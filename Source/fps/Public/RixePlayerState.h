// RIXE phase 3 (community safety): player state that carries the EOS product user id.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "RixePlayerState.generated.h"

/**
 * Replicates each player's EOS product user id so other players can report or block a stable identity
 * instead of a display name. The owning client sends its id together with its EOS Connect ID token; the
 * host accepts the id only after EOS verifies the token, and never for an id another player already holds.
 * The id is not secret but must never be shown in the UI; the token is never replicated or logged.
 */
UCLASS()
class FPS_API ARixePlayerState : public APlayerState
{
	GENERATED_BODY()

public:
	/** Scoreboard (server-written by URixeScoreTracker): enemy eliminations credited to this player this match. */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "RIXE|Score")
	int32 RixeKills = 0;

	/** Deaths that count in K/D (a death from a teammate does not). */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "RIXE|Score")
	int32 RixeDeaths = 0;

	/** Teammates eliminated (friendly-fire modes only). */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "RIXE|Score")
	int32 RixeTeamKills = 0;

	/** Last known team of this player's pawn: 0 red, 1 blue, -1 unknown (kept while the player is dead). */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "RIXE|Score")
	int32 RixeTeam = -1;

	/** Server-written hint for this player's own game: the host let them use /kick (URixeModerationSubsystem). */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "RIXE|Moderation")
	bool bRixeModerator = false;

	/** A moderator's /kick; the server checks the right itself. */
	UFUNCTION(Server, Reliable, WithValidation)
	void ServerRixeModeratorKick(const FString& TargetName);

	/** Empty in LAN/direct mode (no EOS login). */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "RIXE|EOS")
	FString RixeProductUserId;

	UFUNCTION(Server, Reliable, WithValidation)
	void ServerSetProductUserId(const FString& Id, const FString& IdToken);

	static bool IsValidProductUserId(const FString& Id);

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/**
	 * Seamless match restart (same connection, new controller and player state): keeps the verified id and takes
	 * the replaced controller out of the team count.
	 */
	virtual void CopyProperties(APlayerState* PlayerState) override;

	/** Server: every name (login ?Name= and setname) is cleaned, unique among the players, and rate-limited. */
	virtual void SetPlayerName(const FString& S) override;

	/** No spaces, control or formatting characters, ':' or the chat line marker; at most 20 characters. */
	static FString CleanPlayerName(const FString& In);

	/** Called on the owning client (by URixeSafetySubsystem's periodic check): sends the local id if it changed. */
	void PushProductUserId(const FString& LocalId, const FString& IdToken);

private:
	bool IsIdHeldByOtherPlayer(const FString& Id) const;
	bool IsNameHeldByOtherPlayer(const FString& Name) const;
	/** Server: times of the recent name changes. */
	TArray<double> RenameTimes;
	int32 RefusedRenames = 0;
	/** Server: at most one /kick request a second from this player. */
	double LastModeratorKickTime = -1.0;

	/** Owning client: last id sent and how many times, so a rejected id is not resent every tick. */
	FString LastSentId;
	int32 SendCount = 0;
	/** Server: a verification is in flight; further requests are ignored until it completes. */
	bool bVerifyPending = false;
	int32 VerifyRequests = 0;
};
