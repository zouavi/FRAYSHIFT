// RIXE end-of-match distinctions (spec section 6): counted by the server, shown by every PC, no reward attached.
#pragma once

#include "CoreMinimal.h"
#include "RixeDistinctions.generated.h"

UENUM()
enum class ERixeDistinction : uint8
{
	Support,		// most counted assists (team match)
	CoolHead,		// best series of counted eliminations without dying
	Attack,			// most counted eliminations
	Varied,			// most different opponents eliminated (Gun Game)
	TeamSpirit		// team with the highest share of eliminations made together (team match)
};

/** One distinction as the server sends it; each PC writes its own text from it (FRixeDistinctionRule::Lines). */
USTRUCT()
struct FRixeDistinction
{
	GENERATED_BODY()

	UPROPERTY()
	ERixeDistinction Kind = ERixeDistinction::Support;

	/** Empty for a team distinction. */
	UPROPERTY()
	FString Player;

	/** 0 red, 1 blue; only for a team distinction. */
	UPROPERTY()
	int32 Team = -1;

	UPROPERTY()
	int32 Value = 0;

	/** Team distinction: the eliminations Value is a part of. */
	UPROPERTY()
	int32 Total = 0;
};

/** The numbers given to the players of one match. The same private seat gets the same number again, however it left. */
struct FPS_API FRixeMatchKeys
{
	/** Without a seat (the host, a direct connection) nobody can be recognised: a new number each time. */
	int32 Give(const FString& Seat);

private:
	TMap<FString, int32> BySeat;
	int32 Last = 0;
};

/**
 * What the server counts during one match. Players are known by their match key (FRixeMatchKeys), so that a new name,
 * a reconnection or leaving and joining again with the same private seat does not start the caps again. A guest who
 * restarts the game or uses another code gets a new seat and cannot be recognised: accepted, a distinction gives no reward.
 * Key 0 = a bot or nobody: never counted.
 */
struct FPS_API FRixeDistinctionBook
{
	struct FPlayer
	{
		TMap<int32, int32> KillsOn, AssistsOn;	// counted, by opponent
		int32 Kills = 0;
		int32 Assists = 0;
		int32 Deaths = 0;
		int32 Series = 0;
		TSet<int32> SeriesOn;
		int32 BestSeries = 0;	// only series on enough different opponents
	};
	struct FTeam
	{
		int32 Kills = 0;
		int32 Assisted = 0;
		TSet<int32> Helpers;
	};

	/** An elimination credited to Killer, and the players credited with an assist on it. */
	void CountKill(int32 Killer, int32 KillerTeam, int32 Victim, TConstArrayView<int32> Helpers);
	/** Any death, whatever the cause: it ends the series. */
	void CountDeath(int32 Player);
	/** The player left just after being hit: not a death, but the series is over. */
	void EndSeries(int32 Player);

	TMap<int32, FPlayer> Players;
	FTeam Teams[2];
};

/** Rules and texts. The numbers are starting values to be tuned. */
struct FPS_API FRixeDistinctionRule
{
	// One constant per line: MSVC refuses "A = 1, B = 2" in an exported struct (C2487).
	/** Against farming one friend: what counts against the same opponent in one match. */
	static constexpr int32 MaxKillsPerOpponent = 5;
	static constexpr int32 MaxAssistsPerOpponent = 3;
	/** Nobody receives a distinction for next to nothing. */
	static constexpr int32 MinKills = 6;
	static constexpr int32 MinAssists = 4;
	static constexpr int32 MinSeries = 4;
	static constexpr int32 MinSeriesOpponents = 2;
	static constexpr int32 MinOpponents = 3;
	static constexpr int32 MinTeamKills = 10;
	static constexpr int32 MinTeamAssisted = 3;
	static constexpr int32 MinTeamHelpers = 2;

	/** Someone still in the match at its end. */
	struct FCandidate
	{
		int32 Key = 0;
		FString Name;
	};

	/** At most one per player: whoever already has one leaves the next to the best of the others. */
	static TArray<FRixeDistinction> Pick(const FRixeDistinctionBook& Book, const TArray<FCandidate>& Candidates, bool bGunGame);

	/** The title of a Gun Game goes with no distinction. A draw has several names here and no winner: nobody is left out. */
	static bool HasGunGameTitle(const TArray<FString>& Winners, const FString& Name) { return Winners.Num() == 1 && Winners[0] == Name; }
	/** A player renamed on the end screen keeps the distinction. Returns whether a line changes. */
	static bool Rename(TArray<FRixeDistinction>& Distinctions, const FString& OldName, const FString& NewName);

	/** What to show at the end: title, one line with its reason per distinction, reminder. Empty when there is none. */
	static TArray<FString> Lines(const TArray<FRixeDistinction>& Distinctions);
	/** The published criteria, under the table while the match runs. */
	static TArray<FString> CriteriaLines(bool bGunGame);

	/** Room these lines take under the scoreboard, in its units. */
	static constexpr float TitleH = 20.f;
	static constexpr float LineH = 18.f;
	static constexpr float NoteH = 16.f;
	static constexpr float Padding = 6.f;
	static float EndHeight(int32 NumLines) { return NumLines < 2 ? 0.f : Padding + TitleH + LineH * (NumLines - 2) + NoteH; }
	static float CriteriaHeight(int32 NumLines) { return Padding + NoteH * NumLines; }
};
