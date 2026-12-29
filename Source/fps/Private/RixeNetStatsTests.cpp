#include "RixeNetStatsSubsystem.h"

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeLinkQualityTest, "RIXE.Net.ConnectionWarning",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeLinkQualityTest::RunTest(const FString& Parameters)
{
	using EWarn = ERixeLinkWarning;
	const auto Make = [](float Delay, float Jitter, float Loss)
	{
		FRixeLinkSample Sample;
		Sample.DelayMs = Delay;
		Sample.JitterMs = Jitter;
		Sample.LossPct = Loss;
		return Sample;
	};
	const FRixeLinkSample Good = Make(40.f, 5.f, 0.5f), Lossy = Make(40.f, 5.f, 8.f), Slow = Make(260.f, 5.f, 0.f), Uneven = Make(80.f, 60.f, 0.f);

	TestTrue(TEXT("good"), FRixeLinkQuality::Judge(Good) == EWarn::None);
	TestTrue(TEXT("loss"), FRixeLinkQuality::Judge(Lossy) == EWarn::Loss);
	TestTrue(TEXT("delay"), FRixeLinkQuality::Judge(Slow) == EWarn::Delay);
	TestTrue(TEXT("variation"), FRixeLinkQuality::Judge(Uneven) == EWarn::Variation);
	TestTrue(TEXT("loss is named before a high delay"), FRixeLinkQuality::Judge(Make(300.f, 90.f, 9.f)) == EWarn::Loss);

	FRixeLinkQuality Link;
	TestTrue(TEXT("one bad second"), Link.Add(Lossy, 0.0) == EWarn::None);
	TestTrue(TEXT("two bad seconds"), Link.Add(Lossy, 0.0) == EWarn::None);
	TestTrue(TEXT("three bad seconds warn"), Link.Add(Lossy, 0.0) == EWarn::Loss);
	for (int32 I = 0; I < FRixeLinkQuality::Window - 1; ++I)
	{
		TestTrue(TEXT("still shown until a whole good window"), Link.Add(Good, 0.0) == EWarn::Loss);
	}
	TestTrue(TEXT("gone after a whole good window"), Link.Add(Good, 0.0) == EWarn::None);

	Link.Add(Slow, 0.0);
	Link.Add(Good, 0.0);
	Link.Add(Slow, 0.0);
	TestTrue(TEXT("three bad seconds out of five are enough"), Link.Add(Slow, 0.0) == EWarn::Delay);
	Link.Reset();
	TestTrue(TEXT("a new match starts clean"), Link.Current() == EWarn::None && Link.Add(Slow, 0.0) == EWarn::None);

	Link.Reset();
	TestTrue(TEXT("a short silence is normal"), Link.Add(Good, FRixeLinkQuality::SilentSeconds - 0.5) == EWarn::None);
	TestTrue(TEXT("a long silence is shown at once"), Link.Add(Good, FRixeLinkQuality::SilentSeconds) == EWarn::Silent);
	TestTrue(TEXT("packets are back"), Link.Add(Good, 0.0) == EWarn::None);

	TestTrue(TEXT("no text without a warning"), FRixeLinkQuality::TextFor(EWarn::None).IsEmpty());
	for (const EWarn One : { EWarn::Loss, EWarn::Delay, EWarn::Variation, EWarn::Silent })
	{
		TestFalse(TEXT("every warning has a text"), FRixeLinkQuality::TextFor(One).IsEmpty());
	}
	return true;
}

#endif
