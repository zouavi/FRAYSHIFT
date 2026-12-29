// Automation test of the player limit of a match (RixeGameSession.h).
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "RixeGameSession.h"
#include "RixeGunGame.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/PlayerState.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeGameSessionPlayerLimitTest, "RIXE.GunGame.PlayerLimit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeGameSessionPlayerLimitTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	const auto LimitFor = [World](const TCHAR* Options)
	{
		ARixeGameSession* Session = World->SpawnActor<ARixeGameSession>();
		Session->InitOptions(Options);
		return Session->MaxPlayers;
	};
	const int32 Server = GetDefault<ARixeGameSession>()->MaxPlayers;
	TestEqual(TEXT("eight players in a Gun Game"), GetDefault<URixeGunGameSettings>()->MaxPlayers, 8);
	TestTrue(TEXT("team deathmatch takes more"), Server > 8);
	TestEqual(TEXT("team deathmatch keeps the server's limit"), LimitFor(TEXT("?listen?Name=Ana")), Server);
	TestEqual(TEXT("Gun Game"), LimitFor(TEXT("?GunGame?listen?Name=Ana")), 8);
	TestEqual(TEXT("Gun Game refused by its option"), LimitFor(TEXT("?GunGame=0?listen")), Server);
	TestEqual(TEXT("a smaller limit stays"), LimitFor(TEXT("?GunGame?MaxPlayers=4")), 4);
	TestEqual(TEXT("the option cannot raise it"), LimitFor(TEXT("?GunGame?MaxPlayers=20")), 8);
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeInitialSpawnTest, "RIXE.Spawn.InitialFailure",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeInitialSpawnTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	auto* Mode = World->SpawnActor<AGameModeBase>();
	auto* PC = World->SpawnActor<APlayerController>();
	PC->SetPlayerState(World->SpawnActor<APlayerState>());
	PC->StartSpot = World->SpawnActor<APlayerStart>();
	PC->ChangeState(NAME_Spectating);
	ARixeGameSession::RetryInitialSpawn(Mode, PC, 1);
	TestNull(TEXT("no intervention while spectating"), PC->GetPawn());
	PC->FailedToSpawnPawn();
	PC->PlayerState->SetIsOnlyASpectator(true);
	ARixeGameSession::RetryInitialSpawn(Mode, PC, 1);
	TestNull(TEXT("spectator-only login stays out"), PC->GetPawn());
	PC->PlayerState->SetIsOnlyASpectator(false);
	ARixeGameSession::RetryInitialSpawn(Mode, PC, 1);
	APawn* Pawn = PC->GetPawn();
	TestNotNull(TEXT("failed initial spawn recovers once the start is free"), Pawn);
	ARixeGameSession::RetryInitialSpawn(Mode, PC, 1);
	TestTrue(TEXT("existing pawn preserved"), Pawn == PC->GetPawn());
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

#endif
