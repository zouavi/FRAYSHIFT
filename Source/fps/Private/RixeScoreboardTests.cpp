// Automation test of the scoreboard rules (no world, no network).
// Run: UnrealEditor-Cmd fps.uproject -ExecCmds="Automation RunTests RIXE.Scoreboard; Quit" -nullrhi -unattended
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "RixeScoreboard.h"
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeScoreboardReplicationTest, "RIXE.Scoreboard.Replication",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeScoreboardReplicationTest::RunTest(const FString& Parameters)
{
	// The counters must be replicated to every client, or remote players would read 0.
	for (const TCHAR* Name : { TEXT("RixeKills"), TEXT("RixeDeaths"), TEXT("RixeTeamKills"), TEXT("RixeTeam") })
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
