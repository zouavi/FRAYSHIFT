// RIXE scoreboard: per-player eliminations and deaths of the current match, shown while Tab is held and at the
// end of the match (spec 012 "score et fin de partie", spec 019 E first step; scoring rule:
// DECISIONS_GAMEPLAY_2026-11-25.md section 2).
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "Subsystems/WorldSubsystem.h"
#include "Containers/Ticker.h"
#include "RixeScoreboard.generated.h"

class APawn;
class APlayerState;
class ARixePlayerState;
class UDamageType;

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

	/** True when two known teams differ. */
	static bool AreEnemies(int32 TeamA, int32 TeamB) { return TeamA >= 0 && TeamB >= 0 && TeamA != TeamB; }
};

/** One scoreboard row (display data only). */
struct FRixeScoreRow
{
	FString Name;
	int32 Kills = 0;
	int32 Deaths = 0;
	int32 PingMs = 0;
	bool bLocal = false;
	bool bBot = false;

	/** Most kills first, then fewest deaths, then name: a stable order for the same numbers. */
	static void Sort(TArray<FRixeScoreRow>& Rows);
};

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

protected:
	/** Game and PIE worlds only (not the editor world). */
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	void Watch(AActor* Actor);
	void RefreshTeams();

	UFUNCTION()
	void HandleDamage(AActor* DamagedActor, float Damage, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser);

	struct FVictimState
	{
		TWeakObjectPtr<ARixePlayerState> LastEnemy;
		double LastEnemyTime = -1000.0;
		bool bDead = false;
	};
	TMap<TWeakObjectPtr<APawn>, FVictimState> Victims;
	FDelegateHandle SpawnHandle;
	FTimerHandle TeamTimer;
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

	/** The rows this machine would draw for one team (0 red, 1 blue), sorted. */
	static void GatherRows(const UWorld* World, const APlayerController* LocalPC, int32 Team, TArray<FRixeScoreRow>& OutRows);

private:
	/** Test only (rixe.scoreboard.LogEvery N): logs the rows seen on this machine every N seconds. */
	bool LogTick(float DeltaTime);

	UPROPERTY(Transient)
	TObjectPtr<URixeScoreboardWidget> Widget;
	FTSTicker::FDelegateHandle LogHandle;
	double NextLogTime = 0.0;
};
