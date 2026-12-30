// RIXE scoreboard: server-side kill/death credit and the Tab overlay.
#include "RixeScoreboard.h"
#include "RixePresentation.h"
#include "RixeReflect.h"

#include "RixeGunGameDirector.h"
#include "RixeMatchClock.h"
#include "RixePlayerState.h"
#include "RixePrivateCodeSubsystem.h"
#include "RixeTeamColours.h"
#include "Brushes/SlateColorBrush.h"
#include "Engine/GameInstance.h"
#include "UObject/StructOnScope.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Engine/NetConnection.h"
#include "GameFramework/Controller.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "InputCoreTypes.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "TimerManager.h"
#include "UObject/UnrealType.h"

DEFINE_LOG_CATEGORY_STATIC(LogRixeScore, Log, All);

#if !UE_BUILD_SHIPPING
static TAutoConsoleVariable<int32> CVarRixeScoreboardShow(TEXT("rixe.scoreboard.Show"), 0,
	TEXT("Test only: 1 = draw the scoreboard without holding Tab."), ECVF_Default);
static TAutoConsoleVariable<float> CVarRixeScoreboardLogEvery(TEXT("rixe.scoreboard.LogEvery"), 0.f,
	TEXT("Test only: every N seconds, log the scoreboard rows this machine sees (0 = off)."), ECVF_Default);
#endif

namespace RixeScore
{
	static const FName TeamByte(TEXT("Team Byte"));
	static const FName CurrentHp(TEXT("Current HP"));
	static const FName MaxHp(TEXT("Max HP"));

	/** Blueprint variable "Team Byte" of a pawn (0 red, 1 blue), or -1. */
	static int32 ReadPawnTeam(const APawn* Pawn)
	{
		const FByteProperty* Prop = RixeReflect::Find<FByteProperty>(Pawn, TeamByte);
		return Prop ? static_cast<int32>(Prop->GetPropertyValue_InContainer(Pawn)) : -1;
	}

	static bool ReadPawnNumber(const APawn* Pawn, FName Name, double& Out)
	{
		const FNumericProperty* Prop = RixeReflect::Find<FNumericProperty>(Pawn, Name);
		if (!Prop)
		{
			return false;
		}
		const void* Value = Prop->ContainerPtrToValuePtr<void>(Pawn);
		Out = Prop->IsFloatingPoint() ? Prop->GetFloatingPointPropertyValue(Value) : static_cast<double>(Prop->GetSignedIntPropertyValue(Value));
		return true;
	}

	bool ReadPawnHealth(const APawn* Pawn, double& OutHp)
	{
		return ReadPawnNumber(Pawn, CurrentHp, OutHp);
	}

	/** The project's exploding projectiles are the "Grenade" ones (URixeAudioSubsystem::IsBulletClass uses the same rule). */
	static bool IsExplosive(const AActor* DamageCauser)
	{
		for (const UClass* Class = DamageCauser ? DamageCauser->GetClass() : nullptr; Class; Class = Class->GetSuperClass())
		{
			if (Class->GetName().Contains(TEXT("Grenade")))
			{
				return true;
			}
		}
		return false;
	}

	/** Name of a weapon class: BP_Rixe_SMG_C gives SMG, and a bot's template weapon BP_ShooterWeapon_Rifle_C gives Rifle. */
	static FName ShotWeaponName(const FString& ClassName)
	{
		FString Name = ClassName;
		if (!Name.RemoveFromStart(TEXT("BP_ShooterWeapon_")))
		{
			return FRixeGunGameNames::WeaponFromClassName(ClassName);
		}
		Name.RemoveFromEnd(TEXT("_C"));
		return Name.IsEmpty() ? NAME_None : FName(*Name);
	}

	/** Blueprint int variable of the game state (RedScore, BlueScore), or -1. */
	static int32 ReadGameStateInt(const AActor* GS, const TCHAR* Name)
	{
		const FIntProperty* Prop = RixeReflect::Find<FIntProperty>(GS, Name);
		return Prop ? Prop->GetPropertyValue_InContainer(GS) : -1;
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Rules

FRixeKillCredit::EOutcome FRixeKillCredit::Decide(int32 VictimTeam, int32 AttackerTeam, bool bAttackerIsVictim, bool bRecentEnemy)
{
	if (!bAttackerIsVictim && AreEnemies(VictimTeam, AttackerTeam))
	{
		return EOutcome::EnemyKill;
	}
	if (!bAttackerIsVictim && VictimTeam >= 0 && AttackerTeam == VictimTeam)
	{
		return EOutcome::TeamKill;	// nobody scores, even with recent enemy damage
	}
	// Suicide, fall, environment or an attacker of unknown team.
	return bRecentEnemy ? EOutcome::LastEnemyKill : EOutcome::DeathOnly;
}

bool FRixeKillCredit::CanBeDecidingDeath(int32 WinningTeam, bool bTimeUp, int32 VictimTeam)
{
	return !bTimeUp && ((WinningTeam == 1 && VictimTeam == 1) || (WinningTeam == 2 && VictimTeam == 0));
}

void FRixeAssistRule::Add(TArray<FPart>& Parts, ARixePlayerState* Player, double Lost, double Now)
{
	if (!Player || Lost <= 0.0)
	{
		return;
	}
	FPart* Part = Parts.FindByPredicate([Player](const FPart& P) { return P.Player.Get() == Player; });
	if (!Part)
	{
		Part = &Parts.AddDefaulted_GetRef();
		Part->Player = Player;
	}
	Part->Lost += Lost;
	Part->LastTime = Now;
}

TArray<ARixePlayerState*> FRixeAssistRule::Pick(const TArray<FPart>& Parts, const ARixePlayerState* Credited, double Now)
{
	double Total = 0.0;
	TArray<FPart> Earned;
	for (const FPart& Part : Parts)
	{
		Total += Part.Lost;
		if (Part.Player.IsValid() && Part.Player.Get() != Credited && Now - Part.LastTime <= Window)
		{
			Earned.Add(Part);
		}
	}
	Earned.RemoveAll([Total](const FPart& Part) { return Part.Lost < MinShare * Total; });
	Earned.StableSort([](const FPart& A, const FPart& B) { return A.Lost > B.Lost; });
	TArray<ARixePlayerState*> Out;
	for (int32 I = 0; I < FMath::Min(Earned.Num(), MaxPerDeath); ++I)
	{
		Out.Add(Earned[I].Player.Get());
	}
	return Out;
}

void FRixeScoreRow::Sort(TArray<FRixeScoreRow>& Rows)
{
	Rows.Sort([](const FRixeScoreRow& A, const FRixeScoreRow& B)
	{
		if (A.Step != B.Step)
		{
			return A.Step > B.Step;
		}
		if (A.Points != B.Points)
		{
			return A.Points > B.Points;
		}
		if (A.Kills != B.Kills)
		{
			return A.Kills > B.Kills;
		}
		if (A.Deaths != B.Deaths)
		{
			return A.Deaths < B.Deaths;
		}
		return A.Name.Compare(B.Name, ESearchCase::IgnoreCase) < 0;
	});
}

// ---------------------------------------------------------------------------------------------------------------
// Server tracker

bool URixeScoreTracker::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void URixeScoreTracker::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (InWorld.GetNetMode() == NM_Client)
	{
		return;	// clients only read the replicated counters
	}
	SpawnHandle = InWorld.AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateUObject(this, &URixeScoreTracker::Watch));
	for (TActorIterator<APawn> It(&InWorld); It; ++It)
	{
		Watch(*It);
	}
	LogoutHandle = FGameModeEvents::OnGameModeLogoutEvent().AddUObject(this, &URixeScoreTracker::HandleLogout);
	InWorld.GetTimerManager().SetTimer(TeamTimer, FTimerDelegate::CreateUObject(this, &URixeScoreTracker::RefreshTeams), 0.5f, true);
}

void URixeScoreTracker::Deinitialize()
{
	FGameModeEvents::OnGameModeLogoutEvent().Remove(LogoutHandle);
	if (UWorld* World = GetWorld())
	{
		World->RemoveOnActorSpawnedHandler(SpawnHandle);
		World->GetTimerManager().ClearTimer(TeamTimer);
	}
	Victims.Reset();
	ShotWeapons.Reset();
	Super::Deinitialize();
}

void URixeScoreTracker::Watch(AActor* Actor)
{
	if (ARixeGameState::InPrematch(GetWorld())) return;
	if (APawn* Pawn = Cast<APawn>(Actor))
	{
		Pawn->OnTakeAnyDamage.AddUniqueDynamic(this, &URixeScoreTracker::HandleDamage);
		Pawn->OnTakeRadialDamage.AddUniqueDynamic(this, &URixeScoreTracker::HandleRadialDamage);
	}
	else
	{
		RememberShot(Actor);
	}
}

void URixeScoreTracker::RememberShot(const AActor* Actor)
{
	const APawn* Shooter = Actor ? Cast<APawn>(Actor->GetOwner()) : nullptr;
	const UObject* Item = nullptr;
	for (const FName Variable : { FName(TEXT("Current Weapon")), FName(TEXT("Weapon")) })	// a player's, then a bot's
	{
		const FObjectPropertyBase* Held = Item ? nullptr : RixeReflect::Find<FObjectPropertyBase>(Shooter, Variable);
		Item = Held ? Held->GetObjectPropertyValue_InContainer(Shooter) : Item;
	}
	const FName Weapon = Item ? RixeScore::ShotWeaponName(Item->GetClass()->GetName()) : NAME_None;
	// A weapon given to the pawn names itself.
	if (!Weapon.IsNone() && RixeScore::ShotWeaponName(Actor->GetClass()->GetName()).IsNone())
	{
		ShotWeapons.Add(Actor, Weapon);
	}
}

FName URixeScoreTracker::WeaponOf(const AActor* DamageCauser) const
{
	if (const FName* Shot = ShotWeapons.Find(DamageCauser))
	{
		return *Shot;
	}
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

void URixeScoreTracker::HandleRadialDamage(AActor* DamagedActor, float Damage, const UDamageType* DamageType, FVector Origin,
	const FHitResult& HitInfo, AController* InstigatedBy, AActor* DamageCauser)
{
	if (APawn* Victim = Cast<APawn>(DamagedActor))
	{
		Victims.FindOrAdd(Victim).bRadialHit = true;
	}
}

void URixeScoreTracker::RefreshTeams()
{
	const UWorld* World = GetWorld();
	const AGameStateBase* GS = World ? World->GetGameState() : nullptr;
	if (!GS)
	{
		return;
	}
	for (APlayerState* PS : GS->PlayerArray)
	{
		ARixePlayerState* RPS = Cast<ARixePlayerState>(PS);
		// Known early, so that a place kept after a lost connection has it too.
		MatchKeyOf(RPS);
		const int32 Team = RPS ? RixeScore::ReadPawnTeam(RPS->GetPawn()) : -1;
		if (Team >= 0 && RPS->RixeTeam != Team)
		{
			RPS->RixeTeam = Team;
		}
		// Healing between two hits must not hide part of the next one; full health makes the old hits irrelevant.
		APawn* Pawn = RPS ? RPS->GetPawn() : nullptr;
		double Hp = 0.0, MaxHp = 0.0;
		if (Pawn && RixeScore::ReadPawnHealth(Pawn, Hp) && Hp > 0.0)
		{
			FVictimState& State = Victims.FindOrAdd(Pawn);
			State.LastHp = Hp;
			if ((!State.Hits.IsEmpty() || !State.Parts.IsEmpty()) && RixeScore::ReadPawnNumber(Pawn, RixeScore::MaxHp, MaxHp) && Hp >= MaxHp)
			{
				State.Hits.Reset();
				State.DroppedHits = 0;
				State.Parts.Reset();
			}
		}
	}
	for (auto It = ShotWeapons.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			It.RemoveCurrent();
		}
	}
	for (auto It = Victims.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			It.RemoveCurrent();
		}
	}
	// The elimination that ends the match is counted in the same frame as its point, so it is already in.
	ARixeGameState* RGS = World->GetGameState<ARixeGameState>();
	if (RGS && !bDistinctionsPublished && RGS->GetWinningTeam() != 0)
	{
		PublishDistinctions(*RGS);
	}
}

void URixeScoreTracker::HandleDamage(AActor* DamagedActor, float Damage, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser)
{
	if (ARixeGameState::InPrematch(GetWorld())) return;
	APawn* Victim = Cast<APawn>(DamagedActor);
	UWorld* World = GetWorld();
	if (!Victim || !World)
	{
		return;
	}
	const ARixeGameState* RGS = World->GetGameState<ARixeGameState>();
	const int32 Winner = RGS ? RGS->GetWinningTeam() : 0;
	if (Winner != 0 && bDecidingDeathCounted)
	{
		return;	// match over: nothing counts until the restart
	}
	FVictimState& State = Victims.FindOrAdd(Victim);
	if (State.bDead)
	{
		return;
	}

	ARixePlayerState* VictimPS = Victim->GetPlayerState<ARixePlayerState>();
	const int32 VictimTeam = RixeScore::ReadPawnTeam(Victim);
	if (Winner != 0 && !FRixeKillCredit::CanBeDecidingDeath(Winner, RGS->IsTimeUp(), VictimTeam))
	{
		return;
	}

	// The attacker: the instigating controller, else the projectile's instigator or owner.
	const APawn* AttackerPawn = InstigatedBy ? InstigatedBy->GetPawn() : nullptr;
	if (!AttackerPawn && DamageCauser)
	{
		AttackerPawn = DamageCauser->GetInstigator();
		if (!AttackerPawn)
		{
			AttackerPawn = Cast<APawn>(DamageCauser->GetOwner());
		}
		if (!AttackerPawn)
		{
			AttackerPawn = Cast<APawn>(DamageCauser);
		}
	}
	ARixePlayerState* AttackerPS = InstigatedBy ? InstigatedBy->GetPlayerState<ARixePlayerState>() : nullptr;
	if (!AttackerPS && AttackerPawn)
	{
		AttackerPS = AttackerPawn->GetPlayerState<ARixePlayerState>();
	}
	int32 AttackerTeam = RixeScore::ReadPawnTeam(AttackerPawn);
	if (AttackerTeam < 0 && AttackerPS)
	{
		AttackerTeam = AttackerPS->RixeTeam;	// the attacker died before the projectile landed
	}
	const bool bAttackerIsVictim = (!AttackerPawn && !AttackerPS) || AttackerPawn == Victim || (AttackerPS && AttackerPS == VictimPS);

	State.Player = VictimPS;
	const double Now = World->GetTimeSeconds();
	const bool bEnemyHit = !bAttackerIsVictim && AttackerPS && FRixeKillCredit::AreEnemies(VictimTeam, AttackerTeam);
	if (bEnemyHit)
	{
		State.LastEnemy = AttackerPS;
		State.LastEnemyTime = Now;
	}

	double Hp = 1.0;
	const bool bHpKnown = RixeScore::ReadPawnHealth(Victim, Hp);
	const bool bArea = State.bRadialHit || RixeScore::IsExplosive(DamageCauser);
	State.bRadialHit = false;
	const bool bRecap = VictimPS && !VictimPS->IsABot();
	double Lost = 0.0;
	if (bHpKnown)
	{
		double Before = State.LastHp;
		if (Before < 0.0 && !RixeScore::ReadPawnNumber(Victim, RixeScore::MaxHp, Before))
		{
			Before = -1.0;
		}
		Lost = FRixeDeathRecap::HealthLost(Before, Hp, Damage);
		State.LastHp = Hp;
		if (bEnemyHit)
		{
			FRixeAssistRule::Add(State.Parts, AttackerPS, Lost, Now);
		}
	}
	if (bRecap && bHpKnown)
	{
		FRixeRecapHit Hit;
		Hit.Lost = static_cast<float>(Lost);
		Hit.LastTime = Now;
		Hit.bArea = bArea;
		const bool bOwnHit = AttackerPawn == Victim || (AttackerPS && AttackerPS == VictimPS);
		Hit.Source = bOwnHit ? ERixeHitSource::Self : (bAttackerIsVictim ? ERixeHitSource::World : ERixeHitSource::Player);
		if (Hit.Source != ERixeHitSource::World)
		{
			Hit.Weapon = WeaponOf(DamageCauser);
			// RixeApplyHit saves the same result used for damage before calling ApplyDamage.
			if (!bArea)
			{
				const auto* Target = RixeReflect::Find<FObjectPropertyBase>(DamageCauser, TEXT("RixeHitActorV"));
				const auto* Head = RixeReflect::Find<FBoolProperty>(DamageCauser, TEXT("RixeRecapHead"));
				if (Target && Head && Target->GetObjectPropertyValue_InContainer(DamageCauser) == Victim)
				{
					Hit.Zone = Head->GetPropertyValue_InContainer(DamageCauser) ? ERixeHitZone::Head : ERixeHitZone::Body;
				}
			}
		}
		if (Hit.Source == ERixeHitSource::Player)
		{
			Hit.Attacker = AttackerPS ? AttackerPS->GetPlayerName() : FString();
			Hit.Team = static_cast<int8>(FMath::Clamp(AttackerTeam, -1, 1));
			Hit.Metres = AttackerPawn ? static_cast<float>(FVector::Dist(AttackerPawn->GetActorLocation(), Victim->GetActorLocation()) / 100.0) : 0.f;
		}
		// A hit that took nothing (a teammate's, refused by the rules) is not a hit.
		if (Hit.Lost > 0.f || Hp <= 0.0)
		{
			FRixeDeathRecap::AddHit(State.Hits, State.DroppedHits, Hit);
		}
	}
	if (!bHpKnown || Hp > 0.0)
	{
		return;
	}
	State.bDead = true;
	bDecidingDeathCounted = Winner != 0;

	FRixeDeathEvent Death;
	Death.Victim = Victim;
	Death.VictimPS = VictimPS;
	Death.KillerPS = bAttackerIsVictim ? nullptr : AttackerPS;
	Death.KillerPawn = bAttackerIsVictim ? nullptr : AttackerPawn;
	Death.DamageCauser = DamageCauser;
	OnDeath.Broadcast(Death);

	const bool bRecentEnemy = FRixeKillCredit::FallGivesKill(RGS && RGS->bGunGame, State.LastEnemy.IsValid() ? Now - State.LastEnemyTime : -1.0);
	const FRixeKillCredit::EOutcome Outcome = FRixeKillCredit::Decide(VictimTeam, AttackerTeam, bAttackerIsVictim, bRecentEnemy);
	const FString VictimName = VictimPS ? VictimPS->GetPlayerName() : Victim->GetName();
	switch (Outcome)
	{
	case FRixeKillCredit::EOutcome::EnemyKill:
		if (AttackerPS) { ++AttackerPS->RixeKills; }
		if (VictimPS) { ++VictimPS->RixeDeaths; }
		CountForDistinctions(AttackerPS, AttackerTeam, VictimPS, AwardAssists(State, AttackerPS, VictimTeam, VictimName));
		break;
	case FRixeKillCredit::EOutcome::LastEnemyKill:
		++State.LastEnemy->RixeKills;
		if (VictimPS) { ++VictimPS->RixeDeaths; }
		CountForDistinctions(State.LastEnemy.Get(), State.LastEnemy->RixeTeam, VictimPS,
			AwardAssists(State, State.LastEnemy.Get(), VictimTeam, VictimName));
		break;
	case FRixeKillCredit::EOutcome::TeamKill:
		if (AttackerPS) { ++AttackerPS->RixeTeamKills; }
		break;
	case FRixeKillCredit::EOutcome::DeathOnly:
		if (VictimPS) { ++VictimPS->RixeDeaths; }
		break;
	}
	// Killed by a teammate too: the player did die.
	Book.CountDeath(MatchKeyOf(VictimPS));
	UE_LOG(LogRixeScore, Log, TEXT("Death of %s (team %d) by %s (team %d): outcome %d."),
		*VictimName, VictimTeam,
		AttackerPS ? *AttackerPS->GetPlayerName() : TEXT("-"), AttackerTeam, static_cast<int32>(Outcome));

	if (bRecap)
	{
		const bool bLastEnemy = Outcome == FRixeKillCredit::EOutcome::LastEnemyKill;
		VictimPS->ClientRixeDeathRecap(FRixeDeathRecap::Make(State.Hits, State.DroppedHits, Now,
			bLastEnemy ? State.LastEnemy->GetPlayerName() : FString()));
	}
}

TArray<ARixePlayerState*> URixeScoreTracker::AwardAssists(const FVictimState& State, const ARixePlayerState* Credited, int32 VictimTeam, const FString& VictimName) const
{
	TArray<ARixePlayerState*> Helpers;
	const UWorld* World = GetWorld();
	const ARixeGameState* RGS = World ? World->GetGameState<ARixeGameState>() : nullptr;
	if (!World || (RGS && RGS->bGunGame))
	{
		return Helpers;
	}
	for (ARixePlayerState* Helper : FRixeAssistRule::Pick(State.Parts, Credited, World->GetTimeSeconds()))
	{
		// Someone who has joined the victim's team since does not profit from it.
		if (!Helper->IsInactive() && FRixeKillCredit::AreEnemies(VictimTeam, Helper->RixeTeam))
		{
			++Helper->RixeAssists;
			Helpers.Add(Helper);
			UE_LOG(LogRixeScore, Log, TEXT("Assist of %s on %s."), *Helper->GetPlayerName(), *VictimName);
		}
	}
	return Helpers;
}

int32 URixeScoreTracker::MatchKeyOf(ARixePlayerState* Player)
{
	// After a restart, a player still loading keeps its state of the match before, with the number of that match.
	if (!Player || Player->IsABot() || Player->IsFromPreviousLevel())
	{
		return 0;
	}
	if (Player->RixeMatchKey == 0)
	{
		Player->RixeMatchKey = MatchKeys.Give(Player->RixeSeat);
	}
	return Player->RixeMatchKey;
}

void URixeScoreTracker::CountForDistinctions(ARixePlayerState* Killer, int32 KillerTeam, ARixePlayerState* Victim, const TArray<ARixePlayerState*>& Helpers)
{
	TArray<int32, TInlineAllocator<4>> HelperKeys;
	for (ARixePlayerState* Helper : Helpers)
	{
		HelperKeys.Add(MatchKeyOf(Helper));
	}
	Book.CountKill(MatchKeyOf(Killer), KillerTeam, MatchKeyOf(Victim), HelperKeys);
}

void URixeScoreTracker::PublishDistinctions(ARixeGameState& GameState)
{
	bDistinctionsPublished = true;
	TArray<FRixeDistinctionRule::FCandidate> Candidates;
	for (APlayerState* PS : GameState.PlayerArray)
	{
		ARixePlayerState* Player = Cast<ARixePlayerState>(PS);
		const int32 Key = Player && !Player->IsInactive() ? MatchKeyOf(Player) : 0;
		if (Key != 0 && !(GameState.bGunGame && FRixeDistinctionRule::HasGunGameTitle(GameState.GunGameWinners, Player->GetPlayerName())))
		{
			Candidates.Add({ Key, Player->GetPlayerName() });
		}
	}
	GameState.Distinctions = FRixeDistinctionRule::Pick(Book, Candidates, GameState.bGunGame);
	GameState.ForceNetUpdate();
	const TArray<FString> Lines = FRixeDistinctionRule::Lines(GameState.Distinctions);
	UE_LOG(LogRixeScore, Log, TEXT("Distinctions given: %s"), Lines.IsEmpty() ? TEXT("none") : *FString::Join(Lines, TEXT(" | ")));
}

/** The team point of a credited quit. The Blueprint adds a point to the opponents of the team it is given. */
static void GiveTeamPointAgainst(AGameModeBase* Mode, APawn* LeaverPawn, int32 LeaverTeam)
{
	// If the pawn is still there, the Blueprint must not give the same point a second time (RixeLogoutCredit).
	if (const FBoolProperty* Scored = LeaverPawn ? FindFProperty<FBoolProperty>(LeaverPawn->GetClass(), TEXT("RixeDeathScored")) : nullptr)
	{
		if (Scored->GetPropertyValue_InContainer(LeaverPawn))
		{
			return;
		}
		Scored->SetPropertyValue_InContainer(LeaverPawn, true);
	}
	UFunction* Fn = Mode->FindFunction(TEXT("IncrementTeamScore"));
	const FByteProperty* Team = nullptr;
	if (Fn)
	{
		TFieldIterator<FByteProperty> It(Fn);
		Team = It && It->HasAnyPropertyFlags(CPF_Parm) ? *It : nullptr;
	}
	if (!Team || (LeaverTeam != 0 && LeaverTeam != 1))
	{
		UE_LOG(LogRixeScore, Error, TEXT("No team point for a quit: IncrementTeamScore unusable or team %d unknown."), LeaverTeam);
		return;
	}
	FStructOnScope Params(Fn);
	Team->SetPropertyValue_InContainer(Params.GetStructMemory(), static_cast<uint8>(LeaverTeam));
	Mode->ProcessEvent(Fn, Params.GetStructMemory());
}

void URixeScoreTracker::HandleLogout(AGameModeBase* Mode, AController* Exiting)
{
	if (ARixeGameState::InPrematch(GetWorld())) return;
	const UWorld* World = GetWorld();
	// The event is shared by every world of the process (PIE), and bots never quit: they are removed.
	ARixePlayerState* LeaverPS = Exiting && Exiting->IsA<APlayerController>() ? Exiting->GetPlayerState<ARixePlayerState>() : nullptr;
	if (!World || !Mode || Mode->GetWorld() != World || !LeaverPS)
	{
		return;
	}
	const ARixeGameState* RGS = World->GetGameState<ARixeGameState>();
	const bool bMatchOver = RGS && RGS->GetWinningTeam() != 0;
	const bool bFreeForAll = RGS && RGS->bGunGame;
	// The controller has already lost its connection here, but the seat still knows it. Without a seat, no silence is known.
	const UGameInstance* GI = World->GetGameInstance();
	const URixePrivateCodeSubsystem* Codes = GI ? GI->GetSubsystem<URixePrivateCodeSubsystem>() : nullptr;
	const UNetConnection* Closing = Codes && !LeaverPS->RixeSeat.IsEmpty() ? Codes->ConnectionOf(LeaverPS->RixeSeat) : nullptr;
	const double Silent = Closing ? FPlatformTime::Seconds() - Closing->LastReceiveRealtime : 0.0;
	for (TPair<TWeakObjectPtr<APawn>, FVictimState>& Pair : Victims)
	{
		FVictimState& State = Pair.Value;
		ARixePlayerState* Enemy = State.LastEnemy.Get();
		const double SinceHit = FRixeKillCredit::SecondsBeforeQuit(World->GetTimeSeconds() - State.LastEnemyTime, Silent);
		if (State.Player.Get() != LeaverPS || !Enemy || !FRixeKillCredit::QuitGivesKill(State.bDead, bMatchOver, false, SinceHit))
		{
			continue;
		}
		Book.EndSeries(MatchKeyOf(LeaverPS));	// leaving under fire ends the series in every mode
		if (!FRixeKillCredit::QuitGivesKill(State.bDead, bMatchOver, bFreeForAll, SinceHit))
		{
			return;	// Gun Game: nobody earns the elimination
		}
		State.bDead = true;	// this pawn has given its kill
		++Enemy->RixeKills;
		UE_LOG(LogRixeScore, Log, TEXT("Quit of %s credited to %s (hit %.1f s before, silent for %.1f s)."), *LeaverPS->GetPlayerName(),
			*Enemy->GetPlayerName(), SinceHit, Silent);
		CountForDistinctions(Enemy, Enemy->RixeTeam, LeaverPS, AwardAssists(State, Enemy, LeaverPS->RixeTeam, LeaverPS->GetPlayerName()));
		// Last: the point may end the match, so neither State nor the map is used afterwards.
		GiveTeamPointAgainst(Mode, Pair.Key.Get(true), LeaverPS->RixeTeam);
		return;
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Overlay

namespace RixeScoreDraw
{
	enum class EAlign : uint8 { Left, Centre, Right };

	static void Text(FSlateWindowElementList& Out, int32 Layer, const FGeometry& G, const FString& Str, const FSlateFontInfo& Font,
		float X, float Top, EAlign Align, const FLinearColor& Color)
	{
		FSlateRenderer* Renderer = FSlateApplication::Get().GetRenderer();
		if (!Renderer || Str.IsEmpty())
		{
			return;
		}
		const FVector2f Size(Renderer->GetFontMeasureService()->Measure(Str, Font));
		const float Left = Align == EAlign::Left ? X : (Align == EAlign::Centre ? X - Size.X * 0.5f : X - Size.X);
		FSlateDrawElement::MakeText(Out, Layer, G.ToPaintGeometry(Size, FSlateLayoutTransform(FVector2f(Left + 1.f, Top + 1.f))),
			Str, Font, ESlateDrawEffect::None, FLinearColor(0.f, 0.f, 0.f, 0.6f));
		FSlateDrawElement::MakeText(Out, Layer + 1, G.ToPaintGeometry(Size, FSlateLayoutTransform(FVector2f(Left, Top))),
			Str, Font, ESlateDrawEffect::None, Color);
	}

	static void Box(FSlateWindowElementList& Out, int32 Layer, const FGeometry& G, float X, float Y, float W, float H, const FLinearColor& Color)
	{
		static const FSlateColorBrush White(FLinearColor::White);
		FSlateDrawElement::MakeBox(Out, Layer, G.ToPaintGeometry(FVector2f(W, H), FSlateLayoutTransform(FVector2f(X, Y))),
			&White, ESlateDrawEffect::None, Color);
	}
}

bool URixeScoreboardWidget::IsForcedVisible()
{
#if !UE_BUILD_SHIPPING
	return CVarRixeScoreboardShow.GetValueOnGameThread() != 0;
#else
	return false;
#endif
}

void URixeScoreboardWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::HitTestInvisible);
	ForceVolatile(true);
}

int32 URixeScoreboardWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	using namespace RixeScoreDraw;
	LayerId = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	const UWorld* World = GetWorld();
	const ARixeGameState* GS = World ? World->GetGameState<ARixeGameState>() : nullptr;
	const APlayerController* PC = GetOwningPlayer();
	if (!GS || !PC || !FSlateApplication::IsInitialized())
	{
		return LayerId;
	}
	const bool bMatchOver = GS->GetWinningTeam() != 0;
	if (bMatchOver && GS->bGunGame)
	{
		return LayerId;	// the final Gun Game table (URixeMatchClockWidget) takes this place
	}
	if (!bMatchOver && !IsForcedVisible() && !PC->IsInputKeyDown(EKeys::Tab) && !PC->IsInputKeyDown(EKeys::Gamepad_Special_Left))
	{
		return LayerId;
	}

	TArray<FRixeScoreRow> Teams[2];
	// Free-for-all: every player has their own team, so one panel lists everyone.
	const bool bFreeForAll = GS->bGunGame;
	const int32 NumPanels = bFreeForAll ? 1 : 2;
	for (int32 T = 0; T < NumPanels; ++T)
	{
		URixeScoreboardSubsystem::GatherRows(World, PC, bFreeForAll ? URixeScoreboardSubsystem::AllTeams : T, Teams[T]);
	}

	// Layout, in the widget's DPI-scaled units: the panels side by side, under the HUD's score box and the clock.
	const FVector2f Screen = AllottedGeometry.GetLocalSize();
	const float Gap = 16.f;
	const float PanelW = FMath::Min(bFreeForAll ? 440.f : 480.f, (Screen.X - 3.f * Gap) * 0.5f);
	const float Left0 = (Screen.X - NumPanels * PanelW - (NumPanels - 1) * Gap) * 0.5f;
	const float HeaderH = 44.f, ColumnsH = 24.f, RowH = 26.f;
	constexpr int32 MaxRows = 10;
	const int32 Shown = FMath::Min(MaxRows, FMath::Max3(Teams[0].Num(), Teams[1].Num(), 1));
	const float PanelH = HeaderH + ColumnsH + RowH * Shown + 8.f;
	// Under the panels: how the points are made, then the rules of the distinctions, or who has earned one.
	const TArray<FString> Notes = bMatchOver ? FRixeDistinctionRule::Lines(GS->Distinctions) : FRixeDistinctionRule::CriteriaLines(bFreeForAll);
	const float LegendH = bFreeForAll ? 0.f : 22.f;
	const float FooterH = LegendH + (bMatchOver ? FRixeDistinctionRule::EndHeight(Notes.Num()) : FRixeDistinctionRule::CriteriaHeight(Notes.Num()));
	const float Top = RixeScore::PanelTop(Screen.Y, PanelH + FooterH, bMatchOver && !bFreeForAll);

	const FSlateFontInfo TitleFont = FCoreStyle::GetDefaultFontStyle("Bold", 13);
	const FSlateFontInfo HeaderFont = FCoreStyle::GetDefaultFontStyle("Bold", 18);
	const FSlateFontInfo ColumnFont = FCoreStyle::GetDefaultFontStyle("Bold", 9);
	const FSlateFontInfo NoteFont = FCoreStyle::GetDefaultFontStyle("Bold", 11);
	const FSlateFontInfo RowFont = FCoreStyle::GetDefaultFontStyle("Regular", 12);
	const FSlateFontInfo LocalFont = FCoreStyle::GetDefaultFontStyle("Bold", 12);
	const FLinearColor Dim(0.75f, 0.8f, 0.85f, 0.9f);

	const int32 L = LayerId + 1;
	Text(OutDrawElements, L + 2, AllottedGeometry, bMatchOver ? NSLOCTEXT("RixeScoreboard", "LabelMatchOver626", "FIN DE PARTIE").ToString() : NSLOCTEXT("RixeScoreboard", "LabelScoreboard627", "TABLEAU DES SCORES").ToString(), TitleFont,
		Screen.X * 0.5f, Top - 26.f, EAlign::Centre, FLinearColor::White);
	if (!bFreeForAll)
	{
		Text(OutDrawElements, L + 2, AllottedGeometry, FString::Format(*NSLOCTEXT("RixeScoreboard", "LabelPointsKill0Assist1TeamWin2628", "Points : élimination {0}, assistance {1}, victoire de l'équipe {2}").ToString(), {
			FString::FromInt(FRixeContribution::PerKill),
			FString::FromInt(FRixeContribution::PerAssist),
			FString::FromInt(FRixeContribution::ForVictory)}), ColumnFont, Screen.X * 0.5f, Top + PanelH + 6.f,
			EAlign::Centre, Dim);
	}
	float NoteY = Top + PanelH + LegendH + FRixeDistinctionRule::Padding;
	if (FooterH > 0.f)
	{
		// The rules are wider than the single panel of a free-for-all.
		const float NotesW = FMath::Min(FMath::Max(NumPanels * PanelW + (NumPanels - 1) * Gap, 720.f), Screen.X);
		Box(OutDrawElements, L, AllottedGeometry, (Screen.X - NotesW) * 0.5f, Top + PanelH, NotesW, FooterH, RixePresentation::Ink);
	}
	for (int32 I = 0; I < Notes.Num(); ++I)
	{
		const bool bTitle = bMatchOver && I == 0, bSmall = !bMatchOver || I == Notes.Num() - 1;
		Text(OutDrawElements, L + 2, AllottedGeometry, Notes[I], bTitle ? TitleFont : (bSmall ? ColumnFont : NoteFont), Screen.X * 0.5f, NoteY,
			EAlign::Centre, bTitle ? RixePresentation::Signal : (bSmall ? Dim : FLinearColor::White));
		NoteY += bTitle ? FRixeDistinctionRule::TitleH : (bSmall ? FRixeDistinctionRule::NoteH : FRixeDistinctionRule::LineH);
	}

	const FString TeamNames[2] = { NSLOCTEXT("RixeScoreboard", "LabelRed746", "ROUGE").ToString(), NSLOCTEXT("RixeScoreboard", "LabelBlue747", "BLEUE").ToString() };
	static const TCHAR* const ScoreVars[2] = { TEXT("RedScore"), TEXT("BlueScore") };
	const FLinearColor TeamColors[2] = { FLinearColor(0.85f, 0.18f, 0.16f), FLinearColor(0.2f, 0.5f, 1.f) };
	for (int32 T = 0; T < NumPanels; ++T)
	{
		const FLinearColor PanelColour = bFreeForAll ? RixePresentation::Signal : RixeColours::InterfaceColour(this, T, TeamColors[T]);
		const float X = Left0 + T * (PanelW + Gap);
		Box(OutDrawElements, L, AllottedGeometry, X, Top, PanelW, PanelH, RixePresentation::Ink);
		Box(OutDrawElements, L + 1, AllottedGeometry, X, Top, PanelW, HeaderH,
			PanelColour * FLinearColor(0.36f, 0.36f, 0.36f, 1.f));
		Box(OutDrawElements, L + 1, AllottedGeometry, X, Top, PanelW, 3.f, PanelColour);
		Text(OutDrawElements, L + 2, AllottedGeometry, bFreeForAll ? NSLOCTEXT("RixeScoreboard", "LabelFreeForAll629", "CHACUN POUR SOI").ToString() : FString::Format(*NSLOCTEXT("RixeScoreboard", "Label0Team630", "ÉQUIPE {0}").ToString(), {TeamNames[T]}),
			HeaderFont, X + 14.f, Top + 9.f, EAlign::Left, FLinearColor::White);
		const int32 Score = bFreeForAll ? -1 : RixeScore::ReadGameStateInt(GS, ScoreVars[T]);
		if (Score >= 0)
		{
			Text(OutDrawElements, L + 2, AllottedGeometry, FString::FromInt(Score), HeaderFont, X + PanelW - 14.f, Top + 9.f,
				EAlign::Right, FLinearColor::White);
		}

		const float ColDeaths = X + PanelW - (bFreeForAll ? 90.f : 76.f), ColPing = X + PanelW - 16.f;
		const float ColKills = X + PanelW - (bFreeForAll ? 150.f : 190.f);
		const float ColAssists = X + PanelW - 130.f, ColPoints = X + PanelW - 238.f;
		const float ColTop = Top + HeaderH + 6.f;
		Text(OutDrawElements, L + 2, AllottedGeometry, NSLOCTEXT("RixeScoreboard", "LabelPlayer748", "JOUEUR").ToString(), ColumnFont, X + 14.f, ColTop, EAlign::Left, Dim);
		const float ColStep = X + PanelW - 210.f;
		if (bFreeForAll)
		{
			Text(OutDrawElements, L + 2, AllottedGeometry, NSLOCTEXT("RixeScoreboard", "LabelTier749", "PALIER").ToString(), ColumnFont, ColStep, ColTop, EAlign::Right, Dim);
		}
		else
		{
			Text(OutDrawElements, L + 2, AllottedGeometry, NSLOCTEXT("RixeScoreboard", "LabelPts750", "PTS").ToString(), ColumnFont, ColPoints, ColTop, EAlign::Right, Dim);
			Text(OutDrawElements, L + 2, AllottedGeometry, NSLOCTEXT("RixeScoreboard", "LabelAst751", "ASSIST.").ToString(), ColumnFont, ColAssists, ColTop, EAlign::Right, Dim);
		}
		Text(OutDrawElements, L + 2, AllottedGeometry, NSLOCTEXT("RixeScoreboard", "LabelKills631", "ÉLIM.").ToString(), ColumnFont, ColKills, ColTop, EAlign::Right, Dim);
		Text(OutDrawElements, L + 2, AllottedGeometry, NSLOCTEXT("RixeScoreboard", "LabelDeaths752", "MORTS").ToString(), ColumnFont, ColDeaths, ColTop, EAlign::Right, Dim);
		Text(OutDrawElements, L + 2, AllottedGeometry, NSLOCTEXT("RixeScoreboard", "LabelPing753", "PING").ToString(), ColumnFont, ColPing, ColTop, EAlign::Right, Dim);

		const TArray<FRixeScoreRow>& Rows = Teams[T];
		for (int32 I = 0; I < Rows.Num() && I < MaxRows; ++I)
		{
			const FRixeScoreRow& Row = Rows[I];
			const float Y = Top + HeaderH + ColumnsH + RowH * I;
			if (Row.bLocal)
			{
				Box(OutDrawElements, L + 1, AllottedGeometry, X + 4.f, Y, PanelW - 8.f, RowH - 2.f, FLinearColor(0.025f, 0.16f, 0.17f, 0.9f));
				Box(OutDrawElements, L + 1, AllottedGeometry, X + 4.f, Y, 3.f, RowH - 2.f, RixePresentation::Signal);
			}
			else if (I % 2 == 1)
			{
				Box(OutDrawElements, L + 1, AllottedGeometry, X + 4.f, Y, PanelW - 8.f, RowH - 2.f, FLinearColor(1.f, 1.f, 1.f, 0.04f));
			}
			const FSlateFontInfo& Font = Row.bLocal ? LocalFont : RowFont;
			const float TextY = Y + 4.f;
			FString Name = Row.Name;
			if (Rows.Num() > MaxRows && I == MaxRows - 1)
			{
				Name = FString::Format(*NSLOCTEXT("RixeScoreboard", "Label0More632", "+ {0} autres").ToString(), {FString::FromInt(Rows.Num() - (MaxRows - 1))});
				Text(OutDrawElements, L + 2, AllottedGeometry, Name, RowFont, X + 14.f, TextY, EAlign::Left, Dim);
				continue;
			}
			Text(OutDrawElements, L + 2, AllottedGeometry, Name, Font, X + 14.f, TextY, EAlign::Left, FLinearColor::White);
			if (bFreeForAll)
			{
				Text(OutDrawElements, L + 2, AllottedGeometry, Row.Step > 0 ? FString::Printf(TEXT("%d/%d"), Row.Step, GS->GunGameLadder.Num())
					: FString(TEXT("-")), Font, ColStep, TextY, EAlign::Right, RixePresentation::Signal);
			}
			else
			{
				Text(OutDrawElements, L + 2, AllottedGeometry, FString::FromInt(Row.Points), Font, ColPoints, TextY, EAlign::Right, FLinearColor::White);
				Text(OutDrawElements, L + 2, AllottedGeometry, FString::FromInt(Row.Assists), Font, ColAssists, TextY, EAlign::Right, FLinearColor::White);
			}
			Text(OutDrawElements, L + 2, AllottedGeometry, FString::FromInt(Row.Kills), Font, ColKills, TextY, EAlign::Right, FLinearColor::White);
			Text(OutDrawElements, L + 2, AllottedGeometry, FString::FromInt(Row.Deaths), Font, ColDeaths, TextY, EAlign::Right, FLinearColor::White);
			Text(OutDrawElements, L + 2, AllottedGeometry, Row.bBot ? NSLOCTEXT("RixeScoreboard", "LabelBot754", "BOT").ToString() : FString::FromInt(Row.PingMs), Font, ColPing, TextY,
				EAlign::Right, Dim);
		}
	}
	return LayerId + 5;
}

void URixeScoreboardSubsystem::GatherRows(const UWorld* World, const APlayerController* LocalPC, int32 Team, TArray<FRixeScoreRow>& OutRows)
{
	OutRows.Reset();
	const AGameStateBase* GS = World ? World->GetGameState() : nullptr;
	if (!GS)
	{
		return;
	}
	const ARixeGameState* RGS = Cast<ARixeGameState>(GS);
	const bool bGunGame = RGS && RGS->bGunGame;
	for (const APlayerState* PS : GS->PlayerArray)
	{
		const ARixePlayerState* RPS = Cast<ARixePlayerState>(PS);
		if (!RPS || RPS->IsInactive() || (Team != AllTeams && RPS->RixeTeam != Team))
		{
			continue;
		}
		FRixeScoreRow& Row = OutRows.AddDefaulted_GetRef();
		Row.Name = RPS->GetPlayerName();
		Row.Kills = RPS->RixeKills;
		Row.Deaths = RPS->RixeDeaths;
		Row.PingMs = FMath::RoundToInt32(RPS->GetPingInMilliseconds());
		Row.bLocal = LocalPC && RPS == LocalPC->PlayerState;
		Row.bBot = RPS->IsABot();
		const FRixeGunGameStanding* Standing = bGunGame && !Row.bBot
			? RGS->GunGameStandings.FindByPredicate([&Row](const FRixeGunGameStanding& S) { return S.Player == Row.Name; }) : nullptr;
		Row.Step = Standing ? Standing->Step : 0;
		if (!bGunGame)
		{
			// Winning side: 1 red (team 0), 2 blue (team 1).
			Row.Assists = RPS->RixeAssists;
			Row.Points = FRixeContribution::Points(Row.Kills, Row.Assists, RGS && RPS->RixeTeam >= 0 && RGS->GetWinningTeam() == RPS->RixeTeam + 1);
		}
	}
	FRixeScoreRow::Sort(OutRows);
}

void URixeScoreboardSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
#if !UE_BUILD_SHIPPING
	LogHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &URixeScoreboardSubsystem::LogTick), 1.f);
#endif
}

void URixeScoreboardSubsystem::Deinitialize()
{
	FTSTicker::GetCoreTicker().RemoveTicker(LogHandle);
	Super::Deinitialize();
}

bool URixeScoreboardSubsystem::LogTick(float DeltaTime)
{
#if !UE_BUILD_SHIPPING
	const float Every = CVarRixeScoreboardLogEvery.GetValueOnGameThread();
	const double Now = FPlatformTime::Seconds();
	if (Every <= 0.f || Now < NextLogTime)
	{
		return true;
	}
	NextLogTime = Now + Every;
	const ULocalPlayer* LP = GetLocalPlayer();
	const UWorld* World = LP ? LP->GetWorld() : nullptr;
	const APlayerController* PC = World ? LP->GetPlayerController(World) : nullptr;
	if (!World)
	{
		return true;
	}
	const AGameStateBase* GS = World->GetGameState();
	FString Line = FString::Printf(TEXT("Scoreboard (%s, red %d, blue %d):"), World->GetNetMode() == NM_Client ? TEXT("client") : TEXT("host"),
		RixeScore::ReadGameStateInt(GS, TEXT("RedScore")), RixeScore::ReadGameStateInt(GS, TEXT("BlueScore")));
	const ARixeGameState* RGS = Cast<ARixeGameState>(GS);
	const bool bFreeForAll = RGS && RGS->bGunGame;
	for (int32 T = 0; T < (bFreeForAll ? 1 : 2); ++T)
	{
		TArray<FRixeScoreRow> Rows;
		GatherRows(World, PC, bFreeForAll ? AllTeams : T, Rows);
		for (const FRixeScoreRow& Row : Rows)
		{
			Line += FString::Printf(TEXT(" [%s %s K%d D%d%s]"), bFreeForAll ? TEXT("F") : (T == 0 ? TEXT("R") : TEXT("B")), *Row.Name, Row.Kills, Row.Deaths, Row.bLocal ? TEXT(" local") : TEXT(""));
			if (Row.Step > 0)
			{
				Line += FString::Printf(TEXT(" step %d"), Row.Step);
			}
			if (!bFreeForAll)
			{
				Line += FString::Printf(TEXT(" assists %d points %d"), Row.Assists, Row.Points);
			}
		}
	}
	UE_LOG(LogRixeScore, Log, TEXT("%s"), *Line);
	if (RGS && RGS->GetWinningTeam() != 0)
	{
		const TArray<FString> Given = FRixeDistinctionRule::Lines(RGS->Distinctions);
		UE_LOG(LogRixeScore, Log, TEXT("Distinctions (%s): %s"), World->GetNetMode() == NM_Client ? TEXT("client") : TEXT("host"),
			Given.IsEmpty() ? TEXT("none") : *FString::Join(Given, TEXT(" | ")));
	}
#endif
	return true;
}

void URixeScoreboardSubsystem::PlayerControllerChanged(APlayerController* NewPlayerController)
{
	Super::PlayerControllerChanged(NewPlayerController);
	if (!NewPlayerController || !NewPlayerController->IsLocalController() || IsRunningDedicatedServer())
	{
		return;
	}
	if (Widget && Widget->GetOwningPlayer() == NewPlayerController && Widget->IsInViewport())
	{
		return;
	}
	if (Widget)
	{
		Widget->RemoveFromParent();
	}
	Widget = CreateWidget<URixeScoreboardWidget>(NewPlayerController, URixeScoreboardWidget::StaticClass(), TEXT("RixeScoreboard"));
	if (Widget)
	{
		// Above the match clock (-5), under the HUD and the menus.
		Widget->AddToPlayerScreen(4);
	}
}
