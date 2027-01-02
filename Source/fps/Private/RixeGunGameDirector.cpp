// RIXE Gun Game server director (issue #262).
#include "RixeGunGameDirector.h"

#include "RixeLobby.h"
#include "RixeMatchClock.h"
#include "RixePlayerState.h"
#include "RixePrivateCodeSubsystem.h"
#include "RixeReflect.h"
#include "RixeScoreboard.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Net/Core/PushModel/PushModel.h"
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

bool FRixeGunGameNames::AllowsBotProgression(ENetMode Mode, bool bPrivateHosting)
{
	return Mode == NM_Standalone || (Mode == NM_ListenServer && bPrivateHosting);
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

uint8 FRixeGunGameNames::TeamFor(TMap<FString, uint8>& Teams, const FString& Player)
{
	if (const uint8* Known = Teams.Find(Player))
	{
		return *Known;
	}
	TSet<uint8> Used;
	for (const TPair<FString, uint8>& Pair : Teams)
	{
		Used.Add(Pair.Value);
	}
	uint8 Team = FirstTeam;
	while (Used.Contains(Team) && Team < MAX_uint8)
	{
		++Team;
	}
	return Teams.Add(Player, Team);
}

UFunction* FRixeGunGameNames::FindSetTeam(const UClass* PawnClass, const FByteProperty*& OutTeam)
{
	OutTeam = nullptr;
	UFunction* Fn = PawnClass ? PawnClass->FindFunctionByName(TEXT("Set Team")) : nullptr;
	if (!Fn || Fn->NumParms != 1)
	{
		return nullptr;
	}
	OutTeam = CastField<FByteProperty>(Fn->ChildProperties);
	return OutTeam && OutTeam->HasAnyPropertyFlags(CPF_Parm) && !OutTeam->HasAnyPropertyFlags(CPF_ReturnParm) ? Fn : nullptr;
}

int32 FRixeGunGameNames::SpawnIndexOf(FName Weapon)
{
	// Order of the switch in BP_ShooterCharacter.RixeSpawnWeapon.
	static const FName Order[] = { TEXT("AR"), TEXT("SMG"), TEXT("LMG"), TEXT("DMR"), TEXT("Sniper"), TEXT("Shotgun"), TEXT("Pistol"), TEXT("Revolver") };
	for (int32 Index = 0; Index < UE_ARRAY_COUNT(Order); ++Index)
	{
		if (Order[Index] == Weapon)
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

/** The function when it takes exactly Num integers and returns nothing, else null. */
static UFunction* FindIntFunction(const UClass* Class, FName Name, int32 Num)
{
	UFunction* Fn = Class ? Class->FindFunctionByName(Name) : nullptr;
	if (!Fn || Fn->NumParms != Num)
	{
		return nullptr;
	}
	for (TFieldIterator<FProperty> It(Fn); It && It->HasAnyPropertyFlags(CPF_Parm); ++It)
	{
		if (!It->IsA<FIntProperty>() || It->HasAnyPropertyFlags(CPF_ReturnParm | CPF_OutParm))
		{
			return nullptr;
		}
	}
	return Fn;
}

static bool CallIntFunction(UObject* Object, FName Name, TArrayView<const int32> Args)
{
	UFunction* Fn = FindIntFunction(Object->GetClass(), Name, Args.Num());
	if (!Fn)
	{
		return false;
	}
	uint8* Params = static_cast<uint8*>(FMemory_Alloca(FMath::Max<int32>(Fn->ParmsSize, 1)));
	FMemory::Memzero(Params, Fn->ParmsSize);
	int32 Index = 0;
	for (TFieldIterator<FIntProperty> It(Fn); It && Index < Args.Num(); ++It)
	{
		It->SetPropertyValue_InContainer(Params, Args[Index++]);
	}
	Object->ProcessEvent(Fn, Params);
	return true;
}

static const FObjectPropertyBase* OwnedWeaponsInner(const FArrayProperty* Owned)
{
	return Owned ? CastField<FObjectPropertyBase>(Owned->Inner) : nullptr;
}

bool FRixeGunGameNames::CanHoldLadderWeapon(const UClass* PawnClass)
{
	return PawnClass
		&& FindIntFunction(PawnClass, TEXT("RixeSpawnWeapon"), 3)
		&& FindIntFunction(PawnClass, TEXT("RixeApplyWeaponIdx"), 1)
		&& OwnedWeaponsInner(CastField<FArrayProperty>(PawnClass->FindPropertyByName(TEXT("Owned Weapons"))))
		&& CastField<FIntProperty>(PawnClass->FindPropertyByName(TEXT("RixeWeaponIdxRep")))
		&& CastField<FBoolProperty>(PawnClass->FindPropertyByName(TEXT("bFiringRep")))
		&& CastField<FBoolProperty>(PawnClass->FindPropertyByName(TEXT("bDeadRep")));
}

bool URixeGunGameDirector::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void URixeGunGameDirector::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	const AGameModeBase* Mode = InWorld.GetAuthGameMode();
	// The private lobby carries the same option for its next match, but nothing is played there.
	if (InWorld.GetNetMode() == NM_Client || !Mode || Mode->IsA<ARixeLobbyMode>() || !FRixeGunGameNames::IsRequested(Mode->OptionsString))
	{
		return;
	}
	const URixeGunGameSettings* Settings = GetDefault<URixeGunGameSettings>();
	// This is decided on the server when this match starts. No client option
	// can change the scope or turn a public match into a practice match mid-round.
	UGameInstance* GI = InWorld.GetGameInstance();
	const URixePrivateCodeSubsystem* PrivateCodes = GI ? GI->GetSubsystem<URixePrivateCodeSubsystem>() : nullptr;
	if (FRixeGunGameNames::AllowsBotProgression(InWorld.GetNetMode(), PrivateCodes && PrivateCodes->IsPrivateHosting()))
	{
		PracticeBotPawnClass = LoadClass<APawn>(nullptr,
			TEXT("/Game/Variant_Shooter/Blueprints/AI/BP_ShooterNPC.BP_ShooterNPC_C"));
	}
	if (!Match.Start(Settings->WeaponSequence, PracticeBotPawnClass != nullptr))
	{
		UE_LOG(LogRixeGunGameDirector, Warning, TEXT("Gun Game requested, but the weapon ladder is empty or invalid: off."));
		return;
	}
	if (ARixeGameState* RGS = InWorld.GetGameState<ARixeGameState>())
	{
		RGS->SetGunGame();	// before the match rules are applied: no team score limit in free-for-all
	}
	if (URixeScoreTracker* Tracker = InWorld.GetSubsystem<URixeScoreTracker>())
	{
		DeathHandle = Tracker->OnDeath.AddUObject(this, &URixeGunGameDirector::HandleDeath);
	}
	SpawnHandle = InWorld.AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateUObject(this, &URixeGunGameDirector::HandleSpawned));
	InWorld.GetTimerManager().SetTimer(SyncTimer, FTimerDelegate::CreateUObject(this, &URixeGunGameDirector::SyncPlayers), 0.5f, true);
	UE_LOG(LogRixeGunGameDirector, Log, TEXT("Gun Game on: %d steps."), Match.NumSteps());
	UE_LOG(LogRixeGunGameDirector, Log, TEXT("Gun Game practice bot progression: %s."), PracticeBotPawnClass ? TEXT("enabled") : TEXT("disabled"));
}

void URixeGunGameDirector::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearAllTimersForObject(this);
		World->RemoveOnActorSpawnedHandler(SpawnHandle);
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
	SyncTeams();
	QueueWeaponCheck();

	ARixeGameState* RGS = Cast<ARixeGameState>(GS);
	if (RGS && !RGS->bGunGame)
	{
		RGS->SetGunGame();
	}
	if (bChanged)
	{
		PublishStandings();
	}
}

void URixeGunGameDirector::HandleRename(const FString& OldName, const FString& NewName)
{
	if (!IsActive() || !Present.Contains(OldName))
	{
		return;	// not seen yet: the next sync joins the player under the new name
	}
	Match.Rename(OldName, NewName);
	Present.Remove(OldName);
	Present.Add(NewName);
	uint8 Team = 0;
	if (Teams.RemoveAndCopyValue(OldName, Team))
	{
		Teams.Add(NewName, Team);
	}
	if (ARixeGameState* RGS = bFinished ? GetWorld()->GetGameState<ARixeGameState>() : nullptr)
	{
		RGS->GunGameWinners = Match.GetWinners();
	}
	const FRixeGunGamePlayer* State = Match.Find(NewName);
	UE_LOG(LogRixeGunGameDirector, Log, TEXT("Gun Game rename: %s -> %s, step %d."), *OldName, *NewName, State ? State->Step + 1 : 0);
	PublishStandings();
}

void URixeGunGameDirector::SyncTeams()
{
	for (auto It = Teams.CreateIterator(); It; ++It)
	{
		if (!Present.Contains(It.Key()))
		{
			It.RemoveCurrent();
		}
	}
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (APlayerController* PC = It->Get())
		{
			PC->OnPossessedPawnChanged.AddUniqueDynamic(this, &URixeGunGameDirector::HandlePossessed);
			ApplyTeam(PC);	// a pawn possessed before the binding, or whose Blueprint set its team again
		}
	}
}

void URixeGunGameDirector::HandlePossessed(APawn* OldPawn, APawn* NewPawn)
{
	ApplyTeam(NewPawn ? Cast<APlayerController>(NewPawn->GetController()) : nullptr);
	QueueWeaponCheck();
}

void URixeGunGameDirector::ApplyTeam(const APlayerController* PC)
{
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	const FString Player = PC && PC->PlayerState ? PC->PlayerState->GetPlayerName() : FString();
	const FByteProperty* Current = RixeReflect::Find<FByteProperty>(Pawn, TEXT("Team Byte"));
	if (!Current || Player.IsEmpty())
	{
		return;	// not a match character (spectator, menu pawn)
	}
	const uint8 Team = FRixeGunGameNames::TeamFor(Teams, Player);
	const uint8 Before = Current->GetPropertyValue_InContainer(Pawn);
	if (Before == Team)
	{
		return;
	}
	const FByteProperty* Param = nullptr;
	UFunction* SetTeam = FRixeGunGameNames::FindSetTeam(Pawn->GetClass(), Param);
	if (!SetTeam)
	{
		UE_LOG(LogRixeGunGameDirector, Error, TEXT("Gun Game: %s has no Set Team(byte), the player stays on team %d."), *Pawn->GetClass()->GetName(), Before);
		return;
	}
	uint8* Params = static_cast<uint8*>(FMemory_Alloca(SetTeam->ParmsSize));
	FMemory::Memzero(Params, SetTeam->ParmsSize);
	Param->SetPropertyValue_InContainer(Params, Team);
	Pawn->ProcessEvent(SetTeam, Params);
	UE_LOG(LogRixeGunGameDirector, Log, TEXT("Gun Game team: %s %d -> %d."), *Player, Before, Current->GetPropertyValue_InContainer(Pawn));
}

void URixeGunGameDirector::QueueWeaponCheck()
{
	if (bWeaponCheckQueued || bGivingWeapon || !Match.IsRunning())
	{
		return;
	}
	bWeaponCheckQueued = true;
	GetWorld()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateUObject(this, &URixeGunGameDirector::CheckWeapons));
}

void URixeGunGameDirector::CheckWeapons()
{
	bWeaponCheckQueued = false;
	if (!Match.IsRunning())
	{
		return;	// the weapons of the last moment stay in hand until the restart
	}
	TGuardValue<bool> Giving(bGivingWeapon, true);
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		EnsureWeapon(It->Get());
	}
}

void URixeGunGameDirector::EnsureWeapon(const APlayerController* PC)
{
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	const FString Player = PC && PC->PlayerState ? PC->PlayerState->GetPlayerName() : FString();
	const FName Weapon = Match.CurrentWeapon(Player);
	const FArrayProperty* Owned = RixeReflect::Find<FArrayProperty>(Pawn, TEXT("Owned Weapons"));
	const FObjectPropertyBase* Inner = OwnedWeaponsInner(Owned);
	if (!Inner || Weapon.IsNone())
	{
		return;	// not a match character (spectator, menu pawn), or not in the match yet
	}
	const FBoolProperty* Dead = RixeReflect::Find<FBoolProperty>(Pawn, TEXT("bDeadRep"));
	if (Dead && Dead->GetPropertyValue_InContainer(Pawn))
	{
		return;	// the next pawn gets the weapon
	}
	FScriptArrayHelper_InContainer List(Owned, Pawn);
	const auto WeaponAt = [&List, Inner](int32 Index) { return Cast<AActor>(Inner->GetObjectPropertyValue(List.GetRawPtr(Index))); };
	const auto IsLadderWeapon = [Weapon](const AActor* Item)
	{
		return Item && FRixeGunGameNames::WeaponFromClassName(Item->GetClass()->GetName()) == Weapon;
	};
	if (List.Num() == 1 && IsLadderWeapon(WeaponAt(0)))
	{
		return;
	}
	const int32 SpawnIndex = FRixeGunGameNames::SpawnIndexOf(Weapon);
	if (SpawnIndex == INDEX_NONE || !FRixeGunGameNames::CanHoldLadderWeapon(Pawn->GetClass()))
	{
		UE_LOG(LogRixeGunGameDirector, Error, TEXT("Gun Game: %s cannot be given %s, the player keeps their weapons."), *Pawn->GetClass()->GetName(), *Weapon.ToString());
		return;
	}
	TArray<AActor*> Old;
	TArray<FString> OldNames;
	for (int32 Index = 0; Index < List.Num(); ++Index)
	{
		if (AActor* Item = WeaponAt(Index))
		{
			Old.Add(Item);
			OldNames.Add(FRixeGunGameNames::WeaponFromClassName(Item->GetClass()->GetName()).ToString());
		}
	}
	const int32 Before = List.Num();
	CallIntFunction(Pawn, TEXT("RixeSpawnWeapon"), { SpawnIndex, 0, 0 });	// no attachment, no skin: same weapon for everyone
	AActor* Given = List.Num() == Before + 1 ? WeaponAt(Before) : nullptr;
	if (!IsLadderWeapon(Given))
	{
		UE_LOG(LogRixeGunGameDirector, Error, TEXT("Gun Game: %s was not spawned for %s."), *Weapon.ToString(), *Pawn->GetClass()->GetName());
		return;
	}
	CallIntFunction(Pawn, TEXT("RixeApplyWeaponIdx"), { Before });	// puts the old weapon down and takes the new one

	List.EmptyValues();
	Inner->SetObjectPropertyValue(List.GetRawPtr(List.AddValue()), Given);
	const FIntProperty* HeldIndex = RixeReflect::Find<FIntProperty>(Pawn, TEXT("RixeWeaponIdxRep"));
	const FBoolProperty* Firing = RixeReflect::Find<FBoolProperty>(Pawn, TEXT("bFiringRep"));
	HeldIndex->SetPropertyValue_InContainer(Pawn, 0);
	Firing->SetPropertyValue_InContainer(Pawn, false);	// the trigger must be pressed again with the new weapon
	MARK_PROPERTY_DIRTY(Pawn, Owned);
	MARK_PROPERTY_DIRTY(Pawn, HeldIndex);
	MARK_PROPERTY_DIRTY(Pawn, Firing);
	for (AActor* Item : Old)
	{
		Item->Destroy();
	}
	Pawn->ForceNetUpdate();
	const FRixeGunGamePlayer* State = Match.Find(Player);
	UE_LOG(LogRixeGunGameDirector, Log, TEXT("Gun Game weapon: %s step %d, [%s] -> %s."), *Player, State ? State->Step + 1 : 0,
		*FString::Join(OldNames, TEXT(" ")), *Weapon.ToString());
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
		RGS->GunGameLadder = Match.GetSequence();
		RGS->GunGameStandings = Match.GetStandings();
		RGS->ForceNetUpdate();
	}
}

void URixeGunGameDirector::HandleSpawned(AActor* Actor)
{
	const APawn* Shooter = Actor ? Cast<APawn>(Actor->GetOwner()) : nullptr;
	const FString ClassName = Actor ? Actor->GetClass()->GetName() : FString();
	if (Shooter && (ClassName.StartsWith(TEXT("BP_Rixe_")) || ClassName.StartsWith(TEXT("BP_ShooterWeapon_"))))
	{
		QueueWeaponCheck();	// a loadout or a pickup
	}
}

void URixeGunGameDirector::HandleDeath(const FRixeDeathEvent& Death)
{
	if (ARixeGameState::InPrematch(GetWorld())) return;
	if (!Match.IsRunning() && !Match.IsOver())
	{
		return;
	}
	SyncPlayers();	// a player who joined since the last sync
	const FString Victim = Death.VictimPS ? Death.VictimPS->GetPlayerName() : FString();
	const FString Killer = Death.KillerPS ? Death.KillerPS->GetPlayerName() : FString();
	if (Victim.IsEmpty())
	{
		// Treat only the known NPC class as a bot, not every pawn without a
		// player state (which could be a disconnected human or some other actor).
		if (!PracticeBotPawnClass || Death.VictimPS || !Death.Victim
			|| !Death.Victim->IsA(PracticeBotPawnClass.Get()) || Killer.IsEmpty())
		{
			return;
		}
		const URixeScoreTracker* Tracker = GetWorld()->GetSubsystem<URixeScoreTracker>();
		const FName Weapon = Tracker ? Tracker->WeaponOf(Death.DamageCauser) : NAME_None;
		const bool bCounted = Match.ReportBotElimination(Killer, Weapon, GFrameCounter);
		const FRixeGunGamePlayer* State = Match.Find(Killer);
		UE_LOG(LogRixeGunGameDirector, Log, TEXT("Gun Game practice bot elimination: %s with %s, counted %d; killer step %d%s."),
			*Killer, *Weapon.ToString(), bCounted ? 1 : 0, State ? State->Step + 1 : 0,
			Match.IsOver() ? TEXT(", match over") : TEXT(""));
		ApplyDeathResult(bCounted);
		return;
	}
	// The tracker leaves KillerPawn empty for a fall or the victim's own damage.
	const TOptional<ERixeGunGameDeath> Cause = FRixeGunGameNames::CauseOf(Victim, Killer, Death.KillerPawn != nullptr);
	if (!Cause.IsSet())
	{
		const FRixeGunGamePlayer* State = Match.Find(Victim);
		UE_LOG(LogRixeGunGameDirector, Log, TEXT("Gun Game death: %s by a bot, no step change; victim step %d."), *Victim, State ? State->Step + 1 : 0);
		return;
	}
	const bool bByPlayer = Cause.GetValue() == ERixeGunGameDeath::Weapon;
	const URixeScoreTracker* Tracker = GetWorld()->GetSubsystem<URixeScoreTracker>();
	const FName Weapon = bByPlayer && Tracker ? Tracker->WeaponOf(Death.DamageCauser) : NAME_None;
	const uint64 Tick = GFrameCounter;
	const bool bCounted = Match.ReportDeath(Victim, bByPlayer ? Killer : FString(), Cause.GetValue(), Weapon, Tick);
	const FRixeGunGamePlayer* KillerState = bByPlayer ? Match.Find(Killer) : nullptr;
	const FRixeGunGamePlayer* VictimState = Match.Find(Victim);
	UE_LOG(LogRixeGunGameDirector, Log, TEXT("Gun Game death: %s by %s with %s, counted %d; killer step %d, victim step %d%s."),
		*Victim, bByPlayer ? *Killer : TEXT("-"), *Weapon.ToString(), bCounted ? 1 : 0,
		KillerState ? KillerState->Step + 1 : 0, VictimState ? VictimState->Step + 1 : 0,
		Match.IsOver() ? TEXT(", match over") : TEXT(""));
	ApplyDeathResult(bCounted);
}

void URixeGunGameDirector::ApplyDeathResult(bool bCounted)
{
	if (bCounted)
	{
		PublishStandings();
		QueueWeaponCheck();
	}
	if (Match.IsOver() && !bFinished)
	{
		// Waits for the end of this tick: another last-weapon kill in the same tick makes a draw.
		GetWorld()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateUObject(this, &URixeGunGameDirector::FinishMatch));
	}
}
