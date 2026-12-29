// RIXE private match screen, see RixeConnectPanel.h.
#include "RixeConnectPanel.h"
#include "RixeLocalProfileSubsystem.h"
#include "Widgets/Layout/SScrollBox.h"
#include "RixePrivateCodeSubsystem.h"

#include "Containers/Ticker.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Styling/CoreStyle.h"
#include "RixePresentation.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SDPIScaler.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "RixeConnectPanel"

namespace RixeConnectUI
{
	static TSharedRef<STextBlock> Line(const FText& Text, const FLinearColor& Color)
	{
		return SNew(STextBlock).AutoWrapText(true).ColorAndOpacity(Color).Text(Text);
	}

	static TSharedRef<STextBlock> Heading(const FText& Text)
	{
		return SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 16)).ColorAndOpacity(FLinearColor::White).Text(Text);
	}
}

void SRixeConnectPanel::Construct(const FArguments& InArgs)
{
	using namespace RixeConnectUI;
	Codes = InArgs._Codes;
	Profile = InArgs._Profile;
	OnClose = InArgs._OnClose;

	const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
	const FLinearColor Grey(0.75f, 0.75f, 0.75f);
	const FLinearColor Warning(1.f, 0.75f, 0.2f);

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
			.WidthOverride(640.f)
			[
				SNew(SBorder)
				.BorderImage(RixePresentation::Panel())
				.Padding(24.f)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SBox)
						.MaxDesiredHeight(540.f)
						[
							SNew(SScrollBox)
							+ SScrollBox::Slot()
							[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						RixePresentation::Title(LOCTEXT("Title", "Partie privée"))
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 8.f, 0.f, 16.f)
					[
						Line(LOCTEXT("Intro", "Aucun serveur central ni compte : l'hôte crée un code temporaire et l'envoie par le moyen de son choix, son ami le colle ici. Pas d'invitation automatique."), Grey)
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						Heading(LOCTEXT("JoinTitle", "Rejoindre un ami"))
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f)
					[
						Line(LOCTEXT("JoinWarning", "En rejoignant, l'hôte (et les intermédiaires réseau) voient votre adresse IP. Ne rejoignez que des personnes de confiance."), Warning)
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
						[
							SAssignNew(CodeBox, SEditableTextBox)
							.HintText(LOCTEXT("CodeHint", "Collez le code reçu (RIXE-...)"))
							.Text(FText::FromString(InArgs._InitialCode))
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
							.Text(LOCTEXT("Join", "Rejoindre"))
							.OnClicked_Lambda([this]() { SubmitCode(CodeBox->GetText().ToString()); return FReply::Handled(); })
						]
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 20.f, 0.f, 0.f)
					[
						Heading(LOCTEXT("HostTitle", "Inviter (vous hébergez)"))
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f)
					[
						Line(LOCTEXT("HostWarning", "En hébergeant, vous voyez l'adresse IP de ceux qui vous rejoignent, et votre code contient la vôtre : envoyez-le seulement à des amis. Dès le premier code, la partie est privée : il faut un code pour la rejoindre, l'adresse seule ne suffit plus."), Warning)
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SAssignNew(AddressBox, SEditableTextBox)
						.HintText(LOCTEXT("AddressHint", "Votre IP publique (laisser vide : même réseau local)"))
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f)
					[
						Line(LOCTEXT("Internet", "Par Internet, indiquez votre IP publique et redirigez le port UDP 7777 de votre box vers ce PC."), Grey)
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(1.f)
						[
							SNew(SButton).ButtonStyle(&RixePresentation::Button())
							.HAlign(HAlign_Center)
							.Text(LOCTEXT("Create", "Créer et copier le code"))
							.OnClicked_Lambda([this]() { CreateAndCopy(AddressBox->GetText().ToString()); return FReply::Handled(); })
						]
						+ SHorizontalBox::Slot().AutoWidth().Padding(8.f, 0.f, 0.f, 0.f)
						[
							SNew(SButton).ButtonStyle(&RixePresentation::Button())
							.Text(LOCTEXT("Revoke", "Révoquer"))
							.OnClicked_Lambda([this]() { Revoke(); return FReply::Handled(); })
						]
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 20.f, 0.f, 0.f)
					[
						SNew(SVerticalBox)
						.Visibility(Profile.IsValid() ? EVisibility::Visible : EVisibility::Collapsed)
						+ SVerticalBox::Slot().AutoHeight()
						[
							Heading(LOCTEXT("ServersTitle", "Serveurs favoris"))
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 4.f)
						[
							Line(LOCTEXT("ServersIntro", "Ajoutez à la main l'adresse d'un serveur de confiance. Aucune liste n'est téléchargée."), Grey)
						]
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(SHorizontalBox)
							+ SHorizontalBox::Slot().FillWidth(1.f)
							[
								SAssignNew(ServerNameBox, SEditableTextBox).HintText(LOCTEXT("ServerName", "Nom"))
							]
							+ SHorizontalBox::Slot().FillWidth(1.f).Padding(8.f, 0.f, 0.f, 0.f)
							[
								SAssignNew(ServerAddressBox, SEditableTextBox).HintText(LOCTEXT("ServerAddress", "Adresse (IP ou IP:port)"))
							]
							+ SHorizontalBox::Slot().AutoWidth().Padding(8.f, 0.f, 0.f, 0.f)
							[
								SNew(SButton).ButtonStyle(&RixePresentation::Button())
								.VAlign(VAlign_Center)
								.Text(LOCTEXT("ServerAdd", "Ajouter"))
								.OnClicked_Lambda([this]() { AddServer(ServerNameBox->GetText().ToString(), ServerAddressBox->GetText().ToString()); return FReply::Handled(); })
							]
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 6.f, 0.f, 0.f)
						[
							SAssignNew(ServerList, SVerticalBox)
						]
					]
							]
						]
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.f, 12.f)
					[
						SNew(STextBlock)
						.AutoWrapText(true)
						.ColorAndOpacity(FLinearColor::White)
						.Text_Lambda([this]() { return FText::FromString(Status); })
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
					[
						SNew(SButton).ButtonStyle(&RixePresentation::Button())
						.Text(LOCTEXT("Close", "Fermer (Échap)"))
						.OnClicked_Lambda([this]() { OnClose.ExecuteIfBound(); return FReply::Handled(); })
					]
				]
			]
			]
		]
	];
	RebuildServers();
}

void SRixeConnectPanel::RebuildServers()
{
	ServerList->ClearChildren();
	ServerRows = 0;
	if (const URixeLocalProfileSubsystem* P = Profile.Get())
	{
		for (const TPair<FString, FString>& Server : P->GetServers())
		{
			const FString Name = Server.Key;
			ServerList->AddSlot().AutoHeight().Padding(0.f, 2.f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
				[
					SNew(STextBlock).Text(FText::FromString(Name)).ColorAndOpacity(FLinearColor::White)
				]
				+ SHorizontalBox::Slot().AutoWidth().Padding(0.f, 0.f, 8.f, 0.f)
				[
					SNew(SButton).ButtonStyle(&RixePresentation::Button())
					.Text(LOCTEXT("ServerJoin", "Rejoindre"))
					.OnClicked_Lambda([this, Name]() { JoinServer(Name); return FReply::Handled(); })
				]
				+ SHorizontalBox::Slot().AutoWidth()
				[
					SNew(SButton).ButtonStyle(&RixePresentation::Button())
					.Text(LOCTEXT("ServerRemove", "Retirer"))
					.OnClicked_Lambda([this, Name]() { RemoveServer(Name); return FReply::Handled(); })
				]
			];
			++ServerRows;
		}
	}
}

bool SRixeConnectPanel::AddServer(const FString& Name, const FString& Address)
{
	URixeLocalProfileSubsystem* P = Profile.Get();
	if (!P || !P->AddServer(Name, Address, Status))
	{
		return false;
	}
	ServerNameBox->SetText(FText::GetEmpty());
	ServerAddressBox->SetText(FText::GetEmpty());
	RebuildServers();
	return true;
}

void SRixeConnectPanel::RemoveServer(FString Name)
{
	URixeLocalProfileSubsystem* P = Profile.Get();
	FString Why;
	if (P && P->TryRemoveServer(Name, Why))
	{
		Status = NSLOCTEXT("RixeConnectPanel", "LabelServerRemoved141", "Serveur retiré.").ToString();
		RebuildServers();
	}
	else if (!Why.IsEmpty())
	{
		Status = Why;
	}
}

bool SRixeConnectPanel::JoinServer(FString Name)
{
	URixeLocalProfileSubsystem* P = Profile.Get();
	const bool bJoining = P && P->JoinServer(Name, Status);
	if (bJoining)
	{
		OnClose.ExecuteIfBound();	// may release this panel: nothing may follow
	}
	return bJoining;
}

bool SRixeConnectPanel::CreateAndCopy(const FString& Address)
{
	URixePrivateCodeSubsystem* C = Codes.Get();
	if (!C)
	{
		return false;
	}
	const bool bCreated = C->CreateConnectCode(60, URixePrivateCodeSubsystem::DefaultGuestSeats, Address);
	Status = C->GetLastMessage();
	if (bCreated && C->CopyConnectCode())
	{
		Status += NSLOCTEXT("RixeConnectPanel", "LabelCopiedPasteItIntoYourMessage142", " Copié : collez-le dans le message à votre ami.").ToString();
	}
	return bCreated;
}

void SRixeConnectPanel::Revoke()
{
	if (URixePrivateCodeSubsystem* C = Codes.Get())
	{
		C->RevokeConnectCode();
		Status = C->GetLastMessage();
	}
}

bool SRixeConnectPanel::SubmitCode(const FString& Code)
{
	URixePrivateCodeSubsystem* C = Codes.Get();
	if (!C)
	{
		return false;
	}
	if (Code.TrimStartAndEnd().IsEmpty())
	{
		Status = NSLOCTEXT("RixeConnectPanel", "LabelPasteTheCodeYouReceivedFirst143", "Collez d'abord le code reçu.").ToString();
		return false;
	}
	const bool bJoining = C->JoinConnectCode(Code);
	Status = C->GetLastMessage();
	if (bJoining)
	{
		OnClose.ExecuteIfBound();	// may release this panel: nothing may follow
	}
	return bJoining;
}

TSharedPtr<SWidget> SRixeConnectPanel::GetInitialFocus() const
{
	return CodeBox;
}

FReply SRixeConnectPanel::OnPreviewKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == EKeys::Escape || InKeyEvent.GetKey() == EKeys::Gamepad_FaceButton_Right)
	{
		OnClose.ExecuteIfBound();
		return FReply::Handled();
	}
	return SCompoundWidget::OnPreviewKeyDown(MyGeometry, InKeyEvent);
}

#undef LOCTEXT_NAMESPACE

void URixePrivateCodeSubsystem::OpenConnectPanel(const FString& InitialCode)
{
	// Next frame: the chat box or the main menu sets the input mode right after the call that got us here.
	// A core ticker rather than a game timer, so it also runs when the menu pauses the game.
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this, InitialCode](float)
	{
		ShowConnectPanel(InitialCode);
		return false;
	}));
}

void URixePrivateCodeSubsystem::ShowConnectPanel(const FString& InitialCode)
{
	UGameInstance* GI = GetGameInstance();
	UGameViewportClient* Viewport = GI ? GI->GetGameViewportClient() : nullptr;
	ULocalPlayer* LocalPlayer = GI ? GI->GetFirstGamePlayer() : nullptr;
	APlayerController* PC = GI ? GI->GetFirstLocalPlayerController() : nullptr;
	if (!Viewport || !LocalPlayer || !PC)
	{
		return;
	}
	CloseConnectPanel();
	bCursorBeforePanel = PC->bShowMouseCursor;
	FocusBeforePanel = FSlateApplication::Get().GetUserFocusedWidget(0);
	const TSharedRef<SRixeConnectPanel> Panel = SNew(SRixeConnectPanel)
		.Codes(this)
		.Profile(GI->GetSubsystem<URixeLocalProfileSubsystem>())
		.InitialCode(InitialCode)
		.OnClose(FSimpleDelegate::CreateUObject(this, &URixePrivateCodeSubsystem::CloseConnectPanel));
	ConnectPanel = Panel;
	// Viewport content, not the player layer: that layer is drawn under the menus.
	Viewport->AddViewportWidgetContent(Panel, 500);

	PC->FlushPressedKeys();
	FInputModeUIOnly Mode;
	Mode.SetWidgetToFocus(Panel->GetInitialFocus());
	PC->SetInputMode(Mode);
	PC->bShowMouseCursor = true;
}

void URixePrivateCodeSubsystem::CloseConnectPanel()
{
	if (!ConnectPanel)
	{
		return;
	}
	if (UGameInstance* GI = GetGameInstance())
	{
		UGameViewportClient* Viewport = GI->GetGameViewportClient();
		if (Viewport)
		{
			Viewport->RemoveViewportWidgetContent(ConnectPanel.ToSharedRef());
		}
		if (APlayerController* PC = GI->GetFirstLocalPlayerController())
		{
			// A menu that had the cursor underneath gets it back, with the keyboard.
			if (bCursorBeforePanel)
			{
				FInputModeGameAndUI Mode;
				Mode.SetWidgetToFocus(FocusBeforePanel.Pin());
				PC->SetInputMode(Mode);
			}
			else
			{
				PC->SetInputMode(FInputModeGameOnly());
			}
			PC->bShowMouseCursor = bCursorBeforePanel;
		}
	}
	ConnectPanel.Reset();
}
