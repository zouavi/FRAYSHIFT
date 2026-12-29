// Automation test of the scoreboard rules (no world, no network).
// Run: UnrealEditor-Cmd fps.uproject -ExecCmds="Automation RunTests RIXE.Scoreboard; Quit" -nullrhi -unattended
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "RixeScoreboard.h"
#include "RixeReflect.h"
#include "RixePlayerState.h"
#include "RixeMatchClock.h"
#include "GameFramework/GameModeBase.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeScoreboardLayoutTest, "RIXE.Scoreboard.EndLayout",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeScoreboardLayoutTest::RunTest(const FString& Parameters)
{
	for (float Height : { 900.f, 1080.f, 1200.f, 1440.f })
	{
		for (float PanelHeight : { 102.f, 336.f })
		{
			const float Top = RixeScore::PanelTop(Height, PanelHeight, true);
			TestTrue(TEXT("title clears the end subtitle"), Top - 26.f >= Height * 0.4f);
			TestTrue(TEXT("last row fits"), Top + PanelHeight <= Height - 16.f);
		}
		// Ten rows, how the points are made (22) and the most distinctions a match can give: title, 3 players, 2 equal teams, reminder.
		const float Full = 336.f + 22.f + FRixeDistinctionRule::EndHeight(7);
		TestTrue(TEXT("title still clears the end subtitle"), RixeScore::PanelTop(Height, Full, true) - 26.f >= Height * 0.4f);
		TestTrue(TEXT("the distinctions fit"), RixeScore::PanelTop(Height, Full, true) + Full <= Height - 16.f);
	}
	TestEqual(TEXT("live table stays in place"), RixeScore::PanelTop(1080.f, 102.f, false), 216.f);
	TestEqual(TEXT("short viewport keeps the full table"), RixeScore::PanelTop(600.f, 336.f, true), 248.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeScoreboardCreditTest, "RIXE.Scoreboard.Credit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeScoreboardCreditTest::RunTest(const FString& Parameters)
{
	using EOutcome = FRixeKillCredit::EOutcome;
	// Enemy kill, whatever the recent damage.
	TestTrue(TEXT("red kills blue"), FRixeKillCredit::Decide(1, 0, false, false) == EOutcome::EnemyKill);
	TestTrue(TEXT("blue kills red"), FRixeKillCredit::Decide(0, 1, false, true) == EOutcome::EnemyKill);
	// Team kill: nobody scores, even after enemy damage.
	TestTrue(TEXT("team kill"), FRixeKillCredit::Decide(0, 0, false, false) == EOutcome::TeamKill);
	TestTrue(TEXT("team kill after enemy damage"), FRixeKillCredit::Decide(1, 1, false, true) == EOutcome::TeamKill);
	// Suicide / fall: the last enemy within 5 s gets the kill, else a plain death.
	TestTrue(TEXT("suicide, enemy damage recent"), FRixeKillCredit::Decide(0, 0, true, true) == EOutcome::LastEnemyKill);
	TestTrue(TEXT("suicide, no enemy damage"), FRixeKillCredit::Decide(0, 0, true, false) == EOutcome::DeathOnly);
	TestTrue(TEXT("environment, unknown teams"), FRixeKillCredit::Decide(-1, -1, true, false) == EOutcome::DeathOnly);
	// Attacker of unknown team is not treated as an enemy.
	TestTrue(TEXT("unknown attacker team"), FRixeKillCredit::Decide(0, -1, false, false) == EOutcome::DeathOnly);
	TestTrue(TEXT("unknown attacker team, recent enemy"), FRixeKillCredit::Decide(0, -1, false, true) == EOutcome::LastEnemyKill);
	TestFalse(TEXT("unknown victim team"), FRixeKillCredit::AreEnemies(-1, 0));
	TestEqual(TEXT("credit window"), FRixeKillCredit::LastEnemyWindow, 5.0);
	TestTrue(TEXT("fall just after an enemy hit"), FRixeKillCredit::FallGivesKill(false, 5.0));
	TestFalse(TEXT("fall too long after an enemy hit"), FRixeKillCredit::FallGivesKill(false, 5.1));
	TestFalse(TEXT("fall without any enemy hit"), FRixeKillCredit::FallGivesKill(false, -1.0));
	TestFalse(TEXT("fall in Gun Game"), FRixeKillCredit::FallGivesKill(true, 1.0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeScoreboardQuitTest, "RIXE.Scoreboard.Quit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeScoreboardQuitTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("clean quit: the real delay"), FRixeKillCredit::SecondsBeforeQuit(6.0, 0.1), 6.0);
	TestEqual(TEXT("lost connection: counted up to the silence"), FRixeKillCredit::SecondsBeforeQuit(62.0, 60.0), 2.0);
	TestEqual(TEXT("hit after the silence began"), FRixeKillCredit::SecondsBeforeQuit(10.0, 60.0), 0.0);
	TestTrue(TEXT("leaving right after an enemy hit"), FRixeKillCredit::QuitGivesKill(false, false, false, 0.0));
	TestTrue(TEXT("leaving at the end of the window"), FRixeKillCredit::QuitGivesKill(false, false, false, 5.0));
	TestFalse(TEXT("leaving after the window"), FRixeKillCredit::QuitGivesKill(false, false, false, 5.1));
	TestFalse(TEXT("never hit by an enemy"), FRixeKillCredit::QuitGivesKill(false, false, false, 1000.0));
	TestFalse(TEXT("already dead: the kill is counted"), FRixeKillCredit::QuitGivesKill(true, false, false, 1.0));
	TestFalse(TEXT("match over"), FRixeKillCredit::QuitGivesKill(false, true, false, 1.0));
	TestFalse(TEXT("Gun Game: no credit for an exit"), FRixeKillCredit::QuitGivesKill(false, false, true, 1.0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeDeathRecapTest, "RIXE.Scoreboard.DeathRecap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeDeathRecapTest::RunTest(const FString& Parameters)
{
	auto Hit = [](const TCHAR* Attacker, FName Weapon, float Lost, double Time, float Metres = 0.f, bool bArea = false)
	{
		FRixeRecapHit H;
		H.Attacker = Attacker;
		H.Weapon = Weapon;
		H.Lost = Lost;
		H.LastTime = Time;
		H.Metres = Metres;
		H.bArea = bArea;
		H.Source = ERixeHitSource::Player;
		return H;
	};

	TestEqual(TEXT("health lost: known before"), FRixeDeathRecap::HealthLost(100.0, 66.0, 34.0), 34.0);
	TestEqual(TEXT("health lost: overkill is not counted"), FRixeDeathRecap::HealthLost(10.0, -24.0, 34.0), 10.0);
	TestEqual(TEXT("health lost: refused hit"), FRixeDeathRecap::HealthLost(100.0, 100.0, 34.0), 0.0);
	TestEqual(TEXT("health lost: never more than the hit"), FRixeDeathRecap::HealthLost(100.0, 20.0, 34.0), 34.0);
	TestEqual(TEXT("health lost: unknown before"), FRixeDeathRecap::HealthLost(-1.0, 66.0, 34.0), 34.0);

	TArray<FRixeRecapHit> Rows;
	int32 Dropped = 0;
	FRixeDeathRecap::AddHit(Rows, Dropped, Hit(TEXT("Ana"), TEXT("AR"), 20.f, 10.0, 12.f));
	FRixeDeathRecap::AddHit(Rows, Dropped, Hit(TEXT("Ana"), TEXT("AR"), 20.f, 10.2, 14.f));
	FRixeDeathRecap::AddHit(Rows, Dropped, Hit(TEXT("Bob"), TEXT("Pistol"), 30.f, 11.0));
	FRixeDeathRecap::AddHit(Rows, Dropped, Hit(TEXT("Ana"), TEXT("AR"), 30.f, 12.0, 24.f));
	TestEqual(TEXT("a burst is one row, another player starts a new one"), Rows.Num(), 3);
	TestEqual(TEXT("burst: hits"), static_cast<int32>(Rows[0].Count), 2);
	TestEqual(TEXT("burst: health"), Rows[0].Lost, 40.f);
	TestEqual(TEXT("burst: last distance"), Rows[0].Metres, 14.f);

	const FRixeDeathRecap Recap = FRixeDeathRecap::Make(Rows, Dropped, 12.0, FString());
	const TArray<FString> Lines = Recap.Lines();
	TestEqual(TEXT("title, three rows, shares"), Lines.Num(), 5);
	if (Lines.Num() == 5)
	{
		TestEqual(TEXT("title: the last hit only"), Lines[0], FString(TEXT("Dernier coup : Ana (AR)")));
		TestEqual(TEXT("burst row"), Lines[1], FString(TEXT("-2.0 s   Ana (AR)   -40 PV en 2 impacts   ~14 m")));
		TestEqual(TEXT("unknown distance is left out"), Lines[2], FString(TEXT("-1.0 s   Bob (Pistol)   -30 PV")));
		TestEqual(TEXT("each player's share"), Lines[4], FString(TEXT("PV perdus : Ana 70, Bob 30")));
	}

	UClass* Bullet = LoadClass<AActor>(nullptr, TEXT("/Game/Variant_Shooter/Blueprints/Pickups/Projectiles/BP_ShooterProjectile_Bullet.BP_ShooterProjectile_Bullet_C"));
	const UObject* Projectile = Bullet ? Bullet->GetDefaultObject() : nullptr;
	TestNotNull(TEXT("server projectile records the hit actor"), RixeReflect::Find<FObjectPropertyBase>(Projectile, TEXT("RixeHitActorV")));
	TestNotNull(TEXT("server projectile records the zone"), RixeReflect::Find<FBoolProperty>(Projectile, TEXT("RixeRecapHead")));

	TArray<FRixeRecapHit> Mixed;
	FRixeRecapHit Shot = Hit(TEXT("Ana"), TEXT("AR"), 20.f, 1.0);
	Shot.Zone = ERixeHitZone::Body;
	FRixeDeathRecap::AddHit(Mixed, Dropped, Shot);
	Shot.Zone = ERixeHitZone::Head;
	FRixeDeathRecap::AddHit(Mixed, Dropped, Shot);
	const auto MixedLines = FRixeDeathRecap::Make(Mixed, Dropped, 1.0, FString()).Lines();
	TestTrue(TEXT("same burst, separate zones and final head shot"), Mixed.Num() == 2 && MixedLines.Num() >= 3
		&& MixedLines[0].Contains(TEXT("AR, tête")) && MixedLines[1].Contains(TEXT("AR, corps")) && MixedLines[2].Contains(TEXT("AR, tête")));

	// A fall after enemy damage; an explosion with an unknown weapon.
	TArray<FRixeRecapHit> Fall;
	FRixeDeathRecap::AddHit(Fall, Dropped, Hit(TEXT("Bob"), NAME_None, 60.f, 1.0, 0.f, true));
	FRixeRecapHit World;
	World.Lost = 40.f;
	World.LastTime = 3.0;
	FRixeDeathRecap::AddHit(Fall, Dropped, World);
	const TArray<FString> FallLines = FRixeDeathRecap::Make(Fall, 0, 3.0, TEXT("Bob")).Lines();
	TestTrue(TEXT("a fall is not given to the enemy"), FallLines.Num() > 2 && FallLines[0] == TEXT("Dernier coup : chute ou décor"));
	TestTrue(TEXT("the credited enemy is named apart"), FallLines.Contains(TEXT("Élimination comptée pour Bob")));
	TestTrue(TEXT("explosion and unknown weapon"), FallLines.Contains(TEXT("-2.0 s   Bob (arme inconnue, explosion)   -60 PV")));

	// Many rows: the message stays small and says what it leaves out.
	TArray<FRixeRecapHit> Many;
	int32 ManyDropped = 0;
	for (int32 i = 0; i < 15; ++i)
	{
		FRixeDeathRecap::AddHit(Many, ManyDropped, Hit(i % 2 ? TEXT("Ana") : TEXT("Bob"), TEXT("AR"), 5.f, i));
	}
	TestEqual(TEXT("rows kept"), Many.Num(), FRixeDeathRecap::MaxRows);
	TestEqual(TEXT("rows dropped"), ManyDropped, 3);
	TestTrue(TEXT("older rows announced"), FRixeDeathRecap::Make(Many, ManyDropped, 15.0, FString()).Lines().Contains(TEXT("10 plus anciens non affichés")));
	TestEqual(TEXT("no hit, no text"), FRixeDeathRecap().Lines().Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeScoreboardSortTest, "RIXE.Scoreboard.Sort",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeScoreboardSortTest::RunTest(const FString& Parameters)
{
	auto Make = [](const TCHAR* Name, int32 K, int32 D)
	{
		FRixeScoreRow Row;
		Row.Name = Name;
		Row.Kills = K;
		Row.Deaths = D;
		return Row;
	};
	TArray<FRixeScoreRow> Rows = { Make(TEXT("zed"), 3, 2), Make(TEXT("amy"), 3, 2), Make(TEXT("bob"), 5, 9), Make(TEXT("cat"), 3, 1) };
	FRixeScoreRow::Sort(Rows);
	TestEqual(TEXT("most kills first"), Rows[0].Name, FString(TEXT("bob")));
	TestEqual(TEXT("then fewest deaths"), Rows[1].Name, FString(TEXT("cat")));
	TestEqual(TEXT("then name"), Rows[2].Name, FString(TEXT("amy")));
	TestEqual(TEXT("last"), Rows[3].Name, FString(TEXT("zed")));

	// Gun Game: the step on the ladder decides, whatever the number of kills; a bot (no step) is last.
	Rows[0].Step = 0;
	Rows[1].Step = 2;
	Rows[2].Step = 4;
	Rows[3].Step = 2;
	FRixeScoreRow::Sort(Rows);
	TestEqual(TEXT("highest step first"), Rows[0].Name, FString(TEXT("amy")));
	TestEqual(TEXT("same step: fewest deaths"), Rows[1].Name, FString(TEXT("cat")));
	TestEqual(TEXT("same step, more deaths"), Rows[2].Name, FString(TEXT("zed")));
	TestEqual(TEXT("no step: last"), Rows[3].Name, FString(TEXT("bob")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeScoreboardAssistTest, "RIXE.Scoreboard.Assists",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeScoreboardAssistTest::RunTest(const FString& Parameters)
{
	ARixePlayerState* P[4];
	for (ARixePlayerState*& Player : P)
	{
		Player = NewObject<ARixePlayerState>(GetTransientPackage());
	}
	TArray<FRixeAssistRule::FPart> Parts;
	FRixeAssistRule::Add(Parts, P[0], 15.0, 100.0);
	FRixeAssistRule::Add(Parts, P[0], 15.0, 104.0);
	FRixeAssistRule::Add(Parts, P[1], 70.0, 105.0);
	FRixeAssistRule::Add(Parts, P[2], 0.0, 105.0);
	FRixeAssistRule::Add(Parts, nullptr, 50.0, 105.0);
	TestEqual(TEXT("one entry per player who took health"), Parts.Num(), 2);
	TestTrue(TEXT("the helper gets it, not the killer"), FRixeAssistRule::Pick(Parts, P[1], 105.0) == TArray<ARixePlayerState*>({ P[0] }));
	TestTrue(TEXT("last moment of the window"), FRixeAssistRule::Pick(Parts, P[1], 114.0).Num() == 1);
	TestTrue(TEXT("too long ago"), FRixeAssistRule::Pick(Parts, P[1], 114.1).IsEmpty());
	TestTrue(TEXT("killed alone: no assist"), FRixeAssistRule::Pick({ Parts[1] }, P[1], 105.0).IsEmpty());

	TArray<FRixeAssistRule::FPart> Scratch;
	FRixeAssistRule::Add(Scratch, P[0], 19.0, 10.0);
	FRixeAssistRule::Add(Scratch, P[1], 81.0, 10.0);
	TestTrue(TEXT("a scratch is not an assist"), FRixeAssistRule::Pick(Scratch, P[1], 10.0).IsEmpty());

	TArray<FRixeAssistRule::FPart> Crowd;
	FRixeAssistRule::Add(Crowd, P[0], 22.0, 10.0);
	FRixeAssistRule::Add(Crowd, P[1], 26.0, 10.0);
	FRixeAssistRule::Add(Crowd, P[2], 24.0, 10.0);
	FRixeAssistRule::Add(Crowd, P[3], 28.0, 10.0);
	TestTrue(TEXT("at most two, the biggest"), FRixeAssistRule::Pick(Crowd, P[3], 10.0) == TArray<ARixePlayerState*>({ P[1], P[2] }));

	TestEqual(TEXT("points"), FRixeContribution::Points(3, 2, false), 420);
	TestEqual(TEXT("points of a winner"), FRixeContribution::Points(3, 2, true), 570);
	TArray<FRixeScoreRow> Rows;
	Rows.SetNum(2);
	Rows[0].Name = TEXT("two kills");
	Rows[0].Kills = 2;
	Rows[0].Points = FRixeContribution::Points(2, 0, false);
	Rows[1].Name = TEXT("one kill, two assists");
	Rows[1].Kills = 1;
	Rows[1].Assists = 2;
	Rows[1].Points = FRixeContribution::Points(1, 2, false);
	FRixeScoreRow::Sort(Rows);
	TestEqual(TEXT("points decide before kills"), Rows[0].Assists, 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeScoreboardReplicationTest, "RIXE.Scoreboard.Replication",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeScoreboardReplicationTest::RunTest(const FString& Parameters)
{
	// The counters must be replicated to every client, or remote players would read 0.
	for (const TCHAR* Name : { TEXT("RixeKills"), TEXT("RixeDeaths"), TEXT("RixeAssists"), TEXT("RixeTeamKills"), TEXT("RixeTeam") })
	{
		const FProperty* Prop = ARixePlayerState::StaticClass()->FindPropertyByName(Name);
		if (TestNotNull(Name, Prop))
		{
			TestTrue(FString::Printf(TEXT("%s replicated"), Name), Prop->HasAnyPropertyFlags(CPF_Net));
		}
	}
	// The overlay's game state must be the C++ parent of BP_RixeGameState.
	const UClass* GameStateBP = LoadClass<AGameStateBase>(nullptr, TEXT("/Game/Rixe/Blueprints/BP_RixeGameState.BP_RixeGameState_C"));
	if (TestNotNull(TEXT("BP_RixeGameState loads"), GameStateBP))
	{
		TestTrue(TEXT("BP_RixeGameState is an ARixeGameState"), GameStateBP->IsChildOf(ARixeGameState::StaticClass()));
		TestNotNull(TEXT("RedScore is an int"), FindFProperty<FIntProperty>(GameStateBP, TEXT("RedScore")));
		TestNotNull(TEXT("BlueScore is an int"), FindFProperty<FIntProperty>(GameStateBP, TEXT("BlueScore")));
	}
	// The game mode must spawn ARixePlayerState.
	const UClass* ModeBP = LoadClass<AGameModeBase>(nullptr, TEXT("/Game/Variant_Shooter/Blueprints/BP_ShooterGameMode.BP_ShooterGameMode_C"));
	if (TestNotNull(TEXT("BP_ShooterGameMode loads"), ModeBP))
	{
		const AGameModeBase* CDO = ModeBP->GetDefaultObject<AGameModeBase>();
		TestTrue(TEXT("player state class is ARixePlayerState"), CDO->PlayerStateClass && CDO->PlayerStateClass->IsChildOf(ARixePlayerState::StaticClass()));
	}
	return true;
}

#endif
