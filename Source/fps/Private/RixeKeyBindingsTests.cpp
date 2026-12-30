#include "RixeKeyBindings.h"
#include "RixeMenuButtons.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/HorizontalBox.h"
#include "Components/TextBlock.h"
#include "Components/WidgetSwitcher.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Internationalization/Culture.h"
#include "Engine/LocalPlayer.h"
#include "GameplayTagContainer.h"
#include "UserSettings/EnhancedInputUserSettings.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeKeyNamesTest, "RIXE.Keys.FrenchNames",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeKeyNamesTest::RunTest(const FString& Parameters)
{
	FInternationalization& I18n = FInternationalization::Get();
	const FString Original = I18n.GetCurrentLanguage()->GetName();
	RixeKeyBindings::RegisterLocalizedNames();
	I18n.SetCurrentLanguage(TEXT("fr"));
	const TPair<FKey, const TCHAR*> Names[] = {
		{ EKeys::MiddleMouseButton, TEXT("Clic molette") }, { EKeys::LeftMouseButton, TEXT("Clic gauche") },
		{ EKeys::SpaceBar, TEXT("Espace") }, { EKeys::LeftShift, TEXT("Maj gauche") },
		{ EKeys::LeftControl, TEXT("Ctrl gauche") }, { EKeys::Escape, TEXT("Échap") }, { EKeys::A, TEXT("A") } };
	for (const auto& Name : Names)
	{
		TestEqual(Name.Key.ToString(), Name.Key.GetDisplayName().ToString(), FString(Name.Value));
	}
	I18n.SetCurrentLanguage(TEXT("zh-Hans"));
	TestEqual(TEXT("Chinese"), EKeys::SpaceBar.GetDisplayName().ToString(), FString(TEXT("空格键")));
	I18n.SetCurrentLanguage(TEXT("ja"));
	TestEqual(TEXT("Japanese"), EKeys::SpaceBar.GetDisplayName().ToString(), FString(TEXT("スペースキー")));
	I18n.SetCurrentLanguage(TEXT("en"));
	TestEqual(TEXT("English"), EKeys::SpaceBar.GetDisplayName().ToString(), FString(TEXT("Space Bar")));
	I18n.SetCurrentLanguage(Original);
	return true;
}

namespace RixeKeyBindingsTests
{
	/** Settings of a player who has changed nothing, with the keys the game really ships. Null if a context is missing. */
	static UEnhancedInputUserSettings* DefaultKeys()
	{
		UEnhancedInputUserSettings* Settings = NewObject<UEnhancedInputUserSettings>();
		Settings->Initialize(NewObject<ULocalPlayer>(GEngine));	// no key profile without a player
		return RixeKeyBindings::RegisterContexts(*Settings) && Settings->GetActiveKeyProfile() ? Settings : nullptr;
	}

	static bool Choose(UEnhancedInputUserSettings& Settings, FName Action, const FKey& Key,
		EPlayerMappableKeySlot Slot = EPlayerMappableKeySlot::First)
	{
		FMapPlayerKeyArgs Args;
		Args.MappingName = Action;
		Args.Slot = Slot;
		Args.NewKey = Key;
		FGameplayTagContainer Failure;
		Settings.MapPlayerKey(Args, Failure);
		return Failure.IsEmpty();
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeKeyChangesTest, "RIXE.KeyBindings.Changes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FRixeKeyChangesTest::RunTest(const FString&)
{
	using namespace RixeKeyBindingsTests;
	using RixeKeyBindings::ReadChanges;
	using RixeKeyBindings::WriteChanges;
	UEnhancedInputUserSettings* Old = DefaultKeys();
	UEnhancedInputUserSettings* New = DefaultKeys();
	if (!TestTrue(TEXT("the key contexts of the game register"), Old && New)) return false;
	const FName Jump(TEXT("Jump")), Reload(TEXT("Reload"));
	const auto Keys = [](const UEnhancedInputUserSettings* Settings, FName Action)
	{
		TArray<FKey> Out;
		Settings->GetActiveKeyProfile()->GetMappedKeysInRow(Action, Out);
		return Out;
	};
	const FString Header = WriteChanges(*Old);
	TestFalse(TEXT("nothing changed: the header alone"), Header.IsEmpty() || Header.Contains(TEXT("\n")));

	// What one player changed is what the other one gets, and nothing else.
	TestTrue(TEXT("a key, a second key and an emptied box"), Choose(*Old, Jump, EKeys::P)
		&& Choose(*Old, Reload, EKeys::K, EPlayerMappableKeySlot::Second) && Choose(*Old, Reload, EKeys::Invalid));
	const FString Text = WriteChanges(*Old);
	TestEqual(TEXT("one line for each of them"), Text, Header + TEXT("\nJump\t0\tP\nReload\t0\tNone\nReload\t1\tK"));
	TestTrue(TEXT("the other player has changed Jump as well"), Choose(*New, Jump, EKeys::O));
	TestEqual(TEXT("every line is understood"), ReadChanges(*New, Text), 0);
	TestEqual(TEXT("the same text comes out"), WriteChanges(*New), Text);
	TestTrue(TEXT("the new key of Jump"), Keys(New, Jump).Contains(EKeys::P) && !Keys(New, Jump).Contains(EKeys::O) && !Keys(New, Jump).Contains(EKeys::SpaceBar));
	TestTrue(TEXT("Reload has its second key only"), Keys(New, Reload).Contains(EKeys::K) && !Keys(New, Reload).Contains(EKeys::R));

	// Settings that have not met the actions yet, as in the main menu.
	UEnhancedInputUserSettings* Menu = NewObject<UEnhancedInputUserSettings>();
	Menu->Initialize(NewObject<ULocalPlayer>(GEngine));
	TestEqual(TEXT("in the main menu too"), ReadChanges(*Menu, Text), 0);
	TestEqual(TEXT("with the same result"), WriteChanges(*Menu), Text);

	// The same choices read from the disk by the next start: until the actions are known, an emptied box looks unchanged.
	TArray<uint8> Saved;
	UGameplayStatics::SaveGameToMemory(Old, Saved);
	UEnhancedInputUserSettings* Next = Cast<UEnhancedInputUserSettings>(UGameplayStatics::LoadGameFromMemory(Saved));
	if (!TestNotNull(TEXT("the choices are saved and loaded"), Next)) return false;
	Next->Initialize(NewObject<ULocalPlayer>(GEngine));
	TestEqual(TEXT("none of them is lost"), WriteChanges(*Next), Text);

	// Damaged or forged text: what is not known is counted and left out.
	const FString Forged = Header + TEXT("\nNoSuchAction\t0\tP\nJump\t0\tNoSuchKey\nJump\t7\tP\nJump\t-1\tP\nJump\t0\nJump\t0\tP\tP\n\t0\tP\nNone\t0\tP\nReload\t0\tL\nJump\t0\t")
		+ FString::ChrN(5000, TEXT('x'));
	TestEqual(TEXT("nine lines are ignored"), ReadChanges(*New, Forged), 9);
	TestEqual(TEXT("the good one is taken"), WriteChanges(*New), Header + TEXT("\nReload\t0\tL"));
	TestTrue(TEXT("Jump has its own key back"), Keys(New, Jump).Contains(EKeys::SpaceBar));
	const FString TooLong = Header + FString::ChrN(5000, TEXT('+')).Replace(TEXT("+"), TEXT("\nJump\t0\tP"));
	for (const FString& Bad : { FString(), FString(TEXT("RIXE-TOUCHES 2\nJump\t0\tP")), FString(TEXT("Jump\t0\tP")), TooLong })
	{
		TestEqual(TEXT("not a list of keys"), ReadChanges(*New, Bad), static_cast<int32>(INDEX_NONE));
	}
	TestEqual(TEXT("nothing was changed by those"), WriteChanges(*New), Header + TEXT("\nReload\t0\tL"));

	TestEqual(TEXT("the header alone is read"), ReadChanges(*New, Header), 0);
	TestEqual(TEXT("and gives every default key back"), WriteChanges(*New), Header);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeKeyConflictsTest, "RIXE.KeyBindings.Conflicts",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FRixeKeyConflictsTest::RunTest(const FString&)
{
	using namespace RixeKeyBindings;
	const auto Action = [](const TCHAR* Name, TArray<FKey> Keys) { return FAction{ FText::FromString(Name), MoveTemp(Keys) }; };

	TArray<FAction> List = { Action(TEXT("Sauter"), { EKeys::SpaceBar, EKeys::Invalid }), Action(TEXT("Recharger"), { EKeys::R, EKeys::R }),
		Action(TEXT("Viser"), { EKeys::Invalid, EKeys::Gamepad_LeftTrigger }), Action(TEXT("Tirer"), { EKeys::Gamepad_LeftTrigger }) };
	TestEqual(TEXT("an empty box, one key in both boxes and a pad key are no conflict"), FindConflicts(List).Num(), 0);
	TestTrue(TEXT("no conflict, no text"), Describe(FindConflicts(List), List).IsEmpty());

	List[2].Keys.Add(EKeys::R);
	List[3].Keys.Add(EKeys::Tab);
	const TArray<FConflict> Found = FindConflicts(List);
	if (!TestEqual(TEXT("a shared key and a key of the game"), Found.Num(), 2)) return false;
	TestTrue(TEXT("the shared key"), Found[0].Key == EKeys::R && Found[0].Actions == TArray<int32>({ 1, 2 }) && Found[0].FixedUse.IsEmpty());
	TestTrue(TEXT("the key of the game"), Found[1].Key == EKeys::Tab && Found[1].Actions == TArray<int32>({ 3 }) && !Found[1].FixedUse.IsEmpty());
	const FString Text = Describe(Found, List).ToString();
	TestTrue(TEXT("both actions are named together"), Text.Contains(TEXT("Recharger, Viser")));
	TestTrue(TEXT("and what the game does with the key"), Text.Contains(TEXT("Tirer, ") + FixedUse(EKeys::Tab).ToString()));

	List = { Action(TEXT("A"), { EKeys::A, EKeys::B, EKeys::C, EKeys::D }), Action(TEXT("B"), { EKeys::A, EKeys::B, EKeys::C, EKeys::D }) };
	TArray<FString> Lines;
	Describe(FindConflicts(List), List).ToString().ParseIntoArrayLines(Lines);
	TestEqual(TEXT("title, three keys, and a mark for the rest"), Lines.Num(), 5);

	for (const FKey& Key : { EKeys::M, EKeys::Escape, EKeys::Tab, EKeys::F11 })
	{
		TestFalse(FString::Printf(TEXT("%s is used by the game"), *Key.ToString()), FixedUse(Key).IsEmpty());
	}
	TestTrue(TEXT("an ordinary key is free"), FixedUse(EKeys::P).IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeKeyResetTest, "RIXE.KeyBindings.Menu",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FRixeKeyResetTest::RunTest(const FString&)
{
	using namespace RixeKeyBindingsTests;
	UEnhancedInputUserSettings* Settings = DefaultKeys();
	UClass* MenuClass = LoadClass<UUserWidget>(nullptr, TEXT("/Game/Rixe/UI/WBP_RixeMenu.WBP_RixeMenu_C"));
	UClass* RowClass = LoadClass<UUserWidget>(nullptr, TEXT("/Game/Rixe/UI/WBP_RixeKeyRow.WBP_RixeKeyRow_C"));
	if (!TestNotNull(TEXT("the key contexts of the game register"), Settings) || !TestNotNull(TEXT("the pause menu loads"), MenuClass)
		|| !TestNotNull(TEXT("the key row loads"), RowClass))
	{
		return false;
	}
	UGameInstance* Game = NewObject<UGameInstance>(GEngine);
	UUserWidget* Menu = CreateWidget<UUserWidget>(Game, MenuClass);
	NewObject<URixeMenuButtonsSubsystem>(Game)->AddToMenu(Menu);
	UPanelWidget* List = Cast<UPanelWidget>(Menu->WidgetTree->FindWidget(TEXT("KeyList")));
	const UTextBlock* Note = Cast<UTextBlock>(Menu->WidgetTree->FindWidget(TEXT("RixeKeyConflicts")));
	const FNameProperty* Mapping = FindFProperty<FNameProperty>(RowClass, TEXT("MappingName"));
	if (!TestNotNull(TEXT("the menu still has its key list"), List) || !TestNotNull(TEXT("the menu has the warning"), Note)
		|| !TestNotNull(TEXT("the rows still name their key"), Mapping))
	{
		return false;
	}

	// One row for every action of the game, as the menu makes them in a running game.
	TMap<FName, UUserWidget*> Rows;
	for (const auto& [Action, Keys] : Settings->GetActiveKeyProfile()->GetPlayerMappingRows())
	{
		UUserWidget* Row = CreateWidget<UUserWidget>(Game, RowClass);
		Mapping->SetPropertyValue_InContainer(Row, Action);
		Cast<UTextBlock>(Row->GetWidgetFromName(TEXT("Lbl")))->SetText(FText::FromName(Action));
		List->AddChild(Row);
		Rows.Add(Action, Row);
	}
	const FName Jump(TEXT("Jump")), Reload(TEXT("Reload"));
	if (!TestTrue(TEXT("the actions used below exist"), Rows.Contains(Jump) && Rows.Contains(Reload))) return false;
	const auto Button = [&Rows](FName Action) { return Cast<URixeKeyResetButton>(Rows[Action]->WidgetTree->FindWidget(TEXT("RixeKeyReset"))); };
	const auto Colour = [&Rows](FName Action) { return Cast<UTextBlock>(Rows[Action]->GetWidgetFromName(TEXT("Lbl")))->GetColorAndOpacity(); };
	const FSlateColor Normal = Colour(Jump);

	RixeKeyBindings::Refresh(*Menu, *Settings);
	TestEqual(TEXT("the keys the game ships do not clash"), Note->GetText().ToString(), FString());
	for (const auto& [Action, Row] : Rows)
	{
		const URixeKeyResetButton* Reset = Button(Action);
		TestTrue(Action.ToString() + TEXT(": nothing to reset"), Reset && Reset->GetVisibility() == ESlateVisibility::Hidden);
	}
	const UHorizontalBox* Line = Cast<UHorizontalBox>(Rows[Jump]->GetWidgetFromName(TEXT("Lbl"))->GetParent());
	TestTrue(TEXT("name, button, then the two boxes"), Line && Line->GetChildrenCount() == 4 && Line->GetChildIndex(Button(Jump)) == 1);

	TestTrue(TEXT("Reload takes the key of Jump"), Choose(*Settings, Reload, EKeys::SpaceBar));
	RixeKeyBindings::Refresh(*Menu, *Settings);
	TestTrue(TEXT("both are named"), Note->GetText().ToString().Contains(TEXT("Jump")) && Note->GetText().ToString().Contains(TEXT("Reload")));
	TestTrue(TEXT("the warning shows"), Note->GetVisibility() != ESlateVisibility::Collapsed);
	TestTrue(TEXT("both names change colour"), Colour(Jump) == FSlateColor(RixeKeyBindings::Warning) && Colour(Reload) == Colour(Jump));
	TestTrue(TEXT("only the changed one can be reset"), Button(Reload)->GetVisibility() == ESlateVisibility::Visible
		&& Button(Jump)->GetVisibility() == ESlateVisibility::Hidden);

	TestTrue(TEXT("Jump is changed too"), Choose(*Settings, Jump, EKeys::P));
	TestTrue(TEXT("Reload gets its default back"), RixeKeyBindings::ResetAction(*Settings, Reload));
	RixeKeyBindings::Refresh(*Menu, *Settings);
	TestTrue(TEXT("no warning any more"), Note->GetText().IsEmpty() && Note->GetVisibility() == ESlateVisibility::Collapsed);
	TestTrue(TEXT("the names are as before"), Colour(Jump) == Normal && Colour(Reload) == Normal);
	TestTrue(TEXT("the other change is kept"), Button(Reload)->GetVisibility() == ESlateVisibility::Hidden
		&& Button(Jump)->GetVisibility() == ESlateVisibility::Visible);
	TestFalse(TEXT("an unknown action is refused"), RixeKeyBindings::ResetAction(*Settings, TEXT("NoSuchAction")));

	TestTrue(TEXT("Reload also takes the key of Interact, in its second box"), Choose(*Settings, Reload, EKeys::E, EPlayerMappableKeySlot::Second));
	RixeKeyBindings::Refresh(*Menu, *Settings);
	TestTrue(TEXT("a second key is compared too"), Note->GetText().ToString().Contains(TEXT("Reload")));
	TestTrue(TEXT("a second key can be reset"), Button(Reload)->GetVisibility() == ESlateVisibility::Visible);
	TestTrue(TEXT("Reload gets its default back again"), RixeKeyBindings::ResetAction(*Settings, Reload));
	RixeKeyBindings::Refresh(*Menu, *Settings);
	TestTrue(TEXT("no warning after the second reset"), Note->GetText().IsEmpty() && Button(Reload)->GetVisibility() == ESlateVisibility::Hidden);
	TArray<FKey> Left;
	Settings->GetActiveKeyProfile()->GetMappedKeysInRow(Reload, Left);
	TestTrue(TEXT("only the shipped key is left"), Left.Contains(EKeys::R) && !Left.Contains(EKeys::E));

	UWidgetSwitcher* Pages = Cast<UWidgetSwitcher>(Menu->WidgetTree->FindWidget(TEXT("Pages")));
	UWidget* KeyPage = Menu->WidgetTree->FindWidget(TEXT("PageKeys"));
	if (!TestTrue(TEXT("the menu still has its pages"), Pages && KeyPage)) return false;
	Pages->SetActiveWidget(KeyPage);
	TestTrue(TEXT("the keys tab is seen"), RixeKeyBindings::IsShown(*Menu));
	Pages->SetActiveWidgetIndex(Pages->GetChildIndex(KeyPage) == 0 ? 1 : 0);
	TestFalse(TEXT("another tab is not"), RixeKeyBindings::IsShown(*Menu));
	return true;
}

#endif
