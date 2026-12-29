// RIXE game session, see RixeGameSession.h.
#include "RixeGameSession.h"
#include "RixeGunGameDirector.h"
#include "RixeModeration.h"
#include "RixeLobby.h"
#include "Engine/World.h"
#include "RixePrivateCodeSubsystem.h"
#include "RixeRejoin.h"

#include "Engine/GameInstance.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"

void ARixeGameSession::InitOptions(const FString& Options)
{
	Super::InitOptions(Options);
	if (FRixeGunGameNames::IsRequested(Options))
	{
		MaxPlayers = FMath::Min(MaxPlayers, GetDefault<URixeGunGameSettings>()->MaxPlayers);
	}
}

FString ARixeGameSession::ApproveLogin(const FString& Options)
{
	// Do not consume a seat while the lobby roster is being transferred.
	if (auto* Lobby = GetWorld() ? GetWorld()->GetGameState<ARixeLobbyState>() : nullptr; Lobby && Lobby->bLaunching)
		return TEXT("Lancement en cours");
	// Engine checks first ("Server full."), so a refused player does not use up the code.
	FString Error = Super::ApproveLogin(Options);
	if (!Error.IsEmpty())
	{
		return Error;
	}
	UGameInstance* GI = GetGameInstance();
	URixePrivateCodeSubsystem* Codes = GI ? GI->GetSubsystem<URixePrivateCodeSubsystem>() : nullptr;
	// A player who dropped out of the match keeps their place for a while: it counts as taken for everybody else.
	// The first player is the host, who is always let in.
	const URixeRejoinSubsystem* Rejoin = GI ? GI->GetSubsystem<URixeRejoinSubsystem>() : nullptr;
	AGameModeBase* GameMode = GetWorld()->GetAuthGameMode();
	const int32 Players = GameMode ? GameMode->GetNumPlayers() : 0;
	if (Codes && Rejoin && MaxPlayers > 0 && Players > 0 && GetNetMode() != NM_Standalone
		&& Players + Rejoin->ReservedPlaces(Codes->SeatOf(Options)) >= MaxPlayers)
	{
		return TEXT("Server full.");
	}
	return Codes ? Codes->ApproveConnect(Options) : FString();
}

void ARixeGameSession::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);
	UGameInstance* GI = GetGameInstance();
	if (URixePrivateCodeSubsystem* Codes = GI ? GI->GetSubsystem<URixePrivateCodeSubsystem>() : nullptr)
	{
		Codes->BindSeat(NewPlayer);
		if (URixeRejoinSubsystem* Rejoin = GI->GetSubsystem<URixeRejoinSubsystem>())
		{
			Rejoin->HandlePostLogin(NewPlayer, Codes->SeatOf(NewPlayer));	// before the Blueprint team balancing
		}
	}
	if (URixeModerationSubsystem* Moderation = GI ? GI->GetSubsystem<URixeModerationSubsystem>() : nullptr)
	{
		Moderation->HandlePostLogin(NewPlayer);
	}

	// HandleStartingNewPlayer runs after PostLogin. Check once on the next tick,
	// before a normal death/respawn cycle, and only for a joining remote player.
	AGameModeBase* Mode = GetWorld()->GetAuthGameMode();
	if (IsValid(NewPlayer) && NewPlayer->GetNetConnection() && Mode && !Mode->IsA<ARixeLobbyMode>())
	{
		GetWorldTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(NewPlayer,
			[NewPlayer, Game = TWeakObjectPtr<AGameModeBase>(Mode)] { RetryInitialSpawn(Game.Get(), NewPlayer, 6); }));
	}
}

void ARixeGameSession::RetryInitialSpawn(AGameModeBase* Mode, APlayerController* Player, int32 Remaining)
{
	// FailedToSpawnPawn leaves an admitted player inactive when a bot blocks the start.
	if (!IsValid(Mode) || !IsValid(Player) || Player->GetWorld() != Mode->GetWorld()
		|| Player->GetPawn() || !Player->IsInState(NAME_Inactive)
		|| Mode->MustSpectate(Player) || !Mode->PlayerCanRestart(Player))
	{
		return;
	}
	// Keep the normal game mode, team start and collision rules.
	Mode->RestartPlayer(Player);
	if (!Player->GetPawn() && Remaining > 1)
	{
		FTimerHandle Handle;
		Mode->GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(Player,
			[Player, Game = TWeakObjectPtr<AGameModeBase>(Mode), Remaining]
			{
				RetryInitialSpawn(Game.Get(), Player, Remaining - 1);
			}), 0.5f, false);
	}
}
