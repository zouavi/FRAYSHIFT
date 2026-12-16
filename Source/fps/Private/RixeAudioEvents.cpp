// RIXE sound effects: turns state changes into sounds.
#include "RixeAudioEvents.h"

namespace
{
	constexpr double WalkStride = 190.0;	// cm between two footsteps
	constexpr double MinStepSpeed = 80.0;
	constexpr double MinJumpSpeed = 100.0;
	constexpr double MinAirTime = 0.2;		// shorter falls (steps, slopes) stay silent

	void Add(TArray<FRixeAudioEvent>& Out, ERixeSound Sound, const FRixePawnSnapshot& Snap, float Volume = 1.f, float Pitch = 1.f)
	{
		FRixeAudioEvent& E = Out.AddDefaulted_GetRef();
		E.Sound = Sound;
		E.Location = Snap.Location;
		E.bSpatial = !Snap.bLocal;
		E.Volume = Volume;
		E.Pitch = Pitch;
	}

	void AddFlat(TArray<FRixeAudioEvent>& Out, ERixeSound Sound, float Pitch = 1.f)
	{
		FRixeAudioEvent& E = Out.AddDefaulted_GetRef();
		E.Sound = Sound;
		E.Pitch = Pitch;
	}
}

void FRixeAudioTracker::Reset()
{
	*this = FRixeAudioTracker();
}

void FRixeAudioTracker::ObservePawn(const FRixePawnSnapshot& Snap, double DeltaTime, TArray<FRixeAudioEvent>& Out)
{
	if (Snap.Key == 0)
	{
		return;
	}
	const bool bAlive = !Snap.bDead && (!Snap.bHpKnown || Snap.Hp > 0.0);
	FPawnState* State = Pawns.Find(Snap.Key);
	if (!State)
	{
		State = &Pawns.Add(Snap.Key);
		State->Last = Snap;
		State->bAlive = bAlive;
		State->bSeen = true;
		if (Snap.bLocal && bAlive)
		{
			// A second local pawn in the same match is a respawn (the first one is covered by the match start).
			if (bLocalSeen && LocalKey != Snap.Key)
			{
				AddFlat(Out, ERixeSound::Respawn);
			}
			bLocalSeen = true;
			LocalKey = Snap.Key;
		}
		ObserveWeapon(Snap, DeltaTime, Out);
		return;
	}
	State->bSeen = true;
	const FRixePawnSnapshot& Last = State->Last;

	if (Snap.bHpKnown && Last.bHpKnown && Snap.bLocal && Snap.Hp < Last.Hp && State->bAlive && bAlive)
	{
		AddFlat(Out, ERixeSound::DamageTaken);
	}
	if (State->bAlive && !bAlive)
	{
		Add(Out, Snap.bLocal ? ERixeSound::Death : ERixeSound::OtherDeath, Snap);
	}
	State->bAlive = bAlive;

	if (bAlive)
	{
		if (Snap.bOnGround)
		{
			if (Last.bFalling && State->AirTime >= MinAirTime)
			{
				Add(Out, ERixeSound::Land, Snap);
			}
			State->AirTime = 0.0;
			const double Speed = Snap.Velocity.Size2D();
			if (Speed >= MinStepSpeed && !Snap.bSliding && !Snap.bMantling)
			{
				State->Stride += Speed * DeltaTime;
				if (State->Stride >= WalkStride)
				{
					State->Stride = 0.0;
					// Crouched steps are quiet; a slight pitch change keeps a run from sounding like a machine.
					const float Pitch = 0.92f + 0.16f * FMath::FRand();
					Add(Out, ERixeSound::Footstep, Snap, Snap.bCrouched ? 0.3f : 1.f, Pitch);
				}
			}
		}
		else if (Snap.bFalling)
		{
			if (Last.bOnGround && Snap.Velocity.Z > MinJumpSpeed)
			{
				Add(Out, ERixeSound::Jump, Snap);
			}
			State->AirTime += DeltaTime;
		}
		if (Snap.bSliding && !Last.bSliding)
		{
			Add(Out, ERixeSound::Slide, Snap);
		}
		if (Snap.bMantling && !Last.bMantling)
		{
			Add(Out, ERixeSound::Mantle, Snap);
		}
		if (Last.NumWeapons > 0 && Snap.NumWeapons > Last.NumWeapons)
		{
			Add(Out, ERixeSound::Pickup, Snap);
		}
		if (Last.WeaponKey != 0 && Snap.WeaponKey != 0 && Snap.WeaponKey != Last.WeaponKey)
		{
			Add(Out, ERixeSound::WeaponSwap, Snap);
		}
		ObserveWeapon(Snap, DeltaTime, Out);
	}
	State->Last = Snap;
}

void FRixeAudioTracker::ObserveWeapon(const FRixePawnSnapshot& Snap, double DeltaTime, TArray<FRixeAudioEvent>& Out)
{
	if (Snap.WeaponKey == 0)
	{
		return;
	}
	FWeaponState* W = Weapons.Find(Snap.WeaponKey);
	if (!W)
	{
		Weapons.Add(Snap.WeaponKey, { Snap.Bullets, Snap.bReloading, 0.0 });
		return;
	}
	W->Age += DeltaTime;
	W->Unseen = 0.0;
	if (Snap.Bullets >= 0 && W->Bullets >= 0)
	{
		if (Snap.Bullets < W->Bullets && Snap.Shot != ERixeSound::None)
		{
			Add(Out, Snap.Shot, Snap);
		}
		else if (Snap.Bullets > W->Bullets && W->Age >= NewWeaponQuietTime)
		{
			Add(Out, ERixeSound::ReloadEnd, Snap);
		}
	}
	if (Snap.bReloading && !W->bReloading)
	{
		Add(Out, ERixeSound::ReloadStart, Snap);
	}
	W->Bullets = Snap.Bullets;
	W->bReloading = Snap.bReloading;
}

void FRixeAudioTracker::ObserveMatch(int32 WinningTeam, int32 LocalTeam, int32 Remaining, bool bHasLocalPawn, TArray<FRixeAudioEvent>& Out)
{
	if (WinningTeam == 0)
	{
		if (!bStartPlayed && bHasLocalPawn)
		{
			bStartPlayed = true;
			AddFlat(Out, ERixeSound::MatchStart);
		}
		if (Remaining != LastRemaining && Remaining > 0 && Remaining <= CountdownSeconds && LastRemaining > Remaining)
		{
			AddFlat(Out, ERixeSound::CountdownTick);
		}
	}
	else if (LastWinningTeam == 0)
	{
		ERixeSound Result = ERixeSound::MatchDraw;
		if (WinningTeam != 3 && LocalTeam >= 0)
		{
			Result = WinningTeam == LocalTeam + 1 ? ERixeSound::MatchWin : ERixeSound::MatchLose;
		}
		AddFlat(Out, Result);
	}
	LastWinningTeam = WinningTeam;
	LastRemaining = Remaining;
}

void FRixeAudioTracker::ObserveKills(uint32 PlayerStateKey, int32 Kills, TArray<FRixeAudioEvent>& Out)
{
	if (PlayerStateKey != 0 && PlayerStateKey == KillsKey && Kills > LastKills)
	{
		AddFlat(Out, ERixeSound::Elimination);
	}
	KillsKey = PlayerStateKey;
	LastKills = Kills;
}

void FRixeAudioTracker::ObserveHit(uint32 OwnerKey, int32 HitSeq, int32 Kind, ERixeSound CurrentShot, TArray<FRixeAudioEvent>& Out)
{
	if (OwnerKey != 0 && OwnerKey == HitKey && HitSeq > LastHitSeq)
	{
		// Each weapon family keeps its own signature (spec 26): the pitch follows the weapon in hand.
		float Pitch = 1.f;
		if (CurrentShot >= ERixeSound::ShotPistol && CurrentShot <= ERixeSound::ShotLauncher)
		{
			static const float Pitches[] = { 1.12f, 0.88f, 1.00f, 1.20f, 0.84f, 0.94f, 0.76f, 0.80f, 0.72f };
			Pitch = Pitches[static_cast<int32>(CurrentShot) - static_cast<int32>(ERixeSound::ShotPistol)];
		}
		AddFlat(Out, Kind == 2 ? ERixeSound::HitHead : ERixeSound::HitBody, Kind == 3 ? Pitch * 0.75f : Pitch);
	}
	HitKey = OwnerKey;
	LastHitSeq = HitSeq;
}

bool FRixeAudioTracker::IsEmptyTrigger(const FRixePawnSnapshot& Local)
{
	return Local.bLocal && !Local.bDead && (!Local.bHpKnown || Local.Hp > 0.0) && Local.WeaponKey != 0 && Local.Bullets == 0;
}

void FRixeAudioTracker::Prune(double DeltaTime)
{
	for (auto It = Weapons.CreateIterator(); It; ++It)
	{
		It.Value().Unseen += DeltaTime;
		if (It.Value().Unseen > WeaponMemory)
		{
			It.RemoveCurrent();
		}
	}
	for (auto It = Pawns.CreateIterator(); It; ++It)
	{
		if (!It.Value().bSeen)
		{
			It.RemoveCurrent();
		}
		else
		{
			It.Value().bSeen = false;
		}
	}
}
