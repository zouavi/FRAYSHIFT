// Automation test of the buttons added to the pause menu: the real WBP_RixeMenu, built without a viewport.
#include "CoreMinimal.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include <limits>

#include "RixeFieldOfView.h"
#include "RixeGraphicsPanel.h"
#include "RixeGraphicsPresets.h"
#include "RixeMenuButtons.h"
#include "RixeLobby.h"
#include "RixeMatchClock.h"
#include "RixeGameSession.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "RixePadMenu.h"
#include "RixePresentation.h"
#include "InputCoreTypes.h"
#include "Types/NavigationMetaData.h"
#include "Widgets/Text/STextBlock.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/SBoxPanel.h"
#include "Components/TextBlock.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/Slider.h"
#include "Components/WidgetSwitcher.h"
#include "Components/VerticalBox.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/EngineBaseTypes.h"
#include "Misc/PackageName.h"
#include "Internationalization/TextLocalizationManager.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeLobbyContractTest, "RIXE.Lobby.PrivateMode",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeLobbyContractTest::RunTest(const FString& Parameters)
{
	const auto* Mode = GetDefault<ARixeLobbyMode>();
	TestTrue(TEXT("private admission from startup"), Mode->GameSessionClass == ARixeGameSession::StaticClass());
	TestTrue(TEXT("lobby game state"), Mode->GameStateClass == ARixeLobbyState::StaticClass());
	TestTrue(TEXT("lobby player state"), Mode->PlayerStateClass == ARixeLobbyMember::StaticClass());
	TestFalse(TEXT("no combat pawn"), Mode->DefaultPawnClass != nullptr);
	TestFalse(TEXT("a new participant is not ready"), GetDefault<ARixeLobbyMember>()->bLobbyReady);
	TestTrue(TEXT("retain connections during launch"), Mode->bUseSeamlessTravel);
	TestEqual(TEXT("host travel mode path"), ARixeLobbyMode::StaticClass()->GetPathName(), FString(TEXT("/Script/fps.RixeLobbyMode")));
	// The mode chosen on the home screen must survive lobby -> match -> lobby.
	const FString Map(TEXT("/Game/Rixe/Maps/Lvl_RixeDepot"));
	for (const bool bGunGame : { false, true })
	{
		const FURL Match(nullptr, *ARixeLobbyMode::MatchUrl(Map, bGunGame), TRAVEL_Absolute);
		const FURL Return(nullptr, *ARixeLobbyMode::ReturnUrl(Map, bGunGame), TRAVEL_Absolute);
		TestTrue(TEXT("match URL"), Match.Map == Map && Match.HasOption(TEXT("listen")) && Match.HasOption(TEXT("RixeLobbyMatch")));
		TestTrue(TEXT("return URL"), Return.Map == Map && Return.HasOption(TEXT("listen")) && Return.HasOption(TEXT("RixeLobbyReturn")));
		TestEqual(TEXT("match mode"), Match.HasOption(TEXT("GunGame")), bGunGame);
		TestEqual(TEXT("lobby mode"), Return.HasOption(TEXT("GunGame")), bGunGame);
	}
	const FProperty* ModeProp = ARixeLobbyState::StaticClass()->FindPropertyByName(TEXT("bGunGame"));
	TestTrue(TEXT("guests receive the mode"), ModeProp && ModeProp->HasAnyPropertyFlags(CPF_Net));
	auto* Controller = LoadClass<APlayerController>(nullptr,
		TEXT("/Game/Variant_Shooter/Blueprints/BP_ShooterPlayerController.BP_ShooterPlayerController_C"));
	if (!TestNotNull(TEXT("lobby controller"), Controller)) return false;
	for (const TCHAR* Name : { TEXT("OpenRixeMenu"), TEXT("CloseRixeMenu") })
	{
		auto* Action = Controller->FindFunctionByName(Name);
		TestTrue(Name, Action && Action->NumParms == 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixePadMenuTest, "RIXE.Menu.Gamepad",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixePadMenuTest::RunTest(const FString& Parameters)
{
	for (const FKey& Key : { EKeys::Gamepad_DPad_Up, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_LeftStick_Left, EKeys::Gamepad_FaceButton_Bottom })
	{
		TestTrue(*FString::Printf(TEXT("%s shows the focus"), *Key.ToString()), FRixePadMenu::MovesFocus(Key));
	}
	for (const FKey& Key : { EKeys::Gamepad_RightTrigger, EKeys::Gamepad_RightStick_Up, EKeys::Down, EKeys::LeftMouseButton })
	{
		TestFalse(*FString::Printf(TEXT("%s does not"), *Key.ToString()), FRixePadMenu::MovesFocus(Key));
	}

	// Reading order; a hidden, disabled or mouse-only button is passed over.
	TSharedPtr<SButton> Wanted;
	const TSharedRef<SWidget> Screen = SNew(SVerticalBox)
		+ SVerticalBox::Slot()[SNew(SVerticalBox).Visibility(EVisibility::Collapsed) + SVerticalBox::Slot()[SNew(SButton)]]
		+ SVerticalBox::Slot()[SNew(SButton).IsEnabled(false)]
		+ SVerticalBox::Slot()[SNew(SButton).IsFocusable(false)]
		+ SVerticalBox::Slot()[SNew(SVerticalBox) + SVerticalBox::Slot()[SAssignNew(Wanted, SButton)]]
		+ SVerticalBox::Slot()[SNew(SButton)];
	TestTrue(TEXT("the first usable button"), FRixePadMenu::FirstButton(Screen) == Wanted);
	Screen->SetVisibility(EVisibility::Hidden);
	TestFalse(TEXT("nothing on a hidden screen"), FRixePadMenu::FirstButton(Screen).IsValid());

	// A panel opened over the menu: found from one of its buttons, and the D-pad cannot leave it in any direction.
	const TSharedRef<SRixeGraphicsPanel> Panel = SNew(SRixeGraphicsPanel);
	const TSharedPtr<SWidget> First = FRixePadMenu::FirstButton(Panel);
	TestTrue(TEXT("a panel starts from one of its buttons"), First.IsValid());
	TestTrue(TEXT("the panel of its button"), FRixePadMenu::PanelOf(First) == Panel);
	TestTrue(TEXT("the panel itself"), FRixePadMenu::PanelOf(Panel) == Panel);
	TestFalse(TEXT("a button of the menu is in no panel"), FRixePadMenu::PanelOf(Wanted).IsValid());
	FRixePadMenu::KeepFocusIn(*Panel);
	for (const EUINavigation Way : { EUINavigation::Left, EUINavigation::Right, EUINavigation::Up, EUINavigation::Down })
	{
		TestTrue(TEXT("the focus stays in the panel"), Panel->OnNavigation(FGeometry(), Way).GetBoundaryRule() == EUINavigationRule::Stop);
	}

	// The names the gamepad starts from are those of the real menu.
	UClass* MenuClass = LoadClass<UUserWidget>(nullptr, TEXT("/Game/Rixe/UI/WBP_RixeMenu.WBP_RixeMenu_C"));
	const UUserWidget* Menu = MenuClass ? CreateWidget<UUserWidget>(NewObject<UGameInstance>(GEngine), MenuClass) : nullptr;
	if (!TestNotNull(TEXT("the pause menu is created"), Menu))
	{
		return false;
	}
	for (const TCHAR* Name : { TEXT("BtnResume"), TEXT("TabPlay") })
	{
		const UButton* Button = Cast<UButton>(Menu->WidgetTree->FindWidget(Name));
		TestTrue(*FString::Printf(TEXT("%s takes the focus"), Name), Button && Button->GetIsFocusable());
	}
	// The clock stays below the team of the player, in letters of 15 (about 24 high).
	TestTrue(TEXT("team and clock apart"), RixePresentation::ClockTop - RixePresentation::TeamLabelTop >= 24.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeGunGameHudTest, "RIXE.GunGameHud",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeGunGameHudTest::RunTest(const FString& Parameters)
{
	UClass* HudClass = LoadClass<UUserWidget>(nullptr, TEXT("/Game/Rixe/UI/WBP_RixeHUD.WBP_RixeHUD_C"));
	UUserWidget* Hud = HudClass ? CreateWidget<UUserWidget>(NewObject<UGameInstance>(GEngine), HudClass) : nullptr;
	if (!TestNotNull(TEXT("the HUD is created"), Hud))
	{
		return false;
	}
	ARixeGameState* State = NewObject<ARixeGameState>();
	for (const bool bGunGame : { false, true })
	{
		State->bGunGame = bGunGame;
		State->ApplyToHud(*Hud);
		for (const TCHAR* Name : { TEXT("ScoreBox"), TEXT("TxtTeam") })
		{
			const UWidget* Widget = Hud->WidgetTree->FindWidget(Name);
			TestTrue(*FString::Printf(TEXT("%s is %s"), Name, bGunGame ? TEXT("hidden in a Gun Game") : TEXT("shown in a team match")),
				Widget && (Widget->GetVisibility() == ESlateVisibility::Collapsed) == bGunGame);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeMenuGraphicsRowTest, "RIXE.MenuGraphicsRow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeMenuGraphicsRowTest::RunTest(const FString& Parameters)
{
	UClass* MenuClass = LoadClass<UUserWidget>(nullptr, TEXT("/Game/Rixe/UI/WBP_RixeMenu.WBP_RixeMenu_C"));
	UGameInstance* Game = NewObject<UGameInstance>(GEngine);
	UUserWidget* Menu = MenuClass ? CreateWidget<UUserWidget>(Game, MenuClass) : nullptr;
	if (!TestNotNull(TEXT("the pause menu is created"), Menu))
	{
		return false;
	}
	URixeGraphicsSubsystem* Graphics = NewObject<URixeGraphicsSubsystem>(Game);
	TestTrue(TEXT("the preset row is added"), Graphics->AddToMenu(Menu));
	TestNotNull(TEXT("preset row"), Menu->WidgetTree->FindWidget(TEXT("RixeRowPreset")));
	// Verify the six real Blueprint buttons have exactly one native graphics receiver, not an old BP callback.
	for (const TCHAR* Name : { TEXT("BtnFps60"), TEXT("BtnFps120"), TEXT("BtnFps144"), TEXT("BtnFps0"), TEXT("BtnVsOn"), TEXT("BtnVsOff") })
	{
		const UButton* Button = Cast<UButton>(Menu->WidgetTree->FindWidget(Name));
		if (TestNotNull(Name, Button))
		{
			const auto Receivers = Button->OnClicked.GetAllObjects();
			TestTrue(FString::Printf(TEXT("%s only uses the graphics subsystem"), Name), Receivers.Num() == 1 && Receivers[0] == Graphics);
		}
	}
	TestFalse(TEXT("adding the menu again is idempotent"), Graphics->AddToMenu(Menu));
	for (const TCHAR* Name : { TEXT("RowQuality"), TEXT("RowAA"), TEXT("RowWindow") })
	{
		const UWidget* Row = Menu->WidgetTree->FindWidget(Name);
		TestTrue(FString::Printf(TEXT("%s of the prototype is hidden"), Name), Row && Row->GetVisibility() == ESlateVisibility::Collapsed);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeFieldOfViewTest, "RIXE.FieldOfView",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

// The limits of spec 75 and the value the camera reads, on the real game instance class. Nothing is written to a save.
bool FRixeFieldOfViewTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("below the minimum"), RixeFieldOfView::Clamp(5.0), 70.0);
	TestEqual(TEXT("above the maximum"), RixeFieldOfView::Clamp(170.0), 120.0);
	TestEqual(TEXT("an allowed value is kept"), RixeFieldOfView::Clamp(103.0), 103.0);
	TestEqual(TEXT("a broken value"), RixeFieldOfView::Clamp(std::numeric_limits<double>::quiet_NaN()), 70.0);

	UClass* GameClass = LoadClass<UGameInstance>(nullptr, TEXT("/Game/Rixe/Blueprints/BP_RixeGameInstance.BP_RixeGameInstance_C"));
	if (!TestNotNull(TEXT("the project's game instance"), GameClass)) return false;
	UGameInstance* Game = NewObject<UGameInstance>(GEngine, GameClass);
	double Value = 0.0;
	TestTrue(TEXT("the value is found"), RixeFieldOfView::Read(*Game, Value));
	TestTrue(TEXT("written"), RixeFieldOfView::Write(*Game, 500.0) && RixeFieldOfView::Read(*Game, Value));
	TestEqual(TEXT("never written outside the limits"), Value, 120.0);
	RixeFieldOfView::Write(*Game, 95.0);
	RixeFieldOfView::ApplyAtStart(*Game, true);
	RixeFieldOfView::Read(*Game, Value);
	TestEqual(TEXT("a saved value is kept"), Value, 95.0);
	RixeFieldOfView::ApplyAtStart(*Game, false);
	RixeFieldOfView::Read(*Game, Value);
	TestEqual(TEXT("a new player gets the default"), Value, 70.0);

	UGameInstance* Plain = NewObject<UGameInstance>(GEngine);
	TestFalse(TEXT("a game instance without the value"), RixeFieldOfView::Read(*Plain, Value));
	RixeFieldOfView::ApplyAtStart(*Plain, false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeMenuButtonsTest, "RIXE.MenuButtons",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeMenuButtonsTest::RunTest(const FString& Parameters)
{
	UClass* MenuClass = LoadClass<UUserWidget>(nullptr, TEXT("/Game/Rixe/UI/WBP_RixeMenu.WBP_RixeMenu_C"));
	if (!TestNotNull(TEXT("the pause menu loads"), MenuClass))
	{
		return false;
	}
	UGameInstance* Game = NewObject<UGameInstance>(GEngine);
	UUserWidget* Menu = CreateWidget<UUserWidget>(Game, MenuClass);
	if (!TestNotNull(TEXT("the pause menu is created"), Menu))
	{
		return false;
	}
	URixeMenuButtonsSubsystem* Buttons = NewObject<URixeMenuButtonsSubsystem>(Game);

	UVerticalBox* Page = Cast<UVerticalBox>(Menu->WidgetTree->FindWidget(TEXT("PagePlay")));
	if (!TestNotNull(TEXT("the menu still has its play page"), Page))
	{
		return false;
	}
	const int32 Before = Page->GetChildrenCount();

	TestFalse(TEXT("nothing to do without a widget"), Buttons->AddToMenu(nullptr));
	TestTrue(TEXT("the row is added to the menu"), Buttons->AddToMenu(Menu));
	const auto* Attachments = Cast<UTextBlock>(Menu->WidgetTree->FindWidget(TEXT("LblAtt")));
	TestTrue(TEXT("accessories identify their weapon"), Attachments && Attachments->GetText().ToString().Contains(TEXT("principale")));
	TestEqual(TEXT("four rows more"), Page->GetChildrenCount(), Before + 4);

	const int32 Row = Page->GetChildIndex(Menu->WidgetTree->FindWidget(TEXT("RixeRowSocial")));
	TestEqual(TEXT("under the multiplayer help text"), Row,
		Page->GetChildIndex(Menu->WidgetTree->FindWidget(TEXT("TxtNetHelp"))) + 1);
	TestNotNull(TEXT("lobby summary"),Page->GetChildAt(Before+3));
	TestEqual(TEXT("before the training title"), Page->GetChildIndex(Menu->WidgetTree->FindWidget(TEXT("HdrRange"))), Row + 1);
	TestEqual(TEXT("training buttons precede the lobby"), Page->GetChildIndex(Menu->WidgetTree->FindWidget(TEXT("RowRange"))), Row + 2);

	for (const TCHAR* Name : { TEXT("RixeBtnFriends"), TEXT("RixeBtnPrivate"), TEXT("RixeBtnCrosshair"), TEXT("RixeBtnColours"), TEXT("RixeBtnRadar") })
	{
		const UButton* Button = Cast<UButton>(Menu->WidgetTree->FindWidget(Name));
		TestTrue(FString::Printf(TEXT("%s does something when clicked"), Name), Button && Button->OnClicked.IsBound());
	}

	RixePresentation::Apply(*Menu);
	RixePresentation::Apply(*Menu);

	// Damage frame: the four edges are softer with the reduced setting, never hidden, and the animated overlay is left alone.
	UClass* FrameClass = LoadClass<UUserWidget>(nullptr, TEXT("/Game/Variant_Shooter/UI/UI_ShooterBulletCounter.UI_ShooterBulletCounter_C"));
	UUserWidget* Shooter = FrameClass ? CreateWidget<UUserWidget>(Game, FrameClass) : nullptr;
	const UPanelWidget* Frame = Shooter ? Cast<UPanelWidget>(Shooter->WidgetTree->FindWidget(TEXT("DamageOverlay"))) : nullptr;
	if (TestNotNull(TEXT("the damage frame"), Frame))
	{
		TestEqual(TEXT("four edges"), Frame->GetChildrenCount(), 4);
		const float Animated = Frame->GetRenderOpacity();
		for (const bool bSoft : { true, false })
		{
			RixePresentation::SoftenHitFrame(*Shooter, bSoft);
			for (const UWidget* Side : Frame->GetAllChildren())
			{
				TestEqual(TEXT("opacity of an edge"), Side->GetRenderOpacity(), bSoft ? RixePresentation::SoftHitFrame : 1.f);
			}
		}
		TestEqual(TEXT("the animated opacity is untouched"), Frame->GetRenderOpacity(), Animated);
	}
	// Lock the displayed defaults to the live roster, including per-pellet damage.
	const TArray<FString> Expected = {
		TEXT("Fusil d'assaut\n720/min   22 pts"), TEXT("Mitraillette\n900/min   17 pts"),
		TEXT("Fusil tactique\n300/min   40 pts"), TEXT("Mitrailleuse\n600/min   24 pts"),
		TEXT("Pistolet\n400/min   20 pts"), TEXT("Revolver\n143/min   45 pts"),
		TEXT("Pompe\n71/min   9 × 13 pts"), TEXT("Précision\n50/min   90 pts")
	};
	int32 Profiles = 0, Tables = 0;
	TSet<FString> Matched;
	Menu->WidgetTree->ForEachWidget([&](UWidget* Item)
	{
		if (Item->GetFName() == TEXT("BaseComparison")) ++Tables;
		const UTextBlock* RowText = Cast<UTextBlock>(Item);
		if (RowText && RowText->GetText().ToString().Contains(TEXT("/min   ")))
		{
			++Profiles;
			for (const FString& Prefix : Expected)
				if (RowText->GetText().ToString().StartsWith(Prefix)) Matched.Add(Prefix);
		}
	});
	TestEqual(TEXT("rate and damage for every profile"), Matched.Num(), Expected.Num());
	// Verify each portrait and its own displayed values against the Blueprint,
	// independently of the baseline strings above (which cannot catch swapped tiles).
	for (const TCHAR* Id : {TEXT("AR"), TEXT("SMG"), TEXT("LMG"), TEXT("DMR"),
		TEXT("Sniper"), TEXT("Shotgun"), TEXT("Pistol"), TEXT("Revolver")})
	{
		auto* Image = Menu->WidgetTree->FindWidget(*FString::Printf(TEXT("Portrait%s"), Id));
		auto* Tile = Image && Image->GetParent() ? Image->GetParent()->GetParent() : nullptr;
		auto* Caption = Tile ? Cast<UTextBlock>(Tile->GetChildAt(1)) : nullptr;
		const FString Path = FString::Printf(TEXT("/Game/Rixe/Weapons/Blueprints/BP_Rixe_%s.BP_Rixe_%s_C"), Id, Id);
		auto* Type = LoadClass<AActor>(nullptr, *Path);
		if (!TestNotNull(TEXT("profile caption"), Caption) || !TestNotNull(TEXT("gameplay class"), Type)) return false;
		auto Number = [Type](FName Name)
		{
			auto* Field = FindFProperty<FNumericProperty>(Type, Name);
			if (!Field) return 0.;
			FString Value;
			Field->ExportText_InContainer(0, Value, Type->GetDefaultObject(), nullptr, nullptr, PPF_None);
			return FCString::Atod(*Value);
		};
		const int32 Pellets = FMath::RoundToInt(Number(TEXT("RixePellets")));
		const FString Prefix = Pellets > 1 ? FString::Printf(TEXT("%d × "), Pellets) : FString();
		const double Interval = Number(TEXT("Refire Rate"));
		if (!TestTrue(TEXT("positive refire interval"), Interval > 0)) return false;
		const FString Values = FString::Printf(TEXT("\n%d/min   %s%d pts"),
			FMath::RoundToInt(60. / Interval), *Prefix, FMath::RoundToInt(Number(TEXT("RixeDamage"))));
		TestTrue(FString::Printf(TEXT("%s portrait matches rate and per-projectile damage"), Id),
			Caption->GetText().ToString().EndsWith(Values));
	}
	// The same already-created comparison must update without reopening or changing stats.
#if WITH_EDITOR
	auto& Localization = FTextLocalizationManager::Get();
	const bool bPreview = Localization.IsGameLocalizationPreviewEnabled();
	const struct { const TCHAR* Id; const TCHAR* Fr; const TCHAR* En; const TCHAR* Zh; const TCHAR* Ja; } LocalizedProfiles[] = {
		{ TEXT("AR"), TEXT("Fusil d'assaut\n720/min   22 pts"), TEXT("Assault rifle\n720/min   22 pts"), TEXT("突击步枪\n720/分   22 点"), TEXT("アサルトライフル\n720/分   22 pts") },
		{ TEXT("SMG"), TEXT("Mitraillette\n900/min   17 pts"), TEXT("SMG\n900/min   17 pts"), TEXT("冲锋枪\n900/分   17 点"), TEXT("サブマシンガン\n900/分   17 pts") },
		{ TEXT("LMG"), TEXT("Mitrailleuse\n600/min   24 pts"), TEXT("Machine gun\n600/min   24 pts"), TEXT("机枪\n600/分   24 点"), TEXT("マシンガン\n600/分   24 pts") },
		{ TEXT("DMR"), TEXT("Fusil tactique\n300/min   40 pts"), TEXT("Marksman rifle\n300/min   40 pts"), TEXT("精确射手步枪\n300/分   40 点"), TEXT("マークスマン\n300/分   40 pts") },
		{ TEXT("Sniper"), TEXT("Précision\n50/min   90 pts"), TEXT("Sniper rifle\n50/min   90 pts"), TEXT("狙击步枪\n50/分   90 点"), TEXT("スナイパー\n50/分   90 pts") },
		{ TEXT("Shotgun"), TEXT("Pompe\n71/min   9 × 13 pts"), TEXT("Shotgun\n71/min   9 × 13 pts"), TEXT("霰弹枪\n71/分   9 × 13 点"), TEXT("ショットガン\n71/分   9 × 13 pts") },
		{ TEXT("Pistol"), TEXT("Pistolet\n400/min   20 pts"), TEXT("Pistol\n400/min   20 pts"), TEXT("手枪\n400/分   20 点"), TEXT("ピストル\n400/分   20 pts") },
		{ TEXT("Revolver"), TEXT("Revolver\n143/min   45 pts"), TEXT("Revolver\n143/min   45 pts"), TEXT("左轮手枪\n143/分   45 点"), TEXT("リボルバー\n143/分   45 pts") }
	};
	for (const TCHAR* Language : { TEXT("en"), TEXT("zh-Hans"), TEXT("fr"), TEXT("ja") })
	{
		Localization.EnableGameLocalizationPreview(Language);
		Localization.WaitForAsyncTasks();
		for (const auto& Profile : LocalizedProfiles)
		{
			const UWidget* Image = Menu->WidgetTree->FindWidget(*FString::Printf(TEXT("Portrait%s"), Profile.Id));
			const auto* Tile = Image && Image->GetParent() ? Image->GetParent()->GetParent() : nullptr;
			const auto* Caption = Tile ? Cast<UTextBlock>(Tile->GetChildAt(1)) : nullptr;
			const TCHAR* ExpectedText = FCString::Strcmp(Language, TEXT("fr")) == 0 ? Profile.Fr :
				FCString::Strcmp(Language, TEXT("en")) == 0 ? Profile.En :
				FCString::Strcmp(Language, TEXT("ja")) == 0 ? Profile.Ja : Profile.Zh;
			TestTrue(FString::Printf(TEXT("%s updates to %s without recreating the comparison"), Profile.Id, Language),
				Caption && Caption->GetText().ToString() == ExpectedText);
		}
	}
	if (bPreview) Localization.EnableGameLocalizationPreview();
	else Localization.DisableGameLocalizationPreview();
	Localization.WaitForAsyncTasks();
#endif
	TestEqual(TEXT("one comparison after reopening"), Tables, 1);
	TestEqual(TEXT("eight valid gameplay profiles"), Profiles, 8);
	const UTextBlock* Title = Cast<UTextBlock>(Menu->WidgetTree->FindWidget(TEXT("Title")));
	TestTrue(TEXT("the live menu uses the project name"), Title && Title->GetText().ToString() == TEXT("FRAYSHIFT"));
	TestTrue(TEXT("the panel material is available"), FPackageName::DoesPackageExist(TEXT("/Game/Rixe/Materials/M_FrayPanels")));
	USlider* Fov = Cast<USlider>(Menu->WidgetTree->FindWidget(TEXT("SldFov")));
	UButton* FovReset = Cast<UButton>(Menu->WidgetTree->FindWidget(TEXT("RixeBtnFovReset")));
	UHorizontalBox* FovRow = Cast<UHorizontalBox>(Menu->WidgetTree->FindWidget(TEXT("RowFov")));
	if (!TestTrue(TEXT("field of view slider and its reset"), Fov && FovReset && FovRow)) return false;
	TestEqual(TEXT("smallest field of view"), Fov->GetMinValue(), 70.f);
	TestEqual(TEXT("largest field of view"), Fov->GetMaxValue(), 120.f);
	UVerticalBox* FovPage = Cast<UVerticalBox>(FovRow->GetParent());
	if (!TestNotNull(TEXT("settings page"), FovPage)) return false;
	const int32 FovPageCount = FovPage->GetChildrenCount();
	const int32 FovRowCount = FovRow->GetChildrenCount();
	const UTextBlock* FovNote = Cast<UTextBlock>(FovPage->GetChildAt(FovPage->GetChildIndex(FovRow) + 1));
	TestTrue(TEXT("the note follows the slider"), FovNote && FovNote->GetText().ToString().Contains(TEXT("16:9")));
	UHorizontalBox* AimRow = Cast<UHorizontalBox>(Menu->WidgetTree->FindWidget(TEXT("RowAim")));
	UButton* SprintHold = Cast<UButton>(Menu->WidgetTree->FindWidget(TEXT("RixeBtnSprintHold")));
	UButton* SprintToggle = Cast<UButton>(Menu->WidgetTree->FindWidget(TEXT("RixeBtnSprintToggle")));
	if (!TestTrue(TEXT("sprint row"), AimRow && SprintHold && SprintToggle)) return false;
	UVerticalBox* AimPage = Cast<UVerticalBox>(AimRow->GetParent());
	TestTrue(TEXT("right under the aim row"), AimPage && AimPage->GetChildAt(AimPage->GetChildIndex(AimRow) + 1) == SprintHold->GetParent());
	TestTrue(TEXT("both choices answer"), SprintHold->OnClicked.IsBound() && SprintToggle->OnClicked.IsBound());
	const int32 AimPageCount = AimPage ? AimPage->GetChildrenCount() : 0;
	Fov->SetValue(110.f);
	FovReset->OnClicked.Broadcast();
	TestEqual(TEXT("reset goes back to the default"), Fov->GetValue(), 70.f);
	TestFalse(TEXT("opening the menu again adds nothing"), Buttons->AddToMenu(Menu));
	TestEqual(TEXT("one sprint row only"), AimPage ? AimPage->GetChildrenCount() : -1, AimPageCount);
	TestEqual(TEXT("one note only"), FovPage->GetChildrenCount(), FovPageCount);
	TestEqual(TEXT("one reset only"), FovRow->GetChildrenCount(), FovRowCount);
	TestEqual(TEXT("still four rows more"), Page->GetChildrenCount(), Before + 4);

	// Walk each selector in the actual menu, including the stock reset and wraparound.
	const TArray<TArray<FString>> Catalog = {
		{TEXT("DUET"), TEXT("KESTREL"), TEXT("ORMEAU"), TEXT("CARREAU"), TEXT("FLAMBERGE"), TEXT("STANDARD")},
		{TEXT("MOUCHE"), TEXT("VAPEUR"), TEXT("STANDARD")},
		{TEXT("VEX3"), TEXT("KORA"), TEXT("BASTION"), TEXT("STANDARD")}
	};
	for (int32 Group = 0; Group < Catalog.Num(); ++Group)
	{
		auto* Pick = Cast<UButton>(Menu->WidgetTree->FindWidget(*FString::Printf(TEXT("Model%d"),Group)));
		if (!TestNotNull(TEXT("model selector"), Pick)) return false;
		auto* Label = Cast<UTextBlock>(Pick->GetContent());
		if (!TestNotNull(TEXT("model label"), Label)) return false;
		TestTrue(TEXT("stock sight and model at startup"), Label->GetText().ToString().Contains(TEXT("STANDARD")));
		for (const FString& Id : Catalog[Group])
		{
			Pick->OnClicked.Broadcast();
			TestTrue(FString::Printf(TEXT("%s selected"), *Id), Label->GetText().ToString().Contains(Id));
		}
		Pick->OnClicked.Broadcast();
		TestTrue(TEXT("loop back to series one"), Label->GetText().ToString().Contains(Catalog[Group][0]));
	}
	UButton* Arena = Cast<UButton>(Menu->WidgetTree->FindWidget(TEXT("RixeBtnMapArena")));
	UButton* Depot = Cast<UButton>(Menu->WidgetTree->FindWidget(TEXT("RixeBtnMapDepot")));
	if (!TestNotNull(TEXT("an Arena button"), Arena) || !TestNotNull(TEXT("a Depot button"), Depot))
	{
		return false;
	}
	TestTrue(TEXT("Arena is chosen at start"), Buttons->GetHostMap().EndsWith(TEXT("Lvl_ArenaShooter")));
	Depot->OnClicked.Broadcast();
	const UTextBlock* DepotLabel = Cast<UTextBlock>(Depot->GetContent());
	TestTrue(TEXT("the selected map has a visible marker"), DepotLabel && DepotLabel->GetText().ToString().EndsWith(TEXT("✓")));
	TestTrue(TEXT("Depot is chosen"), Buttons->GetHostMap().EndsWith(TEXT("Lvl_RixeDepot")));
	TestTrue(TEXT("the Depot map exists"), FPackageName::DoesPackageExist(Buttons->GetHostMap()));
	Arena->OnClicked.Broadcast();
	TestTrue(TEXT("back to Arena"), Buttons->GetHostMap().EndsWith(TEXT("Lvl_ArenaShooter")));
	UButton* TeamMatch = Cast<UButton>(Menu->WidgetTree->FindWidget(TEXT("RixeBtnModeTeam")));
	UButton* GunGame = Cast<UButton>(Menu->WidgetTree->FindWidget(TEXT("RixeBtnModeGunGame")));
	if (!TestNotNull(TEXT("a team deathmatch button"), TeamMatch) || !TestNotNull(TEXT("a Gun Game button"), GunGame))
	{
		return false;
	}
	TestEqual(TEXT("the mode is chosen right under the map"),
		Page->GetChildIndex(Menu->WidgetTree->FindWidget(TEXT("RixeRowMode"))),
		Page->GetChildIndex(Menu->WidgetTree->FindWidget(TEXT("RixeRowMap"))) + 1);
	const auto IsMarked = [](const UButton* Button)
	{
		const UTextBlock* Label = Cast<UTextBlock>(Button->GetContent());
		return Label && Label->GetText().ToString().EndsWith(TEXT("✓"));
	};
	TestTrue(TEXT("team deathmatch at start"), !Buttons->IsGunGameChosen() && IsMarked(TeamMatch) && !IsMarked(GunGame));
	GunGame->OnClicked.Broadcast();
	TestTrue(TEXT("Gun Game is chosen"), Buttons->IsGunGameChosen() && IsMarked(GunGame) && !IsMarked(TeamMatch));
	TestTrue(TEXT("the map choice stays"), IsMarked(Arena) && Buttons->GetHostMap().EndsWith(TEXT("Lvl_ArenaShooter")));
	TestEqual(TEXT("the hosted map asks for the mode"), Buttons->GetHostUrl(), Buttons->GetHostMap() + TEXT("?GunGame"));
	TeamMatch->OnClicked.Broadcast();
	TestEqual(TEXT("no option for team deathmatch"), Buttons->GetHostUrl(), Buttons->GetHostMap());
	TestTrue(TEXT("back to team deathmatch"), !Buttons->IsGunGameChosen() && IsMarked(TeamMatch));
	// The next start of the game: another subsystem, with the same save (a slot of this test only).
	const FString Slot = TEXT("RixeTestChoixMenu");
	UGameplayStatics::DeleteGameInSlot(Slot, 0);
	Buttons->KeepChoices(Slot);
	TestEqual(TEXT("nothing saved: Arena and team deathmatch"), Buttons->GetHostUrl(), Buttons->GetHostMap());
	Depot->OnClicked.Broadcast();
	GunGame->OnClicked.Broadcast();
	URixeMenuButtonsSubsystem* NextStart = NewObject<URixeMenuButtonsSubsystem>(Game);
	UButton* Rifle = Cast<UButton>(Menu->WidgetTree->FindWidget(TEXT("Model0")));
	const UTextBlock* RifleLabel = Rifle ? Cast<UTextBlock>(Rifle->GetContent()) : nullptr;
	if (!TestNotNull(TEXT("the rifle model button"), RifleLabel)) return false;
	Rifle->OnClicked.Broadcast();
	const FString RifleText = RifleLabel->GetText().ToString();
	TestFalse(TEXT("another rifle model"), RifleText.Contains(TEXT("STANDARD")));
	NextStart->KeepChoices(Slot);
	TestTrue(TEXT("the map is kept"), NextStart->GetHostMap().EndsWith(TEXT("Lvl_RixeDepot")));
	TestTrue(TEXT("the mode is kept"), NextStart->IsGunGameChosen());
	UUserWidget* NextMenu = CreateWidget<UUserWidget>(Game, MenuClass);
	NextStart->AddToMenu(NextMenu);
	const UButton* NextRifle = Cast<UButton>(NextMenu->WidgetTree->FindWidget(TEXT("Model0")));
	const UTextBlock* NextLabel = NextRifle ? Cast<UTextBlock>(NextRifle->GetContent()) : nullptr;
	TestTrue(TEXT("the weapon model is kept"), NextLabel && NextLabel->GetText().ToString() == RifleText);
	// The player erases their data: the first choices come back, and nothing is written again.
	UGameplayStatics::DeleteGameInSlot(Slot, 0);
	Buttons->ForgetChoices();
	TestTrue(TEXT("Arena and team deathmatch after the data is erased"), IsMarked(Arena) && IsMarked(TeamMatch) && Buttons->GetHostUrl() == Buttons->GetHostMap());
	TestTrue(TEXT("the standard rifle too"), RifleLabel->GetText().ToString().Contains(TEXT("STANDARD")));
	TestFalse(TEXT("no choice is written again"), UGameplayStatics::DoesSaveGameExist(Slot, 0));
	Buttons->KeepChoices(FString());
	TestNull(TEXT("pause keeps its normal tabs"), Menu->WidgetTree->FindWidget(TEXT("TabSettings")));
	TestFalse(TEXT("no message line outside the start page"), Buttons->ShowHomeNotice(TEXT("Partie complète")));
#if WITH_EDITOR
	// Materialize the Blueprint label in English before the home menu changes its localization key.
	Localization.EnableGameLocalizationPreview(TEXT("en"));
	Localization.WaitForAsyncTasks();
	auto* ClassesTab = CastChecked<UButton>(Menu->WidgetTree->FindWidget(TEXT("TabArsenal")));
	const TSharedRef<SWidget> TabText = CastChecked<UTextBlock>(ClassesTab->GetContent())->TakeWidget();
#endif
	const TArray<UWidget*> PlayPage = Page->GetAllChildren();
	Buttons->AddHomeNavigation();
	Buttons->AddHomeNavigation();
	auto* Notice = Cast<UTextBlock>(Menu->WidgetTree->FindWidget(TEXT("HomeNotice")));
#if WITH_EDITOR
	if (TestTrue(TEXT("home tab uses a Slate text block"), TabText->GetType() == TEXT("STextBlock")))
	{
		const auto Label = StaticCastSharedRef<STextBlock>(TabText);
		TestEqual(TEXT("English home tab"), Label->GetText().ToString(), FString(TEXT("LOADOUTS")));
		Localization.EnableGameLocalizationPreview(TEXT("fr"));
		Localization.WaitForAsyncTasks();
		TestEqual(TEXT("French home tab after English"), Label->GetText().ToString(), FString(TEXT("CLASSES")));
		Localization.EnableGameLocalizationPreview(TEXT("zh-Hans"));
		Localization.WaitForAsyncTasks();
		TestEqual(TEXT("Chinese home tab"), Label->GetText().ToString(), FString(TEXT("装备配置")));
	}
	if (bPreview) Localization.EnableGameLocalizationPreview();
	else Localization.DisableGameLocalizationPreview();
	Localization.WaitForAsyncTasks();
#endif
	if (!TestNotNull(TEXT("message line on the start page"), Notice)) return false;
	TArray<UWidget*> WithLine = Page->GetAllChildren();
	TestTrue(TEXT("the line comes first"), WithLine.Num() > 0 && WithLine[0] == Notice->GetParent());
	WithLine.RemoveAt(0);
	TestTrue(TEXT("the rest of the page keeps its order"), WithLine == PlayPage);
	TestTrue(TEXT("no message yet"), Notice->GetParent()->GetVisibility() == ESlateVisibility::Collapsed);
	for (const TCHAR* Message : { TEXT("Partie complète"), TEXT("Connexion perdue") })
	{
		TestTrue(TEXT("message taken"), Buttons->ShowHomeNotice(Message));
		TestEqual(TEXT("last message shown"), Notice->GetText().ToString(), FString(Message));
		TestTrue(TEXT("line visible"), Notice->GetParent()->GetVisibility() == ESlateVisibility::HitTestInvisible);
	}
	TestTrue(TEXT("no message any more"), Buttons->ShowHomeNotice(FString()));
	TestTrue(TEXT("line hidden again"), Notice->GetParent()->GetVisibility() == ESlateVisibility::Collapsed);
	auto* Pages = Cast<UWidgetSwitcher>(Menu->WidgetTree->FindWidget(TEXT("Pages")));
	if (!TestNotNull(TEXT("menu page switcher"), Pages)) return false;
	TestEqual(TEXT("one shared career page"), Pages->GetNumWidgets(), 7);
	for (const TCHAR* Name : { TEXT("TabSettings"), TEXT("TabProfile"), TEXT("TabStats") })
	{
		auto* Tab = Cast<UButton>(Menu->WidgetTree->FindWidget(Name));
		if (!TestTrue(Name, Tab && Tab->OnClicked.IsBound())) return false;
	}
	CastChecked<UButton>(Menu->WidgetTree->FindWidget(TEXT("TabSettings")))->OnClicked.Broadcast();
	TestTrue(TEXT("settings exposes graphics"), Menu->WidgetTree->FindWidget(TEXT("TabGfx"))->GetVisibility() == ESlateVisibility::Visible);
	TestTrue(TEXT("home tabs hidden in settings"), Menu->WidgetTree->FindWidget(TEXT("TabProfile"))->GetVisibility() == ESlateVisibility::Collapsed);
	CastChecked<UButton>(Menu->WidgetTree->FindWidget(TEXT("TabPlay")))->OnClicked.Broadcast();
	TestTrue(TEXT("back to profile"), Menu->WidgetTree->FindWidget(TEXT("TabProfile"))->GetVisibility() == ESlateVisibility::Visible);
	TestTrue(TEXT("graphics hidden on home"), Menu->WidgetTree->FindWidget(TEXT("TabGfx"))->GetVisibility() == ESlateVisibility::Collapsed);
	for (const TCHAR* Name : { TEXT("TabProfile"), TEXT("TabStats") })
	{
		CastChecked<UButton>(Menu->WidgetTree->FindWidget(Name))->OnClicked.Broadcast();
		TestEqual(TEXT("career tab opens its page"), Pages->GetActiveWidget(), Menu->WidgetTree->FindWidget(TEXT("PageCareer")));
	}
	return true;
}

#endif
