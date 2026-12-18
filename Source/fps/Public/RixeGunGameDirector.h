// RIXE Gun Game server director (issue #262): feeds the server's deaths to the Gun Game rules (FRixeGunGameMatch).
// First step only: no weapon swap, free-for-all spawns, HUD or mode menu yet. Off unless the server map URL has ?GunGame.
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
};

/**
 * Server only. When the match is a Gun Game, starts FRixeGunGameMatch with the ladder of URixeGunGameSettings,
 * keeps the player list in step (rejoin = same player name, which the server keeps unique) and reports every death
 * of URixeScoreTracker: a kill by another player with a weapon counts as Weapon, any other death as Suicide.
 * The weapon is read from what dealt the hit (the projectile's or weapon's owner chain), so a late projectile of the
 * previous weapon does not move its shooter up.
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

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	void SyncPlayers();
	void HandleDeath(const FRixeDeathEvent& Death);
	static FName WeaponOf(const AActor* DamageCauser);

	FRixeGunGameMatch Match;
	TSet<FString> Present;
	FDelegateHandle DeathHandle;
	FTimerHandle SyncTimer;
};
