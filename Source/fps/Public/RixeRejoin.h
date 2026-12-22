// RIXE phase 3: coming back after a lost connection (spec 26, "Déconnexion, période de grâce").
#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Engine/EngineBaseTypes.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "UObject/WeakObjectPtr.h"
#include "RixeRejoin.generated.h"

class AController;
class AGameModeBase;
class APlayerController;
struct FWorldContext;

/** Grace period, set per mode ([/Script/fps.RixeRejoinSettings] in DefaultGame.ini). */
UCLASS(Config = Game, DefaultConfig)
class FPS_API URixeRejoinSettings : public UObject
{
	GENERATED_BODY()

public:
	/** Team deathmatch: seconds during which the place of a player who dropped out is kept (0 = not kept). */
	UPROPERTY(Config)
	int32 GraceSeconds = 120;

	/** The same for a Gun Game. */
	UPROPERTY(Config)
	int32 GunGameGraceSeconds = 120;

	/** Player side: seconds between two attempts to come back. */
	UPROPERTY(Config)
	int32 RetrySeconds = 5;

	int32 GraceFor(bool bGunGame) const { return FMath::Clamp(bGunGame ? GunGameGraceSeconds : GraceSeconds, 0, 600); }
};

/** What the server knew of a player when they dropped out. Nothing in it comes from the player's own game. */
struct FRixeRejoinRecord
{
	FString Name;
	int32 Team = -1;
	int32 Kills = 0;
	int32 Deaths = 0;
	int32 Assists = 0;
	int32 TeamKills = 0;
	/** Network address, to limit the places kept per address and for a ban while away. Memory only, never shown. */
	FString Address;
	/** The world of that match: team and counters only come back in the same one. Null when they belong to an older match. */
	TWeakObjectPtr<const UObject> Match;
	double LeftAt = 0.0;
	double Deadline = 0.0;
};

/** Host side: the places kept, by private code seat. A seat is a secret between the host and one player: no RIXE log line holds one. */
class FPS_API FRixeRejoinDesk
{
public:
	/** Places kept at most for one network address, so that one person cannot fill the match with absent players. */
	static constexpr int32 MaxPerAddress = 2;
	/** Seconds without a packet from a player from which their departure is a lost connection. Someone who quits is heard until the end. */
	static constexpr double LostAfter = 5.0;

	/**
	 * True for a lost connection, false for someone who quits. Seconds without a packet from the player, since the host's
	 * last regular check, and since the host came back from a freeze. A frozen host reads what the players sent meanwhile,
	 * their farewell included, only once it runs again: they look heard just now although it is the host that was away.
	 */
	static bool IsDropOut(double Silence, double SinceCheck, double SinceFreeze);

	/** The player of this seat dropped out. Record.LeftAt and Deadline are set here. False (nothing kept) without a seat, a grace period or with too many places for this address. */
	bool Leave(const FString& Seat, FRixeRejoinRecord Record, double Now, double Grace);
	/** The player of this seat is back: gives the record, once, if the grace period is not over. */
	bool Return(const FString& Seat, double Now, FRixeRejoinRecord& Out);
	/** Places kept for other players than the one of this seat. */
	int32 Reserved(const FString& ExceptSeat, double Now) const;
	/** True when this name (compared like player names) belongs to an absent player. */
	bool IsNameKept(const FString& Skeleton, double Now) const;
	/** The host removes an absent player (kick, ban): gives their seat and record. */
	bool Remove(const FString& Name, double Now, FString& OutSeat, FRixeRejoinRecord& Out);
	void Reset() { Records.Reset(); }

	/** The old team is given back only when that does not widen the gap between the two teams. */
	static bool KeepsTeam(int32 Team, int32 OwnCount, int32 OtherCount);

private:
	TMap<FString, FRixeRejoinRecord> Records;
};

/** Player side: when to try again, and when to give up. */
class FPS_API FRixeRejoinClient
{
public:
	/** True when an answer or an error leaves a chance that the next attempt works. */
	static bool IsWorthRetrying(ENetworkFailure::Type Type, const FString& Error);

	/** The match connection failed. True when this starts a series of attempts to this address. */
	bool Lost(ENetworkFailure::Type Type, const FString& Error, const FString& URL, double Now, double Length, double Retry);
	/** An attempt failed. True when another one follows; otherwise the series is over. */
	bool AttemptFailed(ENetworkFailure::Type Type, const FString& Error, double Now);
	/** True once per attempt, when its time has come. Never once the time is up. */
	bool Due(double Now);
	/** The time to come back is over. */
	bool IsOver(double Now) const { return IsActive() && Now >= Deadline; }
	/** Back in the match. A new loss within ShortReturn seconds goes on with the same time limit. */
	void Back(double Now) { Target.Reset(); BackAt = Now; }
	void Stop() { Target.Reset(); BackAt = -1000.0; }

	bool IsActive() const { return !Target.IsEmpty(); }
	const FString& GetTarget() const { return Target; }
	int32 GetAttempts() const { return Attempts; }

	static constexpr double ShortReturn = 30.0;

private:
	FString Target;		// empty = no series running
	double Deadline = 0.0;
	double NextAt = 0.0;
	double Interval = 5.0;
	double RefusedAt = -1000.0;	// last failure that must not be followed by an attempt
	double BackAt = -1000.0;	// last time a series brought the player back
	int32 Attempts = 0;
};

/**
 * Host: when the guest of a private code drops out of a match, keeps their place, name, team and counters for the grace
 * period and tells everybody. The same seat gets them back at login, then spawns like anyone else: position, health
 * and weapons are not restored. Nobody is ever removed to make room, and a kicked player gets nothing.
 * Player: after a lost connection, goes back to the same host by itself until it answers no or the time is up.
 */
UCLASS()
class FPS_API URixeRejoinSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Host: a player is in, with the private code seat of their connection (empty without one). Before the team balancing. */
	void HandlePostLogin(APlayerController* Player, const FString& Seat);
	/** Host: places kept for other players than the one of this seat. */
	int32 ReservedPlaces(const FString& ExceptSeat) const;
	bool IsNameKept(const FString& Skeleton) const;
	/** Host: hosting stopped, a new private game starts, or the code was revoked. */
	void ForgetPlaces() { Desk.Reset(); }
	/** Host: gives up the place of an absent player, by name. */
	bool RemoveAbsent(const FString& Name, FString& OutSeat, FRixeRejoinRecord& Out);

	/**
	 * Player: a connection failed. Note is the explanation about to be shown; it is replaced when attempts start and
	 * emptied when another attempt follows. Returns true when a series of attempts just ended.
	 */
	bool HandleFailure(ENetworkFailure::Type Type, const FString& Error, bool bConnecting, FString& Note);
	/** Player: does something else (joins another game, "/join stop"). True when attempts were running. bCancel also ends the attempt under way. */
	bool StopRetrying(bool bCancel = false);

	/**
	 * What this world is now, not what it is about to become: UWorld::GetNetMode() already says "client" for the offline
	 * menu map while a connection is only being tried.
	 */
	static ENetMode ModeOf(const UWorld* World);

	/** Chat note for everybody: Seconds left to come back, or 0 when the player is back. */
	static FString NoticeText(const FString& Player, int32 Seconds);

private:
	void HandleLogout(AGameModeBase* GameMode, AController* Exiting);
	/** Player: any other map opened during an attempt ends it before that map loads. */
	void HandlePreLoadMap(const FWorldContext& Context, const FString& Map);
	void Tick();
	/** The engine reloads the menu map after each failed attempt, which would close the menu and the chat: not while already there. */
	void StayOnHomeMap() const;
	bool RestoreTeam(APlayerController* Player, int32 Team) const;

	FRixeRejoinDesk Desk;
	FRixeRejoinClient Client;
	bool bLeftMatch = false;	// player: the lost match is unloaded, so a client world means "back"
	FString HomeMap;	// player: the offline map shown after the loss
	FDelegateHandle LogoutHandle;
	FDelegateHandle PreLoadHandle;
	FTSTicker::FDelegateHandle TickHandle;
	double CheckedAt = 0.0;	// host: last regular check, about every second
	double FreezeEndedAt = -UE_BIG_NUMBER;	// host: end of the last gap of LostAfter or more between two checks
};
