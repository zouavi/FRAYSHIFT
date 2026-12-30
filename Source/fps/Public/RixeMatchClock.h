// RIXE team deathmatch standard (owner decision of 3 Dec 2026): first team to 100 eliminations, or the higher
// score after 10 minutes; equal scores at the end of the time are an official draw (spec 70: no random winner).
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "GameFramework/GameStateBase.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "RixeDistinctions.h"
#include "RixeGunGame.h"
#include "RixeMatchClock.generated.h"

/**
 * C++ parent of BP_RixeGameState: the server-run match clock.
 *
 * The score, WinningTeam (0 = running, 1 = red, 2 = blue, 3 = draw, 4 = one player won a free-for-all) and the chat
 * log stay Blueprint variables of
 * BP_RixeGameState; the score limit, the score-limit victory and the restart stay in BP_RixeMatchRules (placed in
 * the map). When the match starts, the server finds that rules actor, applies the test overrides and publishes the
 * score limit. An eight-second isolated warm-up starts once every connected player has loaded the map (20 s at most), then ends the match when the time runs out: the higher score wins, equal scores
 * are a draw, and the rules' RestartMatch runs 6 s later, exactly as after a score-limit victory.
 */
UCLASS()
class FPS_API ARixeGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	static constexpr double WarmupSeconds = 8.0;

	/** Zero while loading, positive server deadline during practice, negative once released.
	 * Only the authority releases play. A local clock estimate must never unlock scoring. */
	UPROPERTY(Replicated)
	double WarmupEnd = 0.0;

	UFUNCTION(BlueprintPure, Category = "RIXE|Match")
	bool HasOfficiallyStarted() const { return WarmupEnd < 0.0; }

	/** Modes with their own timers (including solo attempts) start timing and recording here. */
	FSimpleMulticastDelegate OnOfficialStart;
	static bool InPrematch(const UWorld* World);
	static bool CanSharePractice(bool bFreeForAll, bool bSelf, int32 ViewerTeam, int32 SubjectTeam);
	bool CanObserve(const APawn* Viewer, const APawn* Subject) const;
	virtual void PostInitializeComponents() override;

	/** Match length in seconds (0 = no time limit). Standard team deathmatch: 600. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "RIXE|Match")
	double MatchTimeLimit = 600.0;

	/** Server world time (GetServerWorldTimeSeconds) at which the match time runs out; 0 = no time limit, or not started. */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "RIXE|Match")
	double MatchEndTime = 0.0;

	/** Score that wins the match, for display (the rule itself is BP_RixeMatchRules.ScoreLimit). */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "RIXE|Match")
	int32 MatchScoreLimit = 0;

	/** Seconds left (rounded up), or -1 without a time limit or while players are still loading. */
	UFUNCTION(BlueprintPure, Category = "RIXE|Match")
	int32 GetRemainingSeconds() const;

	/** Reads the Blueprint WinningTeam variable (0 when the match is running or the variable is missing). */
	int32 GetWinningTeam() const;

	/** Server: true once the match time ran out, so the result did not come from an elimination. */
	bool IsTimeUp() const { return bTimeUp; }

	/** WinningTeam value when one player wins a free-for-all match (Gun Game); GunGameWinners names that player. */
	static constexpr int32 FreeForAllWin = 4;

	/** True on a Gun Game server (?GunGame): free-for-all, no team score limit (spec 52). */
	UPROPERTY(ReplicatedUsing=OnRep_HudRules, BlueprintReadOnly, Category = "RIXE|Gun Game")
	bool bGunGame = false;

	/** Server: this match is a Gun Game. The HUD of the host follows at once, the others with the replication. */
	void SetGunGame();

	/** Gun Game standings, best first; the server updates them after every counted death and when players come or go. */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "RIXE|Gun Game")
	TArray<FRixeGunGameStanding> GunGameStandings;

	/** The weapons of the running Gun Game match, first step first (the host's list, whatever the client's settings say). */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "RIXE|Gun Game")
	TArray<FName> GunGameLadder;

	/** Gun Game winners once the match is over: one name, or several for a draw. */
	UPROPERTY(Replicated, BlueprintReadOnly, Category = "RIXE|Gun Game")
	TArray<FString> GunGameWinners;

	/** Distinctions of the match that has just ended (URixeScoreTracker); empty while it runs, or when nobody earned one. */
	UPROPERTY(Replicated)
	TArray<FRixeDistinction> Distinctions;

	/**
	 * Server: ends the running match with a WinningTeam value (1 to 4), sets the rules' bMatchOver and restarts the
	 * match or returns to the private lobby 6 s later. False when the match is already over or the value is 0.
	 */
	bool EndMatch(int32 Result);

	/** The server decides the destination. Clients may receive it before or after HUD creation. */
	UPROPERTY(ReplicatedUsing=OnRep_HudRules)
	bool bReturnToLobby = false;

	/** What the match changes in WBP_RixeHUD: the end banner of a lobby match, and no team scores or team name in a Gun Game. */
	void ApplyToHud(UUserWidget& Hud) const;

	/** Chat note on every PC: Player dropped out and has Seconds to come back, or is back (0). See URixeRejoinSubsystem. */
	UFUNCTION(NetMulticast, Reliable)
	void MulticastRejoinNotice(const FString& Player, int32 Seconds);

	virtual void BeginPlay() override;
	virtual void Destroyed() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	UFUNCTION()
	void OnRep_HudRules();

	void ServerTick();
	void FinishWarmup();
	void WatchPracticeActor(AActor* Actor);
	void FilterPractice();
	FDelegateHandle PracticeSpawn;
	FDelegateHandle PracticeDispatch;
	FDelegateHandle PracticePostTick;
	TArray<TWeakObjectPtr<AActor>> PracticeActors;
	TArray<TWeakObjectPtr<AActor>> SuspendedPickups;
	bool ApplyRules();
	bool PlayersReady() const;
	void StartClock();
	void OnTimeUp();
	void EndOnTime();
	void CheckScoreRestart();
	void RestartAfterEnd();
	int32 ReadInt(const UObject* Obj, FName Name, bool& bFound) const;

	FTimerHandle TickHandle;
	FTimerHandle EndHandle;
	FTimerHandle RestartHandle;
	TWeakObjectPtr<AActor> Rules;
	bool bTimeUp = false;
	int32 StartAttempts = 0;
	double RulesAppliedAt = 0.0;
};

/** Match helpers shared by the game state, the overlay and WBP_RixeHUD. */
UCLASS()
class FPS_API URixeMatchLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** End-of-match banner for a WinningTeam value (empty while the match runs). */
	UFUNCTION(BlueprintPure, Category = "RIXE|Match")
	static FString EndBannerText(int32 WinningTeam);

	/** Gun Game end banner: "VICTOIRE DE <name>" with the name as the player wrote it for one winner, the draw banner for several, empty for none. */
	UFUNCTION(BlueprintPure, Category = "RIXE|Gun Game")
	static FString GunGameEndText(const TArray<FString>& Winners);

	/** Gun Game lines for one player while the match runs: step and weapon, next weapon, best opponent. Empty when the player is not in the standings. */
	UFUNCTION(BlueprintPure, Category = "RIXE|Gun Game")
	static TArray<FString> GunGameHudLines(const TArray<FRixeGunGameStanding>& Standings, const TArray<FName>& Ladder, const FString& Player);

	/** Final Gun Game table, best first: "1. Ana : palier 8/8, 9 éliminations". */
	UFUNCTION(BlueprintPure, Category = "RIXE|Gun Game")
	static TArray<FString> GunGameResultLines(const TArray<FRixeGunGameStanding>& Standings, int32 Steps);

	/** Gun Game end result seen by one player, as a WinningTeam value for team 0: 1 = sole winner, 3 = tied winner or no winner, 2 = lost. */
	static int32 FreeForAllResultFor(const TArray<FString>& Winners, const FString& Player);

	/** Result when the time runs out: 1 = red wins, 2 = blue wins, 3 = draw (equal scores). */
	static int32 TimeUpResult(int32 RedScore, int32 BlueScore);

	/** The rules' score limit (at least 1), or the test override rixe.match.ScoreLimit (non-Shipping builds only). */
	static int32 ResolveScoreLimit(int32 RulesValue);

	/** The time limit in seconds (0 = none), or the test override rixe.match.TimeLimit (non-Shipping builds only). */
	static double ResolveTimeLimit(double DefaultSeconds);

	/** True when the match time may start: somebody is ready and nobody is loading, or the wait lasted long enough. */
	static bool CanStartClock(int32 Ready, int32 Loading, double WaitedSeconds);

	/** "9:41" style text for a number of seconds (negative = empty). */
	static FString FormatClock(int32 Seconds);
};

/** Non-interactive overlay at the top centre of the screen: time left and score limit; in Gun Game, the player's step and, at the end, the winner and the final table. */
UCLASS()
class FPS_API URixeMatchClockWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeConstruct() override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
};

/** Adds the match clock overlay to each local player's screen (same pattern as the crosshair overlay). */
UCLASS()
class FPS_API URixeMatchClockSubsystem : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

public:
	virtual void PlayerControllerChanged(APlayerController* NewPlayerController) override;

private:
	UPROPERTY(Transient)
	TObjectPtr<URixeMatchClockWidget> Widget;
};
