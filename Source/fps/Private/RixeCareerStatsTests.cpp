// Automation test of the career statistics rules (no world, no network).
// Run: UnrealEditor-Cmd fps.uproject -ExecCmds="Automation RunTests RIXE.CareerStats; Quit" -nullrhi -unattended
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "RixeCareerStats.h"
#include "RixeLocalProfileSubsystem.h"
#include "RixeMatchClock.h"
#include "Engine/GameInstance.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "UObject/Package.h"
#include "GameFramework/Character.h"
#include "Engine/Blueprint.h"
#include "UObject/UObjectGlobals.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeCareerStatsRulesTest, "RIXE.CareerStats.Rules",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeCareerStatsRulesTest::RunTest(const FString& Parameters)
{
	using namespace RixeCareerCounters;

	// Result per team.
	TestEqual(TEXT("red wins, red player"), FRixeCareerStatsTracker::ResultCounter(1, 0), FString(Wins));
	TestEqual(TEXT("red wins, blue player"), FRixeCareerStatsTracker::ResultCounter(1, 1), FString(Losses));
	TestEqual(TEXT("blue wins, blue player"), FRixeCareerStatsTracker::ResultCounter(2, 1), FString(Wins));
	TestEqual(TEXT("blue wins, red player"), FRixeCareerStatsTracker::ResultCounter(2, 0), FString(Losses));
	TestEqual(TEXT("draw, any team"), FRixeCareerStatsTracker::ResultCounter(3, 0), FString(Draws));
	TestEqual(TEXT("draw, unknown team"), FRixeCareerStatsTracker::ResultCounter(3, -1), FString(Draws));
	TestTrue(TEXT("running match: no result"), FRixeCareerStatsTracker::ResultCounter(0, 0).IsEmpty());
	TestTrue(TEXT("win/loss needs the team"), FRixeCareerStatsTracker::ResultCounter(1, -1).IsEmpty());

	// A whole match: alive, death, respawn (new pawn), match won.
	{
		FRixeCareerStatsTracker T;
		TArray<FString> Out;
		T.Observe(0, 11, 0, true, 0.0, Out);	// fresh pawn reads 0 health before setup: not a death
		TestEqual(TEXT("fresh pawn at 0 health is not a death"), Out.Num(), 0);
		T.Observe(0, 11, 0, true, 100.0, Out);
		T.Observe(0, 11, 0, true, 40.0, Out);
		TestEqual(TEXT("wounded: nothing"), Out.Num(), 0);
		T.Observe(0, 11, 0, true, 0.0, Out);
		TestEqual(TEXT("death counted once"), Out, TArray<FString>({ FString(Deaths) }));
		Out.Reset();
		T.Observe(0, 11, 0, true, 0.0, Out);	// corpse still there on the next ticks
		T.Observe(0, 0, -1, false, 0.0, Out);	// corpse removed
		TestEqual(TEXT("no second count for the same pawn"), Out.Num(), 0);
		T.Observe(0, 12, 0, true, 100.0, Out);	// respawn
		T.Observe(0, 12, 0, true, 0.0, Out);
		TestEqual(TEXT("second pawn, second death"), Out, TArray<FString>({ FString(Deaths) }));
		Out.Reset();
		T.Observe(1, 0, -1, false, 0.0, Out);	// red wins while the player (red) has no pawn
		TestEqual(TEXT("match counted with the last known team"), Out, TArray<FString>({ FString(MatchesPlayed), FString(Wins) }));
		Out.Reset();
		T.Observe(1, 0, -1, false, 0.0, Out);
		T.Observe(1, 12, 0, true, 0.0, Out);	// frozen end screen: a death after the end is not counted
		TestEqual(TEXT("match counted once, no death after the end"), Out.Num(), 0);
	}

	// Joined after the end: not a played match.
	{
		FRixeCareerStatsTracker T;
		TArray<FString> Out;
		T.Observe(2, 21, 1, true, 100.0, Out);
		TestEqual(TEXT("late joiner counts nothing"), Out.Num(), 0);
	}

	// Left before the end: the match never ends for this player.
	{
		FRixeCareerStatsTracker T;
		TArray<FString> Out;
		T.Observe(0, 31, 1, true, 100.0, Out);
		T.Reset();	// new GameState (disconnect, travel)
		T.Observe(0, 0, -1, false, 0.0, Out);
		TestEqual(TEXT("left early: nothing"), Out.Num(), 0);
	}

	// Pawn without readable health: no death, the match still counts.
	{
		FRixeCareerStatsTracker T;
		TArray<FString> Out;
		T.Observe(0, 41, 1, false, 0.0, Out);
		T.Observe(3, 41, 1, false, 0.0, Out);
		TestEqual(TEXT("draw counted without health"), Out, TArray<FString>({ FString(MatchesPlayed), FString(Draws) }));
	}

	// Gun Game: everyone is "team 0" of their own free-for-all.
	{
		const FString Me = TEXT("Ana");
		struct FCase { TArray<FString> Winners; FString Expected; };
		const FCase Cases[] = {
			{ TArray<FString>({ Me }), FString(Wins) },
			{ TArray<FString>({ FString(TEXT("Bo")) }), FString(Losses) },
			{ TArray<FString>({ Me, FString(TEXT("Bo")) }), FString(Draws) },
			{ TArray<FString>(), FString(Draws) } };
		for (const FCase& Case : Cases)
		{
			FRixeCareerStatsTracker T;
			TArray<FString> Out;
			T.Observe(0, 51, 0, true, 100.0, Out);
			T.Observe(URixeMatchLibrary::FreeForAllResultFor(Case.Winners, Me), 51, 0, true, 100.0, Out);
			TestEqual(TEXT("Gun Game result: ") + Case.Expected, Out, TArray<FString>({ FString(MatchesPlayed), Case.Expected }));
		}
	}
	// Kills.
	{
		FRixeCareerStatsTracker T;
		TArray<FString> Out;
		T.ObserveKills(0, 5, Out);
		TestEqual(TEXT("no player state: nothing"), Out.Num(), 0);
		T.ObserveKills(7, 3, Out);
		TestEqual(TEXT("first sight is the baseline"), Out.Num(), 0);
		T.ObserveKills(7, 3, Out);
		TestEqual(TEXT("unchanged: nothing"), Out.Num(), 0);
		T.ObserveKills(7, 4, Out);
		TestEqual(TEXT("one kill"), Out, TArray<FString>({ FString(Kills) }));
		Out.Reset();
		T.ObserveKills(7, 7, Out);
		TestEqual(TEXT("three kills at once"), Out.Num(), 3);
		Out.Reset();
		T.ObserveKills(7, 2, Out);
		TestEqual(TEXT("decrease credits nothing"), Out.Num(), 0);
		T.ObserveKills(7, 3, Out);
		TestEqual(TEXT("increase after a decrease counts from the lower value"), Out.Num(), 1);
		Out.Reset();
		T.ObserveKills(8, 6, Out);
		TestEqual(TEXT("new player state: new baseline"), Out.Num(), 0);
		T.ObserveKills(8, 7, Out);
		TestEqual(TEXT("kill after restart"), Out.Num(), 1);
	}
	// The death that decides the match.
	{
		const TArray<FString> One({ FString(Deaths) });
		FRixeCareerStatsTracker T;
		TArray<FString> Out;
		T.Observe(0, 61, 0, true, 100.0, Out);
		T.ObserveDeaths(9, 2, true, Out);		// two deaths before this tracker started
		T.Observe(0, 61, 0, true, 0.0, Out);
		TestEqual(TEXT("death seen while the match runs"), Out, One);
		Out.Reset();
		T.ObserveDeaths(9, 3, true, Out);
		T.ObserveDeaths(9, 3, false, Out);
		TestEqual(TEXT("a death seen is not counted again at the end"), Out.Num(), 0);
		T.ObserveDeaths(9, 4, true, Out);
		TestEqual(TEXT("nothing from the scoreboard while the match runs"), Out.Num(), 0);
		T.ObserveDeaths(9, 4, false, Out);
		TestEqual(TEXT("the deciding death is counted"), Out, One);
		Out.Reset();
		T.ObserveDeaths(9, 4, false, Out);
		T.ObserveDeaths(9, 8, false, Out);
		TestEqual(TEXT("once"), Out.Num(), 0);
	}
	{
		FRixeCareerStatsTracker T;
		TArray<FString> Out;
		T.ObserveDeaths(9, 0, false, Out);
		T.ObserveDeaths(9, 1, false, Out);
		TestEqual(TEXT("not for who arrived after the end"), Out.Num(), 0);
	}
	return true;
}

// XP values approved by the owner on 12 December 2026: 10 per elimination, 100 per finished match, 50 more for a win,
// one level every 1000 XP.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeCareerStatsXpTest, "RIXE.CareerStats.Xp",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeCareerStatsXpTest::RunTest(const FString& Parameters)
{
	using namespace RixeCareerCounters;
	TestEqual(TEXT("elimination"), XpFor(Kills), (int64)10);
	TestEqual(TEXT("finished match"), XpFor(MatchesPlayed), (int64)100);
	TestEqual(TEXT("win bonus"), XpFor(Wins), (int64)50);
	TestEqual(TEXT("nothing else"), XpFor(Deaths) + XpFor(Losses) + XpFor(Draws) + XpFor(Xp), (int64)0);
	TestEqual(TEXT("start"), Level(0), (int64)1);
	TestEqual(TEXT("just below"), Level(999), (int64)1);
	TestEqual(TEXT("second level"), Level(1000), (int64)2);
	TestEqual(TEXT("third"), Level(2500), (int64)3);
	TestEqual(TEXT("never below 1"), Level(-5), (int64)1);

	const FString Saved = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("RixeXpTest")));
	IFileManager::Get().DeleteDirectory(*Saved, false, true);
	auto Open = [&Saved]()
	{
		URixeLocalProfileSubsystem* P = NewObject<URixeLocalProfileSubsystem>(NewObject<UGameInstance>(GetTransientPackage()));
		P->SetSavedRootForTests(Saved);
		P->ReloadFromDisk();
		return P;
	};
	URixeLocalProfileSubsystem* Profile = Open();

	// A won match with three eliminations, then a lost one and a draw, as the tracker reports them.
	Record(*Profile, { Kills, Kills, Kills, Deaths, MatchesPlayed, Wins });
	TestEqual(TEXT("won match"), Profile->GetCounter(Xp), (int64)180);
	Record(*Profile, { MatchesPlayed, Losses });
	Record(*Profile, { MatchesPlayed, Draws });
	TestEqual(TEXT("lost and drawn matches"), Profile->GetCounter(Xp), (int64)380);
	TestEqual(TEXT("statistics still counted"), Profile->GetCounter(Kills), (int64)3);

	// A won Gun Game counts under its own names: no XP, and the career numbers do not move.
	Record(*Profile, { ForGunGame(Kills), ForGunGame(Kills), ForGunGame(Deaths), ForGunGame(MatchesPlayed), ForGunGame(Wins) });
	TestEqual(TEXT("Gun Game gives no XP"), Profile->GetCounter(Xp), (int64)380);
	TestEqual(TEXT("Gun Game kills are not career kills"), Profile->GetCounter(Kills), (int64)3);
	TestEqual(TEXT("Gun Game matches are not career matches"), Profile->GetCounter(MatchesPlayed), (int64)3);
	TestEqual(TEXT("Gun Game wins are not career wins"), Profile->GetCounter(Wins), (int64)1);
	TestEqual(TEXT("Gun Game kills"), Profile->GetCounter(ForGunGame(Kills)), (int64)2);
	TestEqual(TEXT("Gun Game wins"), Profile->GetCounter(ForGunGame(Wins)), (int64)1);

	URixeLocalProfileSubsystem* Again = Open();
	TestEqual(TEXT("Gun Game kept after a restart"), Again->GetCounter(ForGunGame(MatchesPlayed)), (int64)1);
	TestEqual(TEXT("kept after a restart"), Again->GetCounter(Xp), (int64)380);

	// Saves run on a worker thread: back-to-back reports all land, and a reset is not undone by one still pending.
	for (int32 i = 0; i < 5; ++i)
	{
		Record(*Again, { Kills });
	}
	TestEqual(TEXT("back-to-back reports"), Again->GetCounter(Xp), (int64)430);
	TestEqual(TEXT("written to disk"), Open()->GetCounter(Kills), (int64)8);
	Record(*Again, { Kills });
	Again->ResetAllData();
	TestEqual(TEXT("reset after a pending save"), Open()->GetCounter(Xp), (int64)0);
	IFileManager::Get().DeleteDirectory(*Saved, false, true);
	return true;
}

// The Blueprint variables the subsystem reads must exist on the real pawn class with the expected types.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeCareerStatsPawnVariablesTest, "RIXE.CareerStats.PawnVariables",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeCareerStatsPawnVariablesTest::RunTest(const FString& Parameters)
{
	UBlueprint* BP = LoadObject<UBlueprint>(nullptr, TEXT("/Game/Variant_Shooter/Blueprints/BP_ShooterCharacter.BP_ShooterCharacter"));
	if (!TestNotNull(TEXT("BP_ShooterCharacter loads"), BP) || !TestNotNull(TEXT("generated class"), BP->GeneratedClass.Get()))
	{
		return false;
	}
	UClass* C = BP->GeneratedClass;
	const FProperty* Hp = C->FindPropertyByName(TEXT("Current HP"));
	TestTrue(TEXT("'Current HP' exists and is numeric"), Hp && CastField<FNumericProperty>(Hp));
	AddInfo(FString::Printf(TEXT("Current HP type: %s"), Hp ? *Hp->GetClass()->GetName() : TEXT("missing")));
	TestNotNull(TEXT("'Team Byte' is a byte"), FindFProperty<FByteProperty>(C, TEXT("Team Byte")));
	return true;
}

#endif
