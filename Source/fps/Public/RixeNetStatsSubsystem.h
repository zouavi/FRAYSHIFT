// RIXE phase 2 item 5: periodic network measurement for the multi-machine tests.
#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "RixeNetStatsSubsystem.generated.h"

/** What the player is told about their own connection to the host (spec 35.3). */
enum class ERixeLinkWarning : uint8
{
	None,
	/** Packets are lost in one direction or the other. */
	Loss,
	/** The delay is high. */
	Delay,
	/** The delay keeps changing. */
	Variation,
	/** Nothing at all has arrived for a while. */
	Silent,
};

/** One measurement of the connection, taken once a second. */
struct FRixeLinkSample
{
	float DelayMs = 0.f;
	float JitterMs = 0.f;
	/** The worse of the two directions, 0 to 100. */
	float LossPct = 0.f;
};

/**
 * Decides from a window of measurements whether the player should be warned: one bad second is not a bad connection,
 * and the warning only goes away after a whole good window, so it does not flicker. The limits are starting values,
 * to be tuned with real Internet games. Display only: nothing in the game rules reads this.
 */
struct FPS_API FRixeLinkQuality
{
	static constexpr int32 Window = 5;
	/** Bad seconds out of the last Window needed to warn. */
	static constexpr int32 BadToWarn = 3;
	static constexpr float BadDelayMs = 200.f;
	static constexpr float BadJitterMs = 40.f;
	static constexpr float BadLossPct = 5.f;
	/** The host normally sends many packets a second. */
	static constexpr double SilentSeconds = 3.0;

	/** What this measurement alone says. Loss comes first: it hurts most and explains the others. */
	static ERixeLinkWarning Judge(const FRixeLinkSample& Sample);

	/** Adds one measurement, with the time since anything arrived, and returns the warning to show now. */
	ERixeLinkWarning Add(const FRixeLinkSample& Sample, double SecondsSinceReceive);
	void Reset();
	ERixeLinkWarning Current() const { return Shown; }

	/** Text for the HUD, empty for None. */
	static FString TextFor(ERixeLinkWarning Warning);

private:
	/** Oldest first. */
	TArray<ERixeLinkWarning> Last;
	ERixeLinkWarning Shown = ERixeLinkWarning::None;
};

/**
 * When rixe.net.LogStats is above 0, logs every that many seconds one line per
 * network connection of the game world (the server connection on a client, every
 * client connection on a listen host): round-trip time, jitter, packet loss and
 * throughput, as measured by the engine (UNetConnection). Off by default; read-only,
 * it changes nothing in the game or the network traffic. No address is logged, only
 * the connection index (privacy, spec 27.7 and 87.2).
 *
 * It also watches this machine's own connection to the host and keeps the warning that the match clock overlay shows.
 */
UCLASS()
class FPS_API URixeNetStatsSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Warning about this machine's connection to the host; None for a host, offline and while a map loads. */
	ERixeLinkWarning GetLinkWarning() const { return Link.Current(); }

private:
	bool Tick(float DeltaTime);
	void WatchLink();

	FRixeLinkQuality Link;

	FTSTicker::FDelegateHandle TickerHandle;
	double NextLogTime = 0.0;
};
