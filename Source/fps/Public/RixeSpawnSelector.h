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
	/** Lives begun in this zone and ended by an enemy right after the spawn, in the last TrapMemorySeconds. */
	int32 RecentEarlyDeaths = 0;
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
	/** Spawn trap (spec 35.1): this many lives ended by an enemy this soon after a spawn in the same zone, in this time. */
	static constexpr double EarlyDeathSeconds = 5.0;
	static constexpr double TrapMemorySeconds = 30.0;
	static constexpr int32 TrapDeaths = 2;

	/** Higher is better. */
	static double Score(const FRixeSpawnCandidate& Candidate);

	/** Indices from the best start to the worst; equal scores keep their order, so the result is deterministic. */
	static TArray<int32> Rank(const TArray<FRixeSpawnCandidate>& Candidates);

	/**
	 * The first start of Rank that Take accepts, or INDEX_NONE, without asking for the sight of every start (line traces).
	 * Candidates come in with bSeenByEnemy false; those found in sight are marked. Being seen only lowers a score, so a
	 * start that is still first once its own sight is known is first whatever the others would answer. IsSeen is asked at
	 * most once per start, and always before Take.
	 */
	static int32 Choose(TArray<FRixeSpawnCandidate>& Candidates, TFunctionRef<bool(int32)> IsSeen, TFunctionRef<bool(int32)> Take);

	/** Only a kill by an enemy counts: nobody can move the spawns by falling, killing themselves or leaving. */
	static bool IsEarlyDeath(bool bKilledByEnemy, double SecondsSinceSpawn);
	static bool IsTrapped(const FRixeSpawnCandidate& Candidate);

	/** Free-for-all: everybody. Teams: another known team (-1 = not a match character). */
	static bool IsEnemy(bool bFreeForAll, int32 OwnTeam, int32 OtherTeam);

	/** Time between two bots created by the same refill. */
	static constexpr double BotSpacing = 0.1;
	/** The last bot of a refill must exist before the next one counts them: BP_RixeBotDirector refills once per second. */
	static constexpr double MaxBotDelay = 0.9;

	/** How long the bot number Index (from 0) of a team waits, so that a refill of both teams never needs two bots at once. */
	static double BotDelay(int32 Team, int32 Index);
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

	/**
	 * Called by DirectorTick of BP_RixeBotDirector instead of its own SpawnBot(Team): calls it at the bot's turn, unless
	 * the match has ended meanwhile. Creating a bot is the largest cost of a respawn frame, and up to MaxSpawnPerTick bots
	 * of each team used to be created in the same one (issue 251).
	 */
	UFUNCTION(BlueprintCallable, Category = "RIXE|Spawn", meta = (DefaultToSelf = "Director"))
	static void SpawnBotInTurn(AActor* Director, uint8 Team, int32 Index);

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	struct FDeathSpot
	{
		FVector Location;
		double Time;
	};

	struct FBirth
	{
		TWeakObjectPtr<const APlayerStart> Start;
		double Time = 0.0;
		int32 Team = -1;
	};

	struct FEarlyDeath
	{
		FVector Start;
		double Time;
		int32 Team;
	};

	/** A living match character other than the one being placed, read once for all the starts. */
	struct FOther
	{
		const APawn* Pawn;
		FVector Location;
		bool bEnemy;
	};

	/** Everything about a start but its sight, which costs line traces: see IsInSight. */
	FRixeSpawnCandidate Evaluate(const APlayerStart* Start, const TArray<FOther>& Others, int32 Team, bool bFreeForAll) const;
	/** An enemy would have a clear line to Pawn standing on this start. */
	bool IsInSight(const APlayerStart* Start, const TArray<FOther>& Others, const APawn* Pawn) const;
	void HandleDeath(const FRixeDeathEvent& Death);

	UFUNCTION()
	void HandleDamage(AActor* DamagedActor, float Damage, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser);

	TMap<TWeakObjectPtr<const APlayerStart>, double> LastUse;
	TArray<FDeathSpot> Deaths;
	/** Pawns not hit yet, with their spawn time. */
	TMap<TWeakObjectPtr<const AActor>, double> Fresh;
	/** Where and when the living characters appeared, and the lives that ended too soon in the last TrapMemorySeconds. */
	TMap<TWeakObjectPtr<const AActor>, FBirth> Births;
	TArray<FEarlyDeath> EarlyDeaths;
	/** Whole match, for the summary: early deaths by start name and by team (red, blue). */
	TMap<FString, int32> EarlyDeathsByStart;
	int32 EarlyDeathsByTeam[2] = { 0, 0 };
	int32 NumEarlyDeaths = 0;
	int32 NumTrapsAvoided = 0;
	FDelegateHandle DeathHandle;
	int32 NumSpawns = 0;
	int32 NumEarlyHits = 0;
};
