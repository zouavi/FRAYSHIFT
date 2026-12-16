// RIXE sound effects: which game changes make which sound. Pure logic (no world, no audio), fed once per frame with
// what this machine already knows; unit tested by RIXE.Audio.Events. Nothing here sends anything to the server.
#pragma once

#include "CoreMinimal.h"
#include "RixeAudioSynth.h"

/** One sound to play now. */
struct FRixeAudioEvent
{
	ERixeSound Sound = ERixeSound::None;
	FVector Location = FVector::ZeroVector;
	/** False: the local player's own feedback, played flat. */
	bool bSpatial = false;
	float Pitch = 1.f;
	float Volume = 1.f;
};

/** What this machine sees of one character (player or bot) this frame. */
struct FRixePawnSnapshot
{
	uint32 Key = 0;
	bool bLocal = false;
	FVector Location = FVector::ZeroVector;
	FVector Velocity = FVector::ZeroVector;
	bool bHpKnown = false;
	double Hp = 0.0;
	/** Blueprint bDeadRep. */
	bool bDead = false;
	bool bOnGround = true;
	bool bFalling = false;
	bool bCrouched = false;
	bool bSliding = false;
	bool bMantling = false;
	/** Number of weapons carried (0 while unknown). */
	int32 NumWeapons = 0;
	/** Current weapon, 0 when none. */
	uint32 WeaponKey = 0;
	ERixeSound Shot = ERixeSound::None;
	/** Rounds left, -1 when unknown. */
	int32 Bullets = -1;
	bool bReloading = false;
};

class FPS_API FRixeAudioTracker
{
public:
	/** Seconds counted down aloud at the end of a match. */
	static constexpr int32 CountdownSeconds = 10;

	/** A weapon just seen receives its ammunition: rounds rising that early is not a reload. */
	static constexpr double NewWeaponQuietTime = 0.5;

	/** A new match or map: forget everything. */
	void Reset();

	void ObservePawn(const FRixePawnSnapshot& Snap, double DeltaTime, TArray<FRixeAudioEvent>& Out);

	/** WinningTeam 0 = running, 1 red, 2 blue, 3 draw. LocalTeam 0 red, 1 blue, -1 unknown. Remaining -1 = no limit. */
	void ObserveMatch(int32 WinningTeam, int32 LocalTeam, int32 Remaining, bool bHasLocalPawn, TArray<FRixeAudioEvent>& Out);

	/** Enemy eliminations of the local player, as counted by the server (ARixePlayerState). */
	void ObserveKills(uint32 PlayerStateKey, int32 Kills, TArray<FRixeAudioEvent>& Out);

	/** The server-confirmed hit marker: HitSeq grows on each hit; Kind 1 body, 2 head, 3 elimination. */
	void ObserveHit(uint32 OwnerKey, int32 HitSeq, int32 Kind, ERixeSound CurrentShot, TArray<FRixeAudioEvent>& Out);

	/** True when the local trigger press must click: a weapon in hand with no round in it. */
	static bool IsEmptyTrigger(const FRixePawnSnapshot& Local);

	/** A weapon out of sight this long is forgotten: engine object ids are reused, and a new weapon must not inherit it. */
	static constexpr double WeaponMemory = 20.0;

	/** Forget the characters not observed since the last call, and the weapons not seen for WeaponMemory seconds. */
	void Prune(double DeltaTime = 0.0);

	int32 NumWeapons() const { return Weapons.Num(); }

private:
	struct FPawnState
	{
		FRixePawnSnapshot Last;
		double Stride = 0.0;
		double AirTime = 0.0;
		bool bSeen = false;
		bool bAlive = false;
	};
	struct FWeaponState
	{
		int32 Bullets = -1;
		bool bReloading = false;
		double Age = 0.0;
		double Unseen = 0.0;
	};

	void ObserveWeapon(const FRixePawnSnapshot& Snap, double DeltaTime, TArray<FRixeAudioEvent>& Out);

	TMap<uint32, FPawnState> Pawns;
	TMap<uint32, FWeaponState> Weapons;

	int32 LastWinningTeam = -1;
	int32 LastRemaining = -1;
	bool bStartPlayed = false;
	bool bLocalSeen = false;
	uint32 LocalKey = 0;

	uint32 KillsKey = 0;
	int32 LastKills = 0;
	uint32 HitKey = 0;
	int32 LastHitSeq = 0;
};
