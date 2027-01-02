// RIXE friends screen, see RixeFriendsPanel.h.
#include "RixeFriendsPanel.h"
#include "RixeBugReportPanel.h"
#include "RixeLocalProfileSubsystem.h"
#include "RixeSavePanel.h"

#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/PlatformApplicationMisc.h"
#include "InputCoreTypes.h"
#include "Styling/CoreStyle.h"
#include "RixePresentation.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SDPIScaler.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "RixeFriendsPanel"

void SRixeFriendsPanel::Construct(const FArguments& InArgs)
{
	Profile = InArgs._Profile;
	DisplayName = InArgs._DisplayName;
	OnClose = InArgs._OnClose;

	const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");

	ChildSlot
	[
		SNew(SBorder)
		.BorderImage(White)
		.BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.6f))
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SDPIScaler).DPIScale(RixePresentation::PanelScale)
			[
			SNew(SBox)
			.WidthOverride(620.f)
			[
				SNew(SBorder)
				.BorderImage(RixePresentation::Panel())
				.Padding(24.f)
				[
					SAssignNew(Pages, SWidgetSwitcher)
					+ SWidgetSwitcher::Slot()
					[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						RixePresentation::Title(LOCTEXT("Title", "Amis"))
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 16.f)
					[
						SNew(STextBlock)
						.AutoWrapText(true)
						.ColorAndOpacity(FLinearColor(0.75f, 0.75f, 0.75f))
						.Text(LOCTEXT("Limits", "La liste reste sur ce PC. Pas de statut en ligne ni d'invitation automatique : envoyez votre code à vos amis par le moyen de votre choix et collez le leur ici."))
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 8.f)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
						[
							SAssignNew(PseudonymBox, SEditableTextBox)
							.HintText(LOCTEXT("PseudonymHint", "Mon pseudonyme (dans mon code ami)"))
							.Text(FText::FromString(Profile.IsValid() ? Profile->GetPseudonym() : FString()))
							.ClearKeyboardFocusOnCommit(false)
							.OnTextCommitted_Lambda([this](const FText& Text, ETextCommit::Type Type)
							{
								if (Type == ETextCommit::OnEnter)
								{
									SavePseudonym(Text.ToString());
								}
							})
						]
						+ SHorizontalBox::Slot().AutoWidth().Padding(8.f, 0.f, 0.f, 0.f)
						[
							SNew(SButton).ButtonStyle(&RixePresentation::Button())
							.VAlign(VAlign_Center)
							.Text(LOCTEXT("Save", "Enregistrer"))
							.OnClicked_Lambda([this]() { SavePseudonym(PseudonymBox->GetText().ToString()); return FReply::Handled(); })
						]
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 0.f, 0.f, 12.f)
					[
						SNew(SButton).ButtonStyle(&RixePresentation::Button())
						.HAlign(HAlign_Center)
						.Text(LOCTEXT("Copy", "Copier mon code ami"))
						.OnClicked_Lambda([this]() { CopyOwnCode(); return FReply::Handled(); })
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
						[
							SAssignNew(CodeBox, SEditableTextBox)
							.HintText(LOCTEXT("Hint", "Code d'un ami (Nom~...)"))
							.ClearKeyboardFocusOnCommit(false)
							.OnTextCommitted_Lambda([this](const FText& Text, ETextCommit::Type Type)
							{
								if (Type == ETextCommit::OnEnter)
								{
									SubmitCode(Text.ToString());
								}
							})
						]
						+ SHorizontalBox::Slot().AutoWidth().Padding(8.f, 0.f, 0.f, 0.f)
						[
							SNew(SButton).ButtonStyle(&RixePresentation::Button())
							.VAlign(VAlign_Center)
							.Text(LOCTEXT("Add", "Ajouter"))
							.OnClicked_Lambda([this]() { SubmitCode(CodeBox->GetText().ToString()); return FReply::Handled(); })
						]
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f)
					[
						SNew(STextBlock)
						.AutoWrapText(true)
						.ColorAndOpacity(FLinearColor(1.f, 0.75f, 0.2f))
						.Text_Lambda([this]() { return FText::FromString(Status); })
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SBox)
						.HeightOverride(220.f)
						[
							SNew(SScrollBox)
							+ SScrollBox::Slot()
							[
								SAssignNew(List, SVerticalBox)
							]
						]
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 16.f, 0.f, 0.f)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().AutoWidth()
						[
							SNew(SButton).ButtonStyle(&RixePresentation::Button())
							.Text(LOCTEXT("Data", "Mes données (sauvegarde, effacement)"))
							.OnClicked_Lambda([this]() { ShowDataPage(true); return FReply::Handled(); })
						]
						+ SHorizontalBox::Slot().AutoWidth().Padding(8.f, 0.f, 0.f, 0.f)
						[
							SNew(SButton).ButtonStyle(&RixePresentation::Button())
							.Text(LOCTEXT("Bug", "Signaler un bug"))
							.OnClicked_Lambda([this]() { ShowBugPage(); return FReply::Handled(); })
						]
						+ SHorizontalBox::Slot().FillWidth(1.f).HAlign(HAlign_Right)
						[
							SNew(SButton).ButtonStyle(&RixePresentation::Button())
							.Text(LOCTEXT("Close", "Fermer (Échap)"))
							.OnClicked_Lambda([this]() { OnClose.ExecuteIfBound(); return FReply::Handled(); })
						]
					]
					]
					+ SWidgetSwitcher::Slot()
					[
						SAssignNew(DataPage, SRixeSavePanel)
						.Profile(Profile.Get())
						.OnBack(FSimpleDelegate::CreateLambda([this]() { ShowDataPage(false); }))
						.OnDataChanged(FSimpleDelegate::CreateLambda([this]()
						{
							PseudonymBox->SetText(FText::FromString(Profile.IsValid() ? Profile->GetPseudonym() : FString()));
							RebuildList();
						}))
					]
					+ SWidgetSwitcher::Slot()
					[
						SAssignNew(BugPage, SRixeBugReportPanel)
						.Profile(Profile.Get())
						.OnBack(FSimpleDelegate::CreateLambda([this]() { BackFromBugPage(); }))
					]
				]
			]
			]
		]
	];
	RebuildList();
}

void SRixeFriendsPanel::ShowDataPage(bool bData)
{
	bBugBackClosesPanel = false;
	if (bData)
	{
		DataPage->Refresh();
	}
	Pages->SetActiveWidgetIndex(bData ? 1 : 0);
}

void SRixeFriendsPanel::ShowBugPage(bool bCloseOnBack)
{
	bBugBackClosesPanel = bCloseOnBack;
	BugPage->Refresh();
	Pages->SetActiveWidgetIndex(2);
}

void SRixeFriendsPanel::BackFromBugPage()
{
	if (!IsBugPageShown()) return;
	const bool bClose = bBugBackClosesPanel;
	ShowDataPage(false);
	if (bClose) OnClose.ExecuteIfBound();
}

bool SRixeFriendsPanel::IsBugPageShown() const
{
	return Pages->GetActiveWidgetIndex() == 2;
}

bool SRixeFriendsPanel::IsDataPageShown() const
{
	return Pages->GetActiveWidgetIndex() == 1;
}

bool SRixeFriendsPanel::SubmitCode(const FString& Code)
{
	URixeLocalProfileSubsystem* P = Profile.Get();
	if (!P)
	{
		return false;
	}
	if (Code.TrimStartAndEnd().IsEmpty())
	{
		Status = NSLOCTEXT("RixeFriendsPanel", "LabelPasteAFriendCodeFirst177", "Collez d'abord le code d'un ami.").ToString();
		return false;
	}
	if (!P->AddFriendFromCode(Code, Status))
	{
		return false;
	}
	CodeBox->SetText(FText::GetEmpty());
	RebuildList();
	return true;
}

bool SRixeFriendsPanel::SavePseudonym(const FString& Name)
{
	URixeLocalProfileSubsystem* P = Profile.Get();
	if (!P || !P->SetPseudonym(Name, Status))
	{
		return false;
	}
	PseudonymBox->SetText(FText::FromString(P->GetPseudonym()));
	return true;
}

void SRixeFriendsPanel::RemoveById(FString FriendId)
{
	URixeLocalProfileSubsystem* P = Profile.Get();
	FString Why;
	if (P && P->TryRemoveFriend(FriendId, Why))
	{
		Status = NSLOCTEXT("RixeFriendsPanel", "LabelFriendRemoved178", "Ami retiré.").ToString();
		RebuildList();
	}
	else if (!Why.IsEmpty())
	{
		Status = Why;
	}
}

void SRixeFriendsPanel::CopyOwnCode()
{
	if (const URixeLocalProfileSubsystem* P = Profile.Get())
	{
		FPlatformApplicationMisc::ClipboardCopy(*P->MakeFriendCode(DisplayName));
		Status = NSLOCTEXT("RixeFriendsPanel", "LabelFriendCodeCopiedOnlyShareItWithP179", "Votre code ami est copié. Envoyez-le seulement aux personnes de votre choix.").ToString();
	}
}

void SRixeFriendsPanel::RebuildList()
{
	List->ClearChildren();
	RowCount = 0;
	if (const URixeLocalProfileSubsystem* P = Profile.Get())
	{
		for (const TPair<FString, FString>& Friend : P->GetFriendEntries())
		{
			const FString Id = Friend.Value;
			List->AddSlot().AutoHeight().Padding(0.f, 2.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
				[
					SNew(STextBlock).Text(FText::FromString(Friend.Key)).ColorAndOpacity(FLinearColor::White)
				]
				+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 12.f, 0.f)
				[
					SNew(SButton).ButtonStyle(&RixePresentation::Button())
					.Text(LOCTEXT("Remove", "Retirer"))
					.OnClicked_Lambda([this, Id]() { RemoveById(Id); return FReply::Handled(); })
				]
			];
			++RowCount;
		}
	}
	if (RowCount == 0)
	{
		List->AddSlot().AutoHeight()
		[
			SNew(STextBlock).Text(LOCTEXT("Empty", "Aucun ami enregistré.")).ColorAndOpacity(FLinearColor(0.75f, 0.75f, 0.75f))
		];
	}
}

TSharedPtr<SWidget> SRixeFriendsPanel::GetInitialFocus() const
{
	return IsBugPageShown() ? BugPage->GetInitialFocus() : TSharedPtr<SWidget>(CodeBox);
}

FReply SRixeFriendsPanel::OnPreviewKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == EKeys::Escape || InKeyEvent.GetKey() == EKeys::Gamepad_FaceButton_Right)
	{
		OnClose.ExecuteIfBound();
		return FReply::Handled();
	}
	return SCompoundWidget::OnPreviewKeyDown(MyGeometry, InKeyEvent);
}

#undef LOCTEXT_NAMESPACE

void URixeLocalProfileSubsystem::OpenFriendsPanel()
{
	UGameInstance* GI = GetGameInstance();
	UGameViewportClient* Viewport = GI ? GI->GetGameViewportClient() : nullptr;
	ULocalPlayer* LocalPlayer = GI ? GI->GetFirstGamePlayer() : nullptr;
	APlayerController* PC = GI ? GI->GetFirstLocalPlayerController() : nullptr;
	if (!Viewport || !LocalPlayer || !PC)
	{
		return;
	}
	CloseFriendsPanel();
	bCursorBeforeFriendsPanel = PC->bShowMouseCursor;
	FocusBeforeFriendsPanel = FSlateApplication::Get().GetUserFocusedWidget(0);
	const TSharedRef<SRixeFriendsPanel> Panel = SNew(SRixeFriendsPanel)
		.Profile(this)
		.DisplayName(PC->PlayerState ? PC->PlayerState->GetPlayerName() : FString())
		.OnClose(FSimpleDelegate::CreateUObject(this, &URixeLocalProfileSubsystem::CloseFriendsPanel));
	FriendsPanel = Panel;
	// Viewport content, not the player layer: that layer is drawn under the menus.
	Viewport->AddViewportWidgetContent(Panel, 500);

	PC->FlushPressedKeys();
	FInputModeUIOnly Mode;
	Mode.SetWidgetToFocus(Panel->GetInitialFocus());
	PC->SetInputMode(Mode);
	PC->bShowMouseCursor = true;
}

void URixeLocalProfileSubsystem::CloseFriendsPanel()
{
	if (!FriendsPanel)
	{
		return;
	}
	if (UGameInstance* GI = GetGameInstance())
	{
		UGameViewportClient* Viewport = GI->GetGameViewportClient();
		if (Viewport)
		{
			Viewport->RemoveViewportWidgetContent(FriendsPanel.ToSharedRef());
		}
		if (APlayerController* PC = GI->GetFirstLocalPlayerController())
		{
			// A menu that had the cursor underneath gets it back, with the keyboard.
			if (bCursorBeforeFriendsPanel)
			{
				FInputModeGameAndUI Mode;
				Mode.SetWidgetToFocus(FocusBeforeFriendsPanel.Pin());
				PC->SetInputMode(Mode);
			}
			else
			{
				PC->SetInputMode(FInputModeGameOnly());
			}
			PC->bShowMouseCursor = bCursorBeforeFriendsPanel;
		}
	}
	FriendsPanel.Reset();
}
