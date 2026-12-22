// Automation tests of the adaptive spawn choice (RixeSpawnSelector.h).
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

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

#endif
