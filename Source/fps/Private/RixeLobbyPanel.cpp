#include "RixeLobby.h"
#include "RixeBugReportPanel.h"
#include "RixeCrosshair.h"
#include "RixeFriendsPanel.h"
#include "RixeLocalProfileSubsystem.h"
#include "RixeMenuButtons.h"
#include "RixePresentation.h"
#include "RixePrivateCodeSubsystem.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformApplicationMisc.h"
#include "Styling/CoreStyle.h"
#include "Types/NavigationMetaData.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/Text/STextBlock.h"

namespace RixeLobby
{
	static TSharedRef<STextBlock> Label(const FText& Value, int32 Size, FLinearColor Tint = FLinearColor::White)
	{
		return SNew(STextBlock).Text(Value).ColorAndOpacity(Tint)
			.Font(FCoreStyle::GetDefaultFontStyle("Bold", Size));
	}

	static TSharedRef<STextBlock> Label(const FString& Value, int32 Size, FLinearColor Tint = FLinearColor::White)
	{
		return Label(FText::FromString(Value), Size, Tint);
	}

	static TSharedRef<SButton> Action(const FText& Title, TFunction<void()> Callback, bool bAccent = false)
	{
		return SNew(SButton).ButtonStyle(&RixePresentation::Button()).HAlign(HAlign_Center)
			.ContentPadding(FMargin(15, 10))
			.OnClicked_Lambda([Callback]() { Callback(); return FReply::Handled(); })
			[Label(Title, 14, bAccent ? RixePresentation::Signal : FLinearColor::White)];
	}

	class SPanelView final : public SCompoundWidget
	{
	public:
		SLATE_BEGIN_ARGS(SPanelView) {}
		SLATE_END_ARGS()

		void Construct(const FArguments&, ARixeLobbyView* Camera)
		{
			using namespace RixePresentation;
			View = Camera;
			PC = CastChecked<APlayerController>(Camera->GetOwner());
			auto* GI = PC->GetGameInstance();
			Profile = GI->GetSubsystem<URixeLocalProfileSubsystem>();
			Codes = GI->GetSubsystem<URixePrivateCodeSubsystem>();
			Menu = GI->GetSubsystem<URixeMenuButtonsSubsystem>();
			const auto* State = Camera->GetWorld()->GetGameState<ARixeLobbyState>();
			const FString Package = State->SelectedMapPackage();
			const FText MapTitle = Package.IsEmpty() ? NSLOCTEXT("RixeLobbyPanel", "MapUnavailable", "CARTE INDISPONIBLE") :
				Package.EndsWith(TEXT("Lvl_RixeDepot")) ? NSLOCTEXT("RixeLobbyPanel", "Depot", "DÉPÔT") : NSLOCTEXT("RixeLobbyPanel", "Arena", "ARÈNE");
			const auto Nav = SNew(SHorizontalBox);
			Nav->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(12,0,45,0)[Label(FText::AsCultureInvariant(TEXT("FRAYSHIFT")), 23, Signal)];
			Nav->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(15,0)[Label(NSLOCTEXT("RixeLobbyPanel", "Play", "JOUER"), 14, Signal)];
			auto AddTab = [&](const FText& Title, FName Name)
			{
				const TSharedRef<SButton> Tab = Action(Title, [this, Name]()
				{
					if (Menu.IsValid()) Menu->OpenLobbyTab(Name);
				});
				Nav->AddSlot().AutoWidth().Padding(5,0)[Tab];
				return Tab;
			};
			const TSharedRef<SButton> FirstTab = AddTab(NSLOCTEXT("RixeLobbyPanel", "Classes", "CLASSES"), TEXT("TabArsenal"));
			AddTab(NSLOCTEXT("RixeLobbyPanel", "Settings", "PARAMÈTRES"), TEXT("TabSettings"));
			AddTab(NSLOCTEXT("RixeLobbyPanel", "Profile", "PROFIL"), TEXT("TabProfile"));
			AddTab(NSLOCTEXT("RixeLobbyPanel", "Stats", "STATISTIQUES"), TEXT("TabStats"));
			Nav->AddSlot().FillWidth(1)[SNew(SSpacer)];
			// Up here: the column on the left has no height to spare under the list of players.
			Nav->AddSlot().AutoWidth().Padding(0,0,8,0)[Action(NSLOCTEXT("RixeLobbyPanel", "BugReport", "Signaler un bug"), [this]()
			{
				if (View.IsValid()) View->OpenBugReport();
			})];
			Nav->AddSlot().AutoWidth()[Action(NSLOCTEXT("RixeLobbyPanel", "FriendsHeader", "AMIS"), [this]() { SetFriends(!bFriends); }, true)];

			const auto Left = SNew(SVerticalBox);
			Left->AddSlot().AutoHeight()[Label(NSLOCTEXT("RixeLobbyPanel", "PrivateLobby", "SALON PRIVÉ"), 13, Signal)];
			LastMapPackage = Package;
			Left->AddSlot().AutoHeight().Padding(0,5,0,0)[SAssignNew(MapTitleBox, SBox)[RixePresentation::Title(MapTitle)]];
			const auto ModeRow = SNew(SHorizontalBox);
			ModeRow->AddSlot().FillWidth(1).VAlign(VAlign_Center)[SAssignNew(ModeText, STextBlock).AutoWrapText(true).ColorAndOpacity(FLinearColor::White)
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 14))];
			if (PC->HasAuthority())
			{
				ModeRow->AddSlot().AutoWidth().Padding(4,0)[SAssignNew(Rotation, SButton).ButtonStyle(&Button())
					.ContentPadding(5).OnClicked_Lambda([this]() { if (auto* Mode = Host()) Mode->ToggleRotation(); return FReply::Handled(); })
					[SAssignNew(RotationText, STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 12))]];
			}
			Left->AddSlot().AutoHeight().Padding(0,2,0,16)[ModeRow];
			if (PC->HasAuthority())
			{
				Left->AddSlot().AutoHeight().Padding(0,0,0,6)[SAssignNew(CodeStatus, STextBlock)
					.Font(FCoreStyle::GetDefaultFontStyle("Bold", 12)).ColorAndOpacity(Signal)];
				Left->AddSlot().AutoHeight()[Action(NSLOCTEXT("RixeLobbyPanel", "CopyLobbyCode", "Copier le code du salon"), [this]()
				{
					if (!Codes.IsValid()) return;
					if (Codes->CopyConnectCode()) Notice->SetText(NSLOCTEXT("RixeLobbyPanel", "LobbyCodeCopied", "Code du salon copié"));
					else Codes->OpenConnectPanel(FString());
				}, true)];
				auto Warning = Label(NSLOCTEXT("RixeLobbyPanel", "CodeWarning", "Le code contient votre IP. Réservez-le à vos amis."), 11);
				Warning->SetAutoWrapText(true);
				Left->AddSlot().AutoHeight().Padding(0,6)[Warning];
				Left->AddSlot().AutoHeight()[Action(NSLOCTEXT("RixeLobbyPanel", "ManageCode", "Gérer le code"), [this]()
				{
					if (Codes.IsValid()) Codes->OpenConnectPanel(FString());
				})];
			}
			Left->AddSlot().AutoHeight().Padding(0,16,0,8)[SAssignNew(Count, STextBlock).ColorAndOpacity(Signal)
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 13))];
			Left->AddSlot().FillHeight(1)[SNew(SScrollBox) + SScrollBox::Slot()[SAssignNew(Roster, SVerticalBox)]];
			Left->AddSlot().AutoHeight().Padding(0,6)[SAssignNew(Notice, STextBlock).AutoWrapText(true).ColorAndOpacity(Signal)];
			Left->AddSlot().AutoHeight()[SAssignNew(Ready, SButton).ButtonStyle(&Button()).HAlign(HAlign_Center)
				.ContentPadding(12).OnClicked_Lambda([this]()
				{
					if (auto* Member = Local())
						if (const auto* State = Member->GetWorld()->GetGameState<ARixeLobbyState>()) Member->ServerSetReady(!Member->bLobbyReady, State->PlaylistRevision);
					return FReply::Handled();
				})[SAssignNew(ReadyText, STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 15))]];
			if (PC->HasAuthority())
			{
				Launch = Action(NSLOCTEXT("RixeLobbyPanel", "Launch", "LANCER LA PARTIE"), [this]()
				{
					if (auto* Mode = Host(); Mode && !Mode->Launch())
						Notice->SetText(NSLOCTEXT("RixeLobbyPanel", "LaunchUnavailable", "Lancement indisponible"));
				});
				Launch->SetButtonStyle(&RixePresentation::PrimaryButton());
				Launch->SetToolTipText(NSLOCTEXT("RixeLobbyPanel", "ReadyTooltip", "Tous les joueurs doivent être prêts."));
				Left->AddSlot().AutoHeight().Padding(0,8,0,0)[Launch.ToSharedRef()];
			}
			Left->AddSlot().AutoHeight().Padding(0,8,0,0)[Action(NSLOCTEXT("RixeLobbyPanel", "LeaveLobby", "Quitter le salon"), [this]()
			{
				if (Menu.IsValid()) Menu->LeaveMatch();
			})];

			// Project the foreground trio in the same design space as the scaled menu.
			auto Tags = SNew(SOverlay).Visibility(EVisibility::HitTestInvisible);
			for (int32 I = 0; I < 3; ++I)
			{
				Tags->AddSlot().HAlign(HAlign_Center).VAlign(VAlign_Center)
				[
					SAssignNew(Badges[I], SBorder).BorderImage(Panel()).Padding(FMargin(12,5))
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
						[SAssignNew(Names[I], STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold",12))]
						+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
						[SAssignNew(States[I], STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold",11))]
					]
				];
				Badges[I]->SetVisibility(EVisibility::Hidden);
			}
			ChildSlot
			[
				SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
				[
					SNew(SBox).WidthOverride(1440).HeightOverride(810).Padding(32)
					[
						SNew(SOverlay)
						+ SOverlay::Slot()[Tags]
						+ SOverlay::Slot()
						[
							SNew(SVerticalBox)
							+ SVerticalBox::Slot().AutoHeight()[SNew(SBorder).BorderImage(Panel()).Padding(10)[Nav]]
							+ SVerticalBox::Slot().FillHeight(1).Padding(0,20,0,0)
							[
								SNew(SHorizontalBox)
								+ SHorizontalBox::Slot().AutoWidth()
								[SNew(SBox).WidthOverride(352)[SNew(SBorder).BorderImage(Panel()).Padding(20)[Left]]]
								+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Top).HAlign(HAlign_Left).Padding(20,0)
								[
									SAssignNew(Pause, SButton).ButtonStyle(&Button()).ContentPadding(FMargin(14,10))
									.OnClicked_Lambda([this]()
									{
										if (View.IsValid() && !View->bFixed) View->Motion.bPaused = !View->Motion.bPaused;
										return FReply::Handled();
									})[SAssignNew(PauseText, STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold",13))]
								]
								+ SHorizontalBox::Slot().AutoWidth()
								[SAssignNew(Drawer, SBox).WidthOverride(326).Visibility(EVisibility::Collapsed)[FriendsPanel()]]
							]
						]
					]
				]
			];
			// The D-pad goes straight down or across, and misses the column on the left. These ways lead to "ready".
			// Two of them: the preview button is off when the picture does not move.
			const TSharedRef<FNavigationMetaData> FromTab = MakeShared<FNavigationMetaData>();
			FromTab->SetNavigationExplicit(EUINavigation::Down, Ready);
			FirstTab->AddMetadata(FromTab);
			const TSharedRef<FNavigationMetaData> FromPause = MakeShared<FNavigationMetaData>();
			FromPause->SetNavigationExplicit(EUINavigation::Left, Ready);
			FromPause->SetNavigationExplicit(EUINavigation::Down, Ready);
			Pause->AddMetadata(FromPause);
			Refresh();
		}

		virtual void Tick(const FGeometry& Geometry, double Now, float Delta) override
		{
			SCompoundWidget::Tick(Geometry, Now, Delta);
			if (!PC.IsValid() || !View.IsValid()) return;
			int32 W = 0, H = 0;
			PC->GetViewportSize(W, H);
			const double Scale = FMath::Min(W / 1440., H / 810.);
			for (int32 I = 0; I < 3; ++I)
			{
				FVector Point;
				FVector2D Pixel = FVector2D::ZeroVector;
				bool Show = Scale > 0 && Previous.IsValidIndex(I * 2 + 1) &&
					View->GetBadgePoint(I, Point) && PC->ProjectWorldLocationToScreen(Point, Pixel);
				if (Show)
				{
					const double X = (Pixel.X - W * .5) / Scale;
					const double Y = (Pixel.Y - H * .5) / Scale - 22;
					Show = X > -240 && X < (bFriends ? 260 : 590) && Y > -262 && Y < 330;
					if (Show) Badges[I]->SetRenderTransform(FSlateRenderTransform(FVector2f(float(X), float(Y))));
				}
				Badges[I]->SetVisibility(Show ? EVisibility::HitTestInvisible : EVisibility::Hidden);
			}
		}

		void Refresh()
		{
			if (!View.IsValid() || !PC.IsValid()) return;
			const auto* State = PC->GetWorld()->GetGameState<ARixeLobbyState>();
			const auto* Me = Local();
			if (!State || !Me) return;
			const FString Package = State->SelectedMapPackage();
			if (Package != LastMapPackage)
			{
				LastMapPackage = Package;
				MapTitleBox->SetContent(RixePresentation::Title(Package.IsEmpty() ? NSLOCTEXT("RixeLobbyPanel", "MapUnavailable", "CARTE INDISPONIBLE") :
					Package.EndsWith(TEXT("Lvl_RixeDepot")) ? NSLOCTEXT("RixeLobbyPanel", "Depot", "DÉPÔT") : NSLOCTEXT("RixeLobbyPanel", "Arena", "ARÈNE")));
			}
			if (Rotation)
			{
				Rotation->SetEnabled(!State->bLaunching);
				RotationText->SetText(State->bAutoRotation ? NSLOCTEXT("RixeLobbyPanel", "RotationOn", "Rotation : oui") :
					NSLOCTEXT("RixeLobbyPanel", "RotationOff", "Rotation : non"));
			}
			ModeText->SetText(State->bGunGame ? NSLOCTEXT("RixeLobbyPanel", "GunGame", "JEU D'ARMES") : NSLOCTEXT("RixeLobbyPanel", "TeamDeathmatch", "MATCH À MORT PAR ÉQUIPE"));
			Ready->SetEnabled(!State->bLaunching);
			Ready->SetButtonStyle(Me->bLobbyReady ? &RixePresentation::Button() : &RixePresentation::PrimaryButton());
			if (State->bLaunching) Notice->SetText(NSLOCTEXT("RixeLobbyPanel", "Launching", "Lancement en cours…"));
			Pause->SetEnabled(!View->bFixed);
			PauseText->SetText(View->bFixed ? NSLOCTEXT("RixeLobbyPanel", "FixedView", "Vue fixe") :
				View->Motion.bPaused ? NSLOCTEXT("RixeLobbyPanel", "ResumePreview", "Reprendre l’aperçu") : NSLOCTEXT("RixeLobbyPanel", "PausePreview", "Pause aperçu"));
			ReadyText->SetText(Me->bLobbyReady ? NSLOCTEXT("RixeLobbyPanel", "UnreadyAction", "Je ne suis plus prêt") : NSLOCTEXT("RixeLobbyPanel", "ReadyAction", "Je suis prêt"));
			if (Launch)
			{
				Launch->SetEnabled(Host() && Host()->CanLaunch());
				const FString Code = Codes.IsValid() ? Codes->GetConnectCode() : FString();
				// Don't display a complete invitation in screenshots or streams.
				CodeStatus->SetText(Code.IsEmpty() ? NSLOCTEXT("RixeLobbyPanel", "CodeInactive", "CODE INACTIF") :
					FText::Format(NSLOCTEXT("RixeLobbyPanel", "MaskedCode", "CODE DU SALON    RIXE-••••-{0}"), FText::FromString(Code.Right(4))));
			}

			TArray<FString> Rows;
			TArray<bool> RowReadiness;
			int32 Prepared = 0;
			auto AddMember = [&](const ARixeLobbyMember* Member)
			{
				const FString Prefix = Member == Me ? NSLOCTEXT("RixeLobbyPanel", "YouPrefix", "VOUS  ·  ").ToString() : TEXT("");
				const FString Badge = Member->bLobbyHost ? NSLOCTEXT("RixeLobbyPanel", "HostBadge", "  ·  HÔTE").ToString() : TEXT("");
				const FString Nick = Member == Me && Profile.IsValid() ? Profile->GetPseudonym() : FString();
				Rows.Add(Prefix + (Nick.IsEmpty() ? Member->GetPlayerName() : Nick) + Badge);
				Rows.Add((Member->bLobbyReady ? NSLOCTEXT("RixeLobbyPanel", "Ready", "Prêt") : NSLOCTEXT("RixeLobbyPanel", "NotReady", "Pas prêt")).ToString());
				RowReadiness.Add(Member->bLobbyReady);
				Prepared += Member->bLobbyReady ? 1 : 0;
			};
			AddMember(Me);
			for (const APlayerState* PS : State->PlayerArray)
				if (const auto* Other = Cast<ARixeLobbyMember>(PS); IsValid(Other) && Other != Me) AddMember(Other);
			if (Rows == Previous && RowReadiness == PreviousReadiness) return;
			Previous = Rows;
			PreviousReadiness = RowReadiness;
			Count->SetText(FText::Format(NSLOCTEXT("RixeLobbyPanel", "RosterCount", "JOUEURS   {0}     /     PRÊTS   {1}"), FText::AsNumber(Rows.Num()/2), FText::AsNumber(Prepared)));
			Roster->ClearChildren();
			for (int32 I = 0; I < Rows.Num(); I += 2)
			{
				if (I < 6)
				{
					Names[I/2]->SetText(FText::FromString(Rows[I]));
					States[I/2]->SetText(FText::FromString(Rows[I+1]));
					States[I/2]->SetColorAndOpacity(RowReadiness[I/2]
						? RixePresentation::Signal : FLinearColor(1.f,.63f,.25f));
				}
				auto Name = Label(Rows[I], 13);
				Name->SetAutoWrapText(true);
				Roster->AddSlot().AutoHeight().Padding(0,6,0,1)[Name];
				Roster->AddSlot().AutoHeight()[Label(Rows[I+1], 12, RowReadiness[I/2]
					? RixePresentation::Signal : FLinearColor(1.f,.63f,.25f))];
			}
		}

	private:
		ARixeLobbyMember* Local() const
		{
			return PC.IsValid() ? PC->GetPlayerState<ARixeLobbyMember>() : nullptr;
		}

		ARixeLobbyMode* Host() const
		{
			return PC.IsValid() ? PC->GetWorld()->GetAuthGameMode<ARixeLobbyMode>() : nullptr;
		}

		void SetFriends(bool bOpen)
		{
			bFriends = bOpen;
			Drawer->SetVisibility(bOpen ? EVisibility::Visible : EVisibility::Collapsed);
			if (bOpen) ReloadFriends();
		}

		TSharedRef<SWidget> FriendsPanel()
		{
			return SNew(SBorder).BorderImage(RixePresentation::Panel()).Padding(18)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()[RixePresentation::Title(NSLOCTEXT("RixeLobbyPanel", "Friends", "Amis"))]
				+ SVerticalBox::Slot().AutoHeight().Padding(0,18,0,8)[Action(NSLOCTEXT("RixeLobbyPanel", "CopyFriendCode", "Copier mon code ami"), [this]()
				{
					if (!Profile.IsValid()) return;
					const FString Code = Profile->MakeFriendCode(TEXT("Joueur"));
					if (Code.IsEmpty()) return;
					FPlatformApplicationMisc::ClipboardCopy(*Code);
					FriendNote->SetText(NSLOCTEXT("RixeLobbyPanel", "FriendCodeCopied", "Code ami copié"));
				}, true)]
				+ SVerticalBox::Slot().AutoHeight()[SAssignNew(Input, SEditableTextBox)
					.HintText(NSLOCTEXT("RixeLobbyPanel", "FriendCodeHint", "Coller un code ami")).Padding(10)]
				+ SVerticalBox::Slot().AutoHeight().Padding(0,8)[Action(NSLOCTEXT("RixeLobbyPanel", "AddFriend", "Ajouter"), [this]()
				{
					if (!Profile.IsValid()) return;
					FString Note;
					if (Profile->AddFriendFromCode(Input->GetText().ToString().TrimStartAndEnd(), Note))
						Input->SetText(FText::GetEmpty());
					FriendNote->SetText(FText::FromString(Note));
					ReloadFriends();
				})]
				+ SVerticalBox::Slot().AutoHeight().Padding(0,6)[SAssignNew(FriendNote, STextBlock).AutoWrapText(true)]
				+ SVerticalBox::Slot().FillHeight(1)[SAssignNew(Friends, SScrollBox)]
			];
		}

		void ReloadFriends()
		{
			Friends->ClearChildren();
			if (!Profile.IsValid()) return;
			const auto Entries = Profile->GetFriendEntries();
			if (Entries.IsEmpty()) Friends->AddSlot()[Label(NSLOCTEXT("RixeLobbyPanel", "NoFriends", "Aucun ami enregistré"), 13)];
			for (const auto& Entry : Entries)
			{
				auto Name = Label(Entry.Key, 13);
				Name->SetAutoWrapText(true);
				Friends->AddSlot().Padding(0,6)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().FillWidth(1).VAlign(VAlign_Center)[Name]
					+ SHorizontalBox::Slot().AutoWidth()[Action(NSLOCTEXT("RixeLobbyPanel", "RemoveFriend", "Retirer"), [this, Id = Entry.Value]()
					{
						if (!Profile.IsValid()) return;
						FString Note;
						Profile->TryRemoveFriend(Id, Note);
						FriendNote->SetText(FText::FromString(Note));
						ReloadFriends();
					})]
				];
			}
		}

		TWeakObjectPtr<ARixeLobbyView> View;
		TWeakObjectPtr<APlayerController> PC;
		TWeakObjectPtr<URixeMenuButtonsSubsystem> Menu;
		TWeakObjectPtr<URixeLocalProfileSubsystem> Profile;
		TWeakObjectPtr<URixePrivateCodeSubsystem> Codes;
		bool bFriends = false;
		TArray<FString> Previous;
		TArray<bool> PreviousReadiness;
		TSharedPtr<SBorder> Badges[3];
		TSharedPtr<STextBlock> Names[3], States[3];
		TSharedPtr<SVerticalBox> Roster;
		TSharedPtr<SBox> Drawer, MapTitleBox;
		FString LastMapPackage;
		TSharedPtr<SScrollBox> Friends;
		TSharedPtr<SEditableTextBox> Input;
		TSharedPtr<STextBlock> Notice, Count, ModeText, RotationText, FriendNote, ReadyText, PauseText, CodeStatus;
		TSharedPtr<SButton> Ready, Launch, Pause, Rotation;
	};
}

void ARixeLobbyView::RefreshPanel()
{
	auto* PC = Cast<APlayerController>(GetOwner());
	if (!PC || !PC->IsLocalController() || !GetWorld()->GetGameState<ARixeLobbyState>()) return;
	auto* GI = PC->GetGameInstance();
	auto* Menu = GI->GetSubsystem<URixeMenuButtonsSubsystem>();
	if (!Overlay)
	{
		Viewport = GI->GetGameViewportClient();
		if (!Viewport.IsValid()) return;
		GI->GetSubsystem<URixePrivateCodeSubsystem>()->CloseConnectPanel();
		Overlay = SNew(RixeLobby::SPanelView, this);
		Viewport->AddViewportWidgetContent(Overlay.ToSharedRef(), 200);
		Overlay->SetVisibility(EVisibility::Collapsed);
		// The project controller can create a combat HUD even without a pawn.
		for (UClass* HUD : { LoadClass<UUserWidget>(nullptr, TEXT("/Game/Rixe/UI/WBP_RixeHUD.WBP_RixeHUD_C")), URixeCrosshairWidget::StaticClass() })
		{
			if (!HUD) continue;
			TArray<UUserWidget*> Widgets;
			UWidgetBlueprintLibrary::GetAllWidgetsOfClass(this, Widgets, HUD, true);
			for (auto* Widget : Widgets)
			{
				if (!Widget->IsVisible()) continue;
				HiddenHUDs.Add(Widget);
				Widget->SetVisibility(ESlateVisibility::Collapsed);
			}
		}
	}
	if (Menu->IsMenuVisible())
	{
		Overlay->SetVisibility(EVisibility::Collapsed);
		return;
	}
	if (PC->GetViewTarget() != this) PC->SetViewTarget(this);
	// The bug report panel gives back a shared input mode when it closes: the lobby takes its own again.
	const bool bPanelWasOnTop = bPanelOnTop;
	bPanelOnTop = GI->GetSubsystem<URixeLocalProfileSubsystem>()->GetFriendsPanel().IsValid();
	if (!Overlay->GetVisibility().IsVisible() || !PC->bShowMouseCursor || (bPanelWasOnTop && !bPanelOnTop))
	{
		Overlay->SetVisibility(EVisibility::Visible);
		PC->SetInputMode(FInputModeUIOnly());
		PC->bShowMouseCursor = true;
	}
	StaticCastSharedPtr<RixeLobby::SPanelView>(Overlay)->Refresh();
}

TSharedPtr<SWidget> ARixeLobbyView::GetVisiblePanel() const
{
	return Overlay && Overlay->GetVisibility().IsVisible() ? Overlay : nullptr;
}

void ARixeLobbyView::OpenBugReport()
{
	auto* PC = Cast<APlayerController>(GetOwner());
	auto* Profile = PC && PC->GetGameInstance() ? PC->GetGameInstance()->GetSubsystem<URixeLocalProfileSubsystem>() : nullptr;
	if (!Profile) return;
	Profile->OpenFriendsPanel();
	const TSharedPtr<SRixeFriendsPanel> Panel = Profile->GetFriendsPanel();
	if (!Panel) return;
	Panel->ShowBugPage(true);
	FInputModeUIOnly Mode;
	Mode.SetWidgetToFocus(Panel->GetInitialFocus());
	PC->SetInputMode(Mode);
	bPanelOnTop = true;
	// Everybody ready lets the host start, which would close the page and lose the text being written.
	if (auto* Member = PC->GetPlayerState<ARixeLobbyMember>(); Member && Member->bLobbyReady) Member->ServerSetReady(false, 0);
}

void ARixeLobbyView::EndPlay(const EEndPlayReason::Type Reason)
{
	// A match that starts must not stay under the panel, without mouse or keyboard. Nor the home screen after a lost
	// connection: the player controller is already gone there, so do not ask for it (only the local view sets the flag).
	if (UGameInstance* Game = GetGameInstance(); Game && bPanelOnTop)
		if (auto* Profile = Game->GetSubsystem<URixeLocalProfileSubsystem>()) Profile->CloseFriendsPanel();
	if (Overlay && Viewport.IsValid()) Viewport->RemoveViewportWidgetContent(Overlay.ToSharedRef());
	Overlay.Reset();
	for (auto& HUD : HiddenHUDs)
		if (HUD.IsValid()) HUD->SetVisibility(HUD->IsA<URixeCrosshairWidget>() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::SelfHitTestInvisible);
	if (auto* PC = Cast<APlayerController>(GetOwner()); IsValid(PC) && PC->IsLocalController())
	{
		PC->bShowMouseCursor = false;
		PC->SetInputMode(FInputModeGameOnly());
	}
	Super::EndPlay(Reason);
}
