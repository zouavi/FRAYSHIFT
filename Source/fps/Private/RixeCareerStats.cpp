#include "RixeCareerStats.h"
#include "RixeTrial.h"
#include "RixeLocalProfileSubsystem.h"
#include "RixeMatchClock.h"
#include "RixePlayerState.h"
#include "RixeScoreboard.h"
#include "Misc/ConfigCacheIni.h"
#include "EngineUtils.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"

namespace RixeCareerCounters
{
	const TCHAR* const MatchesPlayed = TEXT("matches_played");
	const TCHAR* const Wins = TEXT("wins");
	const TCHAR* const Losses = TEXT("losses");
	const TCHAR* const Draws = TEXT("draws");
	const TCHAR* const Deaths = TEXT("deaths");
	const TCHAR* const Kills = TEXT("kills");
	const TCHAR* const Assists = TEXT("assists");
	const TCHAR* const Contribution = TEXT("contribution");
	const TCHAR* const Xp = TEXT("xp");

	FString ForGunGame(const FString& Counter)
	{
		return TEXT("gungame_") + Counter;
	}

	int64 XpFor(const FString& Counter)
	{
		if (Counter == Kills)
		{
			return XpPerKill;
		}
		if (Counter == MatchesPlayed)
		{
			return XpPerMatch;
		}
		return Counter == Wins ? XpWinBonus : 0;
	}

	int64 Level(int64 TotalXp)
	{
		return 1 + FMath::Max<int64>(0, TotalXp) / XpPerLevel;
	}

	void Record(URixeLocalProfileSubsystem& Profile, const TArray<FString>& Entries)
	{
		TMap<FString, int64> Deltas;
		int64 Earned = 0;
		for (const FString& Name : Entries)
		{
			++Deltas.FindOrAdd(Name);
			Earned += XpFor(Name);
		}
		if (Earned > 0)
		{
			Deltas.FindOrAdd(Xp) += Earned;
		}
		Profile.AddToCountersInBackground(MoveTemp(Deltas));	// one save for the lot
	}
}

FString FRixeCareerStatsTracker::ResultCounter(int32 WinningTeam, int32 LocalTeam)
{
	if (WinningTeam < 1 || WinningTeam > 3)
	{
		return FString();
	}
	if (WinningTeam == 3)
	{
		return RixeCareerCounters::Draws;
	}
	if (LocalTeam != 0 && LocalTeam != 1)
	{
		return FString();
	}
	return WinningTeam == LocalTeam + 1 ? RixeCareerCounters::Wins : RixeCareerCounters::Losses;
}

void FRixeCareerStatsTracker::Observe(int32 WinningTeam, uint32 PawnKey, int32 Team, bool bHpKnown, double Hp, TArray<FString>& OutCounters)
{
	const bool bRunning = WinningTeam == 0;

	if (PawnKey != 0)
	{
		if (bRunning)
		{
			bParticipated = true;	// a player who arrives after the end did not play this match
		}
		if (Team == 0 || Team == 1)
		{
			LastTeam = Team;
		}
	}

	if (PawnKey != 0 && bHpKnown)
	{
		if (PawnKey != TrackedPawn)
		{
			TrackedPawn = PawnKey;
			bAliveSeen = false;
			bDeathCounted = false;
		}
		if (Hp > 0.0)
		{
			bAliveSeen = true;
		}
		else if (bAliveSeen && !bDeathCounted && bRunning)
		{
			bDeathCounted = true;
			++DeathsCounted;
			OutCounters.Add(RixeCareerCounters::Deaths);
		}
	}

	if (!bRunning && !bMatchCounted && bParticipated)
	{
		const FString Result = ResultCounter(WinningTeam, LastTeam);
		if (!Result.IsEmpty())	// a team result needs the player's team; a draw does not
		{
			bMatchCounted = true;
			OutCounters.Add(RixeCareerCounters::MatchesPlayed);
			OutCounters.Add(Result);
		}
	}
}

void FRixeCareerStatsTracker::ObserveKills(uint32 PlayerStateKey, int32 Kills, TArray<FString>& OutCounters)
{
	if (PlayerStateKey == 0)
	{
		return;
	}
	if (PlayerStateKey != KillsStateKey)
	{
		KillsStateKey = PlayerStateKey;
		LastKills = Kills;	// baseline: earlier kills are never credited
		return;
	}
	for (int32 i = LastKills; i < Kills; ++i)
	{
		OutCounters.Add(RixeCareerCounters::Kills);
	}
	LastKills = Kills;
}

void FRixeCareerStatsTracker::ObserveAssists(uint32 PlayerStateKey, int32 Assists, TArray<FString>& OutCounters)
{
	if (PlayerStateKey == 0)
	{
		return;
	}
	if (PlayerStateKey == AssistsStateKey)
	{
		for (int32 i = LastAssists; i < Assists; ++i)
		{
			OutCounters.Add(RixeCareerCounters::Assists);
		}
	}
	AssistsStateKey = PlayerStateKey;
	LastAssists = Assists;
}

void FRixeCareerStatsTracker::ObserveDeaths(uint32 PlayerStateKey, int32 BoardDeaths, bool bRunning, TArray<FString>& OutCounters)
{
	if (PlayerStateKey == 0)
	{
		return;
	}
	if (PlayerStateKey != DeathsStateKey)
	{
		DeathsStateKey = PlayerStateKey;
		DeathsBaseline = BoardDeaths;
		DeathsCounted = 0;
		return;
	}
	if (!bRunning && bParticipated && !bDecidingDeathCounted && BoardDeaths > DeathsBaseline + DeathsCounted)
	{
		bDecidingDeathCounted = true;
		OutCounters.Add(RixeCareerCounters::Deaths);
	}
}

void URixeCareerStatsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<URixeLocalProfileSubsystem>();
	TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &URixeCareerStatsSubsystem::Tick), 0.1f);
}

void URixeCareerStatsSubsystem::Deinitialize()
{
	FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
	CommitMatch();
	if (const URixeLocalProfileSubsystem* Profile = GetGameInstance()->GetSubsystem<URixeLocalProfileSubsystem>())
	{
		Profile->GetMatches();	// waits for the write
	}
	Super::Deinitialize();
}

namespace
{
	/** Health of a pawn from its Blueprint variable "Current HP" (any numeric type). False when it is missing. */
	bool ReadPawnHealth(const APawn* Pawn, double& OutHp)
	{
		const FNumericProperty* Prop = Pawn ? CastField<FNumericProperty>(Pawn->GetClass()->FindPropertyByName(TEXT("Current HP"))) : nullptr;
		if (!Prop)
		{
			return false;
		}
		const void* Value = Prop->ContainerPtrToValuePtr<void>(Pawn);
		OutHp = Prop->IsFloatingPoint() ? Prop->GetFloatingPointPropertyValue(Value) : static_cast<double>(Prop->GetSignedIntPropertyValue(Value));
		return true;
	}

	/** Blueprint variable "Team Byte" of a pawn (0 red, 1 blue), or -1. */
	int32 ReadPawnTeam(const APawn* Pawn)
	{
		const FByteProperty* Prop = Pawn ? FindFProperty<FByteProperty>(Pawn->GetClass(), TEXT("Team Byte")) : nullptr;
		return Prop ? static_cast<int32>(Prop->GetPropertyValue_InContainer(Pawn)) : -1;
	}
}

void URixeCareerStatsSubsystem::SampleBots(const UWorld& World, double Now)
{
	const APawn* Mine = LastPawn.Get();
	if (Now < NextBotSample || !Mine)
	{
		return;
	}
	NextBotSample = Now + 1.0;
	// Every player has the same pawn class and every bot another one. A dead bot is replaced only once its body is gone.
	int32 Bots = 0;
	for (TActorIterator<APawn> It(&World); It; ++It)
	{
		Bots += ReadPawnTeam(*It) >= 0 && !It->IsA(Mine->GetClass()) && !It->GetPlayerState();
	}
	if (RecentBots.Num() == BotSamples)
	{
		RecentBots.RemoveAt(0);
	}
	RecentBots.Add(Bots);
}

void URixeCareerStatsSubsystem::CommitMatch()
{
	URixeLocalProfileSubsystem* Profile = PendingMatch.IsSet() ? GetGameInstance()->GetSubsystem<URixeLocalProfileSubsystem>() : nullptr;
	if (Profile)
	{
		FRixeMatchRecord& Match = PendingMatch.GetValue();
		if (!Match.bGunGame)
		{
			Match.Contribution = FRixeContribution::Points(Match.Kills, Match.Assists, Match.Result == TEXT('w'));
			Profile->AddToCountersInBackground({ { RixeCareerCounters::Contribution, Match.Contribution } });
		}
		Match.Sanitize();
		UE_LOG(LogTemp, Log, TEXT("[RIXE Matches] finished: %s"), *Match.ToLine().Replace(TEXT("\t"), TEXT(" ")));
		Profile->AddMatchInBackground(Match);
	}
	PendingMatch.Reset();
}

bool URixeCareerStatsSubsystem::Tick(float DeltaTime)
{
	UGameInstance* GI = GetGameInstance();
	ULocalPlayer* LP = GI ? GI->GetFirstGamePlayer() : nullptr;
	UWorld* World = LP ? LP->GetWorld() : nullptr;
	ARixeGameState* GS = World ? World->GetGameState<ARixeGameState>() : nullptr;
	if (!GS)
	{
		CommitMatch();
		return true;
	}
	if (TrackedGameState.Get() != GS)
	{
		CommitMatch();
		TrackedGameState = GS;
		Tracker.Reset();
		MatchSeenFrom = 0.0;
		RecentBots.Reset();
	}
	if (ARixeTrial::Enabled(World) || !GS->HasOfficiallyStarted()) return true;
	const APlayerController* PC = LP->GetPlayerController(World);
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (Pawn)
	{
		LastPawn = Pawn;
	}
	else
	{
		Pawn = LastPawn.Get();	// the controller may let go of the pawn at death while the corpse stays a moment
	}
	double Hp = 0.0;
	const bool bHpKnown = ReadPawnHealth(Pawn, Hp);

	const ARixePlayerState* PS = PC ? Cast<ARixePlayerState>(PC->PlayerState) : nullptr;
	int32 Result = GS->GetWinningTeam();
	int32 Team = ReadPawnTeam(Pawn);
	if (GS->bGunGame)
	{
		// Free-for-all: this player is "team 0", so a win of theirs reads 1 and a win of anyone else 2.
		Team = 0;
		if (Result != 0)
		{
			if (!PS)
			{
				return true;	// without the player's name the result is unknown: look again on the next tick
			}
			Result = URixeMatchLibrary::FreeForAllResultFor(GS->GunGameWinners, PS->GetPlayerName());
		}
	}

	TArray<FString> ToAdd;
	Tracker.Observe(Result, Pawn ? Pawn->GetUniqueID() : 0, Team, bHpKnown, Hp, ToAdd);
	if (PS)
	{
		Tracker.ObserveKills(PS->GetUniqueID(), PS->RixeKills, ToAdd);
		Tracker.ObserveAssists(PS->GetUniqueID(), PS->RixeAssists, ToAdd);
		Tracker.ObserveDeaths(PS->GetUniqueID(), PS->RixeDeaths, Result == 0, ToAdd);
	}
	const double Now = FPlatformTime::Seconds();
	if (Result == 0)
	{
		SampleBots(*World, Now);
	}
	if (MatchSeenFrom == 0.0 && Tracker.HasParticipated())
	{
		MatchSeenFrom = Now;
	}
	if (ToAdd.Contains(RixeCareerCounters::MatchesPlayed))
	{
		FRixeMatchRecord Match;
		Match.EndedUtc = FDateTime::UtcNow();
		GConfig->GetString(TEXT("/Script/EngineSettings.GeneralProjectSettings"), TEXT("ProjectVersion"), Match.GameVersion, GGameIni);
		Match.Map = UWorld::RemovePIEPrefix(World->GetMapName());
		Match.bGunGame = GS->bGunGame;
		Match.Side = Tracker.GetLastTeam();
		Match.Result = ToAdd.Contains(RixeCareerCounters::Wins) ? TEXT('w') : ToAdd.Contains(RixeCareerCounters::Losses) ? TEXT('l') : TEXT('d');
		Match.Seconds = FMath::RoundToInt32(Now - MatchSeenFrom);
		Match.Humans = 0;
		for (const APlayerState* Other : GS->PlayerArray)
		{
			Match.Humans += Other && !Other->IsABot();
		}
		for (const int32 Bots : RecentBots)
		{
			Match.Bots = FMath::Max(Match.Bots, Bots);
		}
		Match.bHosted = World->GetNetMode() != NM_Client;
		PendingMatch = Match;
		CommitMatchAt = Now + 1.5;	// the last elimination may arrive after the result
	}
	if (PendingMatch.IsSet())
	{
		if (PS)
		{
			PendingMatch->Kills = FMath::Max(PendingMatch->Kills, PS->RixeKills);
			PendingMatch->Deaths = FMath::Max(PendingMatch->Deaths, PS->RixeDeaths);
			PendingMatch->Assists = FMath::Max(PendingMatch->Assists, PS->RixeAssists);
		}
		if (Now >= CommitMatchAt)
		{
			CommitMatch();
		}
	}
	if (GS->bGunGame)
	{
		// Kept apart from career stats, kills and XP (DECISIONS_GUN_GAME_2026-12-15).
		for (FString& Counter : ToAdd)
		{
			Counter = RixeCareerCounters::ForGunGame(Counter);
		}
	}
	if (ToAdd.Num() > 0)
	{
		if (URixeLocalProfileSubsystem* Profile = GI->GetSubsystem<URixeLocalProfileSubsystem>())
		{
			RixeCareerCounters::Record(*Profile, ToAdd);
		}
	}
	return true;
}
