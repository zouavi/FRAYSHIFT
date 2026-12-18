// RIXE Gun Game server director (issue #262): feeds the server's deaths to the Gun Game rules (FRixeGunGameMatch).
// Ends the match on the winning kill or at time up and publishes the standings. No weapon swap, free-for-all spawns,
// HUD or mode menu yet. Off unless the server map URL has ?GunGame.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RixeGunGame.h"
#include "RixeGunGameDirector.generated.h"

struct FRixeDeathEvent;

/** Pure helpers, unit tested by RIXE.GunGame.Director. */
struct FPS_API FRixeGunGameNames
{
	/** Ladder name of a weapon class or object name: "BP_Rixe_SMG_C" -> "SMG"; None when it is not a RIXE weapon. */
	static FName WeaponFromClassName(const FString& ClassName);

	/** True when the map URL options ask for Gun Game ("?GunGame" or "?GunGame=1"). */
	static bool IsRequested(const FString& Options);

	/** WinningTeam value that ends a Gun Game: one winner -> ARixeGameState::FreeForAllWin, several or none -> 3 (draw). */
	static int32 ResultValue(int32 NumWinners);

	/**
	 * Cause of a player's death, or unset when it must not change any step: a kill by a bot (or by anyone without a
	 * player name) is neither a step for a player nor a suicide. Killer is the killing player's name, empty when none.
	 */
	static TOptional<ERixeGunGameDeath> CauseOf(const FString& Victim, const FString& Killer, bool bKilledByOtherPawn);
};

/**
 * Server only. When the match is a Gun Game, starts FRixeGunGameMatch with the ladder of URixeGunGameSettings,
 * keeps the player list in step (rejoin = same player name, which the server keeps unique) and reports every death
 * of URixeScoreTracker: a kill by another player with a weapon counts as Weapon, a kill by a bot changes nothing, and
 * any other death (fall, own damage) counts as Suicide.
 * The weapon is read from what dealt the hit (the projectile's or weapon's owner chain), so a late projectile of the
 * previous weapon does not move its shooter up.
 * Once the match is over (winning kill, or time up through ARixeGameState::OnTimeUp) and the tick of the winning kill
 * has ended, it ends the match on the game state (WinningTeam, then the usual restart). It keeps the replicated
 * standings and winners of ARixeGameState up to date.
 */
UCLASS()
class FPS_API URixeGunGameDirector : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	bool IsActive() const { return Match.IsRunning() || Match.IsOver(); }
	const FRixeGunGameMatch& GetMatch() const { return Match; }

	/** Called by ARixeGameState when the match time is up: the best step wins, then the most eliminations (spec 52). */
	void HandleTimeUp();

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	void SyncPlayers();
	void HandleDeath(const FRixeDeathEvent& Death);
	static FName WeaponOf(const AActor* DamageCauser);
	void PublishStandings();
	void FinishMatch();

	FRixeGunGameMatch Match;
	TSet<FString> Present;
	FDelegateHandle DeathHandle;
	FTimerHandle SyncTimer;
	bool bFinished = false;
};
