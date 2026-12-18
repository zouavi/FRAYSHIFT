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
		World->GetTimerManager().ClearTimer(SyncTimer);
		if (URixeScoreTracker* Tracker = World->GetSubsystem<URixeScoreTracker>())
		{
			Tracker->OnDeath.Remove(DeathHandle);
		}
	}
	Super::Deinitialize();
}

void URixeGunGameDirector::SyncPlayers()
{
	const AGameStateBase* GS = GetWorld() ? GetWorld()->GetGameState() : nullptr;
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
	for (const FString& Player : Now)
	{
		if (!Present.Contains(Player))
		{
			Match.Join(Player);
		}
	}
	for (const FString& Player : Present)
	{
		if (!Now.Contains(Player))
		{
			Match.Leave(Player);
		}
	}
	Present = MoveTemp(Now);

	const ARixeGameState* RGS = Cast<ARixeGameState>(GS);
	if (RGS && RGS->IsTimeUp() && Match.IsRunning())
	{
		Match.TimeUp();
		UE_LOG(LogRixeGunGameDirector, Log, TEXT("Gun Game time up: winners %s."), *FString::Join(Match.GetWinners(), TEXT(", ")));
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
	const bool bByPlayer = !Killer.IsEmpty() && Killer != Victim;
	const ERixeGunGameDeath Cause = bByPlayer ? ERixeGunGameDeath::Weapon : ERixeGunGameDeath::Suicide;
	const FName Weapon = bByPlayer ? WeaponOf(Death.DamageCauser) : NAME_None;
	const uint64 Tick = GFrameCounter;
	const bool bCounted = Match.ReportDeath(Victim, bByPlayer ? Killer : FString(), Cause, Weapon, Tick);
	const FRixeGunGamePlayer* KillerState = bByPlayer ? Match.Find(Killer) : nullptr;
	const FRixeGunGamePlayer* VictimState = Match.Find(Victim);
	UE_LOG(LogRixeGunGameDirector, Log, TEXT("Gun Game death: %s by %s with %s, counted %d; killer step %d, victim step %d%s."),
		*Victim, bByPlayer ? *Killer : TEXT("-"), *Weapon.ToString(), bCounted ? 1 : 0,
		KillerState ? KillerState->Step + 1 : 0, VictimState ? VictimState->Step + 1 : 0,
		Match.IsOver() ? TEXT(", match over") : TEXT(""));
}
