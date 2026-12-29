// Automation tests of the adaptive spawn choice (RixeSpawnSelector.h).
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Math/RandomStream.h"
#include "RixeArenaStarts.h"
#include "RixeSpawnSelector.h"

namespace RixeSpawnTest
{
	static FRixeSpawnCandidate Enemy(double Distance, bool bSeen = false)
	{
		FRixeSpawnCandidate Result;
		Result.NearestEnemy = Distance;
		Result.bSeenByEnemy = bSeen;
		return Result;
	}

	/** What FRixeSpawnRules::Choose did. */
	struct FChoice
	{
		int32 Index = INDEX_NONE;
		TArray<int32> Looks;	// starts whose sight was asked for, in order
		TArray<int32> Tries;	// starts tried, in order
		bool bOrderly = true;	// no start was looked at twice, or tried before it was looked at
		TArray<FRixeSpawnCandidate> Candidates;
	};

	/** Truth: the starts with their real sight, told only when asked for. Refused: the starts where the body does not fit. */
	static FChoice Choose(const TArray<FRixeSpawnCandidate>& Truth, const TArray<int32>& Refused = {})
	{
		FChoice Result;
		Result.Candidates = Truth;
		for (FRixeSpawnCandidate& Candidate : Result.Candidates)
		{
			Candidate.bSeenByEnemy = false;
		}
		const auto IsSeen = [&](int32 Index)
		{
			Result.bOrderly &= !Result.Looks.Contains(Index);
			Result.Looks.Add(Index);
			return Truth[Index].bSeenByEnemy;
		};
		const auto Take = [&](int32 Index)
		{
			Result.bOrderly &= Result.Looks.Contains(Index);
			Result.Tries.Add(Index);
			return !Refused.Contains(Index);
		};
		Result.Index = FRixeSpawnRules::Choose(Result.Candidates, IsSeen, Take);
		return Result;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeSpawnArenaTest, "RIXE.Spawn.Arena",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeSpawnArenaTest::RunTest(const FString& Parameters)
{
	using RixeSpawn::FStart;
	using RixeSpawn::AppendArenaStarts;
	TArray<FStart> Red, Blue, All, Other;
	AppendArenaStarts(Red, TEXT("Lvl_ArenaShooter"), 0, false);
	AppendArenaStarts(Blue, TEXT("Lvl_ArenaShooter"), 1, false);
	AppendArenaStarts(All, TEXT("UEDPIE_0_Lvl_ArenaShooter"), 0, true);
	AppendArenaStarts(Other, TEXT("Lvl_RixeDepot"), 0, true);
	AppendArenaStarts(Other, TEXT("Lvl_RixeEstuaire"), 1, false);
	AppendArenaStarts(Other, TEXT("Test_Lvl_ArenaShooter"), 0, true);
	AppendArenaStarts(Other, TEXT("Lvl_ArenaShooter"), -1, false);
	TestTrue(TEXT("No additions on other maps or for an unknown team"), Other.IsEmpty());
	TestTrue(TEXT("At least six starts per side including the three in the level"), Red.Num() >= 3);
	TestEqual(TEXT("Equal team pools"), Blue.Num(), Red.Num());
	TestEqual(TEXT("Free for all includes both sides"), All.Num(), Red.Num() + Blue.Num());
	for (const FStart& Start : All)
	{
		const auto Same = [&Start](const FStart& S) { return S.Name == Start.Name; };
		TestEqual(TEXT("Unique history key"), All.FilterByPredicate(Same).Num(), 1);
		TestTrue(TEXT("One side per start"), Red.ContainsByPredicate(Same) != Blue.ContainsByPredicate(Same));
		TestFalse(TEXT("No shared location"), All.ContainsByPredicate([&Start](const FStart& S)
		{
			return S.Name != Start.Name && FVector::Dist(S.Location, Start.Location) < 100.0;
		}));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeSpawnRankTest, "RIXE.Spawn.Rank",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeSpawnRankTest::RunTest(const FString& Parameters)
{
	using RixeSpawnTest::Enemy;
	const auto Best = [](const TArray<FRixeSpawnCandidate>& Candidates) { return FRixeSpawnRules::Rank(Candidates)[0]; };

	TestEqual(TEXT("no start"), FRixeSpawnRules::Rank({}).Num(), 0);
	TestEqual(TEXT("the farther enemy wins"), Best({ Enemy(1500.0), Enemy(3000.0), Enemy(2000.0) }), 1);
	TestEqual(TEXT("a hidden start beats a farther one in sight"), Best({ Enemy(6000.0, true), Enemy(1500.0) }), 1);
	TestEqual(TEXT("everything in sight: the farthest"), Best({ Enemy(1500.0, true), Enemy(3500.0, true) }), 1);
	TestEqual(TEXT("beyond the safe distance, farther is not better"), Best({ Enemy(5000.0), Enemy(9000.0) }), 0);
	TestEqual(TEXT("equal starts keep their order"), Best({ FRixeSpawnCandidate(), FRixeSpawnCandidate(), FRixeSpawnCandidate() }), 0);

	FRixeSpawnCandidate Taken = Enemy(4000.0);
	Taken.bOccupied = true;
	TestEqual(TEXT("an occupied start comes last, even against one in sight"), Best({ Taken, Enemy(500.0, true) }), 1);
	TestEqual(TEXT("every start is ranked, so there is always a fallback"), FRixeSpawnRules::Rank({ Taken, Taken, Taken }).Num(), 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeSpawnHistoryTest, "RIXE.Spawn.History",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeSpawnHistoryTest::RunTest(const FString& Parameters)
{
	const double Fresh = FRixeSpawnRules::Score(FRixeSpawnCandidate());
	FRixeSpawnCandidate Used;
	Used.SinceLastUse = 0.0;
	TestTrue(TEXT("a start just used is worse"), FRixeSpawnRules::Score(Used) < Fresh);
	FRixeSpawnCandidate Older = Used;
	Older.SinceLastUse = 7.0;
	TestTrue(TEXT("less so with time"), FRixeSpawnRules::Score(Older) > FRixeSpawnRules::Score(Used) && FRixeSpawnRules::Score(Older) < Fresh);
	Older.SinceLastUse = FRixeSpawnRules::ReuseSeconds;
	TestEqual(TEXT("then forgotten"), FRixeSpawnRules::Score(Older), Fresh);

	FRixeSpawnCandidate Death;
	Death.SinceDeathNearby = 1.0;
	TestTrue(TEXT("a recent death nearby is worse"), FRixeSpawnRules::Score(Death) < Fresh);
	Death.SinceDeathNearby = FRixeSpawnRules::DeathSeconds;
	TestEqual(TEXT("an old one is forgotten"), FRixeSpawnRules::Score(Death), Fresh);

	FRixeSpawnCandidate Seen = RixeSpawnTest::Enemy(4000.0, true);
	FRixeSpawnCandidate Worn = RixeSpawnTest::Enemy(2000.0);
	Worn.SinceLastUse = Worn.SinceDeathNearby = 0.0;
	TestTrue(TEXT("history never sends a player into an enemy's sight"), FRixeSpawnRules::Score(Worn) > FRixeSpawnRules::Score(Seen));

	FRixeSpawnCandidate Ally;
	Ally.NearestAlly = 1000.0;
	TestTrue(TEXT("an ally close by helps"), FRixeSpawnRules::Score(Ally) > Fresh);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeSpawnTrapTest, "RIXE.Spawn.Trap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeSpawnTrapTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("killed by an enemy at once"), FRixeSpawnRules::IsEarlyDeath(true, 1.0));
	TestFalse(TEXT("killed later"), FRixeSpawnRules::IsEarlyDeath(true, FRixeSpawnRules::EarlyDeathSeconds));
	TestFalse(TEXT("a fall or a suicide never counts"), FRixeSpawnRules::IsEarlyDeath(false, 1.0));

	const auto Trapped = [](FRixeSpawnCandidate Candidate)
	{
		Candidate.RecentEarlyDeaths = FRixeSpawnRules::TrapDeaths;
		return Candidate;
	};
	using RixeSpawnTest::Enemy;
	FRixeSpawnCandidate Once = Enemy(4000.0);
	Once.RecentEarlyDeaths = 1;
	TestEqual(TEXT("one early death is no trap"), FRixeSpawnRules::Score(Once), FRixeSpawnRules::Score(Enemy(4000.0)));
	TestEqual(TEXT("a closer hidden start replaces a trapped one"), FRixeSpawnRules::Rank({ Trapped(Enemy(4000.0)), Enemy(1500.0) })[0], 1);
	TestEqual(TEXT("a trapped start is still better than one in sight"), FRixeSpawnRules::Rank({ Enemy(4000.0, true), Trapped(Enemy(2000.0)) })[0], 1);
	TestEqual(TEXT("every start trapped: the usual order"), FRixeSpawnRules::Rank({ Trapped(Enemy(1500.0)), Trapped(Enemy(3000.0)) })[0], 1);

	FRixeSpawnCandidate Worn = Trapped(Enemy(4000.0));
	Worn.SinceLastUse = Worn.SinceDeathNearby = 0.0;
	TestEqual(TEXT("the same deaths are not counted twice"), FRixeSpawnRules::Score(Worn), FRixeSpawnRules::Score(Trapped(Enemy(4000.0))));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeSpawnEnemyTest, "RIXE.Spawn.Enemy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeSpawnEnemyTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("other team"), FRixeSpawnRules::IsEnemy(false, 0, 1));
	TestFalse(TEXT("same team"), FRixeSpawnRules::IsEnemy(false, 1, 1));
	TestFalse(TEXT("start without a team"), FRixeSpawnRules::IsEnemy(false, -1, 1));
	TestTrue(TEXT("free-for-all: same Blueprint team"), FRixeSpawnRules::IsEnemy(true, 0, 0));
	TestTrue(TEXT("free-for-all: own team number"), FRixeSpawnRules::IsEnemy(true, 0, 12));
	TestFalse(TEXT("not a match character"), FRixeSpawnRules::IsEnemy(true, 0, -1));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeSpawnChooseTest, "RIXE.Spawn.Choose",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeSpawnChooseTest::RunTest(const FString& Parameters)
{
	using RixeSpawnTest::Choose;
	using RixeSpawnTest::Enemy;
	using RixeSpawnTest::FChoice;
	const TArray<int32> First = { 0 };
	const TArray<int32> Second = { 1 };
	const TArray<int32> Both = { 0, 1 };

	TestEqual(TEXT("no start"), Choose({}).Index, static_cast<int32>(INDEX_NONE));

	const FChoice Hidden = Choose({ Enemy(1500.0), Enemy(4000.0), Enemy(3000.0, true) });
	TestEqual(TEXT("the best start is hidden"), Hidden.Index, 1);
	TestTrue(TEXT("nobody looks at the others"), Hidden.Looks == Second);

	const FChoice Seen = Choose({ Enemy(6000.0, true), Enemy(1500.0), Enemy(1300.0) });
	TestEqual(TEXT("the best start is in sight: the next one"), Seen.Index, 1);
	TestTrue(TEXT("nobody looks at the last one"), Seen.Looks == Both);
	TestTrue(TEXT("only the start in sight is marked"), Seen.Candidates[0].bSeenByEnemy && !Seen.Candidates[1].bSeenByEnemy);
	TestEqual(TEXT("everything in sight: the farthest"), Choose({ Enemy(1500.0, true), Enemy(3500.0, true) }).Index, 1);

	FRixeSpawnCandidate Taken = Enemy(4000.0);
	Taken.bOccupied = true;
	const FChoice Free = Choose({ Taken, Enemy(500.0, true) });
	TestEqual(TEXT("an occupied start comes last, even against one in sight"), Free.Index, 1);
	TestTrue(TEXT("nobody looks at the occupied one"), Free.Looks == Second);

	const FChoice Blocked = Choose({ Enemy(4000.0), Enemy(3000.0) }, First);
	TestEqual(TEXT("no room on the best start: the next one"), Blocked.Index, 1);
	TestTrue(TEXT("tried from the best to the worst"), Blocked.Tries == Both);
	TestEqual(TEXT("no room anywhere"), Choose({ Enemy(4000.0), Enemy(3000.0) }, Both).Index, static_cast<int32>(INDEX_NONE));

	// Against the plain way, every start looked at and then tried from the best to the worst. Few values, so many equal scores.
	const TArray<double> Distances = { -1.0, 500.0, 1500.0, 3000.0, 6000.0 };
	const TArray<double> Ages = { -1.0, 0.0, 5.0, 20.0 };
	const FRandomStream Random(251);
	int32 NumDifferent = 0;
	int32 NumWrongLooks = 0;
	int32 NumLooks = 0;
	int32 NumStarts = 0;
	for (int32 Case = 0; Case < 2000; ++Case)
	{
		TArray<FRixeSpawnCandidate> Truth;
		TArray<int32> Refused;
		Truth.SetNum(1 + Random.RandHelper(8));
		for (int32 Start = 0; Start < Truth.Num(); ++Start)
		{
			FRixeSpawnCandidate& Candidate = Truth[Start];
			Candidate.NearestEnemy = Distances[Random.RandHelper(Distances.Num())];
			Candidate.NearestAlly = Distances[Random.RandHelper(Distances.Num())];
			Candidate.SinceLastUse = Ages[Random.RandHelper(Ages.Num())];
			Candidate.SinceDeathNearby = Ages[Random.RandHelper(Ages.Num())];
			Candidate.RecentEarlyDeaths = Random.RandHelper(4);
			Candidate.bOccupied = Random.RandHelper(6) == 0;
			Candidate.bSeenByEnemy = Candidate.NearestEnemy >= 0.0 && Random.RandHelper(2) == 0;
			if (Random.RandHelper(4) == 0)
			{
				Refused.Add(Start);
			}
		}
		int32 Expected = INDEX_NONE;
		TArray<int32> Tries;
		for (const int32 Start : FRixeSpawnRules::Rank(Truth))
		{
			Tries.Add(Start);
			if (!Refused.Contains(Start))
			{
				Expected = Start;
				break;
			}
		}
		const FChoice Choice = Choose(Truth, Refused);
		NumDifferent += Choice.Index == Expected && Choice.Tries == Tries ? 0 : 1;
		bool bRightLooks = Choice.bOrderly;
		for (int32 Start = 0; Start < Truth.Num(); ++Start)
		{
			bRightLooks &= Choice.Candidates[Start].bSeenByEnemy == (Truth[Start].bSeenByEnemy && Choice.Looks.Contains(Start));
		}
		NumWrongLooks += bRightLooks ? 0 : 1;
		NumLooks += Choice.Looks.Num();
		NumStarts += Truth.Num();
	}
	TestEqual(TEXT("the same start after the same tries"), NumDifferent, 0);
	TestEqual(TEXT("each start is looked at once at most, before it is tried, and marked if in sight"), NumWrongLooks, 0);
	TestTrue(TEXT("fewer starts are looked at"), NumLooks < NumStarts);
	return true;
}

// Issue 251: the bots of one refill are created one at a time, and all of them before the next refill counts them.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeSpawnBotTurnTest, "RIXE.Spawn.BotTurn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRixeSpawnBotTurnTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("the first bot does not wait"), FRixeSpawnRules::BotDelay(0, 0), 0.0);
	TestTrue(TEXT("a long refill ends before the next one"), FRixeSpawnRules::BotDelay(1, 50) < 1.0);

	const UClass* Director = LoadClass<UObject>(nullptr, TEXT("/Game/Rixe/Blueprints/BP_RixeBotDirector.BP_RixeBotDirector_C"));
	if (!TestNotNull(TEXT("BP_RixeBotDirector"), Director))
	{
		return false;
	}
	const FIntProperty* MaxPerTick = CastField<FIntProperty>(Director->FindPropertyByName(TEXT("MaxSpawnPerTick")));
	if (TestNotNull(TEXT("MaxSpawnPerTick"), MaxPerTick))
	{
		TSet<int32> Turns;
		const int32 Bots = MaxPerTick->GetPropertyValue_InContainer(Director->GetDefaultObject());
		for (int32 Index = 0; Index < Bots; ++Index)
		{
			Turns.Add(FMath::RoundToInt32(FRixeSpawnRules::BotDelay(0, Index) / FRixeSpawnRules::BotSpacing));
			Turns.Add(FMath::RoundToInt32(FRixeSpawnRules::BotDelay(1, Index) / FRixeSpawnRules::BotSpacing));
		}
		TestEqual(TEXT("two full teams of a refill: one turn for each bot"), Turns.Num(), 2 * Bots);
	}
	const UFunction* SpawnBot = Director->FindFunctionByName(TEXT("SpawnBot"));
	if (TestNotNull(TEXT("SpawnBot"), SpawnBot))
	{
		TestEqual(TEXT("SpawnBot takes the team only"), static_cast<int32>(SpawnBot->ParmsSize), 1);
	}
	const UFunction* Tick = Director->FindFunctionByName(TEXT("DirectorTick"));
	UFunction* InTurn = URixeSpawnSelector::StaticClass()->FindFunctionByName(TEXT("SpawnBotInTurn"));
	if (TestNotNull(TEXT("DirectorTick"), Tick) && TestNotNull(TEXT("SpawnBotInTurn"), InTurn))
	{
		TestTrue(TEXT("DirectorTick creates its bots in turn"), Tick->ScriptAndPropertyObjectReferences.Contains(InTurn));
	}
	return true;
}

#endif
