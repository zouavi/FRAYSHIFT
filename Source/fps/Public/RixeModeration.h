// RIXE server moderation: the host of a game, or the operator of a community server, can remove a player and refuse
// their network address until the process stops. Nothing is written to disk and nothing leaves the machine
// (DECISIONS_ZERO_DATA_2026-12-06.md section 2.10: sanctions belong to the server's operator).
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "RixeModeration.generated.h"

class APlayerController;

/**
 * Host chat commands /joueurs, /kick NAME, /ban NAME, /unban, and the same as console commands rixe.players,
 * rixe.kick, rixe.ban, rixe.unban (the only way on a dedicated server). All of them act locally on the server's
 * game mode, so a client that types them gets a refusal and sends nothing.
 */
UCLASS()
class FPS_API URixeModerationSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** Returns true when Msg is a moderation command; OutNote is the text to show. */
	bool HandleChatCommand(const FString& Msg, FString& OutNote);

	/** Removes the named remote player; with bBan their address is also refused until the process stops. */
	FString Kick(const FString& PlayerName, bool bBan);

	/** Forgets every ban. */
	FString Unban();

	/** Names of the connected remote players. */
	FString ListPlayers() const;

	/** Called by ARixeGameSession for every login: removes a banned address on the next frame. */
	void HandlePostLogin(APlayerController* Player);

	/** An empty address (local player) is never banned. */
	void Ban(const FString& Address);
	bool IsBanned(const FString& Address) const;

private:
	TSet<FString> BannedAddresses;
};
