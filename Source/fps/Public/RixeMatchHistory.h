#pragma once

#include "CoreMinimal.h"

/**
 * The player's own finished matches, one line each, kept next to the career file (spec sections 36.4 and 46.3).
 * Only the player's own numbers: no name, no identifier and no address of anybody.
 */
struct FPS_API FRixeMatchRecord
{
	FDateTime EndedUtc = FDateTime(0);
	FString GameVersion;
	FString Map;
	bool bGunGame = false;
	/** 0 red, 1 blue, -1 without teams or unknown. */
	int32 Side = -1;
	/** 'w' won, 'l' lost, 'd' draw. */
	TCHAR Result = TEXT('d');
	int32 Kills = 0;
	int32 Deaths = 0;
	int32 Assists = 0;
	/** -1 where the mode has none (Gun Game). */
	int32 Contribution = -1;
	/** Time from the moment this player was first in the match to its end. */
	int32 Seconds = 0;
	/** Players at the end, this one included; bots are counted apart. */
	int32 Humans = 1;
	int32 Bots = 0;
	/** This PC ran the match (alone or for others); otherwise the player joined somebody. */
	bool bHosted = false;

	/** Values brought into the ranges the file accepts. */
	void Sanitize();
	FString ToLine() const;
	static bool FromLine(const FString& Line, FRixeMatchRecord& Out);
};

/** Which matches a total or an export covers. */
struct FPS_API FRixeMatchFilter
{
	enum class EMode : uint8 { All, Team, GunGame };
	enum class EBots : uint8 { All, Without, With };

	/** 0 for every date. */
	int32 Days = 0;
	EMode Mode = EMode::All;
	EBots Bots = EBots::All;

	bool Accepts(const FRixeMatchRecord& Match, const FDateTime& NowUtc) const;
};

struct FPS_API FRixeMatchTotals
{
	FString Map;
	bool bGunGame = false;
	/** -1: both sides together. */
	int32 Side = -1;
	int32 Matches = 0;
	int32 Wins = 0;
	int32 Losses = 0;
	int32 Draws = 0;
	int64 Kills = 0;
	int64 Deaths = 0;
	int64 Assists = 0;
	int64 Contribution = 0;
	/** Different game versions among these matches: a map may have changed in between. */
	int32 Versions = 0;

	/** Below this number of matches no rate is shown: it would say nothing. */
	static constexpr int32 MinMatchesForRate = 10;
};

struct FPS_API FRixeMatchHistory
{
	static constexpr int32 CurrentVersion = 1;
	/** Oldest rows leave first. The worst case stays under the 64 KB of one section of a backup. */
	static constexpr int32 MaxRows = 500;
	/** A larger file is never read whole: it counts as damaged. */
	static constexpr int32 MaxFileBytes = 64 * 1024;

	/** Oldest first. */
	TArray<FRixeMatchRecord> Rows;
	/** Off: no new row; the rows already there stay until they are deleted. */
	bool bEnabled = true;
	bool bReadOnly = false;

	static FString FilePath(const FString& Dir);
	void Load(const FString& Dir, bool bMayWrite);
	bool Save(const FString& Dir);
	bool ChangedOnDisk(const FString& Dir) const;
	void Add(FRixeMatchRecord Match);
	/** Deletes the rows and every copy of the file; the switch is kept. */
	bool EraseRows(const FString& Dir);

	FString Serialize() const;
	/** OutVersion is set as soon as the header is readable, also for a file of a newer game. */
	static bool Parse(const FString& Text, FRixeMatchHistory& Out, int32& OutVersion);

	/** Per map and mode, then per side for team matches; the most played first. */
	static TArray<FRixeMatchTotals> Totals(const TArray<FRixeMatchRecord>& Matches, bool bPerSide);
	static TArray<FRixeMatchRecord> Select(const TArray<FRixeMatchRecord>& Matches, const FRixeMatchFilter& Filter, const FDateTime& NowUtc);
	/** « Arène », « Dépôt », or the name of the level. */
	static FString MapLabel(const FString& Map);

private:
	FString SeenText;
};
