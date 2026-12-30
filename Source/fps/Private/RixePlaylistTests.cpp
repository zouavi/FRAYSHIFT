#include "RixePlaylist.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixePlaylistTest, "RIXE.Lobby.PlaylistRotation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FRixePlaylistTest::RunTest(const FString&)
{
	const FRixePlaylistChoice A{TEXT("Arena"),false}, B{TEXT("Depot"),true}, C{TEXT("Arena"),true}, D{TEXT("Depot"),false};
	const TArray<FRixePlaylistChoice> Eligible{A,B,C,D};
	TestFalse(TEXT("no compatible choices"), RixePlaylist::Choose({}, {}).IsSet());
	TestTrue(TEXT("first order deterministic"), RixePlaylist::Choose(Eligible, {}).GetValue() == A);
	TestTrue(TEXT("single eligible remains possible"), RixePlaylist::Choose({A},{A}).GetValue() == A);
	TestTrue(TEXT("avoid last map and prefer different mode"), RixePlaylist::Choose(Eligible,{A}).GetValue() == B);
	TestTrue(TEXT("least played pair before same mode preference"), RixePlaylist::Choose(Eligible,{B,A}).GetValue() == C);
	TestTrue(TEXT("incompatible excluded by caller"), RixePlaylist::Choose({D},{A,B,C}).GetValue() == D);
	TArray<FRixePlaylistChoice> History;
	TArray<FRixePlaylistChoice> Seen;
	for (int32 I = 0; I < 8; ++I)
	{
		const auto Pick = RixePlaylist::Choose(Eligible, History).GetValue();
		if (History.Num()) TestTrue(TEXT("no immediate repeated map"), Pick.MapPackage != History[0].MapPackage);
		Seen.AddUnique(Pick);
		History.Insert(Pick,0);
		if (History.Num() > RixePlaylist::HistoryLimit) History.SetNum(RixePlaylist::HistoryLimit);
	}
	TestEqual(TEXT("all four pairs visited"), Seen.Num(), 4);
	return true;
}
#endif
