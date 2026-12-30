#include "RixeMenuButtons.h"
#include "RixeSaveFile.h"
#include "RixeLobby.h"
#include "RixeRejoin.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/Package.h"
#include "Materials/MaterialInterface.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "Components/Border.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Styling/CoreStyle.h"
#include "Kismet/GameplayStatics.h"
#include "GameMapsSettings.h"
#include "Kismet/KismetInternationalizationLibrary.h"
#include "Misc/PackageName.h"
#include "RixeAudio.h"
#include "Components/EditableTextBox.h"
#include "Components/WidgetSwitcher.h"
#include "Components/NativeWidgetHost.h"
#include "Components/ScaleBox.h"
#include "Components/Image.h"
#include "ImageUtils.h"
#include "Engine/Texture2D.h"
#include "RixeInspection.h"
#include "RixeCareerStats.h"
#include "RixePadMenu.h"
#include "RixePresentation.h"
#include "RixeRadar.h"
#include "RixeTeamColours.h"
#include "RixeCrosshair.h"
#include "RixeFieldOfView.h"
#include "RixeGraphicsPresets.h"
#include "RixeKeyBindings.h"
#include "RixeTrial.h"
#include "RixeLoadingScreenSubsystem.h"
#include "Engine/LocalPlayer.h"

#include "Blueprint/GameViewportSubsystem.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Framework/Application/SlateApplication.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/GameInstance.h"
#include "RixeLocalProfileSubsystem.h"
#include "RixeGunGameDirector.h"
#include "RixeMatchClock.h"
#include "RixePrivateCodeSubsystem.h"
#include "RixeVoice.h"

#define LOCTEXT_NAMESPACE "RixeMenuButtons"

namespace RixeMenuButtons
{
	// Use the controller's usual input and cursor handling, then select the same tab as a click.
	static void OpenHome(UGameInstance& Game, const TWeakObjectPtr<UUserWidget>& LobbyMenu)
	{
		APlayerController* PC = Game.GetFirstLocalPlayerController();
		UFunction* Open = PC ? PC->FindFunction(TEXT("OpenRixeMenu")) : nullptr;
		if (!Open || Open->NumParms != 0) return;
		PC->ProcessEvent(Open, nullptr);
		UUserWidget* Menu = LobbyMenu.Get();
		if (UButton* Play = Menu ? Cast<UButton>(Menu->WidgetTree->FindWidget(TEXT("TabPlay"))) : nullptr)
		{
			Play->OnClicked.Broadcast();
		}
	}

	/** The two maps of PC 1.0, in the order of the buttons. Both are in MapsToCook (DefaultGame.ini). */
	static const FString HostMaps[] = {
		TEXT("/Game/Variant_Shooter/Lvl_ArenaShooter"),
		TEXT("/Game/Rixe/Maps/Lvl_RixeDepot") };

	/** Names of the two maps and of the two modes, in the order of the buttons. */
	static FText MapName(int32 Index)
	{
		return Index == 0 ? LOCTEXT("Arena", "Arène") : LOCTEXT("Depot", "Dépôt");
	}

	static FText ModeName(int32 Index)
	{
		return Index == 0 ? LOCTEXT("TeamMatch", "Match à mort par équipe") : LOCTEXT("GunGame", "Jeu d'armes");
	}

	/** The words of the aim row above it. */
	static FText SprintName(int32 Index)
	{
		return Index == 0 ? LOCTEXT("SprintHold", "MAINTENIR") : LOCTEXT("SprintToggle", "BASCULER");
	}

	/** Marks the chosen button of a row. */
	static void ShowChoice(const TWeakObjectPtr<UButton>& Button, const FText& Name, bool bSelected)
	{
		if (UTextBlock* Label = Button.IsValid() ? Cast<UTextBlock>(Button->GetContent()) : nullptr)
		{
			Label->SetText(bSelected ? FText::Format(LOCTEXT("SelectedMap", "{0} ✓"), Name) : Name);
			Label->SetColorAndOpacity(bSelected ? RixePresentation::Signal : FLinearColor::White);
		}
	}

	/** The new widgets look and line up like the "join" row of the menu. */
	static void CopySlot(UHorizontalBoxSlot* To, const UWidget* Like)
	{
		if (const UHorizontalBoxSlot* From = Cast<UHorizontalBoxSlot>(Like->Slot))
		{
			To->SetPadding(From->GetPadding());
			To->SetSize(From->GetSize());
			To->SetHorizontalAlignment(From->GetHorizontalAlignment());
			To->SetVerticalAlignment(From->GetVerticalAlignment());
		}
	}

	static void Append(UVerticalBox* Box, UWidget* Child, const UVerticalBoxSlot* Like)
	{
		UVerticalBoxSlot* To = Box->AddChildToVerticalBox(Child);
		if (Like)
		{
			To->SetPadding(Like->GetPadding());
			To->SetSize(Like->GetSize());
			To->SetHorizontalAlignment(Like->GetHorizontalAlignment());
			To->SetVerticalAlignment(Like->GetVerticalAlignment());
		}
	}

	/** A vertical box cannot insert into a live menu: takes off what follows At, adds Child, puts the rest back. */
	static void InsertAt(UVerticalBox* Box, int32 At, UWidget* Child, const UVerticalBoxSlot* LikeSlot)
	{
		TArray<TPair<UWidget*, const UVerticalBoxSlot*>> Below;
		while (At < Box->GetChildrenCount())
		{
			UWidget* Next = Box->GetChildAt(At);
			Below.Emplace(Next, Cast<UVerticalBoxSlot>(Next->Slot));
			Box->RemoveChildAt(At);
		}
		Append(Box, Child, LikeSlot);
		for (const TPair<UWidget*, const UVerticalBoxSlot*>& Entry : Below)
		{
			Append(Box, Entry.Key, Entry.Value);
		}
	}

	static void InsertUnder(UVerticalBox* Box, const UWidget& Above, UWidget* Child)
	{
		InsertAt(Box, Box->GetChildIndex(&Above) + 1, Child, Cast<UVerticalBoxSlot>(Above.Slot));
	}

	/** One framed line of text, as wide as its page. */
	static UTextBlock* MakeStrip(UWidgetTree& Tree, const TCHAR* Name)
	{
		auto* Text = Tree.ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), Name);
		Text->SetFont(FCoreStyle::GetDefaultFontStyle("Bold",15));
		Text->SetColorAndOpacity(RixePresentation::Signal);
		Text->SetAutoWrapText(true);
		auto* Strip = Tree.ConstructWidget<UBorder>();
		Strip->SetBrush(FSlateRoundedBoxBrush(RixePresentation::Ink,3.f,RixePresentation::Edge,1.f));
		Strip->SetPadding(FMargin(12,7));
		Strip->SetContent(Text);
		return Text;
	}

	static UTextBlock* MakeText(UWidgetTree& Tree, const FText& Text, const UTextBlock& Like)
	{
		UTextBlock* Block = Tree.ConstructWidget<UTextBlock>();
		Block->SetText(Text);
		Block->SetFont(Like.GetFont());
		Block->SetColorAndOpacity(Like.GetColorAndOpacity());
		return Block;
	}

	static UButton* MakeButton(UWidgetTree& Tree, UHorizontalBox& Row, FName Name, const FText& Text,
		const UButton& Like, const UTextBlock& LikeText)
	{
		UButton* Button = Tree.ConstructWidget<UButton>(UButton::StaticClass(), Name);
		Button->SetStyle(Like.GetStyle());
		Button->SetBackgroundColor(Like.GetBackgroundColor());
		Button->SetColorAndOpacity(Like.GetColorAndOpacity());
		UButtonSlot* Inner = Cast<UButtonSlot>(Button->AddChild(MakeText(Tree, Text, LikeText)));
		if (const UButtonSlot* From = Cast<UButtonSlot>(LikeText.Slot); From && Inner)
		{
			Inner->SetPadding(From->GetPadding());
			Inner->SetHorizontalAlignment(From->GetHorizontalAlignment());
			Inner->SetVerticalAlignment(From->GetVerticalAlignment());
		}
		CopySlot(Row.AddChildToHorizontalBox(Button), &Like);
		return Button;
	}
}

void URixeMenuButtonsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	if (!IsRunningDedicatedServer() && !IsRunningCommandlet())
	{
		// The Blueprint game instance has read its settings by now: its Init event runs before the subsystems start.
		RixeFieldOfView::ApplyAtStart(*GetGameInstance(), UGameplayStatics::DoesSaveGameExist(TEXT("RixeReglages"), 0));
		KeepChoices(TEXT("RixeChoixMenu"));
		ModelTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this,[this, bPausedHome = false](float) mutable
		{
			// Open once per home world, including a return from a hosted match.
			UWorld* World = GetGameInstance()->GetWorld();
			if (World && World != SeenWorld.Get() && World->HasBegunPlay())
			{
				SeenWorld = World;
				bPausedHome = false;
				if (URixeRejoinSubsystem::ModeOf(World) == NM_Standalone && World->URL.HasOption(TEXT("RixeHome")))
				{
					RixeMenuButtons::OpenHome(*GetGameInstance(), LobbyMenu);
#if WITH_DEV_AUTOMATION_TESTS
					if (FParse::Param(FCommandLine::Get(),TEXT("TrialSmoke")) && LobbyMenu.IsValid())
					{
						auto* B = Cast<UButton>(LobbyMenu->WidgetTree->FindWidget(TEXT("RixeBtnTrial")));
						UE_LOG(LogTemp,Display,TEXT("TrialSmoke button=%d"),int32(B!=nullptr));
						if (B) B->OnClicked.Broadcast();
						else FPlatformMisc::RequestExit(false);
					}
#endif
					// The start screen uses the arena as its backdrop. Keep bots and the match clock idle.
					if (LobbyMenu.IsValid() && LobbyMenu->IsInViewport() && !World->IsPaused())
						bPausedHome = UGameplayStatics::SetGamePaused(World, true);
				}
			}
			if (bPausedHome && World && World == SeenWorld.Get() &&
				(!LobbyMenu.IsValid() || !LobbyMenu->IsInViewport() || !LobbyMenu->IsVisible()))
			{
				UGameplayStatics::SetGamePaused(World, false);
				bPausedHome = false;
			}
			// A guest may receive the state and their PlayerState several frames after map load.
			if (World && World->HasBegunPlay() && World->GetGameState<ARixeLobbyState>() &&
				(!LobbyView.IsValid() || LobbyView->GetWorld() != World))
			{
				auto* PC = GetGameInstance()->GetFirstLocalPlayerController();
				if (PC && PC->GetWorld() == World && PC->GetPlayerState<ARixeLobbyMember>() &&
					GetGameInstance()->GetGameViewportClient())
				{
					FActorSpawnParameters Params;
					Params.Owner = PC;
					Params.ObjectFlags |= RF_Transient;
					LobbyView = World->SpawnActor<ARixeLobbyView>(Params);
				}
			}
			ApplyModels();
			UpdateInspection();
			if (const UUserWidget* Menu = LobbyMenu.Get();
				Menu && Menu->IsInViewport() && Menu->IsVisible() && ++LobbyTicks >= 10)
			{
				LobbyTicks = 0;
				UpdateLobby();
				ShowSprintMode();	// erased or restored data changes it from outside this menu
			}
			// The keys tab fills its rows and saves a new key in Blueprint: the notes about them follow what is on screen.
			if (UUserWidget* Menu = LobbyMenu.Get(); Menu && Menu->IsInViewport() && Menu->IsVisible() && RixeKeyBindings::IsShown(*Menu))
			{
				if (const UEnhancedInputUserSettings* Keys = RixeKeyBindings::SettingsOf(*Menu)) RixeKeyBindings::Refresh(*Menu, *Keys);
			}
			return true;
		}),0.1f);
		if (FSlateApplication::IsInitialized())
		{
			PadMenu = MakeShared<FRixePadMenu>(*this);
			FSlateApplication::Get().RegisterInputPreProcessor(PadMenu);
		}
	}
	if (UGameViewportSubsystem* Viewport = UGameViewportSubsystem::Get())
	{
		WidgetAddedHandle = Viewport->OnWidgetAdded.AddUObject(this, &URixeMenuButtonsSubsystem::HandleWidgetAdded);
	}
}

void URixeMenuButtonsSubsystem::Deinitialize()
{
	if (UGameViewportSubsystem* Viewport = UGameViewportSubsystem::Get())
	{
		Viewport->OnWidgetAdded.Remove(WidgetAddedHandle);
	}
	if (auto Panel = Inspection.Pin()) Panel->Close();
	FTSTicker::GetCoreTicker().RemoveTicker(ModelTicker);
	if (PadMenu && FSlateApplication::IsInitialized())
	{
		PadMenu->RemoveFrame();
		FSlateApplication::Get().UnregisterInputPreProcessor(PadMenu);
	}
	PadMenu.Reset();
	Super::Deinitialize();
}

void URixeMenuButtonsSubsystem::HandleWidgetAdded(UWidget* Widget, ULocalPlayer* Player)
{
	// The event is engine wide: with several players in the editor, each game only handles its own menu.
	UUserWidget* Menu = Cast<UUserWidget>(Widget);
	if (Menu && Menu->GetGameInstance() == GetGameInstance())
	{
		AddToMenu(Menu);
		HideTalkKey();
		if (!RixeVoice::IsEnabled())
		{
			RixeVoice::HideTalkKeyHint(*Menu);
		}
		RixePresentation::Apply(*Menu);
		// In the lobby keep the live level behind the existing class, profile and settings pages.
		if (Menu->GetWorld() && Menu->GetWorld()->GetGameState<ARixeLobbyState>() && Menu->WidgetTree &&
			Menu->GetClass()->GetName() == TEXT("WBP_RixeMenu_C"))
		{
			if (auto* Card = Cast<UBorder>(Menu->WidgetTree->FindWidget(TEXT("Card"))))
				Card->SetBrush(FSlateRoundedBoxBrush(RixePresentation::Ink, 5.f, RixePresentation::Edge, 1.f));
		}
	}
}

void URixeMenuButtonsSubsystem::HideTalkKey()
{
	if (const UUserWidget* Menu = LobbyMenu.Get(); Menu && !RixeVoice::IsEnabled())
	{
		RixeVoice::HideTalkKeyRow(*Menu);
	}
}

bool URixeMenuButtonsSubsystem::AddToMenu(UUserWidget* Menu)
{
	if (!Menu || !Menu->WidgetTree || Menu->GetClass()->GetName() != TEXT("WBP_RixeMenu_C"))
	{
		return false;
	}
	UWidgetTree& Tree = *Menu->WidgetTree;
	UVerticalBox* Page = Cast<UVerticalBox>(Tree.FindWidget(TEXT("PagePlay")));
	const UWidget* JoinRow = Tree.FindWidget(TEXT("RowJoin"));
	const UTextBlock* JoinLabel = Cast<UTextBlock>(Tree.FindWidget(TEXT("RowJoin_Lbl")));
	const UButton* JoinButton = Cast<UButton>(Tree.FindWidget(TEXT("BtnJoin")));
	const UTextBlock* JoinText = Cast<UTextBlock>(Tree.FindWidget(TEXT("BtnJoin_Txt")));
	if (!Page || !JoinRow || !JoinLabel || !JoinButton || !JoinText || Tree.FindWidget(TEXT("RixeRowSocial")))
	{
		return false;
	}

	UHorizontalBox* Row = Tree.ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("RixeRowSocial"));
	UTextBlock* Label = RixeMenuButtons::MakeText(Tree, LOCTEXT("RowLabel", "Entre amis"), *JoinLabel);
	Label->SetMinDesiredWidth(JoinLabel->GetMinDesiredWidth());
	RixeMenuButtons::CopySlot(Row->AddChildToHorizontalBox(Label), JoinLabel);
	UButton* Friends = RixeMenuButtons::MakeButton(Tree, *Row, TEXT("RixeBtnFriends"), LOCTEXT("Friends", "Amis"),
		*JoinButton, *JoinText);
	Friends->OnClicked.AddDynamic(this, &URixeMenuButtonsSubsystem::OpenFriends);
	UButton* Private = RixeMenuButtons::MakeButton(Tree, *Row, TEXT("RixeBtnPrivate"), LOCTEXT("Private", "Partie privée"),
		*JoinButton, *JoinText);
	Private->OnClicked.AddDynamic(this, &URixeMenuButtonsSubsystem::OpenPrivateMatch);

	// The row goes at the end of the multiplayer section, before the training one. A vertical box cannot insert into a
	// live menu: take off what follows, append the row, put the rest back.
	const int32 At = Page->GetChildIndex(Tree.FindWidget(TEXT("HdrRange")));
	TArray<TPair<UWidget*, const UVerticalBoxSlot*>> After;
	while (At != INDEX_NONE && At < Page->GetChildrenCount())
	{
		UWidget* Child = Page->GetChildAt(At);
		After.Emplace(Child, Cast<UVerticalBoxSlot>(Child->Slot));
		Page->RemoveChildAt(At);
	}
	RixeMenuButtons::Append(Page, Row, Cast<UVerticalBoxSlot>(JoinRow->Slot));
	for (const TPair<UWidget*, const UVerticalBoxSlot*>& Entry : After)
	{
		RixeMenuButtons::Append(Page, Entry.Key, Entry.Value);
	}
	if (auto* Training = Cast<UHorizontalBox>(Tree.FindWidget(TEXT("RowRange"))); Training && IsHomePage())
	{
		auto* Trial = RixeMenuButtons::MakeButton(Tree, *Training, TEXT("RixeBtnTrial"), ARixeTrial::MapTitle(false), *JoinButton, *JoinText);
		Trial->OnClicked.AddDynamic(this, &URixeMenuButtonsSubsystem::OpenTrial);
        auto* Canopy = RixeMenuButtons::MakeButton(Tree, *Training, TEXT("RixeBtnTrialCanopy"), ARixeTrial::MapTitle(true), *JoinButton, *JoinText);
        Canopy->OnClicked.AddDynamic(this, &URixeMenuButtonsSubsystem::OpenTrialCanopy);
	}
	// The map and mode choices sit just above the host button.
	UWidget* HostRow = Tree.FindWidget(TEXT("BtnHost"));
	while (HostRow && HostRow->GetParent() && HostRow->GetParent() != Page)
	{
		HostRow = HostRow->GetParent();
	}
	const int32 HostAt = HostRow ? Page->GetChildIndex(HostRow) : INDEX_NONE;
	if (HostAt != INDEX_NONE)
	{
		UHorizontalBox* MapRow = Tree.ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("RixeRowMap"));
		UTextBlock* MapLabel = RixeMenuButtons::MakeText(Tree, LOCTEXT("MapLabel", "Carte"), *JoinLabel);
		MapLabel->SetMinDesiredWidth(JoinLabel->GetMinDesiredWidth());
		RixeMenuButtons::CopySlot(MapRow->AddChildToHorizontalBox(MapLabel), JoinLabel);
		MapButtons[0] = RixeMenuButtons::MakeButton(Tree, *MapRow, TEXT("RixeBtnMapArena"), RixeMenuButtons::MapName(0),
			*JoinButton, *JoinText);
		MapButtons[0]->OnClicked.AddDynamic(this, &URixeMenuButtonsSubsystem::ChooseArena);
		MapButtons[1] = RixeMenuButtons::MakeButton(Tree, *MapRow, TEXT("RixeBtnMapDepot"), RixeMenuButtons::MapName(1),
			*JoinButton, *JoinText);
		MapButtons[1]->OnClicked.AddDynamic(this, &URixeMenuButtonsSubsystem::ChooseDepot);
		UHorizontalBox* ModeRow = Tree.ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("RixeRowMode"));
		UTextBlock* ModeLabel = RixeMenuButtons::MakeText(Tree, LOCTEXT("ModeLabel", "Mode"), *JoinLabel);
		ModeLabel->SetMinDesiredWidth(JoinLabel->GetMinDesiredWidth());
		RixeMenuButtons::CopySlot(ModeRow->AddChildToHorizontalBox(ModeLabel), JoinLabel);
		ModeButtons[0] = RixeMenuButtons::MakeButton(Tree, *ModeRow, TEXT("RixeBtnModeTeam"), RixeMenuButtons::ModeName(0),
			*JoinButton, *JoinText);
		ModeButtons[0]->OnClicked.AddDynamic(this, &URixeMenuButtonsSubsystem::ChooseTeamMatch);
		ModeButtons[1] = RixeMenuButtons::MakeButton(Tree, *ModeRow, TEXT("RixeBtnModeGunGame"), RixeMenuButtons::ModeName(1),
			*JoinButton, *JoinText);
		ModeButtons[1]->OnClicked.AddDynamic(this, &URixeMenuButtonsSubsystem::ChooseGunGame);
		ShowChoices();

		TArray<TPair<UWidget*, const UVerticalBoxSlot*>> Below;
		while (HostAt < Page->GetChildrenCount())
		{
			UWidget* Child = Page->GetChildAt(HostAt);
			Below.Emplace(Child, Cast<UVerticalBoxSlot>(Child->Slot));
			Page->RemoveChildAt(HostAt);
		}
		RixeMenuButtons::Append(Page, MapRow, Cast<UVerticalBoxSlot>(JoinRow->Slot));
		RixeMenuButtons::Append(Page, ModeRow, Cast<UVerticalBoxSlot>(JoinRow->Slot));
		for (UWidget* ChoiceRow : { static_cast<UWidget*>(MapRow), static_cast<UWidget*>(ModeRow) })
		{
			UVerticalBoxSlot* RowSlot = Cast<UVerticalBoxSlot>(ChoiceRow->Slot);
			FMargin Space = RowSlot->GetPadding();
			Space.Bottom = FMath::Max(Space.Bottom, 6.f);
			RowSlot->SetPadding(Space);
		}
		for (const TPair<UWidget*, const UVerticalBoxSlot*>& Entry : Below)
		{
			RixeMenuButtons::Append(Page, Entry.Key, Entry.Value);
		}
	}
	// The sound screen (spec 77 and 76) sits under the volume slider of the Audio tab.
	UWidget* VolumeRow = Tree.FindWidget(TEXT("SldVol"));
	while (VolumeRow && VolumeRow->GetParent() && !VolumeRow->GetParent()->IsA<UVerticalBox>())
	{
		VolumeRow = VolumeRow->GetParent();
	}
	if (UVerticalBox* AudioPage = VolumeRow ? Cast<UVerticalBox>(VolumeRow->GetParent()) : nullptr)
	{
		UHorizontalBox* SoundRow = Tree.ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("RixeRowSounds"));
		UButton* Sounds = RixeMenuButtons::MakeButton(Tree, *SoundRow, TEXT("RixeBtnSounds"), LOCTEXT("Sounds", "Sons et indicateur"),
			*JoinButton, *JoinText);
		Sounds->OnClicked.AddDynamic(this, &URixeMenuButtonsSubsystem::OpenSounds);
		RixeMenuButtons::Append(AudioPage, SoundRow, Cast<UVerticalBoxSlot>(VolumeRow->Slot));
	}
	AddFieldOfView(Tree, *JoinButton, *JoinText);
	AddSprintMode(Tree);
	// The crosshair (spec 21) and loading-screen (spec 72) screens sit at the end of the Graphics tab.
	if (UVerticalBox* GraphicsPage = Cast<UVerticalBox>(Tree.FindWidget(TEXT("PageGfx"))))
	{
		auto* Languages = Tree.ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("RixeLanguages"));
		auto* Language = RixeMenuButtons::MakeButton(Tree, *Languages, TEXT("RixeLanguage"),
			LOCTEXT("Language", "Langue  ·  Français  ›"), *JoinButton, *JoinText);
		Language->OnClicked.AddDynamic(this, &URixeMenuButtonsSubsystem::NextLanguage);
		RixeMenuButtons::InsertAt(GraphicsPage, 0, Languages, Cast<UVerticalBoxSlot>(JoinRow->Slot));

		UHorizontalBox* CrosshairRow = Tree.ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("RixeRowCrosshair"));
		UButton* Crosshair = RixeMenuButtons::MakeButton(Tree, *CrosshairRow, TEXT("RixeBtnCrosshair"),
			LOCTEXT("Crosshair", "Réticule"), *JoinButton, *JoinText);
		Crosshair->OnClicked.AddDynamic(this, &URixeMenuButtonsSubsystem::OpenCrosshair);
		UButton* Loading = RixeMenuButtons::MakeButton(Tree, *CrosshairRow, TEXT("RixeBtnLoading"),
			LOCTEXT("LoadingScreen", "Écran de chargement"), *JoinButton, *JoinText);
		Loading->OnClicked.AddDynamic(this, &URixeMenuButtonsSubsystem::OpenLoadingScreen);
		RixeMenuButtons::Append(GraphicsPage, CrosshairRow, Cast<UVerticalBoxSlot>(JoinRow->Slot));
	}
	// The team colour screen (spec 88) sits at the end of the graphics page.
	if (UVerticalBox* GraphicsPage = Cast<UVerticalBox>(Tree.FindWidget(TEXT("PageGfx"))))
	{
		UHorizontalBox* ColourRow = Tree.ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("RixeRowColours"));
		UButton* Colours = RixeMenuButtons::MakeButton(Tree, *ColourRow, TEXT("RixeBtnColours"),
			LOCTEXT("Colours", "Couleurs d'équipe"), *JoinButton, *JoinText);
		Colours->OnClicked.AddDynamic(this, &URixeMenuButtonsSubsystem::OpenColours);
		RixeMenuButtons::Append(GraphicsPage, ColourRow, Cast<UVerticalBoxSlot>(JoinRow->Slot));

		UHorizontalBox* RadarRow = Tree.ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("RixeRowRadar"));
		UButton* Radar = RixeMenuButtons::MakeButton(Tree, *RadarRow, TEXT("RixeBtnRadar"), LOCTEXT("Radar", "Radar et repères"), *JoinButton, *JoinText);
		Radar->OnClicked.AddDynamic(this, &URixeMenuButtonsSubsystem::OpenRadar);
		RixeMenuButtons::Append(GraphicsPage, RadarRow, Cast<UVerticalBoxSlot>(JoinRow->Slot));
	}
	// The Blueprint's QuitGame action is only appropriate outside a network match.
	const UWorld* MenuWorld = Menu->GetWorld();
	if (MenuWorld && URixeRejoinSubsystem::ModeOf(MenuWorld) != NM_Standalone)
	{
		UButton* Quit = Cast<UButton>(Tree.FindWidget(TEXT("BtnQuit")));
		UTextBlock* Caption = Cast<UTextBlock>(Tree.FindWidget(TEXT("BtnQuit_Txt")));
		if (Quit && Caption)
		{
			Quit->OnClicked.Clear();
			Quit->OnClicked.AddDynamic(this, &URixeMenuButtonsSubsystem::LeaveMatch);
			Caption->SetText(LOCTEXT("LeaveMatch", "QUITTER LA PARTIE"));
		}
	}
	const bool bHome = MenuWorld && URixeRejoinSubsystem::ModeOf(MenuWorld) == NM_Standalone && MenuWorld->URL.HasOption(TEXT("RixeHome"));
	const bool bInLobby = MenuWorld && MenuWorld->GetGameState<ARixeLobbyState>();
	if (bHome)
	{
		if (auto* Host = Cast<UButton>(Tree.FindWidget(TEXT("BtnHost"))))
		{
			Host->OnClicked.Clear();
			Host->OnClicked.AddDynamic(this, &URixeMenuButtonsSubsystem::CreateLobby);
			if (auto* Text = Cast<UTextBlock>(Host->GetContent()))
				Text->SetText(LOCTEXT("CreateLobby", "CRÉER UN SALON PRIVÉ"));
		}
		CastChecked<UTextBlock>(Private->GetContent())->SetText(LOCTEXT("JoinLobby", "Rejoindre par code"));
	}
	// The Blueprint retains its direct-address join for non-private servers.
	UTextBlock* Summary = RixeMenuButtons::MakeStrip(Tree, TEXT("LobbySummary"));
	UWidget* Strip = Summary->GetParent();
	Page->AddChildToVerticalBox(Strip)->SetPadding(FMargin(0,12,0,0));
	LobbyMenu = Menu;
	if (bHome || bInLobby)
	{
		AddHomeNavigation();
		Strip->SetVisibility(ESlateVisibility::Collapsed);
		if (auto* Hint = Tree.FindWidget(TEXT("Hint"))) Hint->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (bInLobby)
	{
		if (auto* Play = Cast<UButton>(Tree.FindWidget(TEXT("TabPlay"))))
		{
			Play->OnClicked.Clear();
			Play->OnClicked.AddDynamic(this, &URixeMenuButtonsSubsystem::ReturnToLobby);
		}
		if (auto* Resume = Cast<UTextBlock>(Tree.FindWidget(TEXT("BtnResume_Txt"))))
			Resume->SetText(LOCTEXT("ResumeLobby", "RETOUR AU SALON"));
		if (auto* Quit = Cast<UTextBlock>(Tree.FindWidget(TEXT("BtnQuit_Txt"))))
			Quit->SetText(LOCTEXT("QuitLobby", "QUITTER LE SALON"));
		Page->SetVisibility(ESlateVisibility::Collapsed);
	}
	LobbySummary = Summary;
	UpdateLobby();
	// The menu fills its key list again on a reset, before this handler: the Blueprint's own comes first.
	if (UButton* ResetKeys = Cast<UButton>(Tree.FindWidget(TEXT("BtnResetKeys"))))
	{
		ResetKeys->OnClicked.AddDynamic(this, &URixeMenuButtonsSubsystem::HideTalkKey);
	}
	// Keys used by several actions (spec 32.2), told between the list and the button that resets them all.
	auto* KeyPage = Cast<UVerticalBox>(Tree.FindWidget(TEXT("PageKeys")));
	const auto* KeyScroll = Cast<UScrollBox>(Tree.FindWidget(TEXT("KeyScroll")));
	if (KeyPage && KeyScroll && KeyScroll->GetParent() == KeyPage)
	{
		auto* Shared = Tree.ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), TEXT("RixeKeyConflicts"));
		FSlateFontInfo Font = JoinText->GetFont();
		Font.Size = 13;
		Shared->SetFont(Font);
		Shared->SetColorAndOpacity(RixeKeyBindings::Warning);
		Shared->SetAutoWrapText(true);
		Shared->SetVisibility(ESlateVisibility::Collapsed);
		RixeMenuButtons::InsertUnder(KeyPage, *KeyScroll, Shared);
		if (auto* Place = Cast<UVerticalBoxSlot>(Shared->Slot))
		{
			Place->SetSize(FSlateChildSize(ESlateSizeRule::Automatic));
			Place->SetPadding(FMargin(0.f, 6.f));
		}
	}
	// Keep the Blueprint choice objects and their original selection callbacks.
	auto* Arsenal = Cast<UVerticalBox>(Tree.FindWidget(TEXT("PageArsenal")));
	auto* Head = Cast<UTextBlock>(Tree.FindWidget(TEXT("TxtArsenal")));
	if (auto* Attachments = Cast<UTextBlock>(Tree.FindWidget(TEXT("LblAtt"))))
	{
		Attachments->SetText(LOCTEXT("MainAttachments", "Accessoires de l’arme principale"));
		Attachments->SetToolTipText(LOCTEXT("EditAttachments", "Sélectionnez l’arme principale pour modifier ses accessoires."));
	}
	if (Arsenal && Head && Arsenal->GetChildIndex(Head) == 0)
	{
		TArray<TPair<UWidget*,const UVerticalBoxSlot*>> Rows;
		while (Arsenal->GetChildrenCount() > 1)
		{
			UWidget* Child = Arsenal->GetChildAt(1);
			Rows.Emplace(Child, Cast<UVerticalBoxSlot>(Child->Slot));
			Arsenal->RemoveChildAt(1);
		}
		auto* Bar = Tree.ConstructWidget<UHorizontalBox>();
		for (int32 Group = 0; Group < 3; ++Group)
		{
			auto* Pick = RixeMenuButtons::MakeButton(Tree, *Bar, *FString::Printf(TEXT("Model%d"),Group),
				FText::GetEmpty(), *JoinButton, *JoinText);
			Pick->SetToolTipText(LOCTEXT("NextLook","Parcourir les modèles de cette catégorie. STANDARD rétablit le modèle d’origine."));
			CastChecked<UHorizontalBoxSlot>(Pick->Slot)->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
			ModelLabels[Group] = Cast<UTextBlock>(Pick->GetContent());
			if (Group == 0) Pick->OnClicked.AddDynamic(this, &URixeMenuButtonsSubsystem::NextRifle);
			if (Group == 1) Pick->OnClicked.AddDynamic(this, &URixeMenuButtonsSubsystem::NextCompact);
			if (Group == 2) Pick->OnClicked.AddDynamic(this, &URixeMenuButtonsSubsystem::NextSidearm);
		}
		Head->SetVisibility(ESlateVisibility::Collapsed);
		auto* Split = Tree.ConstructWidget<UHorizontalBox>();
		Arsenal->AddChildToVerticalBox(Split)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		auto Column = [&](float Weight)
		{
			auto* Frame = Tree.ConstructWidget<UBorder>();
			Frame->SetBrush(FSlateRoundedBoxBrush(RixePresentation::Ink, 2.f, RixePresentation::Edge, 1.f));
			Frame->SetPadding(FMargin(9,6));
			auto* Fit = Tree.ConstructWidget<UScaleBox>();
			Fit->SetStretch(EStretch::ScaleToFit);
			Fit->SetStretchDirection(EStretchDirection::DownOnly);
			Frame->SetContent(Fit);
			auto* List = Tree.ConstructWidget<UVerticalBox>();
			Fit->AddChild(List);
			FSlateChildSize Size(ESlateSizeRule::Fill);
			Size.Value = Weight;
			Split->AddChildToHorizontalBox(Frame)->SetSize(Size);
			return List;
		};
		auto* Types = Column(.18f);
		auto* Center = Tree.ConstructWidget<UVerticalBox>();
		FSlateChildSize Size(ESlateSizeRule::Fill);
		Size.Value = .58f;
		auto* Middle = Split->AddChildToHorizontalBox(Center);
		Middle->SetSize(Size);
		Middle->SetPadding(FMargin(7,0));
		auto* Specs = Column(.24f);
		auto* Host = Tree.ConstructWidget<UNativeWidgetHost>(UNativeWidgetHost::StaticClass(), TEXT("WeaponInspection"));
		TSharedRef<SRixeInspection> Panel = SNew(SRixeInspection);
		Inspection = Panel;
		Host->SetContent(Panel);
		Center->AddChildToVerticalBox(Host)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		auto* Finish = Tree.ConstructWidget<UScaleBox>();
		Finish->SetStretch(EStretch::ScaleToFit);
		Finish->SetStretchDirection(EStretchDirection::DownOnly);
		Center->AddChildToVerticalBox(Finish)->SetPadding(FMargin(0,5));
		Panel->OnGallery = [Left = TWeakObjectPtr<UWidget>(Types->GetParent()->GetParent()),
			Right = TWeakObjectPtr<UWidget>(Specs->GetParent()->GetParent()), Skins = TWeakObjectPtr<UWidget>(Finish), MenuTree = TWeakObjectPtr<UWidgetTree>(&Tree)](bool bExpanded)
		{
			if (MenuTree.IsValid())
				if (auto* Strip = MenuTree->FindWidget(TEXT("BaseComparison")))
					Strip->SetVisibility(bExpanded ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
			for (auto Side : {Left, Right, Skins})
				if (Side.IsValid()) Side->SetVisibility(bExpanded ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
		};
		auto* Header = Tree.ConstructWidget<UTextBlock>();
		Header->SetText(LOCTEXT("WeaponCharacteristics", "CARACTÉRISTIQUES"));
		Header->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 15));
		Header->SetColorAndOpacity(RixePresentation::Signal);
		Specs->AddChildToVerticalBox(Header)->SetPadding(FMargin(0,5));
		auto* Data = Tree.ConstructWidget<UTextBlock>(UTextBlock::StaticClass(),TEXT("WeaponData"));
		Data->SetFont(FCoreStyle::GetDefaultFontStyle("Regular", 15));
		Specs->AddChildToVerticalBox(Data)->SetPadding(FMargin(0,4,0,10));
		for (const auto& Entry : Rows)
		{
			auto* Item = Entry.Key;
			const FName Id = Item->GetFName();
			if (Id == TEXT("RowSkin")) Finish->AddChild(Item);
			else if (Id == TEXT("RowPrim") || Id == TEXT("RowSec") || Id == TEXT("RowAtt"))
			{
				auto* List = Id == TEXT("RowAtt") ? Specs : Types;
				List->AddChildToVerticalBox(Item);
				auto* Stack = Tree.ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), *FString::Printf(TEXT("Stack%s"), *Item->GetName()));
				List->AddChildToVerticalBox(Stack);
			}
			else if (Id == TEXT("LblPrim") || Id == TEXT("LblSec") || Id == TEXT("LblAtt"))
				(Id == TEXT("LblAtt") ? Specs : Types)->AddChildToVerticalBox(Item)->SetPadding(FMargin(0,4));
			else
			{
				Arsenal->AddChildToVerticalBox(Item);
				Item->SetVisibility(ESlateVisibility::Collapsed);
			}
		}
		while (Bar->GetChildrenCount())
		{
			auto* Pick = Bar->GetChildAt(0);
			Bar->RemoveChildAt(0);
			Types->AddChildToVerticalBox(Pick)->SetPadding(FMargin(0,2));
		}
		RefreshModels();
	}
	return true;
}

void URixeMenuButtonsSubsystem::AddFieldOfView(UWidgetTree& Tree, const UButton& LikeButton, const UTextBlock& LikeText)
{
	USlider* Slider = Cast<USlider>(Tree.FindWidget(TEXT("SldFov")));
	UHorizontalBox* Row = Cast<UHorizontalBox>(Tree.FindWidget(TEXT("RowFov")));
	const UTextBlock* Label = Cast<UTextBlock>(Tree.FindWidget(TEXT("RowFov_Lbl")));
	UVerticalBox* Page = Row ? Cast<UVerticalBox>(Row->GetParent()) : nullptr;
	if (!Slider || !Label || !Page)
	{
		return;
	}
	Slider->SetMinValue(RixeFieldOfView::Min);
	Slider->SetMaxValue(RixeFieldOfView::Max);
	// The Blueprint shows, applies and saves the value when the slider changes. Nothing happens for a value already allowed.
	Slider->SetValue(RixeFieldOfView::Clamp(Slider->GetValue()));
	FieldOfViewSlider = Slider;

	UButton* Reset = RixeMenuButtons::MakeButton(Tree, *Row, TEXT("RixeBtnFovReset"), LOCTEXT("FovReset", "Réinitialiser"),
		LikeButton, LikeText);
	CastChecked<UHorizontalBoxSlot>(Reset->Slot)->SetPadding(FMargin(14.f, 0.f, 0.f, 0.f));
	Reset->OnClicked.AddDynamic(this, &URixeMenuButtonsSubsystem::ResetFieldOfView);

	UTextBlock* Note = RixeMenuButtons::MakeText(Tree,
		LOCTEXT("FovNote", "Angle horizontal sur un écran 16:9. Une valeur élevée peut réduire les performances."), *Label);
	FSlateFontInfo Font = Label->GetFont();
	Font.Size = FMath::Max(8.f, Font.Size * 0.75f);
	Note->SetFont(Font);
	Note->SetAutoWrapText(true);
	RixeMenuButtons::InsertUnder(Page, *Row, Note);
}

void URixeMenuButtonsSubsystem::AddSprintMode(UWidgetTree& Tree)
{
	UHorizontalBox* AimRow = Cast<UHorizontalBox>(Tree.FindWidget(TEXT("RowAim")));
	const UTextBlock* AimLabel = Cast<UTextBlock>(Tree.FindWidget(TEXT("RowAim_Lbl")));
	const UButton* AimHold = Cast<UButton>(Tree.FindWidget(TEXT("BtnAimHold")));
	const UButton* AimToggle = Cast<UButton>(Tree.FindWidget(TEXT("BtnAimToggle")));
	const UTextBlock* AimText = AimHold ? Cast<UTextBlock>(AimHold->GetContent()) : nullptr;
	UVerticalBox* Page = AimRow ? Cast<UVerticalBox>(AimRow->GetParent()) : nullptr;
	if (!AimLabel || !AimToggle || !AimText || !Page)
	{
		return;
	}
	UHorizontalBox* Row = Tree.ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("RixeRowSprint"));
	UTextBlock* Label = RixeMenuButtons::MakeText(Tree, LOCTEXT("SprintMode", "Mode de course"), *AimLabel);
	Label->SetMinDesiredWidth(AimLabel->GetMinDesiredWidth());
	Row->AddChildToHorizontalBox(Label);
	RixeMenuButtons::CopySlot(Cast<UHorizontalBoxSlot>(Label->Slot), AimLabel);
	SprintButtons[0] = RixeMenuButtons::MakeButton(Tree, *Row, TEXT("RixeBtnSprintHold"), RixeMenuButtons::SprintName(0), *AimHold, *AimText);
	SprintButtons[1] = RixeMenuButtons::MakeButton(Tree, *Row, TEXT("RixeBtnSprintToggle"), RixeMenuButtons::SprintName(1), *AimToggle, *AimText);
	for (const auto& Button : SprintButtons)
	{
		// The Blueprint tints the aim button in use, and that tint came with the copy.
		Button->SetBackgroundColor(FLinearColor::White);
	}
	SprintButtons[0]->OnClicked.AddDynamic(this, &URixeMenuButtonsSubsystem::HoldToSprint);
	SprintButtons[1]->OnClicked.AddDynamic(this, &URixeMenuButtonsSubsystem::PressToSprint);
	RixeMenuButtons::InsertUnder(Page, *AimRow, Row);
	ShowSprintMode();
}

void URixeMenuButtonsSubsystem::HoldToSprint()
{
	if (URixeGraphicsSubsystem* Options = GetGameInstance()->GetSubsystem<URixeGraphicsSubsystem>())
	{
		Options->SetSprintToggle(false);
	}
	ShowSprintMode();
}

void URixeMenuButtonsSubsystem::PressToSprint()
{
	if (URixeGraphicsSubsystem* Options = GetGameInstance()->GetSubsystem<URixeGraphicsSubsystem>())
	{
		Options->SetSprintToggle(true);
	}
	ShowSprintMode();
}

void URixeMenuButtonsSubsystem::ShowSprintMode()
{
	const URixeGraphicsSubsystem* Options = GetGameInstance()->GetSubsystem<URixeGraphicsSubsystem>();
	const int32 Mode = Options && Options->IsSprintToggle() ? 1 : 0;
	for (int32 i = 0; i < 2; ++i)
	{
		RixeMenuButtons::ShowChoice(SprintButtons[i], RixeMenuButtons::SprintName(i), i == Mode);
	}
}

void URixeMenuButtonsSubsystem::ResetFieldOfView()
{
	if (USlider* Slider = FieldOfViewSlider.Get())
	{
		Slider->SetValue(RixeFieldOfView::Default);
	}
}

void URixeMenuButtonsSubsystem::AddHomeNavigation()
{
	UUserWidget* Menu = LobbyMenu.Get();
	if (!Menu) return;
	UWidgetTree& Tree = *Menu->WidgetTree;
	auto* Bar = Cast<UHorizontalBox>(Tree.FindWidget(TEXT("TabBar")));
	auto* Pages = Cast<UWidgetSwitcher>(Tree.FindWidget(TEXT("Pages")));
	auto* Page = Cast<UVerticalBox>(Tree.FindWidget(TEXT("PagePlay")));
	auto* Play = Cast<UButton>(Tree.FindWidget(TEXT("TabPlay")));
	auto* Arsenal = Cast<UButton>(Tree.FindWidget(TEXT("TabArsenal")));
	auto* Label = Arsenal ? Cast<UTextBlock>(Arsenal->GetContent()) : nullptr;
	if (!Bar || !Pages || !Page || !Play || !Label || Tree.FindWidget(TEXT("TabSettings"))) return;

	if (auto* Hint = Cast<UTextBlock>(Tree.FindWidget(TEXT("Hint"))))
		Hint->SetText(LOCTEXT("HomeHint", "ACCUEIL"));
	if (auto* Resume = Cast<UTextBlock>(Tree.FindWidget(TEXT("BtnResume_Txt"))))
		Resume->SetText(LOCTEXT("Training", "JOUER EN LOCAL"));
	// Slate can keep the Blueprint's ARSENAL key when both translations share a display string
	// (LOADOUTS in English). Break that identity before assigning the home tab's key.
	Label->SetText(FText::GetEmpty());
	Label->SetText(LOCTEXT("Classes", "CLASSES"));
	auto AddTab = [&](FName Name, const FText& Text)
	{
		return RixeMenuButtons::MakeButton(Tree, *Bar, Name, Text, *Arsenal, *Label);
	};
	auto* Settings = AddTab(TEXT("TabSettings"), LOCTEXT("Settings", "PARAMÈTRES"));
	auto* Profile = AddTab(TEXT("TabProfile"), LOCTEXT("Profile", "PROFIL"));
	auto* Stats = AddTab(TEXT("TabStats"), LOCTEXT("Stats", "STATISTIQUES"));
	Pages->AddChild(Tree.ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), TEXT("PageCareer")));
	Play->OnClicked.AddDynamic(this, &URixeMenuButtonsSubsystem::ShowHomeTabs);
	Arsenal->OnClicked.AddDynamic(this, &URixeMenuButtonsSubsystem::ShowHomeTabs);
	Settings->OnClicked.AddDynamic(this, &URixeMenuButtonsSubsystem::ShowSettings);
	Profile->OnClicked.AddDynamic(this, &URixeMenuButtonsSubsystem::ShowProfile);
	Stats->OnClicked.AddDynamic(this, &URixeMenuButtonsSubsystem::ShowStatistics);
	// Made now, empty and hidden: adding it with the first message would rebuild a page the player is using.
	UWidget* Notice = RixeMenuButtons::MakeStrip(Tree, TEXT("HomeNotice"))->GetParent();
	Notice->SetVisibility(ESlateVisibility::Collapsed);
	RixeMenuButtons::InsertAt(Page, 0, Notice, nullptr);
	Cast<UVerticalBoxSlot>(Notice->Slot)->SetPadding(FMargin(0,0,0,12));
	ShowHomeTabs();
}

bool URixeMenuButtonsSubsystem::ShowHomeNotice(const FString& Text)
{
	const UUserWidget* Menu = LobbyMenu.Get();
	auto* Notice = Menu ? Cast<UTextBlock>(Menu->WidgetTree->FindWidget(TEXT("HomeNotice"))) : nullptr;
	if (!Notice) return false;
	Notice->SetText(FText::FromString(Text));
	Notice->GetParent()->SetVisibility(Text.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	return true;
}

bool URixeMenuButtonsSubsystem::IsHomeComing() const
{
	const UWorld* World = GetGameInstance()->GetWorld();
	return World && World != SeenWorld.Get() && URixeRejoinSubsystem::ModeOf(World) == NM_Standalone &&
		World->URL.HasOption(TEXT("RixeHome"));
}

void URixeMenuButtonsSubsystem::NextLanguage()
{
	const FString Current = UKismetInternationalizationLibrary::GetCurrentLanguage();
	const FString Next = Current.StartsWith(TEXT("en")) ? TEXT("fr") :
		Current.StartsWith(TEXT("fr")) ? TEXT("zh-Hans") :
		Current.StartsWith(TEXT("zh")) ? TEXT("ja") : TEXT("en");
	if (!UKismetInternationalizationLibrary::SetCurrentLanguage(Next, true)) return;
	if (UUserWidget* Menu = LobbyMenu.Get())
	{
		if (auto* B = Cast<UButton>(Menu->WidgetTree->FindWidget(TEXT("RixeBtnTrial"))))
			if (auto* Label = Cast<UTextBlock>(B->GetContent())) Label->SetText(ARixeTrial::MapTitle(false));
        if (auto* B = Cast<UButton>(Menu->WidgetTree->FindWidget(TEXT("RixeBtnTrialCanopy"))))
            if (auto* Label = Cast<UTextBlock>(B->GetContent())) Label->SetText(ARixeTrial::MapTitle(true));
		if (const auto* Keys = RixeKeyBindings::SettingsOf(*Menu)) RixeKeyBindings::Refresh(*Menu, *Keys);
		RefreshModels();
		UpdateLobby();
	}
}

void URixeMenuButtonsSubsystem::ShowSettings()
{
	if (UUserWidget* Menu = LobbyMenu.Get())
	{
		SetSettingsTabs(true);
		if (auto* Graphics = Cast<UButton>(Menu->WidgetTree->FindWidget(TEXT("TabGfx"))))
		{
			Graphics->OnClicked.Broadcast();
		}
	}
}

void URixeMenuButtonsSubsystem::ShowHomeTabs()
{
	SetSettingsTabs(false);
	if (UUserWidget* Menu = LobbyMenu.Get())
	{
		auto& Tree = *Menu->WidgetTree;
		const FLinearColor Idle = CastChecked<UButton>(Tree.FindWidget(TEXT("TabSettings")))->GetBackgroundColor();
		for (const TCHAR* Name : { TEXT("TabProfile"), TEXT("TabStats") })
			CastChecked<UButton>(Tree.FindWidget(Name))->SetBackgroundColor(Idle);
	}
}

void URixeMenuButtonsSubsystem::SetSettingsTabs(bool bSettings)
{
	UUserWidget* Menu = LobbyMenu.Get();
	if (!Menu) return;
	UWidgetTree& Tree = *Menu->WidgetTree;
	for (const TCHAR* Name : { TEXT("TabCtl"), TEXT("TabKeys"), TEXT("TabGfx"), TEXT("TabAudio") })
	{
		if (auto* Tab = Tree.FindWidget(Name))
			Tab->SetVisibility(bSettings ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
	for (const TCHAR* Name : { TEXT("TabArsenal"), TEXT("TabSettings"), TEXT("TabProfile"), TEXT("TabStats") })
	{
		if (auto* Tab = Tree.FindWidget(Name))
			Tab->SetVisibility(bSettings ? ESlateVisibility::Collapsed : ESlateVisibility::Visible);
	}
	if (auto* Play = Cast<UButton>(Tree.FindWidget(TEXT("TabPlay"))))
	{
		if (auto* Label = Cast<UTextBlock>(Play->GetContent()))
			Label->SetText(bSettings ? (Menu->GetWorld() && Menu->GetWorld()->GetGameState<ARixeLobbyState>()
				? LOCTEXT("BackLobby", "‹ SALON") : LOCTEXT("BackHome", "‹ ACCUEIL")) : LOCTEXT("Play", "JOUER"));
	}
}

void URixeMenuButtonsSubsystem::ShowProfile()
{
	ShowCareer(false);
}

void URixeMenuButtonsSubsystem::ShowStatistics()
{
	ShowCareer(true);
}

void URixeMenuButtonsSubsystem::ShowCareer(bool bStats)
{
	UUserWidget* Menu = LobbyMenu.Get();
	if (!Menu) return;
	UWidgetTree& Tree = *Menu->WidgetTree;
	auto* Pages = Cast<UWidgetSwitcher>(Tree.FindWidget(TEXT("Pages")));
	auto* Page = Cast<UVerticalBox>(Tree.FindWidget(TEXT("PageCareer")));
	if (!Pages || !Page) return;

	// Transfer the Blueprint selection colour to the active career tab.
	const auto Idle = CastChecked<UButton>(Tree.FindWidget(TEXT("TabSettings")))->GetBackgroundColor();
	auto Active = Idle;
	for (const TCHAR* Name : { TEXT("TabPlay"), TEXT("TabArsenal"), TEXT("TabProfile"), TEXT("TabStats") })
	{
		auto* Tab = CastChecked<UButton>(Tree.FindWidget(Name));
		if (Tab->GetBackgroundColor() != Idle) Active = Tab->GetBackgroundColor();
		Tab->SetBackgroundColor(Idle);
	}
	CastChecked<UButton>(Tree.FindWidget(bStats ? TEXT("TabStats") : TEXT("TabProfile")))->SetBackgroundColor(Active);
	Pages->SetActiveWidget(Page);
	Page->ClearChildren();
	auto AddLine = [&](const FString& Text, bool bHeading = false)
	{
		auto* Line = Tree.ConstructWidget<UTextBlock>();
		Line->SetText(FText::FromString(Text));
		Line->SetFont(FCoreStyle::GetDefaultFontStyle(bHeading ? "Bold" : "Regular", bHeading ? 20 : 17));
		Line->SetColorAndOpacity(bHeading ? RixePresentation::Signal : FLinearColor::White);
		Page->AddChildToVerticalBox(Line)->SetPadding(FMargin(0, 8));
		return Line;
	};
	auto* Profile = GetGameInstance()->GetSubsystem<URixeLocalProfileSubsystem>();
	AddLine(bStats ? NSLOCTEXT("RixeMenuButtons", "LabelLocalStats448", "STATISTIQUES LOCALES").ToString() : NSLOCTEXT("RixeMenuButtons", "LabelLocalProfile449", "PROFIL LOCAL").ToString(), true);
	if (!Profile)
	{
		AddLine(NSLOCTEXT("RixeMenuButtons", "LabelProfileUnavailable450", "Profil indisponible.").ToString());
		return;
	}

	using namespace RixeCareerCounters;
	if (bStats)
	{
		const int64 Played = Profile->GetCounter(MatchesPlayed);
		const int64 Won = Profile->GetCounter(Wins);
		const int64 Eliminations = Profile->GetCounter(Kills);
		const int64 Fallen = Profile->GetCounter(Deaths);
		AddLine(FString::Format(*NSLOCTEXT("RixeMenuButtons", "LabelCompletedMatches0451", "Parties terminées    {0}").ToString(), {LexToString(Played)}));
		AddLine(FString::Format(*NSLOCTEXT("RixeMenuButtons", "LabelWins0Losses1Draws2452", "Victoires    {0}       Défaites    {1}       Nuls    {2}").ToString(), {
			LexToString(Won),
			LexToString(Profile->GetCounter(Losses)),
			LexToString(Profile->GetCounter(Draws))}));
		AddLine(Played > 0 ? FString::Format(*NSLOCTEXT("RixeMenuButtons", "LabelWinRate0453", "Taux de victoire    {0} %").ToString(), {FString::Printf(TEXT("%.1f"), 100.0 * Won / Played)})
			: NSLOCTEXT("RixeMenuButtons", "LabelWinRate454", "Taux de victoire    —").ToString());
		AddLine(FString::Format(*NSLOCTEXT("RixeMenuButtons", "LabelKills0Deaths1455", "Éliminations    {0}       Morts    {1}").ToString(), {LexToString(Eliminations), LexToString(Fallen)}));
		AddLine(Fallen > 0 ? FString::Format(*NSLOCTEXT("RixeMenuButtons", "LabelKDRatio0456", "Ratio É/M    {0}").ToString(), {FString::Printf(TEXT("%.2f"), double(Eliminations) / Fallen)})
			: NSLOCTEXT("RixeMenuButtons", "LabelKDRatio457", "Ratio É/M    —").ToString());
		AddLine(FString::Format(*NSLOCTEXT("RixeMenuButtons", "LabelGunGame0Matches1Wins2Kills3Death458", "Jeu d'armes    {0} parties       {1} victoires       {2} éliminations       {3} morts").ToString(), {
			LexToString(Profile->GetCounter(ForGunGame(MatchesPlayed))),
			LexToString(Profile->GetCounter(ForGunGame(Wins))),
			LexToString(Profile->GetCounter(ForGunGame(Kills))),
			LexToString(Profile->GetCounter(ForGunGame(Deaths)))}));
		return;
	}

	const int64 Total = Profile->GetCounter(Xp);
	AddLine(FString::Format(*NSLOCTEXT("RixeMenuButtons", "LabelLevel01TotalXp459", "Niveau {0}       {1} XP au total").ToString(), {LexToString(Level(Total)), LexToString(Total)}));
	AddLine(FString::Format(*NSLOCTEXT("RixeMenuButtons", "Label0XpToNextLevel460", "{0} XP avant le niveau suivant").ToString(), {LexToString(XpPerLevel - Total % XpPerLevel)}));
	AddLine(NSLOCTEXT("RixeMenuButtons", "LabelFriendCodeDisplayName461", "Pseudonyme du code ami").ToString());
	auto* Row = Tree.ConstructWidget<UHorizontalBox>();
	Page->AddChildToVerticalBox(Row)->SetPadding(FMargin(0, 8));
	auto* Input = Tree.ConstructWidget<UEditableTextBox>();
	Input->SetText(FText::FromString(Profile->GetPseudonym()));
	if (auto* LikeName = Cast<UEditableTextBox>(Tree.FindWidget(TEXT("EdtName"))))
		Input->SetWidgetStyle(LikeName->GetWidgetStyle());
	Input->SetHintText(LOCTEXT("NameHint", "Ton pseudonyme"));
	Input->SetMinDesiredWidth(280);
	Row->AddChildToHorizontalBox(Input)->SetPadding(FMargin(0, 0, 8, 0));
	auto* Like = CastChecked<UButton>(Tree.FindWidget(TEXT("BtnJoin")));
	auto* Save = RixeMenuButtons::MakeButton(Tree, *Row, NAME_None, LOCTEXT("SaveName", "Enregistrer"),
		*Like, *CastChecked<UTextBlock>(Tree.FindWidget(TEXT("BtnJoin_Txt"))));
	Save->OnClicked.AddDynamic(this, &URixeMenuButtonsSubsystem::SaveName);
	NameInput = Input;
	NameStatus = AddLine(TEXT(""));
	NameStatus->SetAutoWrapText(true);
}

void URixeMenuButtonsSubsystem::SaveName()
{
	auto* Profile = GetGameInstance()->GetSubsystem<URixeLocalProfileSubsystem>();
	if (!Profile || !NameInput.IsValid() || !NameStatus.IsValid()) return;
	FString Note;
	if (Profile->SetPseudonym(NameInput->GetText().ToString(), Note))
		NameInput->SetText(FText::FromString(Profile->GetPseudonym()));
	NameStatus->SetText(FText::FromString(Note));
}


const FString& URixeMenuButtonsSubsystem::GetHostMap() const
{
	return RixeMenuButtons::HostMaps[HostMapIndex];
}

FString URixeMenuButtonsSubsystem::GetHostUrl() const
{
	// Open Level appends the menu's own options after this one ("<map>?GunGame?listen?Name=...").
	return GetHostMap() + FRixeGunGameNames::UrlOption(IsGunGameChosen());
}

FName URixeMenuButtonsSubsystem::HostMapName(const UObject* WorldContext)
{
	const UGameInstance* Game = UGameplayStatics::GetGameInstance(WorldContext);
	const URixeMenuButtonsSubsystem* Menu = Game ? Game->GetSubsystem<URixeMenuButtonsSubsystem>() : nullptr;
	return FName(*(Menu ? Menu->GetHostUrl() : RixeMenuButtons::HostMaps[0]));
}

void URixeMenuButtonsSubsystem::ChooseArena()
{
	ChooseMap(0);
}

void URixeMenuButtonsSubsystem::ChooseDepot()
{
	ChooseMap(1);
}

void URixeMenuButtonsSubsystem::CreateLobby()
{
	UWorld* World = GetGameInstance()->GetWorld();
	if (!World || URixeRejoinSubsystem::ModeOf(World) != NM_Standalone || !World->URL.HasOption(TEXT("RixeHome"))) return;
	// A connection still being tried would later close this lobby or pull the host out of it.
	if (URixeRejoinSubsystem* Rejoin = GetGameInstance()->GetSubsystem<URixeRejoinSubsystem>()) Rejoin->StopRetrying(true);
	GEngine->CancelPending(World);
	UGameplayStatics::OpenLevel(GetGameInstance(), FName(*GetHostUrl()), true,
		TEXT("listen?game=/Script/fps.RixeLobbyMode"));
}

bool URixeMenuButtonsSubsystem::IsMenuVisible() const
{
	return LobbyMenu.IsValid() && LobbyMenu->GetWorld() == GetGameInstance()->GetWorld() &&
		LobbyMenu->IsInViewport() && LobbyMenu->IsVisible();
}

void URixeMenuButtonsSubsystem::OpenTrial()
{
	if (!IsHomePage()) return;
	UGameplayStatics::SetGamePaused(GetGameInstance(), false);
	#if WITH_DEV_AUTOMATION_TESTS
	// Keep the already-tested stand route as an explicit developer smoke harness.
	if (FParse::Param(FCommandLine::Get(),TEXT("TrialSmoke")))
	{
		UGameplayStatics::OpenLevel(GetGameInstance(),TEXT("/Game/Rixe/Maps/Lvl_RixeRange"),true,TEXT("RixeTrial"));
		return;
	}
#endif
	UGameplayStatics::OpenLevel(GetGameInstance(),TEXT("/Game/Rixe/Maps/Lvl_RixeTrialDrift"),true,TEXT("RixeTrial"));
}

void URixeMenuButtonsSubsystem::OpenTrialCanopy()
{
    if (!IsHomePage()) return;
    UGameplayStatics::SetGamePaused(GetGameInstance(), false);
    UGameplayStatics::OpenLevel(GetGameInstance(), TEXT("/Game/Rixe/Maps/Lvl_RixeTrialCanopy"), true, TEXT("RixeTrial"));
}

bool URixeMenuButtonsSubsystem::IsHomePage() const
{
	const UWorld* World = GetGameInstance()->GetWorld();
	return World && URixeRejoinSubsystem::ModeOf(World) == NM_Standalone && World->URL.HasOption(TEXT("RixeHome"));
}

bool URixeMenuButtonsSubsystem::ShowPauseMenu(bool bShow)
{
	APlayerController* PC = GetGameInstance()->GetFirstLocalPlayerController();
	// The lobby is a screen of its own, and nothing is behind the start page.
	if (!PC || bShow == IsMenuVisible() || (bShow ? GetPadRoot().IsValid() : IsHomePage()))
	{
		return false;
	}
	UFunction* Action = PC->FindFunction(bShow ? TEXT("OpenRixeMenu") : TEXT("CloseRixeMenu"));
	if (!Action || Action->NumParms != 0)
	{
		return false;
	}
	PC->ProcessEvent(Action, nullptr);
	return true;
}

TSharedPtr<SWidget> URixeMenuButtonsSubsystem::GetPadRoot() const
{
	if (IsMenuVisible())
	{
		return LobbyMenu->GetCachedWidget();
	}
	const ARixeLobbyView* View = LobbyView.Get();
	return View && View->GetWorld() == GetGameInstance()->GetWorld() ? View->GetVisiblePanel() : nullptr;
}

TSharedPtr<SWidget> URixeMenuButtonsSubsystem::GetPadStart() const
{
	for (const TCHAR* Name : { TEXT("BtnResume"), TEXT("TabPlay") })
	{
		const UWidget* Button = IsMenuVisible() ? LobbyMenu->WidgetTree->FindWidget(Name) : nullptr;
		if (Button && Button->IsVisible() && Button->GetIsEnabled())
		{
			return Button->GetCachedWidget();
		}
	}
	return nullptr;
}

void URixeMenuButtonsSubsystem::OpenLobbyTab(FName Tab)
{
	auto* PC = GetGameInstance()->GetFirstLocalPlayerController();
	if (!PC || !PC->GetWorld()->GetGameState<ARixeLobbyState>()) return;
	if (auto* Open = PC->FindFunction(TEXT("OpenRixeMenu")); Open && Open->NumParms == 0)
		PC->ProcessEvent(Open, nullptr);
	if (!IsMenuVisible()) return;
	SetSettingsTabs(false);
	if (auto* Button = Cast<UButton>(LobbyMenu->WidgetTree->FindWidget(Tab)))
		Button->OnClicked.Broadcast();
	else
		ReturnToLobby();
}

void URixeMenuButtonsSubsystem::ReturnToLobby()
{
	auto* PC = GetGameInstance()->GetFirstLocalPlayerController();
	if (!PC || !PC->GetWorld()->GetGameState<ARixeLobbyState>()) return;
	if (auto* Close = PC->FindFunction(TEXT("CloseRixeMenu")); Close && Close->NumParms == 0)
		PC->ProcessEvent(Close, nullptr);
}

void URixeMenuButtonsSubsystem::LeaveMatch()
{
	// Absolute travel drops the listen option and tears down the old net driver.
	const FString Home = FPackageName::ObjectPathToPackageName(UGameMapsSettings::GetGameDefaultMap());
	UGameplayStatics::OpenLevel(GetGameInstance(), FName(*Home), true, TEXT("RixeHome"));
}

void URixeMenuButtonsSubsystem::ChooseMap(int32 Index)
{
	HostMapIndex = Index;
	SaveChoices();
	ShowChoices();
	UpdateLobby();
}

void URixeMenuButtonsSubsystem::ChooseTeamMatch()
{
	ChooseMode(0);
}

void URixeMenuButtonsSubsystem::ChooseGunGame()
{
	ChooseMode(1);
}

void URixeMenuButtonsSubsystem::ChooseMode(int32 Index)
{
	HostModeIndex = Index;
	SaveChoices();
	ShowChoices();
	UpdateLobby();
}

void URixeMenuButtonsSubsystem::ShowChoices()
{
	for (int32 i = 0; i < 2; ++i)
	{
		RixeMenuButtons::ShowChoice(MapButtons[i], RixeMenuButtons::MapName(i), i == HostMapIndex);
		RixeMenuButtons::ShowChoice(ModeButtons[i], RixeMenuButtons::ModeName(i), i == HostModeIndex);
	}
}

void URixeMenuButtonsSubsystem::OpenSounds()
{
	if (URixeAudioSubsystem* Audio = GetGameInstance()->GetSubsystem<URixeAudioSubsystem>())
	{
		Audio->OpenSoundPanel();
	}
}

void URixeMenuButtonsSubsystem::OpenCrosshair()
{
	const ULocalPlayer* Player = GetGameInstance()->GetFirstGamePlayer();
	if (URixeCrosshairSubsystem* Sub = Player ? Player->GetSubsystem<URixeCrosshairSubsystem>() : nullptr)
	{
		Sub->OpenPanel();
	}
}

void URixeMenuButtonsSubsystem::OpenLoadingScreen()
{
	if (URixeLoadingScreenSubsystem* Loading = GetGameInstance()->GetSubsystem<URixeLoadingScreenSubsystem>())
	{
		Loading->OpenPanel();
	}
}

void URixeMenuButtonsSubsystem::OpenRadar()
{
	const ULocalPlayer* Player = GetGameInstance()->GetFirstGamePlayer();
	if (URixeRadarSubsystem* Radar = Player ? Player->GetSubsystem<URixeRadarSubsystem>() : nullptr)
	{
		Radar->OpenPanel();
	}
}

void URixeMenuButtonsSubsystem::OpenColours()
{
	if (URixeTeamColoursSubsystem* Colours = GetGameInstance()->GetSubsystem<URixeTeamColoursSubsystem>())
	{
		Colours->OpenPanel();
	}
}

void URixeMenuButtonsSubsystem::OpenFriends()
{
	if (URixeLocalProfileSubsystem* Profile = GetGameInstance()->GetSubsystem<URixeLocalProfileSubsystem>())
	{
		Profile->OpenFriendsPanel();
	}
}

void URixeMenuButtonsSubsystem::OpenPrivateMatch()
{
	if (URixePrivateCodeSubsystem* Codes = GetGameInstance()->GetSubsystem<URixePrivateCodeSubsystem>())
	{
		Codes->OpenConnectPanel(FString());
	}
}

namespace
{
	struct FSeriesLook
	{
		const TCHAR* Id;
		FVector Align;
	};
	// Offsets for the visual component only, relative to each profile's camera anchor.
	const FSeriesLook SeriesModelLooks[][6] = {
		{{TEXT("STANDARD"),{}},{TEXT("DUET"),{0,1.5,1.2}},{TEXT("KESTREL"),{0,1,1.6}},
		 {TEXT("ORMEAU"),{0,1.5,0.4}},{TEXT("CARREAU"),{0,2.5,0.4}},{TEXT("FLAMBERGE"),{0,2.5,-0.6}}},
		{{TEXT("STANDARD"),{}},{TEXT("MOUCHE"),{0,2,0.9}},{TEXT("VAPEUR"),{0,1,2.1}}},
		{{TEXT("STANDARD"),{}},{TEXT("VEX3"),{0,0.2,0}},{TEXT("KORA"),{0,-0.4,-0.3}},{TEXT("BASTION"),{0,1,-2.3}}}
	};
	const int32 SeriesModelCounts[] = {6,3,4};
	const FName SeriesWeaponClasses[] = {TEXT("BP_Rixe_AR_C"), TEXT("BP_Rixe_SMG_C"), TEXT("BP_Rixe_Pistol_C")};
	const FName SeriesStockMeshes[] = {TEXT("SM_Wpn_AR"), TEXT("SM_Wpn_SMG"), TEXT("SM_Wpn_Pistol")};
	const FName SeriesStockIrons[] = {TEXT("SM_Wpn_AR_Irons"), TEXT("SM_Wpn_SMG_Irons"), TEXT("SM_Wpn_Pistol_Irons")};
	const TCHAR* SeriesModelTags[] = {TEXT("AR"),TEXT("PM"),TEXT("PIST.")};
}

namespace
{
	// Imported FBX sections use a different order than the original meshes.
	void SwapFinish(UStaticMeshComponent& Component, UStaticMesh* Mesh)
	{
		auto* Body = Component.GetMaterialByName(TEXT("BodyMat"));
		auto* Accent = Component.GetMaterialByName(TEXT("AccentMat"));
		if (!Component.SetStaticMesh(Mesh)) return;
		Component.EmptyOverrideMaterials();
		if (Body) Component.SetMaterialByName(TEXT("BodyMat"),Body);
		if (Accent) Component.SetMaterialByName(TEXT("AccentMat"),Accent);
	}
}

// PopulateArsenal builds these labels from FString literals, outside the asset gather.
static void LocalizeArsenalChoice(UWidget* Pick)
{
	UUserWidget* Choice = Cast<UUserWidget>(Pick);
	if (!Choice || !Choice->WidgetTree) return;
	Choice->WidgetTree->ForEachWidget([](UWidget* Widget)
	{
		auto* Label = Cast<UTextBlock>(Widget);
		if (!Label) return;
		static const TMap<FString, FText> Names = {
			{TEXT("FUSIL D'ASSAUT"), NSLOCTEXT("RixeArsenal", "Rifle", "FUSIL D'ASSAUT")},
			{TEXT("MITRAILLETTE"), NSLOCTEXT("RixeArsenal", "SMG", "MITRAILLETTE")},
			{TEXT("MITRAILLEUSE"), NSLOCTEXT("RixeArsenal", "LMG", "MITRAILLEUSE")},
			{TEXT("FUSIL TACTIQUE"), NSLOCTEXT("RixeArsenal", "DMR", "FUSIL TACTIQUE")},
			{TEXT("PRÉCISION"), NSLOCTEXT("RixeArsenal", "Sniper", "PRÉCISION")},
			{TEXT("POMPE"), NSLOCTEXT("RixeArsenal", "Shotgun", "POMPE")},
			{TEXT("PISTOLET"), NSLOCTEXT("RixeArsenal", "Pistol", "PISTOLET")},
			{TEXT("REVOLVER"), NSLOCTEXT("RixeArsenal", "Revolver", "REVOLVER")},
			{TEXT("POINT ROUGE"), NSLOCTEXT("RixeArsenal", "RedDot", "POINT ROUGE")},
			{TEXT("LUNETTE ×2"), NSLOCTEXT("RixeArsenal", "Scope2x", "LUNETTE ×2")},
			{TEXT("COMPENSATEUR"), NSLOCTEXT("RixeArsenal", "Compensator", "COMPENSATEUR")},
			{TEXT("SILENCIEUX"), NSLOCTEXT("RixeArsenal", "Suppressor", "SILENCIEUX")},
			{TEXT("POIGNÉE"), NSLOCTEXT("RixeArsenal", "Grip", "POIGNÉE")},
			{TEXT("LASER"), NSLOCTEXT("RixeArsenal", "Laser", "LASER")},
			{TEXT("CHARGEUR +"), NSLOCTEXT("RixeArsenal", "Mag", "CHARGEUR +")},
			{TEXT("ORIGINE"), NSLOCTEXT("RixeArsenal", "Original", "ORIGINE")},
			{TEXT("ONYX"), NSLOCTEXT("RixeArsenal", "Onyx", "ONYX")},
			{TEXT("MAGENTA"), NSLOCTEXT("RixeArsenal", "Magenta", "MAGENTA")},
			{TEXT("ARCTIQUE"), NSLOCTEXT("RixeArsenal", "Arctic", "ARCTIQUE")},
			{TEXT("TOXIQUE"), NSLOCTEXT("RixeArsenal", "Toxic", "TOXIQUE")},
			{TEXT("OR"), NSLOCTEXT("RixeArsenal", "Gold", "OR")},
			{TEXT("AURORE"), NSLOCTEXT("RixeArsenal", "Aurora", "AURORE")},
		};
		if (const FText* Localized = Names.Find(Label->GetText().ToString()))
			Label->SetText(*Localized);
	});
}

void URixeMenuButtonsSubsystem::UpdateInspection()
{
	auto Panel = Inspection.Pin();
	if (!Panel) return;
	auto* Menu = LobbyMenu.Get();
	auto* Pages = IsMenuVisible() ? Cast<UWidgetSwitcher>(Menu->WidgetTree->FindWidget(TEXT("Pages"))) : nullptr;
	const bool bArsenal = Pages && Pages->GetActiveWidget() == Menu->WidgetTree->FindWidget(TEXT("PageArsenal"));
	if (Menu && Menu->WidgetTree)
	{
		if (auto* Card = Menu->WidgetTree->FindWidget(TEXT("Card")))
		{
			const FVector2D Scale = bArsenal ? FVector2D(1.23,1.23) : FVector2D::UnitVector;
			if (!FVector2D(Card->GetRenderTransform().Scale).Equals(Scale, .0001)) Card->SetRenderScale(Scale);
		}
	}
	if (!bArsenal)
	{
		Panel->Close();
		return;
	}

	// PopulateArsenal can rebuild the rows. Move the actual choice widgets, keeping
	// their Blueprint callbacks, selected colours, enabled states and focus targets.
	for (const TCHAR* Name : {TEXT("RowPrim"), TEXT("RowSec"), TEXT("RowAtt")})
	{
		auto* Source = Cast<UHorizontalBox>(Menu->WidgetTree->FindWidget(Name));
		if (!Source || !Source->GetChildrenCount()) continue;
		auto* Stack = Cast<UVerticalBox>(Menu->WidgetTree->FindWidget(*FString::Printf(TEXT("Stack%s"), Name)));
		if (!Stack) continue;
		Stack->ClearChildren();
		while (Source->GetChildrenCount())
		{
			auto* Pick = Source->GetChildAt(0);
			Source->RemoveChildAt(0);
			LocalizeArsenalChoice(Pick);
			Stack->AddChildToVerticalBox(Pick)->SetPadding(FMargin(0,1));
		}
	}

	if (auto* Skins = Cast<UHorizontalBox>(Menu->WidgetTree->FindWidget(TEXT("RowSkin"))))
	{
		for (int32 I = 0; I < Skins->GetChildrenCount(); ++I)
			LocalizeArsenalChoice(Skins->GetChildAt(I));
	}

	// Read the same Blueprint choice that drives the stats and skin rows.
	auto* Game = GetGameInstance();
	const auto* Focus = FindFProperty<FIntProperty>(Menu->GetClass(), TEXT("ArsenalFocus"));
	if (!Focus) return;
	const int32 Index = Focus->GetPropertyValue_InContainer(Menu);
	auto Value = [Game, Index](FName Name)
	{
		const auto* Array = FindFProperty<FArrayProperty>(Game->GetClass(), Name);
		if (!Array || !Array->Inner->IsA<FIntProperty>()) return 0;
		FScriptArrayHelper Values(Array, Array->ContainerPtrToValuePtr<void>(Game));
		return Values.IsValidIndex(Index) ? *reinterpret_cast<const int32*>(Values.GetRawPtr(Index)) : 0;
	};
	const TCHAR* Ids[] = {TEXT("AR"), TEXT("SMG"), TEXT("LMG"), TEXT("DMR"), TEXT("Sniper"), TEXT("Shotgun"), TEXT("Pistol"), TEXT("Revolver")};
	if (Index < 0 || Index >= UE_ARRAY_COUNT(Ids)) return;
	FRixeInspectionChoice Choice;
	Choice.Weapon = Ids[Index];
	if (auto* Stats = Cast<UTextBlock>(Menu->WidgetTree->FindWidget(TEXT("TxtStats"))))
	{
		Choice.Label = Stats->GetText().ToString();
		int32 End;
		if (Choice.Label.FindChar(TEXT('·'), End)) Choice.Label.LeftInline(End);
		Choice.Label.TrimEndInline();
	}
	Choice.Skin = FMath::Clamp(Value(TEXT("RixeSkins")), 0, 6);
	Choice.Bits = Value(TEXT("RixeAttach"));
	const int32 Group = Index == 6 ? 2 : Index;
	if (Index == 0 || Index == 1 || Index == 6)
	{
		Choice.Model = Chosen[Group];
		Choice.Alignment = SeriesModelLooks[Group][Selection[Group]].Align;
	}
	if (const auto* Options = Game->GetSubsystem<URixeGraphicsSubsystem>())
		Panel->bReduceMotion = Options->IsMotionReduced();
	if (!Panel->Update(Choice, !IsHomePage() && !Menu->GetWorld()->GetGameState<ARixeLobbyState>())) return;
	if (auto* Data = Cast<UTextBlock>(Menu->WidgetTree->FindWidget(TEXT("WeaponData"))))
		Data->SetText(FText::FromString(Choice.Describe()));
	// Lazy load only on the arsenal page. The strip shows unmodified profiles.
	for (int32 i = 0; i < UE_ARRAY_COUNT(Ids); ++i)
	{
		auto* Image = Cast<UImage>(Menu->WidgetTree->FindWidget(*FString::Printf(TEXT("Portrait%s"), Ids[i])));
		if (!Image) continue;
		if (!Image->GetBrush().GetResourceObject())
		{
			const FString Path = FPaths::ProjectContentDir() / TEXT("Slate/Arsenal") / (FString(Ids[i]) + TEXT(".png"));
			Image->SetBrushFromTexture(FImageUtils::ImportFileAsTexture2D(Path));
		}
		Image->SetColorAndOpacity(i == Index ? RixePresentation::Signal : FLinearColor(.57f,.68f,.78f));
	}
}

void URixeMenuButtonsSubsystem::NextRifle() { CycleModel(0); }
void URixeMenuButtonsSubsystem::NextCompact() { CycleModel(1); }
void URixeMenuButtonsSubsystem::NextSidearm() { CycleModel(2); }

void URixeMenuButtonsSubsystem::KeepChoices(const FString& SlotName)
{
	ChoiceSlot = SlotName;
	const URixeMenuChoices* Saved = Cast<URixeMenuChoices>(RixeSaveFile::LoadSlot(*SlotName));
	if (!Saved) return;
	HostMapIndex = Saved->bDepot ? 1 : 0;
	HostModeIndex = Saved->bGunGame ? 1 : 0;
	for (int32 Group = 0; Group < 3; ++Group)
	{
		Selection[Group] = 0;
		Chosen[Group] = nullptr;
		// By name: a model that is no longer in the list gives the standard one back.
		for (int32 i = 1; Saved->Models.IsValidIndex(Group) && i < SeriesModelCounts[Group]; ++i)
		{
			if (Saved->Models[Group] == SeriesModelLooks[Group][i].Id) Selection[Group] = i;
		}
	}
	if (ModelTicker.IsValid())
	{
		ShowChoices();
		UpdateLobby();
		RefreshModels();
		ApplyModels();
	}
}

void URixeMenuButtonsSubsystem::ForgetChoices()
{
	HostMapIndex = 0;
	HostModeIndex = 0;
	for (int32 Group = 0; Group < 3; ++Group)
	{
		Selection[Group] = 0;
		Chosen[Group] = nullptr;
	}
	ShowChoices();
	UpdateLobby();
	RefreshModels();
	ApplyModels();
}

void URixeMenuButtonsSubsystem::SaveChoices() const
{
	if (ChoiceSlot.IsEmpty()) return;
	URixeMenuChoices* Choices = NewObject<URixeMenuChoices>();
	Choices->bDepot = HostMapIndex == 1;
	Choices->bGunGame = HostModeIndex == 1;
	for (int32 Group = 0; Group < 3; ++Group)
	{
		Choices->Models.Add(SeriesModelLooks[Group][Selection[Group]].Id);
	}
	if (!UGameplayStatics::SaveGameToSlot(Choices, ChoiceSlot, 0))
	{
		UE_LOG(LogTemp, Warning, TEXT("RIXE: the choices of the menu could not be saved"));
	}
}

void URixeMenuButtonsSubsystem::CycleModel(int32 Group)
{
	Selection[Group] = (Selection[Group]+1)%SeriesModelCounts[Group];
	Chosen[Group] = nullptr;
	RefreshModels();
	SaveChoices();
	ApplyModels();
}

void URixeMenuButtonsSubsystem::RefreshModels()
{
	for (int32 Group = 0; Group < 3; ++Group)
	{
		const TCHAR* Id = SeriesModelLooks[Group][Selection[Group]].Id;
		if (Selection[Group] && !Chosen[Group])
		{
			Chosen[Group] = LoadObject<UStaticMesh>(nullptr,*FString::Printf(
				TEXT("/Game/Rixe/Weapons/Meshes/Series1/SM_Wpn_%s.SM_Wpn_%s"),Id,Id));
			if (!Chosen[Group])
			{
				Selection[Group] = 0;
				Id = SeriesModelLooks[Group][0].Id;
			}
		}
		if (UTextBlock* Label = ModelLabels[Group].Get())
		{
			Label->SetText(FText::FromString(FString::Printf(TEXT("%s   %s  ›"),SeriesModelTags[Group],Id)));
			Label->SetFont(FCoreStyle::GetDefaultFontStyle("Bold",14));
			Label->SetColorAndOpacity(Selection[Group] ? RixePresentation::Signal : FLinearColor::White);
		}
	}
}

// Only the local pawn's visual components. Never rebuild a loadout, touch ammo,
// mutate Blueprint defaults, or change another player's replicated weapon.
void URixeMenuButtonsSubsystem::ApplyModels()
{
	UGameInstance* GI = GetGameInstance();
	APlayerController* PC = GI && GI->GetWorld() ? GI->GetFirstLocalPlayerController() : nullptr;
	APawn* Pawn = PC ? PC->GetPawn().Get() : nullptr;
	if (!Pawn) return;
	for (int32 Group = 0; Group < 3; ++Group)
	{
		// A saved choice, before the menu has been shown.
		if (Selection[Group] && !Chosen[Group])
		{
			RefreshModels();
			break;
		}
	}
	TArray<AActor*> Weapons;
	Pawn->GetAttachedActors(Weapons);
	for (AActor* Weapon : Weapons)
	{
		if (!IsValid(Weapon) || Weapon->GetOwner()!=Pawn) continue;
		const TInlineComponentArray<UStaticMeshComponent*> Components(Weapon);
		for (int32 Group=0; Group<3; ++Group)
		{
			if (Weapon->GetClass()->GetFName() != SeriesWeaponClasses[Group]) continue;
			UStaticMesh* Model = Chosen[Group];
			const auto& Look = SeriesModelLooks[Group][Selection[Group]];
			const FName Base = SeriesStockMeshes[Group];
			for (auto* C : Components)
			{
				if (!IsValid(C) || !C->GetStaticMesh()) continue;
				const UStaticMesh* Current = C->GetStaticMesh();
				if (Model && Current == Model) continue;
				const FName Name = Current->GetFName();
				if (Name == Base || Current->GetPackage()->GetName().StartsWith(TEXT("/Game/Rixe/Weapons/Meshes/Series1/")))
				{
					if (Model)
					{
						SwapFinish(*C,Model);
						C->SetRelativeLocation(Look.Align);
					}
					else if (!Model && Name!=Base)
					{
						if (auto* Stock = LoadObject<UStaticMesh>(nullptr,*FString::Printf(
							TEXT("/Game/Rixe/Weapons/Meshes/%s.%s"),*Base.ToString(), *Base.ToString())))
						{
							SwapFinish(*C,Stock);
							C->SetRelativeLocation(FVector::ZeroVector);
						}
					}
				}
				else if (Name == SeriesStockIrons[Group])
				{
					const bool Hide = Model && Selection[Group]!=0 && FString(Look.Id)!=TEXT("ORMEAU");
					if (Hide && !C->bHiddenInGame)
					{
						C->ComponentTags.AddUnique(TEXT("RixeSeriesHidden"));
						C->SetHiddenInGame(true);
					}
					else if (!Hide && C->ComponentTags.Remove(TEXT("RixeSeriesHidden")))
					{
						C->SetHiddenInGame(false);
					}
				}
			}
		}
	}
}

void URixeMenuButtonsSubsystem::UpdateLobby()
{
	auto* Label = LobbySummary.Get();
	auto* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	if (!Label || !World) return;
	const auto* GS = World->GetGameState();
	TArray<FString> Players;
	if (GS)
	{
		for (const APlayerState* PS : GS->PlayerArray)
			if (IsValid(PS) && !PS->IsABot()) Players.Add(PS->GetPlayerName().Left(15));
	}
	const ENetMode NetMode = URixeRejoinSubsystem::ModeOf(World);
	const bool bHome = NetMode == NM_Standalone && World->URL.HasOption(TEXT("RixeHome"));
	const FString Map = bHome ? GetHostMap() : World->GetMapName();
	const FString Place = Map.EndsWith(TEXT("Lvl_RixeDepot")) ? NSLOCTEXT("RixeMenuButtons", "LabelDepot488", "DÉPÔT").ToString() :
		Map.EndsWith(TEXT("Lvl_RixeRange")) ? NSLOCTEXT("RixeMenuButtons", "LabelFiringRange490", "STAND DE TIR").ToString() : NSLOCTEXT("RixeMenuButtons", "LabelArena491", "ARÈNE").ToString();
	const FString Mode = NetMode==NM_Standalone ? NSLOCTEXT("RixeMenuButtons", "LabelLocal492", "LOCAL").ToString() :
		NetMode==NM_ListenServer ? NSLOCTEXT("RixeMenuButtons", "LabelHost493", "HÔTE").ToString() : NSLOCTEXT("RixeMenuButtons", "LabelOnline494", "EN LIGNE").ToString();
	const ARixeGameState* Match = Cast<ARixeGameState>(GS);
	const bool bGunGame = bHome ? IsGunGameChosen() : Match && Match->bGunGame;
	FString Summary = FString::Format(*(Players.Num() > 1 ?
			NSLOCTEXT("RixeMenuButtons", "LabelLobby012Players3495Plural", "SALON   /   {0}     ·     {1}{2}     ·     {3} JOUEURS") :
			NSLOCTEXT("RixeMenuButtons", "LabelLobby012Players3495", "SALON   /   {0}     ·     {1}{2}     ·     {3} JOUEUR")).ToString(), {
			Mode, Place, FString(bGunGame ? *NSLOCTEXT("RixeMenuButtons", "LabelGunGame496", "     ·     JEU D'ARMES").ToString() : TEXT("")),
			FString::FromInt(Players.Num())});
	const int32 More = Players.Num()-3;
	if (More>0) Players.SetNum(3);
	if (Players.Num()) Summary += TEXT("     /     ") + FString::Join(Players,TEXT("    "));
	if (More>0) Summary += FString::Printf(TEXT("   +%d"),More);
	if (Label->GetText().ToString()!=Summary) Label->SetText(FText::FromString(Summary));
}

#undef LOCTEXT_NAMESPACE
