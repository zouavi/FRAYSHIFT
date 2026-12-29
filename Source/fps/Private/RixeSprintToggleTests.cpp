#include "RixeSprintToggle.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeSprintLatchTest, "RIXE.SprintToggle.Latch",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FRixeSprintLatchTest::RunTest(const FString&)
{
	constexpr float Frame = 0.1f;
	FRixeSprintLatch L;
	TestFalse(TEXT("nothing without a press"), L.Step(true, false, true, true, Frame));
	TestFalse(TEXT("option off"), L.Step(false, true, true, true, Frame));
	TestTrue(TEXT("one press holds the sprint"), L.Step(true, true, true, true, Frame));
	for (int32 i = 0; i < 100; ++i) L.Step(true, false, true, true, Frame);
	TestTrue(TEXT("as long as the player runs"), L.bHeld);
	TestFalse(TEXT("a second press ends it"), L.Step(true, true, true, true, Frame));
	TestFalse(TEXT("and it does not come back"), L.Step(true, false, true, true, Frame));

	L.Step(true, true, true, true, Frame);
	TestFalse(TEXT("firing, aiming or reloading ends it"), L.Step(true, false, false, true, Frame));
	TestFalse(TEXT("it stays ended afterwards"), L.Step(true, false, true, true, Frame));
	TestFalse(TEXT("a press that starts no sprint holds nothing"), L.Step(true, true, false, true, Frame));

	L.Step(true, true, true, true, Frame);
	TestTrue(TEXT("a change of direction keeps it"), L.Step(true, false, true, false, Frame) && L.Step(true, false, true, false, Frame));
	TestTrue(TEXT("running again starts the wait over"), L.Step(true, false, true, true, Frame) && L.Step(true, false, true, false, 0.3f));
	TestFalse(TEXT("standing still ends it"), L.Step(true, false, true, false, 0.2f));
	TestTrue(TEXT("the next press starts with a full wait"), L.Step(true, true, true, false, Frame) && L.Step(true, false, true, false, 0.3f));
	TestFalse(TEXT("a menu or a death ends it"), L.Step(false, false, true, true, Frame));
	return true;
}

#endif
