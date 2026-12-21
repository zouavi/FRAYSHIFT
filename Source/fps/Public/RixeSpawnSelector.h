// RIXE adaptive spawn choice (spec 3 "Apparition automatique et adaptative", gameplay decisions of 25 Nov 2026, section 4).
// The Blueprints still create the pawn on a random start of its team; in the same frame, before anything is replicated,
// the server moves it to the best start. No second spawn system: timers, teams and pawn creation stay in the Blueprints.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RixeSpawnSelector.generated.h"

class AActor;
class AController;
class APawn;
class APlayerStart;
class UDamageType;
struct FRixeDeathEvent;

/** What the server knows about one start at the moment of a spawn. Distances in cm, times in seconds. */
struct FPS_API FRixeSpawnCandidate
{
	/** Distance to the nearest living enemy, or negative when there is none. */
	double NearestEnemy = -1.0;
	/** An enemy has a clear line to a body standing on this start. */
	bool bSeenByEnemy = false;
	/** Distance to the nearest living ally, or negative when there is none. */
	double NearestAlly = -1.0;
	/** Time since the last spawn on this start, or negative when never used. */
	double SinceLastUse = -1.0;
	/** Time since the last death close to this start, or negative when there was none. */
	double SinceDeathNearby = -1.0;
	/** Somebody stands on it. */
	bool bOccupied = false;
};

/** Pure rules, unit tested by RIXE.Spawn.*. Values are provisional, to be tuned in playtests. */
struct FPS_API FRixeSpawnRules
{
	/** Farther than this an enemy no longer matters: the player must get back to the fight. */
	static constexpr double SafeDistance = 4000.0;
	/** Closer than this the start is dangerous even behind a wall. */
	static constexpr double DangerDistance = 1200.0;
	static constexpr double AllyDistance = 2500.0;
	static constexpr double ReuseSeconds = 15.0;
	static constexpr double DeathSeconds = 10.0;
	static constexpr double DeathRadius = 1000.0;
	/** A hit this soon after a spawn counts as a bad spawn (target: fewer than 10 %). */
	static constexpr double EarlySeconds = 3.0;

	/** Higher is better. */
	static double Score(const FRixeSpawnCandidate& Candidate);

	/** Indices from the best start to the worst; equal scores keep their order, so the result is deterministic. */
	static TArray<int32> Rank(const TArray<FRixeSpawnCandidate>& Candidates);

	/** Free-for-all: everybody. Teams: another known team (-1 = not a match character). */
	static bool IsEnemy(bool bFreeForAll, int32 OwnTeam, int32 OtherTeam);
};

/** Server only. Chooses the start of every new match character, human or bot. */
UCLASS()
class FPS_API URixeSpawnSelector : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	/**
	 * Called by ARixeCharacter when a controller takes it. Does nothing unless the pawn was created this frame on a
	 * PlayerStart that has an alternative. The starts allowed are those with the same team tag (RED or BLUE) as the one
	 * the Blueprint used; in free-for-all, all of them. If nothing better is free, the pawn stays where it is.
	 */
	void PlaceNewPawn(APawn* Pawn, AController* NewController);

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	struct FDeathSpot
	{
		FVector Location;
		double Time;
	};

	FRixeSpawnCandidate Evaluate(const APlayerStart* Start, const APawn* Pawn, int32 Team, bool bFreeForAll) const;
	void HandleDeath(const FRixeDeathEvent& Death);

	UFUNCTION()
	void HandleDamage(AActor* DamagedActor, float Damage, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser);

	TMap<TWeakObjectPtr<const APlayerStart>, double> LastUse;
	TArray<FDeathSpot> Deaths;
	/** Pawns not hit yet, with their spawn time. */
	TMap<TWeakObjectPtr<const AActor>, double> Fresh;
	FDelegateHandle DeathHandle;
	int32 NumSpawns = 0;
	int32 NumEarlyHits = 0;
};
