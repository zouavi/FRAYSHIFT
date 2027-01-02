// RIXE Gun Game rules (spec 52, DECISIONS_GUN_GAME_2026-12-15.md): free-for-all weapon ladder.
// Rules only: no world, no network, no weapon handling. Driven by URixeGunGameDirector on a ?GunGame server (issue #262).
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "RixeGunGame.generated.h"

/** The weapon ladder, as data (DefaultGame.ini): weapons can be added without a code change. */
UCLASS(Config = Game, DefaultConfig)
class FPS_API URixeGunGameSettings : public UObject
{
	GENERATED_BODY()

public:
	/** One weapon per step, first to last, named as in Tools/weapons_meta.json. Same ladder for every player. */
	UPROPERTY(Config)
	TArray<FName> WeaponSequence;

	/** Human players in a Gun Game, host included. Never raises the limit of the server ([/Script/Engine.GameSession]). */
	UPROPERTY(Config)
	int32 MaxPlayers = 8;
};

/** How a player died. A fall or another death without an attacker is a Suicide. */
enum class ERixeGunGameDeath : uint8
{
	Weapon,
	Melee,
	Suicide,
};

/** One player of the match. Kept when the player leaves, so that a rejoin finds the same step again. */
struct FRixeGunGamePlayer
{
	/** Index in the ladder (0 = first weapon). */
	int32 Step = 0;
	/** Every eligible elimination (including bots only in practice scope), also those that do not move up the ladder: breaks a tie on time. */
	int32 Eliminations = 0;
	bool bConnected = true;
};

/** One row of the Gun Game standings, as the server publishes them to every player (ARixeGameState::GunGameStandings). */
USTRUCT(BlueprintType)
struct FPS_API FRixeGunGameStanding
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "RIXE|Gun Game")
	FString Player;

	/** Ladder step, 1 = first weapon. */
	UPROPERTY(BlueprintReadOnly, Category = "RIXE|Gun Game")
	int32 Step = 1;

	/** Weapon of that step (ladder name, such as "SMG"). */
	UPROPERTY(BlueprintReadOnly, Category = "RIXE|Gun Game")
	FName Weapon;

	UPROPERTY(BlueprintReadOnly, Category = "RIXE|Gun Game")
	int32 Eliminations = 0;

	UPROPERTY(BlueprintReadOnly, Category = "RIXE|Gun Game")
	bool bConnected = true;
};

/**
 * Server-side state of one Gun Game match. The caller reports deaths one at a time, in the server's event order.
 * Player keys are chosen by the caller; the same player must get the same key when they rejoin.
 * Unit tested by RIXE.GunGame.
 */
class FPS_API FRixeGunGameMatch
{
public:
	/** Starts a new match: everyone is forgotten. False, and no match, when the ladder is empty or has an unnamed step. */
	bool Start(const TArray<FName>& WeaponSequence, bool bAllowBotProgression = false);

	/** A player enters, or comes back to, the match. */
	void Join(const FString& Player);

	/** The player keeps their step, but cannot win on time while away. */
	void Leave(const FString& Player);

	/**
	 * A connected player changes name and keeps their step. When the new name belongs to a player who left, and the one
	 * renamed has done nothing yet, they are that player coming back (a client joins as "Player", then gets its name).
	 */
	void Rename(const FString& OldName, const FString& NewName);

	/**
	 * Weapon is the weapon that killed (ignored for Melee and Suicide), Tick the server frame number.
	 * Only a kill with the killer's current weapon moves them up: a late projectile of the previous weapon does not.
	 * False when the death does not count: no match, match over, or unknown player.
	 */
	bool ReportDeath(const FString& Victim, const FString& Killer, ERixeGunGameDeath Cause, FName Weapon, uint64 Tick);

	/** A server-confirmed bot elimination; only enabled for the approved local/private match scope. No bot entry is created. */
	bool ReportBotElimination(const FString& Killer, FName Weapon, uint64 Tick);

	/** End of the time: highest step, then most eliminations, then a draw. No effect on a match already over. */
	void TimeUp();

	bool IsRunning() const { return Sequence.Num() > 0 && !bOver; }
	bool IsOver() const { return bOver; }

	/** False during the tick of the winning kill: another last-weapon kill in that tick still makes a draw. */
	bool IsResultFinal(uint64 Tick) const { return bOver && (bEndedOnTime || Tick != WinningTick); }

	/** One name = the winner; several = a draw between them; none = nobody was there at the end of the time. */
	const TArray<FString>& GetWinners() const { return Winners; }

	/** Null for an unknown player. */
	const FRixeGunGamePlayer* Find(const FString& Player) const { return Players.Find(Player); }

	/** Weapon the player must hold now, and the one after it. None for an unknown player or past the last step. */
	FName CurrentWeapon(const FString& Player) const { return WeaponAt(Player, 0); }
	FName NextWeapon(const FString& Player) const { return WeaponAt(Player, 1); }

	int32 NumSteps() const { return Sequence.Num(); }

	/** Every player, also those away: the winners first, then the highest step, the most eliminations, the name. */
	TArray<FRixeGunGameStanding> GetStandings() const;

	/** The weapons of this match, first step first. */
	const TArray<FName>& GetSequence() const { return Sequence; }

private:
	FName WeaponAt(const FString& Player, int32 Offset) const;
	bool AdvanceOnWeapon(FRixeGunGamePlayer& KillerState, const FString& Killer, const FString& VictimLabel, FName Weapon, uint64 Tick);

	TArray<FName> Sequence;
	TMap<FString, FRixeGunGamePlayer> Players;
	TArray<FString> Winners;
	uint64 WinningTick = 0;
	bool bOver = false;
	bool bBotsProgress = false;
	bool bEndedOnTime = false;
};
