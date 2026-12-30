// RIXE adaptive spawn choice.
#include "RixeSpawnSelector.h"

#include "RixeArenaStarts.h"
#include "RixeGunGameDirector.h"
#include "RixeMatchClock.h"
#include "RixeReflect.h"
#include "RixeScoreboard.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "Misc/Optional.h"
#include "ProfilingDebugging/CsvProfiler.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogRixeSpawn, Log, All);

// Columns of a CSV capture (issue 251). Place: all the work done here for a new pawn; Move: the teleports, part of Place;
// SightTraces: number of line traces. The Blueprint respawn around it is in none of them. Compiled out in Shipping.
CSV_DEFINE_CATEGORY(RixeSpawn, true);

double FRixeSpawnRules::Score(const FRixeSpawnCandidate& C)
{
	double Score = 100.0;
	if (C.NearestEnemy >= 0.0)
	{
		Score = 100.0 * FMath::Min(C.NearestEnemy, SafeDistance) / SafeDistance;
		if (C.NearestEnemy < DangerDistance)
		{
			Score -= 100.0;
		}
		if (C.bSeenByEnemy)
		{
			Score -= 150.0;	// worse than any distance: a hidden start always beats a visible one, unless an enemy is right there
		}
	}
	if (C.NearestAlly >= 0.0 && C.NearestAlly < AllyDistance)
	{
		Score += 10.0;
	}
	double History = 0.0;
	if (C.SinceLastUse >= 0.0 && C.SinceLastUse < ReuseSeconds)
	{
		History += 40.0 * (1.0 - C.SinceLastUse / ReuseSeconds);
	}
	if (C.SinceDeathNearby >= 0.0 && C.SinceDeathNearby < DeathSeconds)
	{
		History += 30.0 * (1.0 - C.SinceDeathNearby / DeathSeconds);
	}
	// A trapped zone stays bad for as long as it is remembered. Not added to the rest: the same deaths are already in it.
	Score -= IsTrapped(C) ? FMath::Max(History, 90.0) : History;
	if (C.bOccupied)
	{
		Score -= 1000.0;
	}
	return Score;
}

TArray<int32> FRixeSpawnRules::Rank(const TArray<FRixeSpawnCandidate>& Candidates)
{
	TArray<double> Scores;
	TArray<int32> Order;
	for (int32 Index = 0; Index < Candidates.Num(); ++Index)
	{
		Scores.Add(Score(Candidates[Index]));
		Order.Add(Index);
	}
	Order.StableSort([&Scores](int32 A, int32 B) { return Scores[A] > Scores[B]; });
	return Order;
}

int32 FRixeSpawnRules::Choose(TArray<FRixeSpawnCandidate>& Candidates, TFunctionRef<bool(int32)> IsSeen, TFunctionRef<bool(int32)> Take)
{
	TArray<int32> Order = Rank(Candidates);
	for (int32 Next = 0; Next < Order.Num();)
	{
		const int32 First = Order[Next];
		if (!Candidates[First].bSeenByEnemy && IsSeen(First))
		{
			Candidates[First].bSeenByEnemy = true;
			Order = Rank(Candidates);	// the starts refused so far keep their places: this one was behind them and only went down
		}
		else if (Take(First))
		{
			return First;
		}
		else
		{
			++Next;
		}
	}
	return INDEX_NONE;
}

bool FRixeSpawnRules::IsEarlyDeath(bool bKilledByEnemy, double SecondsSinceSpawn)
{
	return bKilledByEnemy && SecondsSinceSpawn >= 0.0 && SecondsSinceSpawn < EarlyDeathSeconds;
}

bool FRixeSpawnRules::IsTrapped(const FRixeSpawnCandidate& Candidate)
{
	return Candidate.RecentEarlyDeaths >= TrapDeaths;
}

bool FRixeSpawnRules::IsEnemy(bool bFreeForAll, int32 OwnTeam, int32 OtherTeam)
{
	return OtherTeam >= 0 && (bFreeForAll || (OwnTeam >= 0 && OtherTeam != OwnTeam));
}

namespace RixeSpawn
{
	static const FName Red(TEXT("RED"));
	static const FName Blue(TEXT("BLUE"));

	/** 0 red, 1 blue, -1 no team tag. */
	static int32 TeamOfStart(const APlayerStart* Start)
	{
		return Start->ActorHasTag(Red) ? 0 : (Start->ActorHasTag(Blue) ? 1 : -1);
	}

	static int32 TeamOfPawn(const APawn* Pawn)
	{
		const FByteProperty* Prop = RixeReflect::Find<FByteProperty>(Pawn, TEXT("Team Byte"));
		return Prop ? static_cast<int32>(Prop->GetPropertyValue_InContainer(Pawn)) : -1;
	}

	static bool IsAlive(const APawn* Pawn)
	{
		double Hp = 0.0;
		const FBoolProperty* Dead = RixeReflect::Find<FBoolProperty>(Pawn, TEXT("bDeadRep"));
		return !(Dead && Dead->GetPropertyValue_InContainer(Pawn)) && !(RixeScore::ReadPawnHealth(Pawn, Hp) && Hp <= 0.0);
	}
}

double FRixeSpawnRules::BotDelay(int32 Team, int32 Index)
{
	const double Turn = 2.0 * FMath::Max(Index, 0) + FMath::Clamp(Team, 0, 1);
	return FMath::Min(Turn * BotSpacing, MaxBotDelay);
}

void URixeSpawnSelector::SpawnBotInTurn(AActor* Director, uint8 Team, int32 Index)
{
	if (Director && ARixeGameState::InPrematch(Director->GetWorld())) return;
	UWorld* World = Director ? Director->GetWorld() : nullptr;
	if (!World)
	{
		return;
	}
	const auto Spawn = [Director, Team]()
	{
		const ARixeGameState* Match = Director->GetWorld()->GetGameState<ARixeGameState>();
		UFunction* SpawnBot = Director->FindFunction(TEXT("SpawnBot"));
		if (!SpawnBot || SpawnBot->ParmsSize != sizeof(uint8))
		{
			UE_LOG(LogRixeSpawn, Error, TEXT("%s has no SpawnBot(Team): no bot."), *Director->GetClass()->GetName());
		}
		else if (!Match || Match->GetWinningTeam() == 0)
		{
			uint8 Params = Team;
			Director->ProcessEvent(SpawnBot, &Params);
		}
	};
	const double Delay = FRixeSpawnRules::BotDelay(Team, Index);
	if (Delay <= 0.0)
	{
		Spawn();
		return;
	}
	FTimerHandle Unused;
	World->GetTimerManager().SetTimer(Unused, FTimerDelegate::CreateWeakLambda(Director, Spawn), Delay, false);
}

bool URixeSpawnSelector::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void URixeSpawnSelector::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	URixeScoreTracker* Tracker = InWorld.GetNetMode() != NM_Client ? InWorld.GetSubsystem<URixeScoreTracker>() : nullptr;
	if (Tracker)
	{
		DeathHandle = Tracker->OnDeath.AddUObject(this, &URixeSpawnSelector::HandleDeath);
	}
}

void URixeSpawnSelector::Deinitialize()
{
	if (NumSpawns > 0)
	{
		UE_LOG(LogRixeSpawn, Log, TEXT("Spawns of the match: %d, hit within %.0f s: %d."), NumSpawns, FRixeSpawnRules::EarlySeconds, NumEarlyHits);
		FString ByStart;
		EarlyDeathsByStart.ValueSort([](int32 A, int32 B) { return A > B; });
		for (const TPair<FString, int32>& Entry : EarlyDeathsByStart)
		{
			ByStart += FString::Printf(TEXT("%s%s %d"), ByStart.IsEmpty() ? TEXT("") : TEXT(", "), *Entry.Key, Entry.Value);
		}
		UE_LOG(LogRixeSpawn, Log, TEXT("Killed within %.0f s of a spawn: %d (red %d, blue %d), trapped starts avoided %d, by start: %s."),
			FRixeSpawnRules::EarlyDeathSeconds, NumEarlyDeaths, EarlyDeathsByTeam[0], EarlyDeathsByTeam[1], NumTrapsAvoided,
			ByStart.IsEmpty() ? TEXT("none") : *ByStart);
	}
	if (URixeScoreTracker* Tracker = GetWorld() ? GetWorld()->GetSubsystem<URixeScoreTracker>() : nullptr)
	{
		Tracker->OnDeath.Remove(DeathHandle);
	}
	Super::Deinitialize();
}

FRixeSpawnCandidate URixeSpawnSelector::Evaluate(FName Start, const FVector& Place, const TArray<FOther>& Others, int32 Team, bool bFreeForAll) const
{
	const double Now = GetWorld()->GetTimeSeconds();
	FRixeSpawnCandidate Result;
	for (const FOther& Other : Others)
	{
		const double Distance = FVector::Dist(Place, Other.Location);
		Result.bOccupied |= Distance < 100.0;
		double& Nearest = Other.bEnemy ? Result.NearestEnemy : Result.NearestAlly;
		Nearest = Nearest < 0.0 ? Distance : FMath::Min(Nearest, Distance);
	}
	if (const double* Used = LastUse.Find(Start))
	{
		Result.SinceLastUse = Now - *Used;
	}
	for (const FDeathSpot& Death : Deaths)
	{
		if (FVector::Dist(Place, Death.Location) < FRixeSpawnRules::DeathRadius)
		{
			Result.SinceDeathNearby = Now - Death.Time;	// the list is in time order: the last one found is the latest
		}
	}
	for (const FEarlyDeath& Death : EarlyDeaths)
	{
		Result.RecentEarlyDeaths += (bFreeForAll || Death.Team == Team) && FVector::Dist(Place, Death.Start) < FRixeSpawnRules::DeathRadius ? 1 : 0;
	}
	return Result;
}

bool URixeSpawnSelector::IsInSight(const FVector& Place, const TArray<FOther>& Others, const APawn* Pawn) const
{
	const UWorld* World = GetWorld();
	for (const FOther& Other : Others)
	{
		if (!Other.bEnemy)
		{
			continue;
		}
		// What hides a character, by its answer to the visibility channel: a trigger volume in a doorway is no wall.
		// Another character in the way protects nobody.
		FCollisionQueryParams Params(SCENE_QUERY_STAT(RixeSpawnSight), false, Other.Pawn);
		FCollisionResponseParams Walls(ECR_Block);
		Walls.CollisionResponse.SetResponse(ECC_Pawn, ECR_Ignore);
		Walls.CollisionResponse.SetResponse(ECC_PhysicsBody, ECR_Ignore);
		const FVector Eye = Other.Pawn->GetPawnViewLocation();
		Params.AddIgnoredActor(Pawn);
		const auto IsClear = [&](const FVector& Target)
		{
			CSV_CUSTOM_STAT(RixeSpawn, SightTraces, 1, ECsvCustomStatOp::Accumulate);
			return !World->LineTraceTestByChannel(Eye, Target, ECC_Visibility, Params, Walls);
		};
		if (IsClear(Place) || IsClear(Place + FVector(0.0, 0.0, 60.0)))
		{
			return true;
		}
	}
	return false;
}

void URixeSpawnSelector::PlaceNewPawn(APawn* Pawn, AController* NewController)
{
	if (ARixeGameState::InPrematch(GetWorld())) return;
	UWorld* World = GetWorld();
	const AGameModeBase* Mode = World ? World->GetAuthGameMode() : nullptr;
	if (!Mode || !Pawn || !NewController || !Pawn->HasAuthority() || Pawn->CreationTime != static_cast<float>(World->GetTimeSeconds())
		|| Fresh.Contains(Pawn) || RixeSpawn::TeamOfPawn(Pawn) < 0)
	{
		return;	// an older pawn changing hands, or not a match character
	}
	CSV_SCOPED_TIMING_STAT(RixeSpawn, Place);
	TArray<APlayerStart*> Placed;
	const APlayerStart* From = nullptr;
	double FromDistance = 400.0;	// bots are created up to 255 cm away from their start
	for (APlayerStart* Start : TActorRange<APlayerStart>(World))
	{
		Placed.Add(Start);
		const double Distance = FVector::Dist2D(Start->GetActorLocation(), Pawn->GetActorLocation());
		if (Distance < FromDistance)
		{
			FromDistance = Distance;
			From = Start;
		}
	}
	if (!From)
	{
		return;	// not created on a start (editor "play from here", placed character)
	}
	const double Now = World->GetTimeSeconds();
	Deaths.RemoveAll([Now](const FDeathSpot& Death) { return Now - Death.Time > FRixeSpawnRules::DeathSeconds; });
	EarlyDeaths.RemoveAll([Now](const FEarlyDeath& Death) { return Now - Death.Time > FRixeSpawnRules::TrapMemorySeconds; });
	const bool bFreeForAll = FRixeGunGameNames::IsRequested(Mode->OptionsString);
	const int32 Team = RixeSpawn::TeamOfStart(From);
	Placed.RemoveAll([Team, bFreeForAll](const APlayerStart* Start) { return !bFreeForAll && RixeSpawn::TeamOfStart(Start) != Team; });
	Placed.Sort([](const APlayerStart& A, const APlayerStart& B) { return A.GetFName().LexicalLess(B.GetFName()); });
	const int32 Original = Placed.IndexOfByKey(From);
	TArray<RixeSpawn::FStart> Starts;
	for (const APlayerStart* Start : Placed)
	{
		Starts.Add({ Start->GetFName(), Start->GetActorLocation(), Start->GetActorRotation() });
	}
	// Keep the level starts first on ties. Only these can be the source of a Blueprint spawn.
	RixeSpawn::AppendArenaStarts(Starts, World->GetMapName(), Team, bFreeForAll);

	TArray<FOther> Others;
	for (const APawn* Other : TActorRange<APawn>(World))
	{
		const int32 OtherTeam = RixeSpawn::TeamOfPawn(Other);
		if (Other != Pawn && OtherTeam >= 0 && RixeSpawn::IsAlive(Other))
		{
			Others.Add({ Other, Other->GetActorLocation(), FRixeSpawnRules::IsEnemy(bFreeForAll, Team, OtherTeam) });
		}
	}
	TArray<FRixeSpawnCandidate> Candidates;
	for (const RixeSpawn::FStart& Start : Starts)
	{
		Candidates.Add(Evaluate(Start.Name, Start.Location, Others, Team, bFreeForAll));
	}
	TArray<TOptional<bool>> Sights;	// by start; unset while nobody asked
	Sights.SetNum(Starts.Num());
	const auto IsSeen = [&](int32 Index)
	{
		if (!Sights[Index].IsSet())
		{
			Sights[Index] = IsInSight(Starts[Index].Location, Others, Pawn);
		}
		return Sights[Index].GetValue();
	};
	int32 Usual = INDEX_NONE;	// the choice without the trap rule, needed only when there is a trap; asked before anything moves
	if (Candidates.ContainsByPredicate(&FRixeSpawnRules::IsTrapped))
	{
		TArray<FRixeSpawnCandidate> WithoutTraps = Candidates;
		for (FRixeSpawnCandidate& Candidate : WithoutTraps)
		{
			Candidate.RecentEarlyDeaths = 0;
		}
		Usual = FRixeSpawnRules::Choose(WithoutTraps, IsSeen, [](int32) { return true; });
	}
	const FVector Offset = Pawn->GetActorLocation() - From->GetActorLocation();
	const int32 Best = FRixeSpawnRules::Choose(Candidates, IsSeen, [&](int32 Index)
	{
		CSV_SCOPED_TIMING_STAT(RixeSpawn, Move);
		const RixeSpawn::FStart& Start = Starts[Index];
		if (Index < Placed.Num())
		{
			return Index == Original || Pawn->TeleportTo(Start.Location + Offset, Start.Rotation);
		}
		// The Blueprint's random bot offset can cross cover. Use the exact point we traced,
		// and try the next candidate if a collision would force an adjustment.
		return !World->EncroachingBlockingGeometry(Pawn, Start.Location, Start.Rotation)
			&& Pawn->TeleportTo(Start.Location, Start.Rotation);
	});
	const int32 Used = Best != INDEX_NONE ? Best : Original;
	const RixeSpawn::FStart& Chosen = Starts[Used];
	if (Usual != INDEX_NONE && Usual != Used && FRixeSpawnRules::IsTrapped(Candidates[Usual]) && !FRixeSpawnRules::IsTrapped(Candidates[Used]))
	{
		++NumTrapsAvoided;
		UE_LOG(LogRixeSpawn, Log, TEXT("Spawn trap avoided: %s (%d early deaths in %.0f s), %s instead."),
			*Starts[Usual].Name.ToString(), Candidates[Usual].RecentEarlyDeaths, FRixeSpawnRules::TrapMemorySeconds, *Chosen.Name.ToString());
	}
	LastUse.Add(Chosen.Name, Now);
	for (auto It = Fresh.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			It.RemoveCurrent();
		}
	}
	Fresh.Add(Pawn, Now);
	for (auto It = Births.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid() || Now - It.Value().Time > FRixeSpawnRules::EarlyDeathSeconds)
		{
			It.RemoveCurrent();
		}
	}
	Births.Add(Pawn, { Chosen.Name, Chosen.Location, Now, Team });
	++NumSpawns;
	Pawn->OnTakeAnyDamage.AddUniqueDynamic(this, &URixeSpawnSelector::HandleDamage);

	APlayerController* PC = Cast<APlayerController>(NewController);
	if (PC && PC->IsLocalController() && Used != Original)
	{
		// First spawn of the host: the game mode turns the view to the start it had chosen, after the possession.
		World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(PC, [PC, Pawn = TWeakObjectPtr<APawn>(Pawn), View = Chosen.Rotation]()
		{
			if (Pawn.IsValid() && PC->GetPawn() == Pawn.Get())
			{
				PC->SetControlRotation(FRotator(View.Pitch, View.Yaw, 0.0));
			}
		}));
	}
	else if (PC && !PC->IsLocalController())
	{
		// Possessing a new character does not turn a remote player's view: after a death it would keep the old one.
		// Sent before the engine's own restart message, so the new character looks the right way from its first image.
		const FRotator View = Chosen.Rotation;
		PC->ClientSetRotation(FRotator(View.Pitch, View.Yaw, 0.0));
	}
	// "hidden starts N of M": M starts were looked at, N of them are out of sight and free. The sight of the others could not
	// change the choice and is not known.
	int32 Looked = 0;
	int32 Hidden = 0;
	for (int32 Index = 0; Index < Sights.Num(); ++Index)
	{
		if (Sights[Index].IsSet())
		{
			++Looked;
			Hidden += Sights[Index].GetValue() || Candidates[Index].bOccupied ? 0 : 1;
		}
	}
	const FRixeSpawnCandidate& Picked = Candidates[Used];
	UE_LOG(LogRixeSpawn, Log, TEXT("Spawn: %s team %d, %s -> %s, score %.0f, enemy %.0f cm, seen %d, hidden starts %d of %d, at (%.0f %.0f) yaw %.0f."),
		PC ? TEXT("player") : TEXT("bot"), bFreeForAll ? -1 : Team, *From->GetName(), *Chosen.Name.ToString(), FRixeSpawnRules::Score(Picked),
		Picked.NearestEnemy, Picked.bSeenByEnemy ? 1 : 0, Hidden, Looked,
		Pawn->GetActorLocation().X, Pawn->GetActorLocation().Y, FRotator::NormalizeAxis(Chosen.Rotation.Yaw));
}

void URixeSpawnSelector::HandleDeath(const FRixeDeathEvent& Death)
{
	if (!Death.Victim)
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	Deaths.Add({ Death.Victim->GetActorLocation(), Now });
	FBirth Birth;
	if (!Births.RemoveAndCopyValue(Death.Victim, Birth))
	{
		return;
	}
	const AGameModeBase* Mode = GetWorld()->GetAuthGameMode();
	const bool bFreeForAll = Mode && FRixeGunGameNames::IsRequested(Mode->OptionsString);
	const bool bByEnemy = Death.KillerPawn
		? Death.KillerPawn != Death.Victim && FRixeSpawnRules::IsEnemy(bFreeForAll, RixeSpawn::TeamOfPawn(Death.Victim), RixeSpawn::TeamOfPawn(Death.KillerPawn))
		: Death.KillerPS != nullptr;
	if (!FRixeSpawnRules::IsEarlyDeath(bByEnemy, Now - Birth.Time))
	{
		return;
	}
	EarlyDeaths.Add({ Birth.Location, Now, Birth.Team });
	++NumEarlyDeaths;
	++EarlyDeathsByStart.FindOrAdd(Birth.Start.ToString());
	if (!bFreeForAll && (Birth.Team == 0 || Birth.Team == 1))
	{
		++EarlyDeathsByTeam[Birth.Team];
	}
	UE_LOG(LogRixeSpawn, Log, TEXT("Early death: %s, %.1f s after its spawn on %s."), *GetNameSafe(Death.Victim), Now - Birth.Time, *Birth.Start.ToString());
}

void URixeSpawnSelector::HandleDamage(AActor* DamagedActor, float Damage, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser)
{
	double Since = 0.0;
	if (Damage <= 0.f || !Fresh.RemoveAndCopyValue(DamagedActor, Since))
	{
		return;
	}
	Since = GetWorld()->GetTimeSeconds() - Since;
	if (Since < FRixeSpawnRules::EarlySeconds)
	{
		++NumEarlyHits;
		UE_LOG(LogRixeSpawn, Log, TEXT("Early hit: %s, %.1f s after the spawn."), *GetNameSafe(DamagedActor), Since);
	}
}
