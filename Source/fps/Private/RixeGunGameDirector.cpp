// RIXE Gun Game server director (issue #262).
#include "RixeGunGameDirector.h"

#include "RixeMatchClock.h"
#include "RixePlayerState.h"
#include "RixeScoreboard.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogRixeGunGameDirector, Log, All);

FName FRixeGunGameNames::WeaponFromClassName(const FString& ClassName)
{
	static const FString Prefix(TEXT("BP_Rixe_"));
	if (!ClassName.StartsWith(Prefix))
	{
		return NAME_None;
	}
	FString Name = ClassName.Mid(Prefix.Len());
	Name.RemoveFromEnd(TEXT("_C"));
	int32 Cut = INDEX_NONE;
	if (Name.FindChar(TEXT('_'), Cut))
	{
		Name.LeftInline(Cut);	// a numbered instance name such as BP_Rixe_SMG_C_3
	}
	return Name.IsEmpty() ? NAME_None : FName(*Name);
}

bool FRixeGunGameNames::IsRequested(const FString& Options)
{
	if (!UGameplayStatics::HasOption(Options, TEXT("GunGame")))
	{
		return false;
	}
	const FString Value = UGameplayStatics::ParseOption(Options, TEXT("GunGame"));
	return Value.IsEmpty() || Value == TEXT("1") || Value.Equals(TEXT("true"), ESearchCase::IgnoreCase);
}

int32 FRixeGunGameNames::ResultValue(int32 NumWinners)
{
	return NumWinners == 1 ? ARixeGameState::FreeForAllWin : 3;
}

TOptional<ERixeGunGameDeath> FRixeGunGameNames::CauseOf(const FString& Victim, const FString& Killer, bool bKilledByOtherPawn)
{
	if (!Killer.IsEmpty() && Killer != Victim)
	{
		return ERixeGunGameDeath::Weapon;
	}
	if (Killer.IsEmpty() && bKilledByOtherPawn)
	{
		return {};
	}
	return ERixeGunGameDeath::Suicide;
}

bool URixeGunGameDirector::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void URixeGunGameDirector::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	const AGameModeBase* Mode = InWorld.GetAuthGameMode();
	if (InWorld.GetNetMode() == NM_Client || !Mode || !FRixeGunGameNames::IsRequested(Mode->OptionsString))
	{
		return;
	}
	const URixeGunGameSettings* Settings = GetDefault<URixeGunGameSettings>();
	if (!Match.Start(Settings->WeaponSequence))
	{
		UE_LOG(LogRixeGunGameDirector, Warning, TEXT("Gun Game requested, but the weapon ladder is empty or invalid: off."));
		return;
	}
	if (ARixeGameState* RGS = InWorld.GetGameState<ARixeGameState>())
	{
		RGS->bGunGame = true;	// before the match rules are applied: no team score limit in free-for-all
	}
	if (URixeScoreTracker* Tracker = InWorld.GetSubsystem<URixeScoreTracker>())
	{
		DeathHandle = Tracker->OnDeath.AddUObject(this, &URixeGunGameDirector::HandleDeath);
	}
	InWorld.GetTimerManager().SetTimer(SyncTimer, FTimerDelegate::CreateUObject(this, &URixeGunGameDirector::SyncPlayers), 0.5f, true);
	UE_LOG(LogRixeGunGameDirector, Log, TEXT("Gun Game on: %d steps."), Match.NumSteps());
}

void URixeGunGameDirector::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearAllTimersForObject(this);
		if (URixeScoreTracker* Tracker = World->GetSubsystem<URixeScoreTracker>())
		{
			Tracker->OnDeath.Remove(DeathHandle);
		}
	}
	Super::Deinitialize();
}

void URixeGunGameDirector::SyncPlayers()
{
	AGameStateBase* GS = GetWorld() ? GetWorld()->GetGameState() : nullptr;
	if (!GS)
	{
		return;
	}
	TSet<FString> Now;
	for (const APlayerState* PS : GS->PlayerArray)
	{
		if (PS && !PS->IsInactive() && !PS->GetPlayerName().IsEmpty())
		{
			Now.Add(PS->GetPlayerName());
		}
	}
	bool bChanged = false;
	for (const FString& Player : Now)
	{
		if (!Present.Contains(Player))
		{
			Match.Join(Player);
			bChanged = true;
		}
	}
	for (const FString& Player : Present)
	{
		if (!Now.Contains(Player))
		{
			Match.Leave(Player);
			bChanged = true;
		}
	}
	Present = MoveTemp(Now);

	ARixeGameState* RGS = Cast<ARixeGameState>(GS);
	if (RGS && !RGS->bGunGame)
	{
		RGS->bGunGame = true;
		RGS->ForceNetUpdate();
	}
	if (bChanged)
	{
		PublishStandings();
	}
}

void URixeGunGameDirector::HandleTimeUp()
{
	// Refresh presence first: a player who left since the last sync cannot win on time.
	SyncPlayers();
	if (Match.IsRunning())
	{
		Match.TimeUp();
		UE_LOG(LogRixeGunGameDirector, Log, TEXT("Gun Game time up: winners %s."), *FString::Join(Match.GetWinners(), TEXT(", ")));
	}
	FinishMatch();
}

void URixeGunGameDirector::FinishMatch()
{
	UWorld* World = GetWorld();
	if (bFinished || !Match.IsOver() || !World)
	{
		return;
	}
	if (!Match.IsResultFinal(GFrameCounter))
	{
		// Still the tick of the winning kill: another last-weapon kill in this tick makes a draw.
		World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateUObject(this, &URixeGunGameDirector::FinishMatch));
		return;
	}
	bFinished = true;
	PublishStandings();
	ARixeGameState* RGS = World->GetGameState<ARixeGameState>();
	if (!RGS)
	{
		UE_LOG(LogRixeGunGameDirector, Error, TEXT("Gun Game over, but the game state is not a RIXE game state: match not ended."));
		return;
	}
	const TArray<FString>& Winners = Match.GetWinners();
	RGS->GunGameWinners = Winners;
	const bool bEnded = RGS->EndMatch(FRixeGunGameNames::ResultValue(Winners.Num()));
	const FString Outcome = Winners.Num() == 1 ? Winners[0] + TEXT(" wins") : FString::Printf(TEXT("draw (%s)"), *FString::Join(Winners, TEXT(", ")));
	UE_LOG(LogRixeGunGameDirector, Log, TEXT("Gun Game over: %s%s."), *Outcome, bEnded ? TEXT("") : TEXT(", match already over"));
}

void URixeGunGameDirector::PublishStandings()
{
	UWorld* World = GetWorld();
	if (ARixeGameState* RGS = World ? World->GetGameState<ARixeGameState>() : nullptr)
	{
		RGS->GunGameStandings = Match.GetStandings();
		RGS->ForceNetUpdate();
	}
}

FName URixeGunGameDirector::WeaponOf(const AActor* DamageCauser)
{
	for (const AActor* Actor = DamageCauser; Actor; Actor = Actor->GetOwner())
	{
		const FName Weapon = FRixeGunGameNames::WeaponFromClassName(Actor->GetClass()->GetName());
		if (!Weapon.IsNone())
		{
			return Weapon;
		}
	}
	return NAME_None;
}

void URixeGunGameDirector::HandleDeath(const FRixeDeathEvent& Death)
{
	if (!Match.IsRunning() && !Match.IsOver())
	{
		return;
	}
	SyncPlayers();	// a player who joined since the last sync
	const FString Victim = Death.VictimPS ? Death.VictimPS->GetPlayerName() : FString();
	if (Victim.IsEmpty())
	{
		return;	// bots are not Gun Game players
	}
	const FString Killer = Death.KillerPS ? Death.KillerPS->GetPlayerName() : FString();
	// The tracker leaves KillerPawn empty for a fall or the victim's own damage.
	const TOptional<ERixeGunGameDeath> Cause = FRixeGunGameNames::CauseOf(Victim, Killer, Death.KillerPawn != nullptr);
	if (!Cause.IsSet())
	{
		const FRixeGunGamePlayer* State = Match.Find(Victim);
		UE_LOG(LogRixeGunGameDirector, Log, TEXT("Gun Game death: %s by a bot, no step change; victim step %d."), *Victim, State ? State->Step + 1 : 0);
		return;
	}
	const bool bByPlayer = Cause.GetValue() == ERixeGunGameDeath::Weapon;
	const FName Weapon = bByPlayer ? WeaponOf(Death.DamageCauser) : NAME_None;
	const uint64 Tick = GFrameCounter;
	const bool bCounted = Match.ReportDeath(Victim, bByPlayer ? Killer : FString(), Cause.GetValue(), Weapon, Tick);
	const FRixeGunGamePlayer* KillerState = bByPlayer ? Match.Find(Killer) : nullptr;
	const FRixeGunGamePlayer* VictimState = Match.Find(Victim);
	UE_LOG(LogRixeGunGameDirector, Log, TEXT("Gun Game death: %s by %s with %s, counted %d; killer step %d, victim step %d%s."),
		*Victim, bByPlayer ? *Killer : TEXT("-"), *Weapon.ToString(), bCounted ? 1 : 0,
		KillerState ? KillerState->Step + 1 : 0, VictimState ? VictimState->Step + 1 : 0,
		Match.IsOver() ? TEXT(", match over") : TEXT(""));
	if (bCounted)
	{
		PublishStandings();
	}
	if (Match.IsOver() && !bFinished)
	{
		// Waits for the end of this tick: another last-weapon kill in the same tick makes a draw.
		GetWorld()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateUObject(this, &URixeGunGameDirector::FinishMatch));
	}
}
