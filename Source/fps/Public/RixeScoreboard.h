// RIXE scoreboard: per-player eliminations and deaths of the current match, shown while Tab is held and at the
// end of the match (spec 012 "score et fin de partie", spec 019 E first step; scoring rule:
// DECISIONS_GAMEPLAY_2026-11-25.md section 2).
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "Subsystems/WorldSubsystem.h"
#include "Containers/Ticker.h"
#include "RixeDeathRecap.h"
#include "RixeDistinctions.h"
#include "RixeScoreboard.generated.h"

class AController;
class AGameModeBase;
class APawn;
class APlayerState;
class ARixeGameState;
class ARixePlayerState;
class UDamageType;

namespace RixeScore
{
	/** Keep the end table below the victory banner and its subtitle, in Slate units. */
	inline float PanelTop(float Height, float PanelHeight, bool bTeamMatchOver)
	{
		const float LiveTop = FMath::Max(170.f, Height * 0.2f);
		if (!bTeamMatchOver) return LiveTop;

		// Reserve the upper 40% for the HUD, plus the title drawn above the panels.
		const float EndTop = Height * 0.4f + 32.f;
		return FMath::Max(0.f, FMath::Min(EndTop, Height - PanelHeight - 16.f));
	}

	/** Blueprint variable "Current HP" of a pawn (any numeric type). False when it is missing. */
	FPS_API bool ReadPawnHealth(const APawn* Pawn, double& OutHp);
}

/** Who gets what when a pawn dies. Pure rules (no world), unit tested by RIXE.Scoreboard.Credit. */
struct FRixeKillCredit
{
	enum class EOutcome : uint8
	{
		EnemyKill,		// the attacker (an enemy) gets a kill, the victim a death
		LastEnemyKill,	// suicide/fall with enemy damage in the last 5 s: that enemy gets the kill, the victim a death
		TeamKill,		// the attacker gets a team kill; the victim's death does not count in K/D
		DeathOnly,		// suicide or unknown cause with no recent enemy damage: the victim gets a death
	};

	/** Seconds during which the last enemy damage still earns the kill (decision of 25 Nov 2026, section 2). */
	static constexpr double LastEnemyWindow = 5.0;

	/**
	 * Teams: 0 red, 1 blue, -1 unknown. bAttackerIsVictim also covers "no attacker player" (environment, fall).
	 * bRecentEnemy: an enemy player damaged the victim within LastEnemyWindow seconds.
	 */
	static EOutcome Decide(int32 VictimTeam, int32 AttackerTeam, bool bAttackerIsVictim, bool bRecentEnemy);

	/**
	 * The Blueprint damage event runs before the tracker hears of the hit, so on the elimination that reaches the
	 * score limit the match is already over. True when a lethal hit seen after the end can be that elimination:
	 * a score-limit victory (not a result on time) and a victim of the losing team.
	 * WinningTeam: 1 red (team 0) wins, 2 blue (team 1) wins, 3 draw.
	 */
	static bool CanBeDecidingDeath(int32 WinningTeam, bool bTimeUp, int32 VictimTeam);

	/**
	 * A suicide or a fall within LastEnemyWindow of an enemy's hit gives that enemy the kill (section 2). Not in a
	 * free-for-all: a fall in Gun Game gives no step and no kill to anybody. Negative seconds: no enemy hit.
	 */
	static bool FallGivesKill(bool bFreeForAll, double SecondsSinceEnemyHit)
	{
		return !bFreeForAll && SecondsSinceEnemyHit >= 0.0 && SecondsSinceEnemyHit <= LastEnemyWindow;
	}

	/** Seconds between the last enemy hit and the moment the player really left; hits after it count as 0. */
	static double SecondsBeforeQuit(double SecondsSinceEnemyHit, double SilentSeconds)
	{
		// A lost connection is only noticed after its time-out: the player left when their game went silent.
		return SilentSeconds > 1.0 ? FMath::Max(0.0, SecondsSinceEnemyHit - SilentSeconds) : SecondsSinceEnemyHit;
	}

	/**
	 * A player who leaves (or loses the connection) within LastEnemyWindow of an enemy's hit gives that enemy the
	 * kill; the leaver gets no death (same decisions, section 2). Not for a victim already counted, not after the
	 * match, and not in a free-for-all, where nobody earns a step for another player's exit.
	 */
	static bool QuitGivesKill(bool bVictimDead, bool bMatchOver, bool bFreeForAll, double SecondsSinceEnemyHit)
	{
		return !bVictimDead && !bMatchOver && !bFreeForAll && SecondsSinceEnemyHit >= 0.0 && SecondsSinceEnemyHit <= LastEnemyWindow;
	}

	/** True when two known teams differ. */
	static bool AreEnemies(int32 TeamA, int32 TeamB) { return TeamA >= 0 && TeamB >= 0 && TeamA != TeamB; }
};

/**
 * Assists of a team match (spec 55.5: time window, threshold and cap). The numbers are starting values to be tuned.
 * Not in Gun Game (its decision 6).
 */
struct FRixeAssistRule
{
	/** Health one enemy player took from the victim in this life. */
	struct FPart
	{
		TWeakObjectPtr<ARixePlayerState> Player;
		double Lost = 0.0;
		double LastTime = 0.0;
	};

	static constexpr double Window = 10.0;		// seconds since that enemy's last hit
	static constexpr double MinShare = 0.2;		// of all the health enemy players took
	static constexpr int32 MaxPerDeath = 2;

	static void Add(TArray<FPart>& Parts, ARixePlayerState* Player, double Lost, double Now);

	/** Everyone who earns an assist, most damage first; never the player credited with the elimination. */
	static TArray<ARixePlayerState*> Pick(const TArray<FPart>& Parts, const ARixePlayerState* Credited, double Now);
};

/** Contribution score of a team match, from the approved starting values (spec section 3). */
struct FRixeContribution
{
	static constexpr int32 PerKill = 100, PerAssist = 60, ForVictory = 150;
	static int32 Points(int32 Kills, int32 Assists, bool bTeamWon)
	{
		return PerKill * Kills + PerAssist * Assists + (bTeamWon ? ForVictory : 0);
	}
};

/** One scoreboard row (display data only). */
struct FRixeScoreRow
{
	FString Name;
	int32 Kills = 0;
	int32 Deaths = 0;
	/** Both stay 0 in Gun Game. */
	int32 Assists = 0;
	int32 Points = 0;
	int32 PingMs = 0;
	/** Gun Game: ladder step, 1 = first weapon. 0 outside Gun Game and for someone who is not on the ladder (a bot). */
	int32 Step = 0;
	bool bLocal = false;
	bool bBot = false;

	/** Highest Gun Game step first, then most points, then most kills, then fewest deaths, then name: a stable order for the same numbers. */
	static void Sort(TArray<FRixeScoreRow>& Rows);
};

/** One death seen by the server, before any team credit: for modes with their own rules (Gun Game). */
struct FRixeDeathEvent
{
	APawn* Victim = nullptr;
	ARixePlayerState* VictimPS = nullptr;
	/** The player whose hit killed, or null when nobody else did (suicide, fall). */
	ARixePlayerState* KillerPS = nullptr;
	/** The killer's pawn when still known, and what dealt the hit (projectile, weapon or pawn). */
	const APawn* KillerPawn = nullptr;
	const AActor* DamageCauser = nullptr;
};
DECLARE_MULTICAST_DELEGATE_OneParam(FRixeOnDeath, const FRixeDeathEvent&);

/**
 * Server (listen host or dedicated server): watches every pawn's damage (AActor::OnTakeAnyDamage, which fires after
 * the Blueprint "Event AnyDamage" has lowered "Current HP"), detects the hit that kills, and writes kills, deaths and
 * team kills on ARixePlayerState. Also keeps ARixePlayerState::RixeTeam equal to the pawn's "Team Byte".
 * Team score and victory stay in the Blueprints; this class only counts for the scoreboard.
 */
UCLASS()
class FPS_API URixeScoreTracker : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	/** Server: every death that can still count, once per pawn, in the server's event order. */
	FRixeOnDeath OnDeath;

	/** Server: the weapon behind a hit's damage causer (projectile, weapon or pawn), or None. */
	FName WeaponOf(const AActor* DamageCauser) const;

protected:
	/** Game and PIE worlds only (not the editor world). */
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	void Watch(AActor* Actor);
	void RefreshTeams();

	UFUNCTION()
	void HandleDamage(AActor* DamagedActor, float Damage, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser);

	/** Runs before HandleDamage for the same hit. */
	UFUNCTION()
	void HandleRadialDamage(AActor* DamagedActor, float Damage, const UDamageType* DamageType, FVector Origin, const FHitResult& HitInfo,
		AController* InstigatedBy, AActor* DamageCauser);

	/** A projectile is owned by the shooter's pawn and does not know its weapon: remembered when it is spawned. */
	void RememberShot(const AActor* Actor);

	/** A player left. Their pawn is already gone after a lost connection: the hits are found by player state. */
	void HandleLogout(AGameModeBase* Mode, AController* Exiting);

	struct FVictimState
	{
		TWeakObjectPtr<ARixePlayerState> Player;
		TWeakObjectPtr<ARixePlayerState> LastEnemy;
		double LastEnemyTime = -1000.0;
		bool bDead = false;
		/** For the death recap: health after the last hit or check (-1 unknown), and the hits of this life. */
		double LastHp = -1.0;
		bool bRadialHit = false;
		int32 DroppedHits = 0;
		TArray<FRixeRecapHit> Hits;
		/** For the assists: what each enemy player took in this life. */
		TArray<FRixeAssistRule::FPart> Parts;
	};
	/** Credits the assists of an elimination that Credited has just earned on this victim, and returns who got one. */
	TArray<ARixePlayerState*> AwardAssists(const FVictimState& State, const ARixePlayerState* Credited, int32 VictimTeam, const FString& VictimName) const;

	/** Distinctions (spec section 6): an elimination that has just been credited. */
	void CountForDistinctions(ARixePlayerState* Killer, int32 KillerTeam, ARixePlayerState* Victim, const TArray<ARixePlayerState*>& Helpers);
	/** A player's number in this match, given the first time it is asked for; 0 for a bot or nobody. */
	int32 MatchKeyOf(ARixePlayerState* Player);
	/** Once, when the match is over: chosen among the players still here, then sent to every PC. */
	void PublishDistinctions(ARixeGameState& GameState);
	FRixeDistinctionBook Book;
	FRixeMatchKeys MatchKeys;
	bool bDistinctionsPublished = false;

	TMap<TWeakObjectPtr<const AActor>, FName> ShotWeapons;
	TMap<TWeakObjectPtr<APawn>, FVictimState> Victims;
	FDelegateHandle SpawnHandle;
	FDelegateHandle LogoutHandle;
	FTimerHandle TeamTimer;
	/** The elimination that ended the match on the score limit has been counted: nothing else counts. */
	bool bDecidingDeathCounted = false;
};

/** Non-interactive overlay: both teams' players with eliminations, deaths and ping. */
UCLASS()
class FPS_API URixeScoreboardWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Test only: draw the scoreboard even when Tab is up (console rixe.scoreboard.Show 1). */
	static bool IsForcedVisible();

protected:
	virtual void NativeConstruct() override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
};

/** Adds the scoreboard overlay to each local player's screen (same pattern as the match clock). */
UCLASS()
class FPS_API URixeScoreboardSubsystem : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

public:
	virtual void PlayerControllerChanged(APlayerController* NewPlayerController) override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** The rows this machine would draw for one team (0 red, 1 blue), sorted; AllTeams for everyone (Gun Game). */
	static constexpr int32 AllTeams = -2;
	static void GatherRows(const UWorld* World, const APlayerController* LocalPC, int32 Team, TArray<FRixeScoreRow>& OutRows);

private:
	/** Test only (rixe.scoreboard.LogEvery N): logs the rows seen on this machine every N seconds. */
	bool LogTick(float DeltaTime);

	UPROPERTY(Transient)
	TObjectPtr<URixeScoreboardWidget> Widget;
	FTSTicker::FDelegateHandle LogHandle;
	double NextLogTime = 0.0;
};
