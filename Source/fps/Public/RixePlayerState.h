// RIXE player state: scoreboard counters, team and cleaned player names.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerState.h"
#include "RixeDeathRecap.h"
#include "RixePing.h"
#include "RixePlayerState.generated.h"

/**
 * Replicates the scoreboard and team of each player. The server also cleans and rate-limits player names.
 * No online account identity is carried (decision of 6 December 2026: no third-party online service).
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

	/** Enemy eliminations this player helped with (team matches only, FRixeAssistRule). */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "RIXE|Score")
	int32 RixeAssists = 0;

	/** Teammates eliminated (friendly-fire modes only). */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "RIXE|Score")
	int32 RixeTeamKills = 0;

	/** Last known team of this player's pawn: 0 red, 1 blue, -1 unknown (kept while the player is dead). */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "RIXE|Score")
	int32 RixeTeam = -1;

	/** Server-written hint for this player's own game: the host let them use /kick (URixeModerationSubsystem). */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "RIXE|Moderation")
	bool bRixeModerator = false;

	/** Server only, never replicated or logged: the private code seat of this player's connection (URixeRejoinSubsystem). */
	FString RixeSeat;

	/** Server only: this player's number in the running match (FRixeMatchKeys). 0 = none yet. */
	int32 RixeMatchKey = 0;

	/** A moderator's /kick; the server checks the right itself. */
	UFUNCTION(Server, Reliable, WithValidation)
	void ServerRixeModeratorKick(const FString& TargetName);

	/** To the player who died, and only to them (URixeScoreTracker). */
	UFUNCTION(Client, Reliable)
	void ClientRixeDeathRecap(const FRixeDeathRecap& Recap);

	/** A contextual ping: the kind only. The server finds the place itself, and limits how many are sent (RixePings). */
	UFUNCTION(Server, Reliable, WithValidation)
	void ServerRixePing(ERixePing Kind);

	/** To this player: a ping of their own team. */
	UFUNCTION(Client, Reliable)
	void ClientRixePing(const FRixePing& Ping);

	/** This machine's own player: the recap to show now, or null once respawned, closed or out of time. */
	const FRixeDeathRecap* GetDeathRecap() const;
	void CloseDeathRecap() { DeathRecap.Hits.Reset(); }

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/**
	 * Seamless match restart (same connection, new controller and player state): takes the replaced controller
	 * out of the team count.
	 */
	virtual void CopyProperties(APlayerState* PlayerState) override;

	/** Server: every name (login ?Name= and setname) is cleaned, unique among the players, and rate-limited. */
	virtual void SetPlayerName(const FString& S) override;

	/** No spaces, control or formatting characters, ':' or the chat line marker; at most 20 characters. */
	static FString CleanPlayerName(const FString& In);

	/** Comparison form of a name: lower case, full-width forms and Cyrillic or Greek look-alikes folded to Latin. */
	static FString NameSkeleton(const FString& Name);

private:
	/** Also true for the name of a player who dropped out and can still come back. */
	bool IsNameHeldByOtherPlayer(const FString& Name) const;
	/** Server: times of the recent name changes. */
	TArray<double> RenameTimes;
	int32 RefusedRenames = 0;
	/** Server: at most one /kick request a second from this player. */
	double LastModeratorKickTime = -1.0;
	/** Server: the pings of this player. */
	FRixePingRate PingRate;

	/** Owning player's machine. */
	FRixeDeathRecap DeathRecap;
	double DeathRecapTime = 0.0;
	TWeakObjectPtr<APawn> DeathRecapPawn;
};
