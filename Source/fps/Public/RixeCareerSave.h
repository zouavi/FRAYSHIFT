// RIXE zero-data profile: versioned, checked, atomically written local career save (spec 18 "Progression locale",
// DECISIONS_ZERO_DATA_2026-12-06.md section 7.3). Pure data and file logic; owned by URixeLocalProfileSubsystem.
#pragma once

#include "CoreMinimal.h"

/**
 * Career counters saved on this PC only (XP, statistics, challenge progress... as named counters; which counters exist
 * and who increments them is decided by the gameplay features, not here).
 *
 * File <Dir>/Career.txt, version 1:
 *   RIXE-CAREER 1
 *   c<TAB><name><TAB><value>      one line per counter
 *   SHA256 <hex of every byte above>
 * The hash only detects accidental damage (a cut write, a bad disk, a hand edit). The player can still edit the file and
 * recompute it: the save is not proof of a competitive result (spec 18).
 *
 * Safety rules:
 *  - writes go to a temporary file first, then replace Career.txt in one step (RixeSaveFile); the previous valid
 *    Career.txt is kept as Career.bak;
 *  - a damaged Career.txt is never overwritten silently: it is renamed Career.corrupt-<time>.txt, then Career.bak is tried;
 *  - a Career.txt changed by someone else since it was read (a second copy of the game) is kept as Career.conflict-<time>.txt
 *    before it is replaced;
 *  - a save written by a newer game (version above CurrentVersion) is left untouched and the career becomes read-only;
 *  - oversized career files are not read or overwritten. Valid counters remain available in memory.
 */
struct FPS_API FRixeCareerSave
{
	static constexpr int32 CurrentVersion = 1;
	static constexpr int32 MaxCounters = 256;
	static constexpr int32 MaxFileBytes = 64 * 1024;
	static constexpr int32 MaxNameLength = 48;
	static constexpr int64 MaxValue = 999999999999999999;	// 18 digits

	enum class ELoadResult : uint8
	{
		NewCareer,			// no file yet
		Loaded,
		RecoveredFromBackup,	// Career.txt was damaged or missing, Career.bak was valid
		DamagedStartedEmpty,	// both damaged: the damaged file was kept as Career.corrupt-*.txt
		NewerVersionReadOnly,	// written by a newer game: not loaded, never overwritten
		OversizedReadOnly	// neither file changed; valid counters can still be displayed
	};

	TMap<FString, int64> Counters;
	bool bReadOnly = false;

	/** Letters, digits, '_', '.', '-', 1..MaxNameLength characters. */
	static bool IsValidName(const FString& Name);
	/** Plain decimal digits only (1..18): no sign, point or exponent. */
	static bool ParseValue(const FString& Text, int64& Out);

	int64 Get(const FString& Name) const;
	/** Adds Delta (result clamped to 0..MaxValue). False for an invalid name, a full table or a read-only career. */
	bool Add(const FString& Name, int64 Delta);

	/** bMayWrite false: nothing is written, moved or recovered on disk and the career is read-only. */
	ELoadResult Load(const FString& Dir, bool bMayWrite = true);
	/** False when read-only or when the file could not be written. */
	bool Save(const FString& Dir);
	/** True when Career.txt is not what this object last read or wrote. */
	bool ChangedOnDisk(const FString& Dir) const;

	static FString Serialize(const TMap<FString, int64>& Counters);
	/** Parses a Career.txt text. OutVersion is filled when the header is readable. False for damaged text or a newer version. */
	static bool Parse(const FString& Text, TMap<FString, int64>& OutCounters, int32& OutVersion);

private:
	FString SeenText;	// Career.txt as last read or written
};

namespace RixeLocalFiles
{
	/**
	 * Keeps a damaged local profile file for the player instead of overwriting it: copies (or moves) Path to
	 * "<name>.corrupt-<UTC time>[-n]<ext>" in the same folder and returns that path. Empty when Path is missing or could
	 * not be kept: the caller must then not overwrite it.
	 */
	FPS_API FString SetAsideDamaged(const FString& Path, bool bMove);
}
