// RIXE Gun Game server director (issue #262): feeds the server's deaths to the Gun Game rules (FRixeGunGameMatch).
// Ends the match on the winning kill or at time up and publishes the standings, and gives every player a team of their
// own. Gives every player the weapon of their step, and nothing else. Spawns are chosen by URixeSpawnSelector. Off unless the server map URL has ?GunGame.
#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineBaseTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "RixeGunGame.h"
#include "RixeGunGameDirector.generated.h"

class APawn;
class APlayerController;
struct FRixeDeathEvent;

/** Pure helpers, unit tested by RIXE.GunGame.Director. */
struct FPS_API FRixeGunGameNames
{
	/** Ladder name of a weapon class or object name: "BP_Rixe_SMG_C" -> "SMG"; None when it is not a RIXE weapon. */
	static FName WeaponFromClassName(const FString& ClassName);

	/** True when the map URL options ask for Gun Game ("?GunGame" or "?GunGame=1"). */
	static bool IsRequested(const FString& Options);

	/** Server-owned scope selection; client or public/dedicated game fails closed. */
	static bool AllowsBotProgression(ENetMode Mode, bool bPrivateHosting);

	/** What a map URL needs to ask for the mode: "?GunGame", or nothing. */
	static const TCHAR* UrlOption(bool bGunGame) { return bGunGame ? TEXT("?GunGame") : TEXT(""); }

	/** WinningTeam value that ends a Gun Game: one winner -> ARixeGameState::FreeForAllWin, several or none -> 3 (draw). */
	static int32 ResultValue(int32 NumWinners);

	/**
	 * Cause of a player's death, or unset when it must not change any step: a kill by a bot (or by anyone without a
	 * player name) is neither a step for a player nor a suicide. Killer is the killing player's name, empty when none.
	 */
	static TOptional<ERixeGunGameDeath> CauseOf(const FString& Victim, const FString& Killer, bool bKilledByOtherPawn);

	/** First team number of the free-for-all: 0 and 1 stay red and blue (bots, controllers). */
	static constexpr uint8 FirstTeam = 10;

	/** Team number of a player: the one already in Teams, else the lowest free one from FirstTeam, which is added. */
	static uint8 TeamFor(TMap<FString, uint8>& Teams, const FString& Player);

	/** "Set Team" of a pawn class (BPI_Teammate) when it takes one byte and nothing else, with that parameter; else null. */
	static UFunction* FindSetTeam(const UClass* PawnClass, const FByteProperty*& OutTeam);

	/** Index of a ladder weapon in the character's Blueprint "RixeSpawnWeapon"; INDEX_NONE when it cannot spawn it. */
	static int32 SpawnIndexOf(FName Weapon);

	/** True when the class has every Blueprint function and variable the director needs to give a weapon. */
	static bool CanHoldLadderWeapon(const UClass* PawnClass);
};

/**
 * Server only. When the match is a Gun Game, starts FRixeGunGameMatch with the ladder of URixeGunGameSettings,
 * keeps the player list in step (rejoin = same player name, which the server keeps unique) and reports every death
 * of URixeScoreTracker: an elimination with a weapon counts; a bot elimination is eligible only in approved local/private matches,
 * a player killed by a bot changes nothing, and
 * any other death (fall, own damage) counts as Suicide.
 * The weapon is the one its shooter held when the projectile was spawned, so a late projectile of the previous weapon
 * does not move its shooter up.
 * Once the match is over (winning kill, or time up through ARixeGameState::OnTimeUp) and the tick of the winning kill
 * has ended, it ends the match on the game state (WinningTeam, then the usual restart). It keeps the replicated
 * standings and winners of ARixeGameState up to date.
 * Free-for-all: each player's pawn gets its own team number through the Blueprint "Set Team", so every existing "same
 * team" check (damage, kill credit, colours, sounds) sees only enemies. Controllers keep red or blue.
 * Weapons: a living player holds exactly the weapon of their step. Whatever else the pawn receives (loadout, pickup) is
 * removed on the next frame. A dead player gets the weapon of their step with the next pawn.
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

	/** Called by ARixePlayerState on the server when a player's name changes: step and team follow the player. */
	void HandleRename(const FString& OldName, const FString& NewName);

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	void SyncPlayers();
	void HandleDeath(const FRixeDeathEvent& Death);
	void ApplyDeathResult(bool bCounted);
	void HandleSpawned(AActor* Actor);
	void PublishStandings();
	void FinishMatch();

	/** Runs after the Blueprint possession events, which give the pawn the controller's red or blue. */
	UFUNCTION()
	void HandlePossessed(APawn* OldPawn, APawn* NewPawn);
	void SyncTeams();
	void ApplyTeam(const APlayerController* PC);

	/** Never during the event itself: a kill arrives from inside the fire code of the weapon to take away. */
	void QueueWeaponCheck();
	void CheckWeapons();
	void EnsureWeapon(const APlayerController* PC);

	FRixeGunGameMatch Match;
	UPROPERTY(Transient)
	TObjectPtr<UClass> PracticeBotPawnClass;
	TSet<FString> Present;
	TMap<FString, uint8> Teams;
	FDelegateHandle DeathHandle;
	FDelegateHandle SpawnHandle;
	FTimerHandle SyncTimer;
	bool bFinished = false;
	bool bWeaponCheckQueued = false;
	bool bGivingWeapon = false;
};
