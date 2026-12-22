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
}
