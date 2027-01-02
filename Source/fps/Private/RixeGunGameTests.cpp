// Automation tests of the Gun Game rules (no world, no network).
// Run: UnrealEditor-Cmd fps.uproject -ExecCmds="Automation RunTests RIXE.GunGame; Quit" -nullrhi -unattended
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "RixeGunGame.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace RixeGunGameTest
{
	using EDeath = ERixeGunGameDeath;

	/** Three steps (A, B, C) and the given players. */
	static FRixeGunGameMatch Make(std::initializer_list<const TCHAR*> Players)
	{
		FRixeGunGameMatch Match;
		Match.Start({ TEXT("A"), TEXT("B"), TEXT("C") });
		for (const TCHAR* Player : Players)
		{
			Match.Join(Player);
		}
		return Match;
	}

	/** Kills with the killer's current weapon, each in its own tick. */
	static void Climb(FRixeGunGameMatch& Match, const FString& Killer, const FString& Victim, int32 Kills, uint64 FirstTick)
	{
		for (int32 i = 0; i < Kills; ++i)
		{
			Match.ReportDeath(Victim, Killer, EDeath::Weapon, Match.CurrentWeapon(Killer), FirstTick + i);
		}
	}

	static int32 Step(const FRixeGunGameMatch& Match, const FString& Player)
	{
		const FRixeGunGamePlayer* Found = Match.Find(Player);
		return Found ? Found->Step : -1;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeGunGameSequenceTest, "RIXE.GunGame.Sequence",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeGunGameSequenceTest::RunTest(const FString& Parameters)
{
	// The starting ladder approved on 15 Dec 2026. Update this test when the owner approves another one.
	const TArray<FName> Approved = { TEXT("AR"), TEXT("SMG"), TEXT("Shotgun"), TEXT("LMG"), TEXT("DMR"), TEXT("Sniper"), TEXT("Revolver"), TEXT("Pistol") };
	const TArray<FName>& Configured = GetDefault<URixeGunGameSettings>()->WeaponSequence;
	TestTrue(TEXT("DefaultGame.ini holds the approved ladder"), Configured == Approved);

	FString Weapons;
	if (TestTrue(TEXT("weapons_meta.json loads"), FFileHelper::LoadFileToString(Weapons, *(FPaths::ProjectDir() / TEXT("Tools/weapons_meta.json")))))
	{
		for (const FName Weapon : Configured)
		{
			TestTrue(FString::Printf(TEXT("%s is a known weapon"), *Weapon.ToString()), Weapons.Contains(FString::Printf(TEXT("\"%s\": {"), *Weapon.ToString()), ESearchCase::CaseSensitive));
		}
	}

	FRixeGunGameMatch Match;
	AddExpectedError(TEXT("Gun Game not started"), EAutomationExpectedErrorFlags::Contains, 2);
	TestFalse(TEXT("empty ladder refused"), Match.Start({}));
	TestFalse(TEXT("unnamed step refused"), Match.Start({ TEXT("A"), NAME_None }));
	TestFalse(TEXT("no match after a refusal"), Match.IsRunning());
	TestTrue(TEXT("any length is accepted"), Match.Start({ TEXT("A") }));
	TestEqual(TEXT("one step"), Match.NumSteps(), 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeGunGameProgressTest, "RIXE.GunGame.Progress",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeGunGameProgressTest::RunTest(const FString& Parameters)
{
	using namespace RixeGunGameTest;
	FRixeGunGameMatch Match = Make({ TEXT("amy"), TEXT("bob") });
	TestTrue(TEXT("same first weapon"), Match.CurrentWeapon(TEXT("amy")) == TEXT("A") && Match.CurrentWeapon(TEXT("bob")) == TEXT("A"));
	TestTrue(TEXT("next weapon"), Match.NextWeapon(TEXT("amy")) == TEXT("B"));

	// Two kills of one shot: the second one is not made with the new weapon.
	TestTrue(TEXT("kill counts"), Match.ReportDeath(TEXT("bob"), TEXT("amy"), EDeath::Weapon, TEXT("A"), 1));
	TestTrue(TEXT("late kill counts"), Match.ReportDeath(TEXT("bob"), TEXT("amy"), EDeath::Weapon, TEXT("A"), 1));
	TestEqual(TEXT("one step only"), Step(Match, TEXT("amy")), 1);
	TestEqual(TEXT("both are eliminations"), Match.Find(TEXT("amy"))->Eliminations, 2);
	TestEqual(TEXT("a victim keeps their step"), Step(Match, TEXT("bob")), 0);

	// Melee: nothing for the killer's ladder, one step down for the victim.
	Match.ReportDeath(TEXT("amy"), TEXT("bob"), EDeath::Melee, NAME_None, 2);
	TestEqual(TEXT("melee victim down"), Step(Match, TEXT("amy")), 0);
	TestEqual(TEXT("melee killer stays"), Step(Match, TEXT("bob")), 0);
	TestEqual(TEXT("melee is an elimination"), Match.Find(TEXT("bob"))->Eliminations, 1);

	// Suicide and fall: down one step, never under the first, nobody credited.
	Climb(Match, TEXT("amy"), TEXT("bob"), 2, 3);
	TestEqual(TEXT("last step"), Step(Match, TEXT("amy")), 2);
	TestTrue(TEXT("nothing after the last weapon"), Match.NextWeapon(TEXT("amy")).IsNone());
	Match.ReportDeath(TEXT("amy"), TEXT("bob"), EDeath::Suicide, NAME_None, 5);
	TestEqual(TEXT("suicide: one down"), Step(Match, TEXT("amy")), 1);
	TestEqual(TEXT("suicide: no credit"), Match.Find(TEXT("bob"))->Eliminations, 1);
	Match.ReportDeath(TEXT("amy"), TEXT("amy"), EDeath::Weapon, TEXT("B"), 6);
	TestEqual(TEXT("own weapon is a suicide"), Step(Match, TEXT("amy")), 0);
	Match.ReportDeath(TEXT("amy"), FString(), EDeath::Suicide, NAME_None, 7);
	TestEqual(TEXT("never under the first step"), Step(Match, TEXT("amy")), 0);

	TestFalse(TEXT("unknown victim"), Match.ReportDeath(TEXT("eve"), TEXT("amy"), EDeath::Weapon, TEXT("A"), 8));
	TestFalse(TEXT("unknown killer"), Match.ReportDeath(TEXT("bob"), TEXT("eve"), EDeath::Weapon, TEXT("A"), 8));
	TestTrue(TEXT("still running"), Match.IsRunning());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeGunGamePracticeBotsTest, "RIXE.GunGame.PracticeBots",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeGunGamePracticeBotsTest::RunTest(const FString& Parameters)
{
	const FString Player(TEXT("solo")), Rival(TEXT("rival"));
	const TArray<FName> Ladder = GetDefault<URixeGunGameSettings>()->WeaponSequence;
	if (!TestTrue(TEXT("at least two steps"), Ladder.Num() >= 2)) return false;
	FRixeGunGameMatch Match;
	TestTrue(TEXT("public match starts"), Match.Start(Ladder));
	Match.Join(Player);
	TestFalse(TEXT("bot does not count publicly"), Match.ReportBotElimination(Player, Ladder[0], 1));
	TestEqual(TEXT("public step stays first"), Match.Find(Player)->Step, 0);
	TestEqual(TEXT("public bot kill never counts for tie"), Match.Find(Player)->Eliminations, 0);

	TestTrue(TEXT("local private starts"), Match.Start(Ladder, true));
	Match.Join(Player);
	TestFalse(TEXT("unknown player cannot score"), Match.ReportBotElimination(Rival, Ladder[0], 1));
	TestFalse(TEXT("unknown damage cannot score"), Match.ReportBotElimination(Player, NAME_None, 2));
	TestTrue(TEXT("known old weapon elimination counts without advance"), Match.ReportBotElimination(Player, Ladder.Last(), 3));
	TestEqual(TEXT("wrong weapon leaves step unchanged"), Match.Find(Player)->Step, 0);
	Match.Leave(Player);
	TestFalse(TEXT("disconnected player cannot score"), Match.ReportBotElimination(Player, Ladder[0], 4));
	Match.Join(Player);
	for (int32 i = 0; i < Ladder.Num(); ++i)
	{
		TestEqual(TEXT("correct ladder weapon"), Match.CurrentWeapon(Player), Ladder[i]);
		TestTrue(TEXT("valid bot elimination"), Match.ReportBotElimination(Player, Ladder[i], 10 + i));
	}
	TestTrue(TEXT("solo can win on the final step"), Match.IsOver() && Match.GetWinners() == TArray<FString>{Player});
	TestEqual(TEXT("no fake bot row"), Match.GetStandings().Num(), 1);
	TestFalse(TEXT("nothing after final tick"), Match.ReportBotElimination(Player, Ladder.Last(), 30));

	TestTrue(TEXT("next public match resets eligibility"), Match.Start(Ladder));
	Match.Join(Player);
	TestFalse(TEXT("private setting does not leak to public"), Match.ReportBotElimination(Player, Ladder[0], 31));
	return true;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeGunGameVictoryTest, "RIXE.GunGame.Victory",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeGunGameVictoryTest::RunTest(const FString& Parameters)
{
	using namespace RixeGunGameTest;
	{
		FRixeGunGameMatch Match = Make({ TEXT("amy"), TEXT("bob") });
		Climb(Match, TEXT("amy"), TEXT("bob"), 2, 1);
		Match.ReportDeath(TEXT("bob"), TEXT("amy"), EDeath::Weapon, TEXT("B"), 9);
		TestFalse(TEXT("the previous weapon does not win"), Match.IsOver());
		Match.ReportDeath(TEXT("bob"), TEXT("amy"), EDeath::Melee, NAME_None, 9);
		TestFalse(TEXT("melee does not win"), Match.IsOver());
		Match.ReportDeath(TEXT("bob"), TEXT("amy"), EDeath::Weapon, TEXT("C"), 10);
		TestTrue(TEXT("over"), Match.IsOver());
		TestFalse(TEXT("not final in the same tick"), Match.IsResultFinal(10));
		TestTrue(TEXT("final in the next tick"), Match.IsResultFinal(11));
		TestFalse(TEXT("nothing counts after the end"), Match.ReportDeath(TEXT("amy"), TEXT("bob"), EDeath::Weapon, TEXT("A"), 11));
		Match.TimeUp();
		TestTrue(TEXT("amy wins"), Match.GetWinners() == TArray<FString>{ TEXT("amy") });
	}
	{
		// Both on the last step, killing each other in the same tick.
		FRixeGunGameMatch Match = Make({ TEXT("amy"), TEXT("bob"), TEXT("cat") });
		Climb(Match, TEXT("amy"), TEXT("cat"), 2, 1);
		Climb(Match, TEXT("bob"), TEXT("cat"), 2, 3);
		Match.ReportDeath(TEXT("bob"), TEXT("amy"), EDeath::Weapon, TEXT("C"), 10);
		Match.ReportDeath(TEXT("cat"), TEXT("amy"), EDeath::Weapon, TEXT("C"), 10);
		TestEqual(TEXT("two kills by one player are not a draw"), Match.GetWinners().Num(), 1);
		Match.ReportDeath(TEXT("amy"), TEXT("bob"), EDeath::Weapon, TEXT("C"), 10);
		TestTrue(TEXT("same tick: draw"), Match.GetWinners() == TArray<FString>{ TEXT("amy"), TEXT("bob") });
	}
	{
		FRixeGunGameMatch Match = Make({ TEXT("amy"), TEXT("bob"), TEXT("cat") });
		Climb(Match, TEXT("amy"), TEXT("cat"), 2, 1);
		Climb(Match, TEXT("bob"), TEXT("cat"), 2, 3);
		Match.ReportDeath(TEXT("bob"), TEXT("amy"), EDeath::Weapon, TEXT("C"), 10);
		TestFalse(TEXT("next tick is too late"), Match.ReportDeath(TEXT("amy"), TEXT("bob"), EDeath::Weapon, TEXT("C"), 11));
		TestTrue(TEXT("first one wins"), Match.GetWinners() == TArray<FString>{ TEXT("amy") });
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeGunGameTimeUpTest, "RIXE.GunGame.TimeUp",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeGunGameTimeUpTest::RunTest(const FString& Parameters)
{
	using namespace RixeGunGameTest;
	{
		// cat has more eliminations, amy is higher.
		FRixeGunGameMatch Match = Make({ TEXT("amy"), TEXT("bob"), TEXT("cat") });
		Climb(Match, TEXT("amy"), TEXT("bob"), 2, 1);
		Climb(Match, TEXT("cat"), TEXT("bob"), 1, 3);
		for (uint64 Tick = 4; Tick < 8; ++Tick)
		{
			Match.ReportDeath(TEXT("bob"), TEXT("cat"), EDeath::Melee, NAME_None, Tick);
		}
		Match.TimeUp();
		TestTrue(TEXT("highest step wins"), Match.GetWinners() == TArray<FString>{ TEXT("amy") });
		TestTrue(TEXT("final at once"), Match.IsResultFinal(8));
		TestFalse(TEXT("nothing counts after the time"), Match.ReportDeath(TEXT("bob"), TEXT("cat"), EDeath::Weapon, TEXT("B"), 8));
	}
	{
		FRixeGunGameMatch Match = Make({ TEXT("amy"), TEXT("bob"), TEXT("cat") });
		Climb(Match, TEXT("amy"), TEXT("cat"), 1, 1);
		Climb(Match, TEXT("bob"), TEXT("cat"), 1, 2);
		Match.ReportDeath(TEXT("cat"), TEXT("bob"), EDeath::Melee, NAME_None, 3);
		Match.TimeUp();
		TestTrue(TEXT("same step: most eliminations"), Match.GetWinners() == TArray<FString>{ TEXT("bob") });
	}
	{
		FRixeGunGameMatch Match = Make({ TEXT("amy"), TEXT("bob"), TEXT("cat") });
		Climb(Match, TEXT("amy"), TEXT("cat"), 1, 1);
		Climb(Match, TEXT("bob"), TEXT("cat"), 1, 2);
		Match.TimeUp();
		TestTrue(TEXT("still equal: draw"), Match.GetWinners() == TArray<FString>{ TEXT("amy"), TEXT("bob") });
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeGunGameRejoinTest, "RIXE.GunGame.Rejoin",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeGunGameRejoinTest::RunTest(const FString& Parameters)
{
	using namespace RixeGunGameTest;
	FRixeGunGameMatch Match = Make({ TEXT("amy"), TEXT("bob") });
	Climb(Match, TEXT("amy"), TEXT("bob"), 2, 1);
	Match.Leave(TEXT("amy"));
	TestFalse(TEXT("late death cannot award a step against a disconnected victim"),
		Match.ReportDeath(TEXT("amy"), TEXT("bob"), EDeath::Weapon, TEXT("A"), 3));
	TestEqual(TEXT("no step awarded"), Step(Match, TEXT("bob")), 0);
	TestEqual(TEXT("no elimination awarded"), Match.Find(TEXT("bob"))->Eliminations, 0);
	TestFalse(TEXT("late fall cannot demote a disconnected victim"),
		Match.ReportDeath(TEXT("amy"), TEXT(""), EDeath::Suicide, NAME_None, 4));
	Match.Join(TEXT("amy"));
	TestEqual(TEXT("step kept"), Step(Match, TEXT("amy")), 2);
	TestEqual(TEXT("eliminations kept"), Match.Find(TEXT("amy"))->Eliminations, 2);
	TestTrue(TEXT("a real elimination counts again after rejoin"),
		Match.ReportDeath(TEXT("amy"), TEXT("bob"), EDeath::Weapon, TEXT("A"), 5));
	TestEqual(TEXT("step awarded after rejoin"), Step(Match, TEXT("bob")), 1);

	Match.Leave(TEXT("amy"));
	Match.TimeUp();
	TestTrue(TEXT("an absent player does not win on time"), Match.GetWinners() == TArray<FString>{ TEXT("bob") });

	TestTrue(TEXT("new match"), Match.Start({ TEXT("A"), TEXT("B") }));
	Match.Join(TEXT("amy"));
	TestEqual(TEXT("new match: first step"), Step(Match, TEXT("amy")), 0);
	TestTrue(TEXT("new match: no winner"), Match.IsRunning() && Match.GetWinners().IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeGunGameRenameTest, "RIXE.GunGame.Rename",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeGunGameRenameTest::RunTest(const FString& Parameters)
{
	using namespace RixeGunGameTest;
	FRixeGunGameMatch Match = Make({ TEXT("amy"), TEXT("bob") });
	Climb(Match, TEXT("amy"), TEXT("bob"), 1, 1);
	Match.Rename(TEXT("amy"), TEXT("zoe"));
	TestEqual(TEXT("step kept under the new name"), Step(Match, TEXT("zoe")), 1);
	TestNull(TEXT("no ghost under the old name"), Match.Find(TEXT("amy")));
	TestEqual(TEXT("still two players"), Match.GetStandings().Num(), 2);

	Match.Rename(TEXT("zoe"), TEXT("ZOE"));
	TestEqual(TEXT("a change of case keeps the step"), Step(Match, TEXT("ZOE")), 1);
	TestTrue(TEXT("the standings show the new case"), Match.GetStandings()[0].Player.Equals(TEXT("ZOE"), ESearchCase::CaseSensitive));

	// Coming back: first seen as "Player", then under the name they left with.
	Match.Leave(TEXT("ZOE"));
	Match.Join(TEXT("Player"));
	Match.Rename(TEXT("Player"), TEXT("ZOE"));
	TestEqual(TEXT("rejoin under the old name: step back"), Step(Match, TEXT("ZOE")), 1);
	TestTrue(TEXT("rejoin: connected"), Match.Find(TEXT("ZOE"))->bConnected);

	// Someone already on the ladder takes the name of a player who left: own progress only.
	Match.Leave(TEXT("ZOE"));
	Match.Join(TEXT("cat"));
	Climb(Match, TEXT("bob"), TEXT("cat"), 2, 5);
	Match.Rename(TEXT("bob"), TEXT("ZOE"));
	TestEqual(TEXT("own progress kept"), Step(Match, TEXT("ZOE")), 2);

	Climb(Match, TEXT("ZOE"), TEXT("cat"), 1, 9);
	Match.Rename(TEXT("ZOE"), TEXT("bob"));
	TestTrue(TEXT("the winner keeps the win"), Match.GetWinners() == TArray<FString>{ TEXT("bob") });

	const int32 Before = Match.GetStandings().Num();
	Match.Rename(TEXT("nobody"), TEXT("dan"));
	TestEqual(TEXT("an unknown player is not added"), Match.GetStandings().Num(), Before);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeGunGameStandingsTest, "RIXE.GunGame.Standings",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeGunGameStandingsTest::RunTest(const FString& Parameters)
{
	using namespace RixeGunGameTest;
	FRixeGunGameMatch Match = Make({ TEXT("Dee"), TEXT("Cy"), TEXT("Bo"), TEXT("Ana") });
	Climb(Match, TEXT("Bo"), TEXT("Cy"), 1, 1);
	Climb(Match, TEXT("Ana"), TEXT("Cy"), 1, 2);
	Match.ReportDeath(TEXT("Cy"), TEXT("Dee"), EDeath::Melee, NAME_None, 3);	// an elimination, no step
	Match.Leave(TEXT("Cy"));

	TArray<FRixeGunGameStanding> Rows = Match.GetStandings();
	if (!TestEqual(TEXT("one row per player"), Rows.Num(), 4))
	{
		return false;
	}
	TestTrue(TEXT("step, then eliminations, then name"),
		Rows[0].Player == TEXT("Ana") && Rows[1].Player == TEXT("Bo") && Rows[2].Player == TEXT("Dee") && Rows[3].Player == TEXT("Cy"));
	TestEqual(TEXT("steps count from 1"), Rows[0].Step, 2);
	TestTrue(TEXT("weapon of the step"), Rows[0].Weapon == FName(TEXT("B")));
	TestEqual(TEXT("eliminations"), Rows[2].Eliminations, 1);
	TestFalse(TEXT("a player who left stays listed, disconnected"), Rows[3].bConnected);
	TestTrue(TEXT("the others are connected"), Rows[0].bConnected && Rows[1].bConnected && Rows[2].bConnected);

	Climb(Match, TEXT("Bo"), TEXT("Dee"), 2, 10);	// B, then the winning kill with C
	Rows = Match.GetStandings();
	TestTrue(TEXT("match won"), Match.IsOver() && Match.GetWinners().Num() == 1);
	TestTrue(TEXT("the winner comes first"), Rows.Num() == 4 && Rows[0].Player == TEXT("Bo") && Rows[0].Step == 3 && Rows[0].Weapon == FName(TEXT("C")));
	return true;
}

#endif
