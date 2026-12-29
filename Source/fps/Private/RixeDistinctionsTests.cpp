// Automation test of the end-of-match distinctions (no world, no network).
// Run: UnrealEditor-Cmd fps.uproject -ExecCmds="Automation RunTests RIXE.Distinctions; Quit" -nullrhi -unattended
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "RixeDistinctions.h"
#include "RixeMatchClock.h"
#include "RixePlayerState.h"
#include "UObject/UnrealType.h"

namespace RixeDistinctionsTest
{
	/** Players 1 to 3 are red, 4 to 6 blue; 0 is a bot. */
	static TArray<FRixeDistinctionRule::FCandidate> Everyone()
	{
		return { { 1, TEXT("Rouge-1") }, { 2, TEXT("Rouge-2") }, { 3, TEXT("Rouge-3") }, { 4, TEXT("Bleu-1") }, { 5, TEXT("Bleu-2") }, { 6, TEXT("Bleu-3") } };
	}

	static void Kill(FRixeDistinctionBook& Book, int32 Killer, int32 Victim, TArray<int32> Helpers = {}, int32 Times = 1)
	{
		for (int32 I = 0; I < Times; ++I)
		{
			Book.CountKill(Killer, Killer == 0 ? 1 : (Killer <= 3 ? 0 : 1), Victim, Helpers);
			Book.CountDeath(Victim);
		}
	}

	static const FRixeDistinction* Find(const TArray<FRixeDistinction>& Given, ERixeDistinction Kind)
	{
		return Given.FindByPredicate([Kind](const FRixeDistinction& D) { return D.Kind == Kind; });
	}

	static FString Who(const TArray<FRixeDistinction>& Given, ERixeDistinction Kind)
	{
		const FRixeDistinction* D = Find(Given, Kind);
		return D ? FString::Printf(TEXT("%s %d"), *D->Player, D->Value) : FString(TEXT("-"));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeDistinctionsRulesTest, "RIXE.Distinctions.Rules",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeDistinctionsRulesTest::RunTest(const FString& Parameters)
{
	using namespace RixeDistinctionsTest;
	using EKind = ERixeDistinction;
	TestTrue(TEXT("an empty match gives nothing"), FRixeDistinctionRule::Pick(FRixeDistinctionBook(), Everyone(), false).IsEmpty());

	// Red 1 leads everywhere; red 2 and red 3 help.
	FRixeDistinctionBook Book;
	Kill(Book, 1, 4, { 2 }, 4);
	Kill(Book, 1, 5, { 2 }, 3);
	Kill(Book, 1, 6, { 3 }, 2);
	Kill(Book, 2, 4);
	Kill(Book, 2, 5);
	Kill(Book, 4, 1);
	Kill(Book, 2, 6, {}, 4);
	TArray<FRixeDistinction> Given = FRixeDistinctionRule::Pick(Book, Everyone(), false);
	TestEqual(TEXT("best support, assists capped at 3 on one opponent"), Who(Given, EKind::Support), FString(TEXT("Rouge-2 6")));
	TestEqual(TEXT("longest series"), Who(Given, EKind::CoolHead), FString(TEXT("Rouge-1 9")));
	TestEqual(TEXT("one distinction per player: nobody else has enough eliminations"), Who(Given, EKind::Attack), FString(TEXT("-")));
	const FRixeDistinction* Team = Find(Given, EKind::TeamSpirit);
	TestTrue(TEXT("team distinction: 15 eliminations, 8 made together (the 9th was over the cap)"),
		Team && Team->Team == 0 && Team->Total == 15 && Team->Value == 8 && Team->Player.IsEmpty());

	// Red 1 has gone before the end: the next player is chosen.
	TArray<FRixeDistinctionRule::FCandidate> Here = Everyone();
	Here.RemoveAt(0);
	Given = FRixeDistinctionRule::Pick(Book, Here, false);
	TestEqual(TEXT("whoever left is not named"), Who(Given, EKind::CoolHead), FString(TEXT("-")));
	Here.RemoveAt(0);
	TestEqual(TEXT("without red 2 either, nobody has enough assists"), Who(FRixeDistinctionRule::Pick(Book, Here, false), EKind::Support), FString(TEXT("-")));

	// Series: broken by a death, and one opponent alone is not enough.
	FRixeDistinctionBook Series;
	Kill(Series, 1, 4, {}, 3);
	Kill(Series, 5, 1);
	Kill(Series, 1, 5, {}, 3);
	TestEqual(TEXT("three and three are not six"), Who(FRixeDistinctionRule::Pick(Series, Everyone(), false), EKind::CoolHead), FString(TEXT("-")));
	TestEqual(TEXT("but they are six eliminations"), Who(FRixeDistinctionRule::Pick(Series, Everyone(), false), EKind::Attack), FString(TEXT("Rouge-1 6")));
	FRixeDistinctionBook OneOpponent;
	Kill(OneOpponent, 1, 4, {}, 5);
	TestTrue(TEXT("a series on one opponent"), FRixeDistinctionRule::Pick(OneOpponent, Everyone(), false).IsEmpty());

	// Equal values: fewer deaths, then the other statistic, then the first known.
	FRixeDistinctionBook Tie;
	Kill(Tie, 2, 4, {}, 3);
	Kill(Tie, 2, 5, {}, 3);
	Kill(Tie, 1, 4, {}, 3);
	Kill(Tie, 1, 5, {}, 3);
	Given = FRixeDistinctionRule::Pick(Tie, Everyone(), false);
	TestEqual(TEXT("equal in everything: the first known"), Who(Given, EKind::CoolHead), FString(TEXT("Rouge-1 6")));
	TestEqual(TEXT("the other one gets the next distinction"), Who(Given, EKind::Attack), FString(TEXT("Rouge-2 6")));
	Kill(Tie, 4, 1);
	TestEqual(TEXT("fewer deaths first"), Who(FRixeDistinctionRule::Pick(Tie, Everyone(), false), EKind::CoolHead), FString(TEXT("Rouge-2 6")));

	// Teams: the larger share wins, not the larger number; equal teams both get it.
	FRixeDistinctionBook Teams;
	Kill(Teams, 1, 4, { 2 }, 3);
	Kill(Teams, 1, 5, { 3 }, 2);
	Kill(Teams, 2, 6, {}, 5);
	Kill(Teams, 4, 1, { 5 }, 3);
	Kill(Teams, 4, 2, { 6 }, 3);
	Kill(Teams, 5, 3, {}, 4);
	Given = FRixeDistinctionRule::Pick(Teams, Everyone(), false);
	Team = Find(Given, EKind::TeamSpirit);
	TestTrue(TEXT("6 of 10 beats 5 of 10"), Team && Team->Team == 1 && Team->Value == 6 && Team->Total == 10);
	Kill(Teams, 3, 6, { 1 });
	Kill(Teams, 6, 3);
	Given = FRixeDistinctionRule::Pick(Teams, Everyone(), false);
	TestEqual(TEXT("6 of 11 each: both teams"), Given.FilterByPredicate([](const FRixeDistinction& D) { return D.Kind == EKind::TeamSpirit; }).Num(), 2);

	// Gun Game: no teams and no assists; the best scorer comes last.
	FRixeDistinctionBook Gun;
	Kill(Gun, 1, 4, {}, 4);
	Kill(Gun, 1, 5, {}, 4);
	Kill(Gun, 2, 4);
	Kill(Gun, 2, 5);
	Kill(Gun, 1, 2);
	Kill(Gun, 2, 6);
	Kill(Gun, 1, 6);
	Kill(Gun, 3, 4, {}, 3);
	Kill(Gun, 3, 5, {}, 3);
	Kill(Gun, 6, 3);
	Given = FRixeDistinctionRule::Pick(Gun, Everyone(), true);
	TestEqual(TEXT("Gun Game series"), Who(Given, EKind::CoolHead), FString(TEXT("Rouge-1 10")));
	TestEqual(TEXT("Gun Game different opponents"), Who(Given, EKind::Varied), FString(TEXT("Rouge-2 3")));
	TestEqual(TEXT("Gun Game eliminations"), Who(Given, EKind::Attack), FString(TEXT("Rouge-3 6")));
	TestEqual(TEXT("nothing else in Gun Game"), Given.Num(), 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeDistinctionsAbuseTest, "RIXE.Distinctions.Abuse",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeDistinctionsAbuseTest::RunTest(const FString& Parameters)
{
	using namespace RixeDistinctionsTest;
	using EKind = ERixeDistinction;
	FRixeDistinctionBook Friend;
	Kill(Friend, 1, 4, { 2 }, 50);
	TestTrue(TEXT("one friend killed fifty times, with a helper, gives nothing"), FRixeDistinctionRule::Pick(Friend, Everyone(), false).IsEmpty());
	TestTrue(TEXT("nor in Gun Game"), FRixeDistinctionRule::Pick(Friend, Everyone(), true).IsEmpty());
	TestEqual(TEXT("the cap also holds for the team"), Friend.Teams[0].Kills, FRixeDistinctionRule::MaxKillsPerOpponent);

	FRixeDistinctionBook Trade;
	for (int32 I = 0; I < 50; ++I)
	{
		Kill(Trade, 1, 4);
		Kill(Trade, 4, 1);
	}
	TestTrue(TEXT("two players trading deaths get nothing"), FRixeDistinctionRule::Pick(Trade, Everyone(), false).IsEmpty());

	FRixeDistinctionBook Bots;
	Kill(Bots, 1, 0, { 2 }, 50);
	TestTrue(TEXT("bots are never counted as victims"), Bots.Players.IsEmpty() && Bots.Teams[0].Kills == 0
		&& FRixeDistinctionRule::Pick(Bots, Everyone(), false).IsEmpty());
	Kill(Bots, 0, 1, {}, 50);
	Kill(Bots, 0, 2, {}, 50);
	TestTrue(TEXT("a bot is never named"), Bots.Teams[1].Kills == 0 && FRixeDistinctionRule::Pick(Bots, { { 0, TEXT("Bot") }, { 1, TEXT("Rouge-1") } }, false).IsEmpty());

	// A teammate who helped a bot has helped all the same.
	FRixeDistinctionBook Helped;
	Kill(Helped, 0, 1, { 4 }, 3);
	Kill(Helped, 0, 2, { 4 }, 3);
	TestEqual(TEXT("assist on a player killed by a bot"), Who(FRixeDistinctionRule::Pick(Helped, Everyone(), false), EKind::Support), FString(TEXT("Bleu-1 6")));

	// Leaving and coming back keeps the number, so it does not open a new allowance; the series is over.
	FRixeDistinctionBook Back;
	Kill(Back, 1, 4, {}, 5);
	Kill(Back, 1, 5);
	Back.EndSeries(1);
	Kill(Back, 1, 4, {}, 5);
	TestEqual(TEXT("the allowance is spent"), Back.Players[1].Kills, 6);
	TestTrue(TEXT("leaving ends the series"), Back.Players[1].Series == 0 && Back.Players[1].BestSeries == 6);

	// The same private seat is the same person, whether the connection was lost or the match was left from the menu.
	FRixeMatchKeys Keys;
	const FString SeatA = TEXT("000000000000000a"), SeatB = TEXT("000000000000000b");
	const int32 A = Keys.Give(SeatA), B = Keys.Give(SeatB), Host = Keys.Give(FString());
	TestTrue(TEXT("one number each, never 0"), A > 0 && B > 0 && Host > 0 && A != B && A != Host && B != Host);
	TestTrue(TEXT("back in the same seat: same number"), Keys.Give(SeatB) == B && Keys.Give(SeatA) == A);
	const int32 Direct = Keys.Give(FString());
	TestTrue(TEXT("without a seat nobody is taken for someone else"), Direct != Host && Direct != A && Direct != B);

	FRixeDistinctionBook Odd;
	Odd.CountKill(1, 0, 1, TArray<int32>{ 1 });
	Odd.CountKill(1, -1, 4, TArray<int32>{ 1, 4, 2 });
	Odd.EndSeries(9);
	TestTrue(TEXT("oneself, an unknown team and an unknown player are harmless"), Odd.Players[1].Kills == 1 && Odd.Players[1].Assists == 0
		&& !Odd.Players.Contains(4) && Odd.Players[2].Assists == 1 && Odd.Teams[0].Kills == 0 && !Odd.Players.Contains(9));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeDistinctionsLinesTest, "RIXE.Distinctions.Lines",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeDistinctionsLinesTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("the only winner of a Gun Game has the title"), FRixeDistinctionRule::HasGunGameTitle({ TEXT("A") }, TEXT("A"))
		&& !FRixeDistinctionRule::HasGunGameTitle({ TEXT("A") }, TEXT("B")));
	TestTrue(TEXT("a draw gives nobody the title"), !FRixeDistinctionRule::HasGunGameTitle({ TEXT("A"), TEXT("B") }, TEXT("A"))
		&& !FRixeDistinctionRule::HasGunGameTitle({}, TEXT("A")));
	TestTrue(TEXT("no title without a distinction"), FRixeDistinctionRule::Lines({}).IsEmpty());
	TestEqual(TEXT("and no room taken"), FRixeDistinctionRule::EndHeight(0), 0.f);
	TArray<FRixeDistinction> Given;
	const auto Add = [&Given](ERixeDistinction Kind, const TCHAR* Player, int32 Team, int32 Value, int32 Total)
	{
		FRixeDistinction& D = Given.AddDefaulted_GetRef();
		D.Kind = Kind; D.Player = Player; D.Team = Team; D.Value = Value; D.Total = Total;
	};
	Add(ERixeDistinction::Support, TEXT("A"), -1, 5, 0);
	Add(ERixeDistinction::CoolHead, TEXT("B"), -1, 6, 0);
	Add(ERixeDistinction::Attack, TEXT("C"), -1, 7, 0);
	Add(ERixeDistinction::Varied, TEXT("D"), -1, 4, 0);
	Add(ERixeDistinction::TeamSpirit, TEXT(""), 1, 6, 11);
	const TArray<FString> Lines = FRixeDistinctionRule::Lines(Given);
	if (TestEqual(TEXT("title, one line each, reminder"), Lines.Num(), 7))
	{
		TestEqual(TEXT("title"), Lines[0], FString(TEXT("DISTINCTIONS")));
		TestEqual(TEXT("support, with its reason"), Lines[1], FString(TEXT("MEILLEUR SOUTIEN : A, 5 assistances retenues")));
		TestEqual(TEXT("series"), Lines[2], FString(TEXT("SANG-FROID : B, 6 éliminations retenues sans mourir")));
		TestEqual(TEXT("attack"), Lines[3], FString(TEXT("MEILLEURE ATTAQUE : C, 7 éliminations retenues")));
		TestEqual(TEXT("different opponents"), Lines[4], FString(TEXT("ADVERSAIRES VARIÉS : D, 4 adversaires différents éliminés")));
		TestEqual(TEXT("the team is named in words, not only by a colour"), Lines[5], FString(TEXT("ESPRIT D'ÉQUIPE : équipe bleue, 6 éliminations faites à plusieurs sur 11 retenues")));
		TestTrue(TEXT("computed by the host, no bonus"), Lines[6].Contains(TEXT("hôte")) && Lines[6].Contains(TEXT("sans bonus")));
	}
	TestTrue(TEXT("a new name on the end screen"), FRixeDistinctionRule::Rename(Given, TEXT("B"), TEXT("Zoe")) && Given[1].Player == TEXT("Zoe")
		&& Given[0].Player == TEXT("A") && Given[4].Player.IsEmpty());
	TestTrue(TEXT("of someone without a distinction"), !FRixeDistinctionRule::Rename(Given, TEXT("E"), TEXT("Max")) && !FRixeDistinctionRule::Rename(Given, TEXT(""), TEXT("Max")));
	// The rules are published before the end, with the values the code uses.
	const FString Team = FString::Join(FRixeDistinctionRule::CriteriaLines(false), TEXT(" ")), Gun = FString::Join(FRixeDistinctionRule::CriteriaLines(true), TEXT(" "));
	TestTrue(TEXT("team criteria"), Team.Contains(TEXT("5 éliminations et 3 assistances")) && Team.Contains(TEXT("6 éliminations, 4 assistances"))
		&& Team.Contains(TEXT("robots exclus")) && Team.Contains(TEXT("10 éliminations, dont 3")));
	TestTrue(TEXT("Gun Game criteria"), Gun.Contains(TEXT("5 éliminations")) && Gun.Contains(TEXT("3 adversaires différents")) && !Gun.Contains(TEXT("assistance")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeDistinctionsReplicationTest, "RIXE.Distinctions.Replication",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeDistinctionsReplicationTest::RunTest(const FString& Parameters)
{
	const FProperty* Given = ARixeGameState::StaticClass()->FindPropertyByName(TEXT("Distinctions"));
	TestTrue(TEXT("every PC receives the distinctions"), Given && Given->HasAnyPropertyFlags(CPF_Net));
	TArray<FLifetimeProperty> Sent;
	GetDefault<ARixeGameState>()->GetLifetimeReplicatedProps(Sent);
	TestTrue(TEXT("and they are registered"), Given && Sent.ContainsByPredicate([Given](const FLifetimeProperty& P) { return P.RepIndex == Given->RepIndex; }));
	TestNull(TEXT("a player's number stays on the server"), ARixePlayerState::StaticClass()->FindPropertyByName(TEXT("RixeMatchKey")));

	TestEqual(TEXT("no number before the match gives one"), GetDefault<ARixePlayerState>()->RixeMatchKey, 0);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
