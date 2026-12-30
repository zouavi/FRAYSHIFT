// RIXE team deathmatch standard (owner decision of 3 Dec 2026): first to 100, or the higher score after 10 minutes.
#include "RixeMatchClock.h"
#include "RixeTrial.h"
#include "RixeGunGameDirector.h"
#include "RixeCharacter.h"
#include "RixeFrameCost.h"
#include "RixePing.h"
#include "RixeSharedPickups.h"
#include "RixeLobby.h"
#include "RixeNetStatsSubsystem.h"
#include "RixePrivateCodeSubsystem.h"
#include "RixeRejoin.h"
#include "RixeScoreboard.h"
#include "RixePresentation.h"
#include "RixeReflect.h"
#include "Brushes/SlateColorBrush.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "Components/TextBlock.h"

#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "EngineUtils.h"
#include "TimerManager.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/IConsoleManager.h"
#include "Net/UnrealNetwork.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "UObject/UnrealType.h"

DEFINE_LOG_CATEGORY_STATIC(LogRixeMatch, Log, All);

// A match restart is a server travel to the same map. Seamless travel keeps every client connected through it:
// no new join. 0 goes back to the reconnecting restart.
static TAutoConsoleVariable<int32> CVarRixeMatchSeamlessRestart(TEXT("rixe.match.SeamlessRestart"), 1,
	TEXT("Host: 1 = players stay connected when a match restarts (seamless travel), 0 = they reconnect."), ECVF_Default);

#if !UE_BUILD_SHIPPING
// Test-only overrides (multi-client tools need a short match); compiled out of Shipping so the official build
// always plays the standard rules. Read by the host when a match starts. Not ECVF_Cheat: the engine refuses
// cheat variables from Engine.ini, and the test tools set these through -ini:Engine:[ConsoleVariables].
static TAutoConsoleVariable<int32> CVarRixeMatchScoreLimit(TEXT("rixe.match.ScoreLimit"), 0,
	TEXT("Test only: score limit of the next matches hosted here (0 = the match rules' value, 100)."), ECVF_Default);
static TAutoConsoleVariable<float> CVarRixeMatchTimeLimit(TEXT("rixe.match.TimeLimit"), 0.f,
	TEXT("Test only: time limit in seconds of the next matches hosted here (0 = the game state's value, 600)."), ECVF_Default);
#endif

// ------------------------------------------------------------------------------------------------ Game state

namespace RixeMatchClockNames
{
	static const FName WinningTeam(TEXT("WinningTeam"));
	static const FName RedScore(TEXT("RedScore"));
	static const FName BlueScore(TEXT("BlueScore"));
	static const FName ScoreLimit(TEXT("ScoreLimit"));
	static const FName MatchOver(TEXT("bMatchOver"));
	static const FName RestartMatch(TEXT("RestartMatch"));
	// Gun Game is free-for-all: the rules' team score limit must never end it (spec 52).
	constexpr int32 GunGameScoreLimit = 1000000;
}

void ARixeGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ARixeGameState, WarmupEnd);
	DOREPLIFETIME(ARixeGameState, MatchEndTime);
	DOREPLIFETIME(ARixeGameState, bReturnToLobby);
	DOREPLIFETIME(ARixeGameState, MatchScoreLimit);
	DOREPLIFETIME(ARixeGameState, bGunGame);
	DOREPLIFETIME(ARixeGameState, GunGameStandings);
	DOREPLIFETIME(ARixeGameState, GunGameLadder);
	DOREPLIFETIME(ARixeGameState, GunGameWinners);
	DOREPLIFETIME(ARixeGameState, Distinctions);
}

void ARixeGameState::MulticastRejoinNotice_Implementation(const FString& Player, int32 Seconds)
{
	if (!HasOfficiallyStarted()) return;
	RixeCode::ShowNote(GetGameInstance(), URixeRejoinSubsystem::NoticeText(Player, Seconds));
}

int32 ARixeGameState::GetRemainingSeconds() const
{
	if (MatchEndTime <= 0.0)
	{
		return -1;
	}
	const double Left = MatchEndTime - GetServerWorldTimeSeconds();
	return Left <= 0.0 ? 0 : FMath::CeilToInt32(Left);
}

int32 ARixeGameState::ReadInt(const UObject* Obj, FName Name, bool& bFound) const
{
	const FIntProperty* Prop = RixeReflect::Find<FIntProperty>(Obj, Name);
	bFound = Prop != nullptr;
	return Prop ? Prop->GetPropertyValue_InContainer(Obj) : 0;
}

int32 ARixeGameState::GetWinningTeam() const
{
	bool bFound = false;
	return ReadInt(this, RixeMatchClockNames::WinningTeam, bFound);
}

void ARixeGameState::Destroyed()
{
	// On a lagging client the old state can be destroyed before seamless travel starts.
	// The HUD still calls GetGameState during that gap. A level collection switch can
	// also restore the old pointer, since SetGameState(nullptr) only clears the world.
	UWorld* World = GetWorld();
	if (!HasAuthority() && World)
	{
		for (ELevelCollectionType Type : { ELevelCollectionType::DynamicSourceLevels, ELevelCollectionType::StaticLevels })
		{
			FLevelCollection* Collection = World->FindCollectionByType(Type);
			if (Collection && Collection->GetGameState() == this)
			{
				Collection->SetGameState(nullptr);
			}
		}
		if (World->GetGameState() == this)
		{
			World->SetGameState(nullptr);
		}
	}
	Super::Destroyed();
}

static bool IsLobbyMatch(const UWorld* World)
{
	return World->GetNetMode() == NM_ListenServer && World->URL.HasOption(TEXT("RixeLobbyMatch"));
}

void ARixeGameState::ApplyToHud(UUserWidget& Hud) const
{
	if (!Hud.WidgetTree)
	{
		return;
	}
	if (bGunGame)	// everyone for themselves: the teams only exist inside the game
	{
		for (const TCHAR* Name : { TEXT("ScoreBox"), TEXT("TxtTeam") })
		{
			if (UWidget* Widget = Hud.WidgetTree->FindWidget(Name))
			{
				Widget->SetVisibility(ESlateVisibility::Collapsed);
			}
		}
	}
	if (bReturnToLobby)
	{
		if (auto* Subtitle = Cast<UTextBlock>(Hud.WidgetTree->FindWidget(TEXT("TxtBannerSub"))))
		{
			Subtitle->SetText(NSLOCTEXT("RixeMatchClock", "LabelReturningToLobbyInAFewSeconds384", "Retour au lobby dans quelques secondes"));
		}
	}
}

void ARixeGameState::SetGunGame()
{
	bGunGame = true;
	ForceNetUpdate();
	OnRep_HudRules();
}

void ARixeGameState::OnRep_HudRules()
{
	TArray<UUserWidget*> Widgets;
	UWidgetBlueprintLibrary::GetAllWidgetsOfClass(this, Widgets, UUserWidget::StaticClass(), true);
	for (UUserWidget* Widget : Widgets)
	{
		if (Widget->GetClass()->GetName() == TEXT("WBP_RixeHUD_C"))
		{
			ApplyToHud(*Widget);
		}
	}
}

bool ARixeGameState::InPrematch(const UWorld* World)
{
	const ARixeGameState* GS = World ? World->GetGameState<ARixeGameState>() : nullptr;
	return GS && !GS->HasOfficiallyStarted();
}

bool ARixeGameState::CanSharePractice(bool bFreeForAll, bool bSelf, int32 ViewerTeam, int32 SubjectTeam)
{
	return bSelf || (!bFreeForAll && ViewerTeam >= 0 && ViewerTeam <= 1 && ViewerTeam == SubjectTeam);
}

bool ARixeGameState::CanObserve(const APawn* Viewer, const APawn* Subject) const
{
	return HasOfficiallyStarted() || (Viewer && Subject && CanSharePractice(bGunGame, Viewer == Subject,
		RixePings::TeamOf(Viewer), RixePings::TeamOf(Subject)));
}

void ARixeGameState::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	UWorld* World = GetWorld();
	if (!HasAuthority() || !World->IsGameWorld()) return;
	if ((World->GetMapName().EndsWith(TEXT("Lvl_RixeRange")) && !ARixeTrial::Enabled(World)) ||
		(World->GetNetMode() == NM_Standalone && World->URL.HasOption(TEXT("RixeHome"))))
	{
		WarmupEnd = -1.0;
		return;
	}
	// Register before PostLogin creates the first pawn and its equipment.
	PracticeSpawn = World->AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateUObject(this, &ARixeGameState::WatchPracticeActor));
	PracticeDispatch = World->OnPostTickDispatch().AddUObject(this, &ARixeGameState::FilterPractice);
	// Also filter local input and projectiles created during this very frame, before replication/rendering.
	PracticePostTick = FWorldDelegates::OnWorldPostActorTick.AddWeakLambda(this, [this](UWorld* W, ELevelTick, float)
	{
		if (W == GetWorld()) FilterPractice();
	});
}

void ARixeGameState::WatchPracticeActor(AActor* Actor)
{
	if (!Actor || HasOfficiallyStarted()) return;
	const bool bCharacter = Actor->IsA<ARixeCharacter>();
	const bool bWeapon = URixeFrameCostSubsystem::IsWeaponClass(Actor->GetClass());
	const FString Name = Actor->GetClass()->GetName();
	if (!bCharacter && !bWeapon && !Name.Contains(TEXT("Projectile")) && !Name.Contains(TEXT("Grenade"))) return;

	PracticeActors.Add(Actor);
	Actor->bAlwaysRelevant = false;
	if (bCharacter)
	{
		Actor->SetCanBeDamaged(false);
	}
	else
	{
		// Equipment can be spawned before its owner is set. Fail closed during that gap.
		Actor->bOnlyRelevantToOwner = true;
		Actor->bNetUseOwnerRelevancy = true;
	}
}

void ARixeGameState::FilterPractice()
{
	// BP_ShooterPlayerController appends to this shared array in its server RPC.
	// Drop messages after network dispatch, before HUD, audio and replication.
	if (const FArrayProperty* Chat = RixeReflect::Find<FArrayProperty>(this, TEXT("ChatLog")))
	{
		FScriptArrayHelper_InContainer(Chat, this).EmptyValues();
	}
	APlayerController* Host = GetWorld()->GetFirstPlayerController();
	if (!Host || !Host->IsLocalController()) return;
	for (auto It = PracticeActors.CreateIterator(); It; ++It)
	{
		AActor* Actor = It->Get();
		if (!Actor)
		{
			It.RemoveCurrentSwap();
			continue;
		}
		const APawn* Pawn = Cast<APawn>(Actor);
		if (!Pawn) Pawn = Cast<APawn>(Actor->GetOwner());
		if (!Pawn) Pawn = Actor->GetInstigator();
		if (CanObserve(Host->GetPawn(), Pawn))
			Host->HiddenActors.Remove(Actor);
		else
			Host->HiddenActors.AddUnique(Actor);
	}
}

void ARixeGameState::FinishWarmup()
{
	const double Now = GetServerWorldTimeSeconds();
	if (Now < WarmupEnd)
	{
		GetWorldTimerManager().SetTimerForNextTick(this, &ARixeGameState::FinishWarmup);
		return;
	}
	UWorld* World = GetWorld();
	World->RemoveOnActorSpawnedHandler(PracticeSpawn);
	World->OnPostTickDispatch().Remove(PracticeDispatch);
	FWorldDelegates::OnWorldPostActorTick.Remove(PracticePostTick);
	FilterPractice();
	TArray<APlayerController*> Players;
	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* PC = It->Get();
		if (!PC) continue;
		if (PC->IsLocalController())
		{
			PC->HiddenActors.RemoveAll([this](const TObjectPtr<AActor>& A) { return !A || PracticeActors.Contains(A.Get()); });
		}
		if (APawn* Pawn = PC->GetPawn(); Pawn && Pawn->IsA<ARixeCharacter>())
		{
			Players.Add(PC);
			// Suppress the Blueprint death/respawn callback. Replace all pawns before selecting any start.
			Pawn->OnDestroyed.RemoveAll(PC);
			PC->UnPossess();
			Pawn->Destroy();
		}
	}
	for (const auto& Item : PracticeActors)
	{
		if (AActor* Actor = Item.Get()) Actor->Destroy();
	}
	PracticeActors.Reset();
	for (const auto& Item : SuspendedPickups)
	{
		if (AActor* Actor = Item.Get()) Actor->SetActorEnableCollision(true);
	}
	SuspendedPickups.Reset();

	WarmupEnd = -1.0;
	for (APlayerController* PC : Players)
	{
		for (const TCHAR* Field : { TEXT("RixeWeaponsUsed"), TEXT("RixeTriggerHeld"), TEXT("RixeReloading"), TEXT("RixeSprintSrv"),
			TEXT("RixeAdsSrv"), TEXT("RixeAdsA0"), TEXT("RixeAdsT0"), TEXT("RixeActTokens"), TEXT("RixeActTokenTime"),
			TEXT("RixeChatCount"), TEXT("RixeChatLastMsg"), TEXT("RixeChatLastTime"), TEXT("RixeChatWinStart"), TEXT("LastChatTime") })
		{
			if (FProperty* Prop = PC->GetClass()->FindPropertyByName(Field))
				Prop->CopyCompleteValue_InContainer(PC, PC->GetClass()->GetDefaultObject());
		}
		// Same spawn path as a normal respawn, including team, loadout and adaptive start.
		if (UFunction* Spawn = PC->FindFunction(TEXT("RixeSpawnAtTeamStart")); Spawn && Spawn->ParmsSize == 0)
			PC->ProcessEvent(Spawn, nullptr);
		else if (AGameModeBase* Mode = World->GetAuthGameMode())
			Mode->RestartPlayer(PC);
	}
	UE_LOG(LogRixeMatch, Log, TEXT("Warmup released %.6f players=%d spawned=%d"), Now, Players.Num(),
		Players.FilterByPredicate([](const APlayerController* PC) { return PC->GetPawn() != nullptr; }).Num());
	if (Rules.IsValid()) StartClock();
	OnOfficialStart.Broadcast();
	ForceNetUpdate();
	if (bReturnToLobby && !bGunGame)
		GetWorldTimerManager().SetTimer(TickHandle, this, &ARixeGameState::CheckScoreRestart, 0.25f, true);
}

void ARixeGameState::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority())
	{
		if (HasOfficiallyStarted()) return;
		for (AActor* Actor : TActorRange<AActor>(GetWorld()))
		{
			if (URixeSharedPickups::IsPickup(Actor) && Actor->GetActorEnableCollision())
			{
				SuspendedPickups.Add(Actor);
				Actor->SetActorEnableCollision(false);
			}
		}
		if (ARixeTrial::Enabled(GetWorld()))
		{
			GetWorld()->SpawnActor<ARixeTrial>();
			StartAttempts = 20; // No team rules to locate on the solo circuit.
		}
		bReturnToLobby = IsLobbyMatch(GetWorld());
		if (bReturnToLobby) OnRep_HudRules();

		// First tick after 1 s: the map's rules actor has begun play and -ExecCmds test overrides have run.
		GetWorldTimerManager().SetTimer(TickHandle, this, &ARixeGameState::ServerTick, 0.25f, true, 1.f);
	}
}

void ARixeGameState::ServerTick()
{
	// The common start gate also applies to modes without the team score/time rules actor.
	if (!Rules.IsValid() && StartAttempts < 20 && !ApplyRules())
	{
		if (++StartAttempts < 20) return;
		RulesAppliedAt = GetWorld()->GetTimeSeconds();
		UE_LOG(LogRixeMatch, Log, TEXT("No team rules actor, warmup without the team match clock."));
	}
	if (!PlayersReady()) return;
	GetWorldTimerManager().ClearTimer(TickHandle);
	WarmupEnd = GetServerWorldTimeSeconds() + WarmupSeconds;
	ForceNetUpdate();
	UE_LOG(LogRixeMatch, Log, TEXT("Warmup start %.6f deadline %.6f"), GetServerWorldTimeSeconds(), WarmupEnd);
	GetWorldTimerManager().SetTimer(TickHandle, this, &ARixeGameState::FinishWarmup, WarmupSeconds, false);
}

void ARixeGameState::OnTimeUp()
{
	// A score-limit victory or a Gun Game winning kill may already have ended the match.
	if (bTimeUp || GetWinningTeam() != 0)
	{
		return;
	}
	// Gun Game is free-for-all: the winner comes from the weapon ladder, not from the team scores.
	URixeGunGameDirector* Director = GetWorld()->GetSubsystem<URixeGunGameDirector>();
	if (Director && Director->IsActive())
	{
		bTimeUp = true;
		Director->HandleTimeUp();
		return;
	}
	EndOnTime();
}

bool ARixeGameState::PlayersReady() const
{
	int32 Ready = 0, Loading = 0;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (APlayerController* PC = It->Get())
		{
			++(PC->HasClientLoadedCurrentWorld() ? Ready : Loading);
		}
	}
	return URixeMatchLibrary::CanStartClock(Ready, Loading, GetWorld()->GetTimeSeconds() - RulesAppliedAt);
}

void ARixeGameState::StartClock()
{
	const double Seconds = URixeMatchLibrary::ResolveTimeLimit(MatchTimeLimit);
	if (Seconds <= 0.0)
	{
		return;
	}
	MatchEndTime = GetServerWorldTimeSeconds() + Seconds;
	// One-shot timer at the exact end time (frame precision), not a poll: a kill after the end must not count.
	GetWorldTimerManager().SetTimer(EndHandle, this, &ARixeGameState::OnTimeUp, static_cast<float>(Seconds), false);
	ForceNetUpdate();
	UE_LOG(LogRixeMatch, Log, TEXT("Match clock started %.1f s after the rules."), GetWorld()->GetTimeSeconds() - RulesAppliedAt);
}

bool ARixeGameState::ApplyRules()
{
	AActor* Found = nullptr;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (FindFProperty<FIntProperty>(It->GetClass(), RixeMatchClockNames::ScoreLimit) && It->FindFunction(RixeMatchClockNames::RestartMatch))
		{
			Found = *It;
			break;
		}
	}
	if (!Found)
	{
		return false;
	}
	Rules = Found;
	const FIntProperty* LimitProp = FindFProperty<FIntProperty>(Found->GetClass(), RixeMatchClockNames::ScoreLimit);
	const int32 Limit = bGunGame ? RixeMatchClockNames::GunGameScoreLimit
		: URixeMatchLibrary::ResolveScoreLimit(LimitProp->GetPropertyValue_InContainer(Found));
	LimitProp->SetPropertyValue_InContainer(Found, Limit);
	const double Seconds = URixeMatchLibrary::ResolveTimeLimit(MatchTimeLimit);
	MatchScoreLimit = bGunGame ? 0 : Limit;	// 0 hides the team objective
	RulesAppliedAt = GetWorld()->GetTimeSeconds();
	ForceNetUpdate();
	if (bGunGame)
	{
		UE_LOG(LogRixeMatch, Log, TEXT("Match rules: Gun Game (free-for-all, no team score limit), time limit %d s."), FMath::RoundToInt32(Seconds));
	}
	else
	{
		UE_LOG(LogRixeMatch, Log, TEXT("Match rules: first team to %d, time limit %d s."), Limit, FMath::RoundToInt32(Seconds));
	}
	// Read by the game mode when the match rules restart the match.
	if (AGameModeBase* Mode = GetWorld()->GetAuthGameMode())
	{
		Mode->bUseSeamlessTravel = bReturnToLobby || CVarRixeMatchSeamlessRestart.GetValueOnGameThread() != 0;
		UE_LOG(LogRixeMatch, Log, TEXT("Match restart: players %s."),
			Mode->bUseSeamlessTravel ? TEXT("stay connected (seamless travel)") : TEXT("reconnect"));
	}
	return true;
}

bool ARixeGameState::EndMatch(int32 Result)
{
	if (!HasAuthority() || !HasOfficiallyStarted() || Result == 0 || GetWinningTeam() != 0)
	{
		return false;
	}
	FIntProperty* WinProp = FindFProperty<FIntProperty>(GetClass(), RixeMatchClockNames::WinningTeam);
	if (!WinProp)
	{
		UE_LOG(LogRixeMatch, Error, TEXT("Match end: the game state has no WinningTeam, match not ended."));
		return false;
	}
	// Same end state as a score-limit victory: scoring, respawns, actions and the bot director stop on WinningTeam != 0.
	WinProp->SetPropertyValue_InContainer(this, Result);
	if (AActor* R = Rules.Get())
	{
		if (const FBoolProperty* Over = FindFProperty<FBoolProperty>(R->GetClass(), RixeMatchClockNames::MatchOver))
		{
			Over->SetPropertyValue_InContainer(R, true);
		}
	}
	ForceNetUpdate();
	GetWorldTimerManager().SetTimer(RestartHandle, this, &ARixeGameState::RestartAfterEnd, 6.f, false);
	return true;
}

void ARixeGameState::EndOnTime()
{
	bTimeUp = true;
	bool bRed = false, bBlue = false;
	const int32 Red = ReadInt(this, RixeMatchClockNames::RedScore, bRed);
	const int32 Blue = ReadInt(this, RixeMatchClockNames::BlueScore, bBlue);
	if (!bRed || !bBlue)
	{
		UE_LOG(LogRixeMatch, Error, TEXT("Match time up but the game state has no RedScore/BlueScore: match not ended."));
		return;
	}
	const int32 Result = URixeMatchLibrary::TimeUpResult(Red, Blue);
	if (EndMatch(Result))
	{
		UE_LOG(LogRixeMatch, Log, TEXT("Match time up: red %d, blue %d, %s."), Red, Blue,
			Result == 1 ? TEXT("red wins") : (Result == 2 ? TEXT("blue wins") : TEXT("draw")));
	}
}

// Score victories schedule RestartMatch in BP_RixeMatchRules. Preserve the remaining banner time.
void ARixeGameState::CheckScoreRestart()
{
	if (GetWinningTeam() == 0) return;
	GetWorldTimerManager().ClearTimer(TickHandle);
	if (bTimeUp || !Rules.IsValid()) return;
	const FString Restart = RixeMatchClockNames::RestartMatch.ToString();
	const float Remaining = UKismetSystemLibrary::K2_GetTimerRemainingTime(Rules.Get(), Restart);
	if (Remaining < 0.f) return;
	UKismetSystemLibrary::K2_ClearTimer(Rules.Get(), Restart);
	GetWorldTimerManager().SetTimer(RestartHandle, this, &ARixeGameState::RestartAfterEnd, FMath::Max(Remaining, 0.01f), false);
}

void ARixeGameState::RestartAfterEnd()
{
	if (bReturnToLobby)
	{
		const FString URL = ARixeLobbyMode::ReturnUrl(GetWorld()->URL.Map, bGunGame);
		if (!GetWorld()->ServerTravel(URL, true))
			UE_LOG(LogRixeMatch, Error, TEXT("Match end: lobby travel rejected."));
		return;
	}
	AActor* R = Rules.Get();
	UFunction* Fn = R ? R->FindFunction(RixeMatchClockNames::RestartMatch) : nullptr;
	if (!Fn || Fn->ParmsSize != 0)
	{
		UE_LOG(LogRixeMatch, Error, TEXT("Match end: the match rules' RestartMatch is missing, no restart."));
		return;
	}
	R->ProcessEvent(Fn, nullptr);
}

// ------------------------------------------------------------------------------------------------ Library

int32 URixeMatchLibrary::ResolveScoreLimit(int32 RulesValue)
{
	int32 Limit = RulesValue;
#if !UE_BUILD_SHIPPING
	if (CVarRixeMatchScoreLimit.GetValueOnGameThread() > 0)
	{
		Limit = CVarRixeMatchScoreLimit.GetValueOnGameThread();
	}
#endif
	return FMath::Max(Limit, 1);
}

double URixeMatchLibrary::ResolveTimeLimit(double DefaultSeconds)
{
	double Seconds = DefaultSeconds;
#if !UE_BUILD_SHIPPING
	if (CVarRixeMatchTimeLimit.GetValueOnGameThread() > 0.f)
	{
		Seconds = CVarRixeMatchTimeLimit.GetValueOnGameThread();
	}
#endif
	return Seconds > 0.0 ? Seconds : 0.0;
}

bool URixeMatchLibrary::CanStartClock(int32 Ready, int32 Loading, double WaitedSeconds)
{
	constexpr double MaxWaitSeconds = 20.0;	// a player who never finishes loading must not hold the match
	return (Ready > 0 && Loading == 0) || WaitedSeconds >= MaxWaitSeconds;
}

int32 URixeMatchLibrary::TimeUpResult(int32 RedScore, int32 BlueScore)
{
	return RedScore > BlueScore ? 1 : (BlueScore > RedScore ? 2 : 3);
}

FString URixeMatchLibrary::EndBannerText(int32 WinningTeam)
{
	switch (WinningTeam)
	{
	case 1: return NSLOCTEXT("RixeMatchClock", "LabelRedTeamWins391", "VICTOIRE DE L'ÉQUIPE ROUGE").ToString();
	case 2: return NSLOCTEXT("RixeMatchClock", "LabelBlueTeamWins392", "VICTOIRE DE L'ÉQUIPE BLEUE").ToString();
	case 3: return NSLOCTEXT("RixeMatchClock", "LabelDraw393", "ÉGALITÉ").ToString();
	case ARixeGameState::FreeForAllWin: return NSLOCTEXT("RixeMatchClock", "LabelMatchOver394", "FIN DE LA PARTIE").ToString();
	default: return FString();
	}
}

FString URixeMatchLibrary::GunGameEndText(const TArray<FString>& Winners)
{
	if (Winners.IsEmpty())
	{
		return FString();
	}
	// The name stays as the player wrote it: upper-casing could make two different names look alike (#172).
	return Winners.Num() == 1 ? NSLOCTEXT("RixeMatchClock", "LabelWinner395", "VICTOIRE DE ").ToString() + Winners[0] : EndBannerText(3);
}

TArray<FString> URixeMatchLibrary::GunGameHudLines(const TArray<FRixeGunGameStanding>& Standings, const TArray<FName>& Ladder, const FString& Player)
{
	TArray<FString> Lines;
	const FRixeGunGameStanding* Own = Player.IsEmpty() ? nullptr : Standings.FindByPredicate([&Player](const FRixeGunGameStanding& Row) { return Row.Player == Player; });
	if (!Own || !Ladder.IsValidIndex(Own->Step - 1))
	{
		return Lines;
	}
	Lines.Add(FString::Format(*NSLOCTEXT("RixeMatchClock", "LabelTier012396", "PALIER {0}/{1} : {2}").ToString(), {
			FString::FromInt(Own->Step),
			FString::FromInt(Ladder.Num()), Ladder[Own->Step - 1].ToString().ToUpper()}));
	Lines.Add(Ladder.IsValidIndex(Own->Step) ? NSLOCTEXT("RixeMatchClock", "LabelNext397", "ENSUITE : ").ToString() + Ladder[Own->Step].ToString().ToUpper() : NSLOCTEXT("RixeMatchClock", "LabelFinalWeapon398", "DERNIÈRE ARME").ToString());
	// Best first, so the first other connected player is the one to catch or to hold off.
	const FRixeGunGameStanding* Rival = Standings.FindByPredicate([Own](const FRixeGunGameStanding& Row) { return &Row != Own && Row.bConnected; });
	if (Rival)
	{
		Lines.Add(FString::Format(*NSLOCTEXT("RixeMatchClock", "LabelTopOpponent0Tier1399", "MEILLEUR ADVERSAIRE : {0}, PALIER {1}").ToString(), {Rival->Player, FString::FromInt(Rival->Step)}));
	}
	return Lines;
}

TArray<FString> URixeMatchLibrary::GunGameResultLines(const TArray<FRixeGunGameStanding>& Standings, int32 Steps)
{
	TArray<FString> Lines;
	for (const FRixeGunGameStanding& Row : Standings)
	{
		Lines.Add(FString::Format(*(Row.Eliminations > 1 ?
			NSLOCTEXT("RixeMatchClock", "Label01Tier23Kills4400Plural", "{0}. {1} : palier {2}/{3}, {4} éliminations") :
			NSLOCTEXT("RixeMatchClock", "Label01Tier23Kills4400", "{0}. {1} : palier {2}/{3}, {4} élimination")).ToString(), {
			FString::FromInt(Lines.Num() + 1), Row.Player, FString::FromInt(Row.Step),
			FString::FromInt(Steps),
			FString::FromInt(Row.Eliminations)}));
	}
	return Lines;
}

int32 URixeMatchLibrary::FreeForAllResultFor(const TArray<FString>& Winners, const FString& Player)
{
	if (Winners.IsEmpty())
	{
		return 3;
	}
	if (Player.IsEmpty() || !Winners.Contains(Player))
	{
		return 2;
	}
	return Winners.Num() == 1 ? 1 : 3;
}

FString URixeMatchLibrary::FormatClock(int32 Seconds)
{
	return Seconds < 0 ? FString() : FString::Printf(TEXT("%d:%02d"), Seconds / 60, Seconds % 60);
}

// ------------------------------------------------------------------------------------------------ Overlay

namespace RixeMatchClock
{
	static void DrawCentredText(FSlateWindowElementList& Out, int32 Layer, const FGeometry& G, const FString& Text,
		const FSlateFontInfo& Font, float CentreX, float Top, const FLinearColor& Color)
	{
		FSlateRenderer* Renderer = FSlateApplication::Get().GetRenderer();
		if (!Renderer)
		{
			return;
		}
		const FVector2f Size(Renderer->GetFontMeasureService()->Measure(Text, Font));
		const FVector2f Pos(CentreX - Size.X * 0.5f, Top);
		// Drop shadow first, for readability over bright scenes.
		FSlateDrawElement::MakeText(Out, Layer, G.ToPaintGeometry(Size, FSlateLayoutTransform(Pos + FVector2f(2.f, 2.f))),
			Text, Font, ESlateDrawEffect::None, FLinearColor(0.f, 0.f, 0.f, 0.75f));
		FSlateDrawElement::MakeText(Out, Layer + 1, G.ToPaintGeometry(Size, FSlateLayoutTransform(Pos)),
			Text, Font, ESlateDrawEffect::None, Color);
	}

	/** Centred lines on one dark plate, the first one larger. */
	static void DrawLines(FSlateWindowElementList& Out, int32 Layer, const FGeometry& G, const TArray<FString>& Lines, float CentreX, float Top)
	{
		FSlateRenderer* Renderer = FSlateApplication::Get().GetRenderer();
		if (!Renderer || Lines.IsEmpty())
		{
			return;
		}
		const FSlateFontInfo First = FCoreStyle::GetDefaultFontStyle("Bold", 15), Other = FCoreStyle::GetDefaultFontStyle("Bold", 11);
		float Width = 0.f;
		for (int32 i = 0; i < Lines.Num(); ++i)
		{
			Width = FMath::Max(Width, static_cast<float>(Renderer->GetFontMeasureService()->Measure(Lines[i], i == 0 ? First : Other).X));
		}
		static const FSlateColorBrush White(FLinearColor::White);
		const FVector2f Size(Width + 24.f, 10.f + 24.f + 20.f * (Lines.Num() - 1));
		FSlateDrawElement::MakeBox(Out, Layer, G.ToPaintGeometry(Size, FSlateLayoutTransform(FVector2f(CentreX - Size.X * 0.5f, Top))),
			&White, ESlateDrawEffect::None, FLinearColor(0.004f, 0.01f, 0.02f, 0.8f));
		float Y = Top + 4.f;
		for (int32 i = 0; i < Lines.Num(); ++i)
		{
			DrawCentredText(Out, Layer, G, Lines[i], i == 0 ? First : Other, CentreX, Y, i == 0 ? FLinearColor::White : FLinearColor(0.75f, 0.9f, 1.f, 0.9f));
			Y += i == 0 ? 24.f : 20.f;
		}
	}
}

void URixeMatchClockWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::HitTestInvisible);
	ForceVolatile(true);
}

int32 URixeMatchClockWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	LayerId = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	const UWorld* World = GetWorld();
	const ARixeGameState* GS = World ? World->GetGameState<ARixeGameState>() : nullptr;
	if (!GS || !FSlateApplication::IsInitialized())
	{
		return LayerId;
	}
	const float CentreX = AllottedGeometry.GetLocalSize().X * 0.5f;
	if (GS->GetWinningTeam() != 0)
	{
		if (GS->bGunGame)	// the HUD banner only says that the match is over
		{
			TArray<FString> Lines = URixeMatchLibrary::GunGameResultLines(GS->GunGameStandings, GS->GunGameLadder.Num());
			const FString Outcome = URixeMatchLibrary::GunGameEndText(GS->GunGameWinners);
			if (!Outcome.IsEmpty())
			{
				Lines.Insert(Outcome, 0);
			}
			Lines.Append(FRixeDistinctionRule::Lines(GS->Distinctions));
			RixeMatchClock::DrawLines(OutDrawElements, LayerId + 1, AllottedGeometry, Lines, CentreX,
				RixeScore::PanelTop(AllottedGeometry.GetLocalSize().Y, 34.f + 20.f * Lines.Num(), true));
		}
		return LayerId + 2;
	}
	if (!GS->HasOfficiallyStarted())
	{
		if (GS->WarmupEnd > 0.0)
		{
			const int32 Count = FMath::Clamp(FMath::CeilToInt(GS->WarmupEnd - GS->GetServerWorldTimeSeconds()), 1, 8);
			RixeMatchClock::DrawCentredText(OutDrawElements, LayerId + 1, AllottedGeometry,
				FString::Format(*NSLOCTEXT("RixeMatchClock", "Warmup", "ÉCHAUFFEMENT  {0}").ToString(), {FString::FromInt(Count)}),
				FCoreStyle::GetDefaultFontStyle("Bold", 20), CentreX, RixePresentation::ClockTop, RixePresentation::Signal);
		}
		return LayerId + 1;
	}
	const int32 Left = GS->GetRemainingSeconds();
	// Under the HUD's score box and team label (WBP_RixeHUD, top centre, same DPI-scaled units), or in their place.
	float Top = GS->bGunGame ? RixePresentation::GunGameClockTop : RixePresentation::ClockTop;
	if (Left >= 0 || GS->MatchScoreLimit > 0)
	{
		static const FSlateColorBrush White(FLinearColor::White);
		const float Height = (Left >= 0 ? 32.f : 0.f) + (GS->MatchScoreLimit > 0 ? 22.f : 0.f);
		const auto Plate = [&](float X, float Y, float W, float H, const FLinearColor& Tint)
		{
			FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 1,
				AllottedGeometry.ToPaintGeometry(FVector2f(W, H), FSlateLayoutTransform(FVector2f(X, Y))),
				&White, ESlateDrawEffect::None, Tint);
		};
		Plate(CentreX - 68.f, Top, 136.f, Height, FLinearColor(0.004f, 0.01f, 0.02f, 0.94f));
		const bool bUrgent = Left >= 0 && Left <= 60;
		Plate(CentreX - 22.f, Top + Height, 44.f, 2.f, bUrgent ? FLinearColor(1.f, 0.45f, 0.08f) : RixePresentation::Signal);
	}
	if (Left >= 0)
	{
		const FLinearColor Color = Left <= 60 ? FLinearColor(1.f, 0.6f, 0.15f) : FLinearColor::White;
		RixeMatchClock::DrawCentredText(OutDrawElements, LayerId + 1, AllottedGeometry, URixeMatchLibrary::FormatClock(Left),
			FCoreStyle::GetDefaultFontStyle("Bold", 22), CentreX, Top, Color);
		Top += 32.f;
	}
	if (GS->MatchScoreLimit > 0)
	{
		RixeMatchClock::DrawCentredText(OutDrawElements, LayerId + 1, AllottedGeometry,
			FString::Format(*NSLOCTEXT("RixeMatchClock", "LabelTarget0401", "OBJECTIF {0}").ToString(), {FString::FromInt(GS->MatchScoreLimit)}), FCoreStyle::GetDefaultFontStyle("Bold", 13), CentreX, Top,
			FLinearColor(0.8f, 0.94f, 1.f));
		Top += 22.f;
	}
	if (GS->bGunGame)
	{
		const APlayerController* Owner = GetOwningPlayer();
		const APlayerState* Own = Owner ? Owner->PlayerState : nullptr;
		const TArray<FString> Lines = URixeMatchLibrary::GunGameHudLines(GS->GunGameStandings, GS->GunGameLadder, Own ? Own->GetPlayerName() : FString());
		RixeMatchClock::DrawLines(OutDrawElements, LayerId + 1, AllottedGeometry, Lines, CentreX, Top + 6.f);
		Top += Lines.IsEmpty() ? 0.f : 20.f + 20.f * Lines.Num();	// 6 above, then the plate (34, and 20 per line after the first)
	}
	// Under everything else, so that nothing moves when it appears.
	const URixeNetStatsSubsystem* Net = UGameInstance::GetSubsystem<URixeNetStatsSubsystem>(World->GetGameInstance());
	const FString Warning = Net ? FRixeLinkQuality::TextFor(Net->GetLinkWarning()) : FString();
	if (!Warning.IsEmpty())
	{
		RixeMatchClock::DrawCentredText(OutDrawElements, LayerId + 1, AllottedGeometry, Warning, FCoreStyle::GetDefaultFontStyle("Bold", 12),
			CentreX, Top + 8.f, FLinearColor(1.f, 0.6f, 0.15f));
	}
	return LayerId + 2;
}

void URixeMatchClockSubsystem::PlayerControllerChanged(APlayerController* NewPlayerController)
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
	Widget = CreateWidget<URixeMatchClockWidget>(NewPlayerController, URixeMatchClockWidget::StaticClass(), TEXT("RixeMatchClock"));
	if (Widget)
	{
		// Above the crosshair (-10) and the other HUD widgets (0 to 2), under the scoreboard (4) and the menus (10).
		Widget->AddToPlayerScreen(3);
	}
}
