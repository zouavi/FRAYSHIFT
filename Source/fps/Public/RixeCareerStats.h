// RIXE phase 5 (spec 18, "Progression locale"): feeds the local career save with simple personal statistics.
// Everything stays on this PC (Career.txt); nothing is sent anywhere. XP and levels use the values the owner approved on
// 12 December 2026 (SUIVI 124). No unlock, challenge or reward depends on them.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Containers/Ticker.h"
#include "RixeMatchHistory.h"
#include "RixeCareerStats.generated.h"

class APawn;

class URixeLocalProfileSubsystem;

/** Counter names written to the career save, and what they are worth. */
namespace RixeCareerCounters
{
	extern const TCHAR* const MatchesPlayed;	// matches that ended while this player was in them
	extern const TCHAR* const Wins;
	extern const TCHAR* const Losses;
	extern const TCHAR* const Draws;
	extern const TCHAR* const Deaths;			// deaths of this player's own pawn
	extern const TCHAR* const Kills;			// eliminations credited to this player by the server (ARixePlayerState::RixeKills)
	/** Assists credited by the server, and the contribution of finished team matches (spec section 3). Worth no XP, none in Gun Game. */
	extern const TCHAR* const Assists;
	extern const TCHAR* const Contribution;
	extern const TCHAR* const Xp;				// experience, stored so that a later change of values never takes any back

	/**
	 * Name of the same counter for Gun Game ("gungame_kills"). The mode keeps its own statistics, which are worth no XP
	 * and never touch the career ones (spec 52.2, DECISIONS_GUN_GAME_2026-12-15).
	 */
	FPS_API FString ForGunGame(const FString& Counter);

	constexpr int64 XpPerKill = 10;
	constexpr int64 XpPerMatch = 100;	// a finished match
	constexpr int64 XpWinBonus = 50;	// added to a won match
	constexpr int64 XpPerLevel = 1000;

	/** XP earned by one increment of Counter (0 for the others). */
	FPS_API int64 XpFor(const FString& Counter);
	/** Level 1 at 0 XP, one more every XpPerLevel. */
	FPS_API int64 Level(int64 TotalXp);
	/** Adds each entry once to the career of Profile, with the XP it is worth. */
	FPS_API void Record(URixeLocalProfileSubsystem& Profile, const TArray<FString>& Entries);
}

/**
 * Pure rules (no world, no UObject), so they can be unit tested. One instance follows one match (one GameState).
 * Match result values: WinningTeam 0 = running, 1 = red wins, 2 = blue wins, 3 = draw. Pawn team byte: 0 red, 1 blue.
 * A Gun Game is given as team 0 against everyone else (URixeMatchLibrary::FreeForAllResultFor).
 */
struct FRixeCareerStatsTracker
{
	/**
	 * One observation of the local player. PawnKey 0 = no pawn. Team < 0 = unknown. bHpKnown false = the pawn has no
	 * readable health. Appends the counters to add (each at most once per match or per pawn).
	 */
	void Observe(int32 WinningTeam, uint32 PawnKey, int32 Team, bool bHpKnown, double Hp, TArray<FString>& OutCounters);

	/** Forget the match (new GameState). */
	void Reset() { *this = FRixeCareerStatsTracker(); }

	/** "wins", "losses" or "draws" for a finished match, empty while it runs or when the team is unknown. */
	static FString ResultCounter(int32 WinningTeam, int32 LocalTeam);

	/**
	 * Observe the local player state's replicated kill count. PlayerStateKey 0 = no player state. The first value seen
	 * for a player state is the baseline (kills made before tracking started are never credited); each later increase
	 * adds that many "kills" entries; a new player state (match restart) resets the baseline; a decrease credits nothing.
	 */
	void ObserveKills(uint32 PlayerStateKey, int32 Kills, TArray<FString>& OutCounters);
	/** The same for the assists. */
	void ObserveAssists(uint32 PlayerStateKey, int32 Assists, TArray<FString>& OutCounters);
	/**
	 * The scoreboard also counts the death that decides the match, and the result can be known before the player is seen
	 * dead: Observe misses it. Once the match is over, a scoreboard above the deaths counted here adds that one death, at
	 * most one per match. PlayerStateKey as in ObserveKills. Call it after Observe.
	 */
	void ObserveDeaths(uint32 PlayerStateKey, int32 BoardDeaths, bool bRunning, TArray<FString>& OutCounters);

	bool HasParticipated() const { return bParticipated; }
	int32 GetLastTeam() const { return LastTeam; }

private:
	bool bParticipated = false;		// had a pawn while the match was running
	int32 LastTeam = -1;			// last known team of the local pawn
	bool bMatchCounted = false;
	uint32 TrackedPawn = 0;
	bool bAliveSeen = false;		// the tracked pawn was seen with health above 0 (a fresh pawn can read 0 before it is set up)
	bool bDeathCounted = false;
	uint32 KillsStateKey = 0;		// player state whose kills are followed
	int32 LastKills = 0;
	uint32 AssistsStateKey = 0;
	int32 LastAssists = 0;
	uint32 DeathsStateKey = 0;
	int32 DeathsBaseline = 0;		// scoreboard deaths this tracker did not see
	int32 DeathsCounted = 0;		// deaths counted for that player state
	bool bDecidingDeathCounted = false;
};

/**
 * Watches the local player's own pawn and the match result on this machine and adds them to the career save
 * (URixeLocalProfileSubsystem). A death is counted on the machine of the player who dies; a match is counted when it
 * ends while the player was in it (leaving before the end counts nothing). Kills are the server-credited ARixePlayerState::RixeKills (SUIVI 93) of the local player, counted per increase seen after the first sighting.
 * Dedicated servers have no local player. A Gun Game goes to its own counters (RixeCareerCounters::ForGunGame).
 */
UCLASS()
class FPS_API URixeCareerStatsSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

private:
	bool Tick(float DeltaTime);

	FTSTicker::FDelegateHandle TickHandle;
	FRixeCareerStatsTracker Tracker;
	TWeakObjectPtr<AActor> TrackedGameState;
	TWeakObjectPtr<const APawn> LastPawn;

	/** Finished match waiting for its last numbers, then sent to the match history. A match left early is never one. */
	void CommitMatch();
	TOptional<FRixeMatchRecord> PendingMatch;
	double CommitMatchAt = 0.0;
	double MatchSeenFrom = 0.0;

	/** Bots have no player state: they are counted by their pawns, once per second, and a match keeps the highest recent count. */
	void SampleBots(const UWorld& World, double Now);
	static constexpr int32 BotSamples = 10;
	TArray<int32, TInlineAllocator<BotSamples>> RecentBots;
	double NextBotSample = 0.0;
};
