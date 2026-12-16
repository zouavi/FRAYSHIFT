// RIXE sound effects (owner request of 12 December 2026): every sound is original and synthesized in code at run
// time. No recorded or imported audio, no Content asset.
#pragma once

#include "CoreMinimal.h"

/** One entry per game event that makes a sound. The shots come first, one signature per weapon family. */
enum class ERixeSound : uint8
{
	None,
	ShotPistol,
	ShotRevolver,
	ShotAR,
	ShotSMG,
	ShotLMG,
	ShotDMR,
	ShotSniper,
	ShotShotgun,
	ShotLauncher,
	ReloadStart,
	ReloadEnd,
	EmptyClick,
	WeaponSwap,
	Pickup,
	HitBody,
	HitHead,
	Elimination,
	DamageTaken,
	Death,
	OtherDeath,
	Respawn,
	Footstep,
	Jump,
	Land,
	Slide,
	Mantle,
	DoorOpen,
	DoorClose,
	Impact,
	Explosion,
	MatchStart,
	CountdownTick,
	MatchWin,
	MatchLose,
	MatchDraw,
	UiClick,
	ChatMessage,
	// Other entries of the player's library (spec 77).
	HitBodyB,
	HitBodyC,
	HitHeadB,
	HitHeadC,
	EliminationB,
	EliminationC,
	DamageTakenB,
	DamageTakenC,
	Count
};

namespace RixeAudioSynth
{
	inline constexpr int32 SampleRate = 32000;

	/** Mono 16-bit PCM of one sound. Deterministic: the same sound always gives the same samples. Empty for None. */
	FPS_API TArray<int16> Render(ERixeSound Sound);

	/** The same samples, synthesised on first use and kept (a few hundred KB for the whole library). Game thread only. */
	FPS_API const TArray<int16>& Samples(ERixeSound Sound);

	/** Short name for logs. */
	FPS_API const TCHAR* Name(ERixeSound Sound);
}
