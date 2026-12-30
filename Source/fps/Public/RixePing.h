// Contextual team pings (section 46.1): what a player chooses to show to the team, for a short time.
// The client sends only the kind. The server finds the place from the sender's own view, checks the match, the sender
// and the rate, and gives the ping to the human players of the sender's team only.
#pragma once

#include "CoreMinimal.h"
#include "Engine/NetSerialization.h"
#include "RixePing.generated.h"

class APawn;
class APlayerController;
class APlayerState;
class ARixePlayerState;

/** The order is part of the network messages: add new kinds before Count only. */
UENUM()
enum class ERixePing : uint8
{
	/** Short press: the server chooses Enemy when a living enemy is in clear sight at the aim point, else Here. */
	Auto,
	Here,
	Enemy,
	/** A supposition: nobody has confirmed an enemy there. */
	Danger,
	Help,
	Regroup,
	Defend,
	Reloading,
	WellPlayed,
	Thanks,
	Count UMETA(Hidden)
};

USTRUCT()
struct FPS_API FRixePing
{
	GENERATED_BODY()

	UPROPERTY()
	ERixePing Kind = ERixePing::Here;

	/** Where the thing was when the ping was sent: it never follows an enemy. */
	UPROPERTY()
	FVector_NetQuantize Location = FVector::ZeroVector;

	UPROPERTY()
	TObjectPtr<APlayerState> Sender = nullptr;
};

/** Anti-spam: a short gap between two pings, and a limit over a longer window. */
struct FPS_API FRixePingRate
{
	static constexpr double Gap = 0.5;
	static constexpr double Window = 10.0;
	static constexpr int32 MaxInWindow = 4;

	/** True, and the ping is counted, when it may be sent now. */
	bool Allow(double Now);

private:
	TArray<double, TInlineAllocator<4>> Times;
};

namespace RixePings
{
	/** Farthest place a ping can point at, in centimetres. */
	inline constexpr double Range = 10000.0;

	/** Half angle, in degrees, inside which an enemy counts as aimed at. */
	inline constexpr double AimAngle = 2.5;

	/** What the wheel offers, clockwise from the top. */
	FPS_API TConstArrayView<ERixePing> Wheel();

	/** Seconds a marker stays: an enemy moves, so that one goes first. */
	FPS_API float Life(ERixePing Kind);

	/** 1, then down to 0 at the end of its life. */
	FPS_API float Opacity(ERixePing Kind, double Age);

	FPS_API FText Label(ERixePing Kind);

	/** The kind the server really sends. An enemy nobody can see becomes a possible danger. */
	FPS_API ERixePing Resolve(ERixePing Asked, bool bEnemyInSight);

	/** The wheel's sector under a direction (X right, Y down), or -1 while it is too close to the centre. */
	FPS_API int32 Sector(const FVector2D& Direction, int32 Count, double DeadZone);

	/** 0 red, 1 blue, -1 unknown. */
	FPS_API int32 TeamOf(const APawn* Pawn);
	FPS_API bool IsAlive(const APawn* Pawn);

	/** True when the match runs in teams and its world is not the lobby. */
	FPS_API bool InTeamMatch(const UWorld* World);

	/** Server: the ping of this player, or false when there is nothing to send. */
	FPS_API bool Make(const APlayerController& Sender, ERixePing Asked, FRixePing& Out);

	/** Server: gives it to the human players of the sender's team, the sender included. */
	FPS_API void Send(const APlayerController& Sender, const FRixePing& Ping);
}
