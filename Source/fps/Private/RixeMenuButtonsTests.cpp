// Automation test of the buttons added to the pause menu: the real WBP_RixeMenu, built without a viewport.
#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "RixeMenuButtons.h"
#include "RixePresentation.h"
#include "Components/TextBlock.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/VerticalBox.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Misc/PackageName.h"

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
	TestEqual(TEXT("two rows more"), Page->GetChildrenCount(), Before + 2);

	const int32 Row = Page->GetChildIndex(Menu->WidgetTree->FindWidget(TEXT("RixeRowSocial")));
	TestEqual(TEXT("under the multiplayer help text"), Row,
		Page->GetChildIndex(Menu->WidgetTree->FindWidget(TEXT("TxtNetHelp"))) + 1);
	TestEqual(TEXT("before the training title"), Page->GetChildIndex(Menu->WidgetTree->FindWidget(TEXT("HdrRange"))), Row + 1);
	TestEqual(TEXT("the training buttons stay last"), Page->GetChildIndex(Menu->WidgetTree->FindWidget(TEXT("RowRange"))), Row + 2);

	for (const TCHAR* Name : { TEXT("RixeBtnFriends"), TEXT("RixeBtnPrivate"), TEXT("RixeBtnCrosshair"), TEXT("RixeBtnColours") })
	{
		const UButton* Button = Cast<UButton>(Menu->WidgetTree->FindWidget(Name));
		TestTrue(FString::Printf(TEXT("%s does something when clicked"), Name), Button && Button->OnClicked.IsBound());
	}

	RixePresentation::Apply(*Menu);
	RixePresentation::Apply(*Menu);
	const UTextBlock* Title = Cast<UTextBlock>(Menu->WidgetTree->FindWidget(TEXT("Title")));
	TestTrue(TEXT("the live menu uses the project name"), Title && Title->GetText().ToString() == TEXT("FRAYSHIFT"));
	TestTrue(TEXT("the panel material is available"), FPackageName::DoesPackageExist(TEXT("/Game/Rixe/Materials/M_FrayPanels")));
	TestFalse(TEXT("opening the menu again adds nothing"), Buttons->AddToMenu(Menu));
	TestEqual(TEXT("still two rows more"), Page->GetChildrenCount(), Before + 2);

	UButton* Arena = Cast<UButton>(Menu->WidgetTree->FindWidget(TEXT("RixeBtnMapArena")));
	UButton* Depot = Cast<UButton>(Menu->WidgetTree->FindWidget(TEXT("RixeBtnMapDepot")));
	if (!TestNotNull(TEXT("an Arena button"), Arena) || !TestNotNull(TEXT("a Depot button"), Depot))
	{
		return false;
	}
	TestTrue(TEXT("Arena is chosen at start"), Buttons->GetHostMap().EndsWith(TEXT("Lvl_ArenaShooter")));
	Depot->OnClicked.Broadcast();
	TestTrue(TEXT("Depot is chosen"), Buttons->GetHostMap().EndsWith(TEXT("Lvl_RixeDepot")));
	TestTrue(TEXT("the Depot map exists"), FPackageName::DoesPackageExist(Buttons->GetHostMap()));
	Arena->OnClicked.Broadcast();
	TestTrue(TEXT("back to Arena"), Buttons->GetHostMap().EndsWith(TEXT("Lvl_ArenaShooter")));
	return true;
}

#endif
