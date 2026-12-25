// Automation tests of player-name comparison (look-alike names, section 172 finding 10).
// Run: UnrealEditor-Cmd fps.uproject -ExecCmds="Automation RunTests RIXE.PlayerName; Quit" -nullrhi -unattended
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "RixePlayerState.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixePlayerNameSkeletonTest, "RIXE.PlayerName.Skeleton",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FRixePlayerNameSkeletonTest::RunTest(const FString& Parameters)
{
	auto Same = [this](const TCHAR* A, const FString& B)
	{
		TestEqual(FString::Printf(TEXT("%s folds like %s"), A, *B), ARixePlayerState::NameSkeleton(A), ARixePlayerState::NameSkeleton(B));
	};
	auto Differ = [this](const TCHAR* A, const TCHAR* B)
	{
		TestNotEqual(FString::Printf(TEXT("%s differs from %s"), A, B), ARixePlayerState::NameSkeleton(A), ARixePlayerState::NameSkeleton(B));
	};

	Same(TEXT("Admin"), TEXT("admin"));
	Same(TEXT("Admin"), FString(TEXT("Adm")) + FString::Chr(0x0456) + TEXT("n"));	// Cyrillic i
	Same(TEXT("Pixel"), FString::Chr(0x0440) + TEXT("ixel"));						// Cyrillic er looks like p
	Same(TEXT("Admin"), FString::Chr(0x0410) + TEXT("dmin"));						// Cyrillic capital A
	Same(TEXT("Hugo"), FString::Chr(0x0397) + TEXT("ugo"));						// Greek capital Eta looks like H
	Same(TEXT("Joe"), FString::Chr(0xFF2A) + TEXT("oe"));							// full-width J
	Same(TEXT("Oscar"), FString(TEXT("Osc")) + FString::Chr(0x0430) + TEXT("r"));	// Cyrillic a
	Differ(TEXT("Alice"), TEXT("Alicia"));
	Differ(TEXT("Player2"), TEXT("Player3"));
	return true;
}

#endif
