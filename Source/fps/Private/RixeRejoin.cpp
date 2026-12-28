// RIXE phase 3: coming back after a lost connection, see RixeRejoin.h.
#include "RixeRejoin.h"
#include "RixeConnectCode.h"
#include "RixeGunGameDirector.h"
#include "RixeMatchClock.h"
#include "RixePlayerState.h"
#include "RixePrivateCodeSubsystem.h"

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/NetConnection.h"
#include "Engine/NetDriver.h"
#include "Engine/PendingNetGame.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformTime.h"
#include "UObject/Package.h"
#include "UObject/UnrealType.h"

DEFINE_LOG_CATEGORY_STATIC(LogRixeRejoin, Log, All);

// ------------------------------------------------------------------------------------------------ Host: places kept

bool FRixeRejoinDesk::IsDropOut(double Silence, double SinceCheck, double SinceFreeze)
{
	return Silence >= LostAfter || SinceCheck >= LostAfter || SinceFreeze < LostAfter;
}

bool FRixeRejoinDesk::Leave(const FString& Seat, FRixeRejoinRecord Record, double Now, double Grace)
{
	if (Seat.IsEmpty() || Grace <= 0.0)
	{
		return false;
	}
	int32 SameAddress = 0;
	for (const TPair<FString, FRixeRejoinRecord>& Pair : Records)
	{
		SameAddress += Pair.Key != Seat && Now < Pair.Value.Deadline && Pair.Value.Address == Record.Address ? 1 : 0;
	}
	if (!Record.Address.IsEmpty() && SameAddress >= MaxPerAddress)
	{
		return false;
	}
	Record.LeftAt = Now;
	Record.Deadline = Now + Grace;
	Records.Add(Seat, MoveTemp(Record));
	return true;
}

bool FRixeRejoinDesk::Return(const FString& Seat, double Now, FRixeRejoinRecord& Out)
{
	return !Seat.IsEmpty() && Records.RemoveAndCopyValue(Seat, Out) && Now < Out.Deadline;
}

int32 FRixeRejoinDesk::Reserved(const FString& ExceptSeat, double Now) const
{
	int32 Count = 0;
	for (const TPair<FString, FRixeRejoinRecord>& Pair : Records)
	{
		Count += Now < Pair.Value.Deadline && Pair.Key != ExceptSeat ? 1 : 0;
	}
	return Count;
}

bool FRixeRejoinDesk::IsNameKept(const FString& Skeleton, double Now) const
{
	for (const TPair<FString, FRixeRejoinRecord>& Pair : Records)
	{
		if (Now < Pair.Value.Deadline && ARixePlayerState::NameSkeleton(Pair.Value.Name) == Skeleton)
		{
			return true;
		}
	}
	return false;
}

bool FRixeRejoinDesk::Remove(const FString& Name, double Now, FString& OutSeat, FRixeRejoinRecord& Out)
{
	for (auto It = Records.CreateIterator(); It; ++It)
	{
		if (Now < It.Value().Deadline && It.Value().Name.Equals(Name, ESearchCase::IgnoreCase))
		{
			OutSeat = It.Key();
			Out = It.Value();
			It.RemoveCurrent();
			return true;
		}
	}
	return false;
}

bool FRixeRejoinDesk::KeepsTeam(int32 Team, int32 OwnCount, int32 OtherCount)
{
	return (Team == 0 || Team == 1) && OwnCount <= OtherCount;
}

// ------------------------------------------------------------------------------------------------ Player: attempts

bool FRixeRejoinClient::IsWorthRetrying(ENetworkFailure::Type Type, const FString& Error)
{
	if (Type == ENetworkFailure::OutdatedClient || Type == ENetworkFailure::OutdatedServer)
	{
		return false;
	}
	// InUse (the host has not noticed the loss yet), "Server full" and a lobby being launched can all change.
	for (const TCHAR* Final : { RixeConnect::RefusedRevoked, RixeConnect::RefusedExpired, RixeConnect::RefusedFull,
		RixeConnect::RefusedPrivate, RixeConnect::RefusedKicked, TEXT("Host closed the connection") })
	{
		if (Error.Contains(Final))
		{
			return false;
		}
	}
	return true;
}

bool FRixeRejoinClient::Lost(ENetworkFailure::Type Type, const FString& Error, const FString& URL, double Now, double Length, double Retry)
{
	if (IsActive())
	{
		return false;	// one loss is reported several times
	}
	if (!IsWorthRetrying(Type, Error))
	{
		RefusedAt = Now;
		return false;
	}
	// The engine reports a plain "connection lost" right after "Host closed the connection".
	if (URL.IsEmpty() || Length <= 0.0 || Now - RefusedAt < 10.0)
	{
		return false;
	}
	// A connection that comes back and drops again at once does not get the whole time again.
	const double End = Now - BackAt < ShortReturn ? Deadline : Now + Length;
	if (Now >= End)
	{
		return false;
	}
	Target = URL;
	Interval = FMath::Max(1.0, Retry);
	Deadline = End;
	NextAt = Now + Interval;
	Attempts = 0;
	return true;
}

bool FRixeRejoinClient::AttemptFailed(ENetworkFailure::Type Type, const FString& Error, double Now)
{
	if (!IsActive())
	{
		return false;
	}
	const bool bWorth = IsWorthRetrying(Type, Error);
	if (!bWorth || Now + Interval >= Deadline)
	{
		RefusedAt = bWorth ? RefusedAt : Now;
		Stop();
		return false;
	}
	NextAt = Now + Interval;
	return true;
}

bool FRixeRejoinClient::Due(double Now)
{
	if (!IsActive() || Now < NextAt || Now >= Deadline)
	{
		return false;
	}
	NextAt = Now + Interval;
	++Attempts;
	return true;
}

// ------------------------------------------------------------------------------------------------ Subsystem

void URixeRejoinSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	LogoutHandle = FGameModeEvents::OnGameModeLogoutEvent().AddUObject(this, &URixeRejoinSubsystem::HandleLogout);
	PreLoadHandle = FCoreUObjectDelegates::PreLoadMapWithContext.AddUObject(this, &URixeRejoinSubsystem::HandlePreLoadMap);
	CheckedAt = FPlatformTime::Seconds();
	// Not a game timer: those stand still while the world is paused, which the offline game after a loss can be.
	TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float)
	{
		Tick();
		return true;
	}), 1.0f);
}

void URixeRejoinSubsystem::Deinitialize()
{
	FGameModeEvents::OnGameModeLogoutEvent().Remove(LogoutHandle);
	FCoreUObjectDelegates::PreLoadMapWithContext.Remove(PreLoadHandle);
	FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
	Super::Deinitialize();
}

int32 URixeRejoinSubsystem::ReservedPlaces(const FString& ExceptSeat) const
{
	return Desk.Reserved(ExceptSeat, FPlatformTime::Seconds());
}

bool URixeRejoinSubsystem::IsNameKept(const FString& Skeleton) const
{
	return Desk.IsNameKept(Skeleton, FPlatformTime::Seconds());
}

bool URixeRejoinSubsystem::RemoveAbsent(const FString& Name, FString& OutSeat, FRixeRejoinRecord& Out)
{
	return Desk.Remove(Name, FPlatformTime::Seconds(), OutSeat, Out);
}

void URixeRejoinSubsystem::HandleLogout(AGameModeBase* GameMode, AController* Exiting)
{
	const ARixePlayerState* PS = Exiting ? Exiting->GetPlayerState<ARixePlayerState>() : nullptr;
	const UWorld* World = GameMode ? GameMode->GetWorld() : nullptr;
	ARixeGameState* GS = World ? World->GetGameState<ARixeGameState>() : nullptr;
	const UGameInstance* GI = GetGameInstance();
	if (!PS || PS->RixeSeat.IsEmpty() || !GS || GameMode->GetGameInstance() != GI || World->bIsTearingDown || World->GetNetMode() != NM_ListenServer)
	{
		return;	// only matches: in the private lobby a player simply joins again
	}
	const URixePrivateCodeSubsystem* Codes = GI->GetSubsystem<URixePrivateCodeSubsystem>();
	if (!Codes || Codes->IsSeatRefused(PS->RixeSeat))
	{
		return;	// kicked or banned
	}
	// After a seamless restart the engine destroys the replaced controller of a player who is still here.
	for (const APlayerState* Other : GS->PlayerArray)
	{
		const ARixePlayerState* Rixe = Cast<ARixePlayerState>(Other);
		if (Rixe && Rixe != PS && !Rixe->IsInactive() && Rixe->RixeSeat == PS->RixeSeat)
		{
			return;
		}
	}
	// The controller has already lost its connection here, but the seat still knows it. Someone who quits says so.
	const UNetConnection* Connection = Codes->ConnectionOf(PS->RixeSeat);
	const double Now = FPlatformTime::Seconds();
	if (!Connection || !FRixeRejoinDesk::IsDropOut(Now - Connection->LastReceiveRealtime, Now - CheckedAt, Now - FreezeEndedAt))
	{
		UE_LOG(LogRixeRejoin, Log, TEXT("Rejoin: %s left, no place kept."), *PS->GetPlayerName());
		return;
	}
	FRixeRejoinRecord Record;
	Record.Address = const_cast<UNetConnection*>(Connection)->LowLevelGetRemoteAddress();
	Record.Name = PS->GetPlayerName();
	Record.Team = PS->RixeTeam;
	Record.Kills = PS->RixeKills;
	Record.Deaths = PS->RixeDeaths;
	Record.Assists = PS->RixeAssists;
	Record.TeamKills = PS->RixeTeamKills;
	// Still loading after a restart: these counters are those of the match before.
	Record.Match = PS->IsFromPreviousLevel() ? nullptr : World;
	const int32 Grace = GetDefault<URixeRejoinSettings>()->GraceFor(GS->bGunGame);
	if (Desk.Leave(PS->RixeSeat, Record, Now, Grace))
	{
		UE_LOG(LogRixeRejoin, Log, TEXT("Rejoin: %s dropped out (team %d, %d/%d), place kept for %d s."), *Record.Name, Record.Team, Record.Kills, Record.Deaths, Grace);
		GS->MulticastRejoinNotice(Record.Name, Grace);
	}
}

void URixeRejoinSubsystem::HandlePostLogin(APlayerController* Player, const FString& Seat)
{
	ARixePlayerState* PS = IsValid(Player) && !Player->IsActorBeingDestroyed() ? Player->GetPlayerState<ARixePlayerState>() : nullptr;
	if (!PS || Seat.IsEmpty())
	{
		return;
	}
	PS->RixeSeat = Seat;
	FRixeRejoinRecord Record;
	const double Now = FPlatformTime::Seconds();
	if (!Desk.Return(Seat, Now, Record))
	{
		return;
	}
	PS->SetPlayerName(Record.Name);
	const UWorld* World = Player->GetWorld();
	ARixeGameState* GS = World->GetGameState<ARixeGameState>();
	const bool bSameMatch = GS && Record.Match.Get() == World;
	bool bTeam = false;
	if (bSameMatch)
	{
		PS->RixeKills = Record.Kills;
		PS->RixeDeaths = Record.Deaths;
		PS->RixeAssists = Record.Assists;
		PS->RixeTeamKills = Record.TeamKills;
		bTeam = !GS->bGunGame && RestoreTeam(Player, Record.Team);
		PS->ForceNetUpdate();
	}
	UE_LOG(LogRixeRejoin, Log, TEXT("Rejoin: %s is back after %d s (%s, %s, %d/%d)."), *PS->GetPlayerName(), FMath::RoundToInt32(Now - Record.LeftAt),
		bSameMatch ? TEXT("same match") : TEXT("new match"), bTeam ? *FString::Printf(TEXT("team %d kept"), Record.Team) : TEXT("team balanced"), PS->RixeKills, PS->RixeDeaths);
	if (GS)
	{
		GS->MulticastRejoinNotice(PS->GetPlayerName(), 0);
	}
}

bool URixeRejoinSubsystem::RestoreTeam(APlayerController* Player, int32 Team) const
{
	ARixePlayerState* PS = Player->GetPlayerState<ARixePlayerState>();
	int32 Count[2] = { 0, 0 };
	for (const APlayerState* Other : Player->GetWorld()->GetGameState()->PlayerArray)
	{
		const ARixePlayerState* Rixe = Cast<ARixePlayerState>(Other);
		if (Rixe && Rixe != PS && !Rixe->IsABot() && !Rixe->IsInactive() && (Rixe->RixeTeam == 0 || Rixe->RixeTeam == 1))
		{
			++Count[Rixe->RixeTeam];
		}
	}
	if (!PS || (Team != 0 && Team != 1) || !FRixeRejoinDesk::KeepsTeam(Team, Count[Team], Count[1 - Team]))
	{
		return false;
	}
	// The same Blueprint setter and flag as BP_ShooterGameMode.RixeAssignTeam, which then leaves this player alone.
	const FByteProperty* Param = nullptr;
	UFunction* SetTeam = FRixeGunGameNames::FindSetTeam(Player->GetClass(), Param);
	const FBoolProperty* Assigned = FindFProperty<FBoolProperty>(Player->GetClass(), TEXT("bTeamAssigned"));
	if (!SetTeam || !Assigned)
	{
		UE_LOG(LogRixeRejoin, Warning, TEXT("Rejoin: %s cannot take a team, the balancing decides."), *Player->GetClass()->GetName());
		return false;
	}
	uint8* Params = static_cast<uint8*>(FMemory_Alloca(SetTeam->ParmsSize));
	FMemory::Memzero(Params, SetTeam->ParmsSize);
	Param->SetPropertyValue_InContainer(Params, static_cast<uint8>(Team));
	Player->ProcessEvent(SetTeam, Params);
	Assigned->SetPropertyValue_InContainer(Player, true);
	PS->RixeTeam = Team;
	return true;
}

ENetMode URixeRejoinSubsystem::ModeOf(const UWorld* World)
{
	const UNetDriver* Driver = World ? World->GetNetDriver() : nullptr;
	return Driver ? Driver->GetNetMode() : NM_Standalone;
}

FString URixeRejoinSubsystem::NoticeText(const FString& Player, int32 Seconds)
{
	if (Seconds <= 0)
	{
		return FString::Format(*NSLOCTEXT("RixeRejoin", "Label0IsBack597", "{0} est de retour.").ToString(), {Player});
	}
	const FString Time = Seconds % 60 == 0 ? FString::Format(*NSLOCTEXT("RixeRejoin", "Label0Min598", "{0} min").ToString(), {FString::FromInt(Seconds / 60)}) : FString::Printf(TEXT("%d s"), Seconds);
	return FString::Format(*NSLOCTEXT("RixeRejoin", "Label0DisconnectedRejoinWithin1599", "{0} a perdu la connexion : reconnexion possible pendant {1}.").ToString(), {Player, Time});
}

bool URixeRejoinSubsystem::HandleFailure(ENetworkFailure::Type Type, const FString& Error, bool bConnecting, FString& Note)
{
	const double Now = FPlatformTime::Seconds();
	if (Client.IsActive())
	{
		if (bConnecting)
		{
			StayOnHomeMap();
		}
		if (!bConnecting)
		{
			Note.Reset();	// the same loss, reported again
			return false;
		}
		if (Client.AttemptFailed(Type, Error, Now))
		{
			Note.Reset();
			return false;
		}
		UE_LOG(LogRixeRejoin, Log, TEXT("Rejoin: given up after %d attempts."), Client.GetAttempts());
		return true;	// Note says why
	}
	const FWorldContext* Context = GetGameInstance()->GetWorldContext();
	const URixeRejoinSettings* Settings = GetDefault<URixeRejoinSettings>();
	// The address the engine's own "reconnect" command uses. Not logged here: it holds the private code.
	FString URL = !bConnecting && Context && Context->LastRemoteURL.Valid && !Context->LastRemoteURL.Host.IsEmpty() ? Context->LastRemoteURL.ToString() : FString();
	if (!RixeConnect::HasSeat(URL))
	{
		URL.Reset();	// joined by address: the host keeps no place and could not tell a kicked player from a lost one
	}
	if (!bConnecting && Client.Lost(Type, Error, URL, Now, FMath::Max(Settings->GraceFor(false), Settings->GraceFor(true)), Settings->RetrySeconds))
	{
		bLeftMatch = false;
		HomeMap.Reset();
		Note = NSLOCTEXT("RixeRejoin", "LabelConnectionLostReconnectingAutoma600", "Connexion perdue : reconnexion automatique en cours (pour rester ici : /join stop dans le chat).").ToString();
		UE_LOG(LogRixeRejoin, Log, TEXT("Rejoin: connection lost, trying to come back."));
	}
	return false;
}

void URixeRejoinSubsystem::StayOnHomeMap() const
{
	// The engine asks for the reload during this call and does it on the next frame.
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float)
	{
		FWorldContext* Context = GetGameInstance()->GetWorldContext();
		const UWorld* World = Context ? Context->World() : nullptr;
		if (World && ModeOf(World) == NM_Standalone && World->GetOutermost()->GetName() == HomeMap && Context->TravelURL == TEXT("?closed"))
		{
			Context->TravelURL.Reset();
		}
		return false;
	}));
}

bool URixeRejoinSubsystem::StopRetrying(bool bCancel)
{
	const bool bWasActive = Client.IsActive();
	FWorldContext* Context = bWasActive && bCancel ? GetGameInstance()->GetWorldContext() : nullptr;
	if (Context && Context->World())
	{
		if (Context->TravelURL == Client.GetTarget())
		{
			Context->TravelURL.Reset();
		}
		if (Context->PendingNetGame)
		{
			GEngine->CancelPending(Context->World());
		}
	}
	Client.Stop();
	// The player moves on: the last connection problem no longer explains what is on the screen.
	if (URixePrivateCodeSubsystem* Codes = GetGameInstance()->GetSubsystem<URixePrivateCodeSubsystem>())
	{
		Codes->ForgetNote();
	}
	return bWasActive;
}

void URixeRejoinSubsystem::HandlePreLoadMap(const FWorldContext& Context, const FString& Map)
{
	// With a connection still pending, the new world would be taken for a client: no game mode, and a fatal error when hosting.
	// The attempt loads the map of the match only once connected, and "?closed" has already dropped the pending game.
	if (Client.IsActive() && Context.OwningGameInstance == GetGameInstance() && Context.PendingNetGame && !Context.PendingNetGame->bSuccessfullyConnected)
	{
		UE_LOG(LogRixeRejoin, Log, TEXT("Rejoin: stopped, the player opened another map."));
		StopRetrying(true);
	}
}

void URixeRejoinSubsystem::Tick()
{
	const double Now = FPlatformTime::Seconds();
	if (Now - CheckedAt >= FRixeRejoinDesk::LostAfter)
	{
		FreezeEndedAt = Now;
	}
	CheckedAt = Now;
	const FWorldContext* Context = Client.IsActive() ? GetGameInstance()->GetWorldContext() : nullptr;
	const UWorld* World = Context ? Context->World() : nullptr;
	if (!World)
	{
		return;
	}
	const ENetMode Mode = ModeOf(World);
	if (Mode != NM_Standalone)
	{
		if (Mode == NM_Client && !bLeftMatch)
		{
			return;	// still the lost match
		}
		UE_LOG(LogRixeRejoin, Log, TEXT("Rejoin: %s after %d attempts."), Mode == NM_Client ? TEXT("back in the match") : TEXT("stopped, hosting"), Client.GetAttempts());
		if (Mode == NM_Client)
		{
			Client.Back(FPlatformTime::Seconds());
		}
		else
		{
			StopRetrying(true);	// an attempt left running would later close the hosted game or pull the player out of it
		}
		return;
	}
	if (!bLeftMatch && !Context->TravelURL.IsEmpty())
	{
		return;	// the lost match has no driver any more, but the menu map only loads on the next frame
	}
	bLeftMatch = true;
	const FString Map = World->GetOutermost()->GetName();
	if (HomeMap.IsEmpty())
	{
		HomeMap = Map;
	}
	if (Map != HomeMap)
	{
		UE_LOG(LogRixeRejoin, Log, TEXT("Rejoin: stopped, the player opened another map."));
		StopRetrying(true);
		return;
	}
	if (!Context->PendingNetGame && Client.IsOver(FPlatformTime::Seconds()))
	{
		UE_LOG(LogRixeRejoin, Log, TEXT("Rejoin: given up after %d attempts."), Client.GetAttempts());
		Client.Stop();
		return;
	}
	APlayerController* PC = GetGameInstance()->GetFirstLocalPlayerController();
	if (PC && !Context->PendingNetGame && Context->TravelURL.IsEmpty() && Client.Due(FPlatformTime::Seconds()))
	{
		UE_LOG(LogRixeRejoin, Log, TEXT("Rejoin: attempt %d."), Client.GetAttempts());
		PC->ClientTravel(Client.GetTarget(), TRAVEL_Absolute);
	}
}
