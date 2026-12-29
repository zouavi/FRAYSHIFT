#include "RixeNetStatsSubsystem.h"

#include "Engine/GameInstance.h"
#include "Engine/NetConnection.h"
#include "Engine/NetDriver.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/App.h"

DEFINE_LOG_CATEGORY_STATIC(LogRixeNet, Log, All);

static TAutoConsoleVariable<float> CVarRixeNetLogStats(
	TEXT("rixe.net.LogStats"),
	0.f,
	TEXT("Seconds between network measurement log lines (RTT, jitter, loss, throughput) per connection. 0 = off."),
	ECVF_Default);

ERixeLinkWarning FRixeLinkQuality::Judge(const FRixeLinkSample& Sample)
{
	if (Sample.LossPct >= BadLossPct)
	{
		return ERixeLinkWarning::Loss;
	}
	if (Sample.DelayMs >= BadDelayMs)
	{
		return ERixeLinkWarning::Delay;
	}
	return Sample.JitterMs >= BadJitterMs ? ERixeLinkWarning::Variation : ERixeLinkWarning::None;
}

ERixeLinkWarning FRixeLinkQuality::Add(const FRixeLinkSample& Sample, double SecondsSinceReceive)
{
	if (SecondsSinceReceive >= SilentSeconds)
	{
		// The other numbers are old by now: they start again when packets arrive.
		Last.Reset();
		return Shown = ERixeLinkWarning::Silent;
	}
	if (Shown == ERixeLinkWarning::Silent)
	{
		Shown = ERixeLinkWarning::None;
	}
	Last.Add(Judge(Sample));
	if (Last.Num() > Window)
	{
		Last.RemoveAt(0);
	}
	int32 Bad = 0;
	ERixeLinkWarning Latest = ERixeLinkWarning::None;
	for (const ERixeLinkWarning One : Last)
	{
		if (One != ERixeLinkWarning::None)
		{
			++Bad;
			Latest = One;
		}
	}
	if (Bad >= BadToWarn)
	{
		Shown = Latest;
	}
	else if (Bad == 0 && Last.Num() == Window)
	{
		Shown = ERixeLinkWarning::None;
	}
	return Shown;
}

void FRixeLinkQuality::Reset()
{
	Last.Reset();
	Shown = ERixeLinkWarning::None;
}

FString FRixeLinkQuality::TextFor(ERixeLinkWarning Warning)
{
	switch (Warning)
	{
	case ERixeLinkWarning::Loss: return NSLOCTEXT("RixeNetStatsSubsystem", "LabelUnstableConnectionPacketLoss543", "CONNEXION INSTABLE : DONNÉES PERDUES").ToString();
	case ERixeLinkWarning::Delay: return NSLOCTEXT("RixeNetStatsSubsystem", "LabelSlowConnectionHighPing544", "CONNEXION LENTE : PING ÉLEVÉ").ToString();
	case ERixeLinkWarning::Variation: return NSLOCTEXT("RixeNetStatsSubsystem", "LabelUnstableConnectionJitter545", "CONNEXION INSTABLE : PING IRRÉGULIER").ToString();
	case ERixeLinkWarning::Silent: return NSLOCTEXT("RixeNetStatsSubsystem", "LabelHostNotResponding546", "L'HÔTE NE RÉPOND PLUS").ToString();
	default: return FString();
	}
}

void URixeNetStatsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	// Once a second: watch the connection, and check whether logging is due, so the CVar can be changed at run time.
	TickerHandle = FTSTicker::GetCoreTicker().AddTicker(
		FTickerDelegate::CreateUObject(this, &URixeNetStatsSubsystem::Tick), 1.0f);
}

void URixeNetStatsSubsystem::Deinitialize()
{
	FTSTicker::GetCoreTicker().RemoveTicker(TickerHandle);
	Super::Deinitialize();
}

static void LogConnection(const TCHAR* Role, int32 Index, const UNetConnection* Conn)
{
	UE_LOG(LogRixeNet, Log,
		TEXT("NetStats role=%s conn=%d rtt_ms=%.1f jitter_ms=%.1f in_loss_pct=%.2f out_loss_pct=%.2f in_lost=%d out_lost=%d in_pkts=%d out_pkts=%d in_Bps=%d out_Bps=%d"),
		Role, Index,
		Conn->AvgLag * 1000.f,
		Conn->GetAverageJitterInMS(),
		Conn->GetInLossPercentage().GetAvgLossPercentage() * 100.f,
		Conn->GetOutLossPercentage().GetAvgLossPercentage() * 100.f,
		Conn->InTotalPacketsLost, Conn->OutTotalPacketsLost,
		Conn->InTotalPackets, Conn->OutTotalPackets,
		Conn->InBytesPerSecond, Conn->OutBytesPerSecond);
}

void URixeNetStatsSubsystem::WatchLink()
{
	const UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	const UNetDriver* Driver = World && !World->IsInSeamlessTravel() ? World->GetNetDriver() : nullptr;
	const UNetConnection* Server = Driver ? Driver->ServerConnection : nullptr;
	const APlayerController* PC = Server ? GetGameInstance()->GetFirstLocalPlayerController() : nullptr;
	const ERixeLinkWarning Before = Link.Current();
	if (!PC || !PC->PlayerState)
	{
		Link.Reset();	// not in a match as a client, or still loading it
	}
	else
	{
		FRixeLinkSample Sample;
		Sample.DelayMs = Server->AvgLag * 1000.f;
		Sample.JitterMs = Server->GetAverageJitterInMS();
		Sample.LossPct = 100.f * FMath::Max(Server->GetInLossPercentage().GetAvgLossPercentage(), Server->GetOutLossPercentage().GetAvgLossPercentage());
		// The engine sets the receive time on the connection's first tick.
		Link.Add(Sample, Server->LastReceiveRealtime > 0.0 ? FPlatformTime::Seconds() - Server->LastReceiveRealtime : 0.0);
	}
	if (Link.Current() != Before)
	{
		const FString Text = FRixeLinkQuality::TextFor(Link.Current());
		UE_LOG(LogRixeNet, Log, TEXT("Connection warning: %s"), Text.IsEmpty() ? TEXT("none") : *Text);
	}
}

bool URixeNetStatsSubsystem::Tick(float /*DeltaTime*/)
{
	WatchLink();
	const float Interval = CVarRixeNetLogStats.GetValueOnGameThread();
	if (Interval <= 0.f)
	{
		return true;
	}
	const double Now = FPlatformTime::Seconds();
	if (Now < NextLogTime)
	{
		return true;
	}
	NextLogTime = Now + Interval;

	const UWorld* World = GetGameInstance() ? GetGameInstance()->GetWorld() : nullptr;
	const UNetDriver* Driver = World ? World->GetNetDriver() : nullptr;
	if (!Driver)
	{
		return true;
	}
	if (const UNetConnection* Server = Driver->ServerConnection)
	{
		LogConnection(TEXT("client"), 0, Server);
	}
	for (int32 i = 0; i < Driver->ClientConnections.Num(); ++i)
	{
		if (const UNetConnection* Conn = Driver->ClientConnections[i])
		{
			LogConnection(TEXT("host"), i, Conn);
		}
	}
	return true;
}
