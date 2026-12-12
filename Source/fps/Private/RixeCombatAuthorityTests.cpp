// Automation tests of the server authority rules of phase 2 item 2 (no world, no network).
// Run: UnrealEditor-Cmd fps.uproject -ExecCmds="Automation RunTests RIXE.Authority; Quit" -nullrhi -unattended
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "RixeCharacter.h"
#include "RixeScoreboard.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeAuthorityDecidingDeathTest, "RIXE.Authority.DecidingDeath",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeAuthorityDecidingDeathTest::RunTest(const FString& Parameters)
{
	// Score limit: the death that reached it (losing team) is counted although the match is already over.
	TestTrue(TEXT("red wins, a blue died"), FRixeKillCredit::CanBeDecidingDeath(1, false, 1));
	TestTrue(TEXT("blue wins, a red died"), FRixeKillCredit::CanBeDecidingDeath(2, false, 0));
	TestFalse(TEXT("red wins, a red died"), FRixeKillCredit::CanBeDecidingDeath(1, false, 0));
	TestFalse(TEXT("blue wins, a blue died"), FRixeKillCredit::CanBeDecidingDeath(2, false, 1));
	TestFalse(TEXT("unknown victim team"), FRixeKillCredit::CanBeDecidingDeath(1, false, -1));
	// Result on time: no death decided it.
	TestFalse(TEXT("red wins on time"), FRixeKillCredit::CanBeDecidingDeath(1, true, 1));
	TestFalse(TEXT("blue wins on time"), FRixeKillCredit::CanBeDecidingDeath(2, true, 0));
	TestFalse(TEXT("draw"), FRixeKillCredit::CanBeDecidingDeath(3, true, 0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeAuthorityActionGateTest, "RIXE.Authority.ActionGate",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeAuthorityActionGateTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("alive, match running"), ARixeCharacter::RixeIsActionAllowed(0, true, 100.0));
	TestTrue(TEXT("no health variable"), ARixeCharacter::RixeIsActionAllowed(0, false, 0.0));
	TestFalse(TEXT("dead"), ARixeCharacter::RixeIsActionAllowed(0, true, 0.0));
	TestFalse(TEXT("overkill"), ARixeCharacter::RixeIsActionAllowed(0, true, -35.0));
	TestFalse(TEXT("red won"), ARixeCharacter::RixeIsActionAllowed(1, true, 100.0));
	TestFalse(TEXT("draw"), ARixeCharacter::RixeIsActionAllowed(3, false, 0.0));
	return true;
}

#endif
