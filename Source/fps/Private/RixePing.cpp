// Contextual team pings (section 46.1).
#include "RixePing.h"
#include "RixeMatchClock.h"
#include "RixePlayerState.h"
#include "RixeReflect.h"
#include "RixeScoreboard.h"
#include "CollisionQueryParams.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

#define LOCTEXT_NAMESPACE "RixePing"

bool FRixePingRate::Allow(double Now)
{
	Times.RemoveAll([Now](double Time) { return Now - Time >= Window; });
	if (Times.Num() >= MaxInWindow || (Times.Num() > 0 && Now - Times.Last() < Gap))
	{
		return false;
	}
	Times.Add(Now);
	return true;
}

TConstArrayView<ERixePing> RixePings::Wheel()
{
	static const ERixePing Kinds[] = { ERixePing::Here, ERixePing::Enemy, ERixePing::Danger, ERixePing::Help, ERixePing::Regroup, ERixePing::Defend, ERixePing::Reloading, ERixePing::WellPlayed, ERixePing::Thanks };
	return Kinds;
}

float RixePings::Life(ERixePing Kind)
{
	return Kind == ERixePing::Enemy ? 4.f : 6.f;
}

float RixePings::Opacity(ERixePing Kind, double Age)
{
	constexpr double Fade = 1.5;
	return static_cast<float>(FMath::Clamp((Life(Kind) - Age) / Fade, 0.0, 1.0));
}

FText RixePings::Label(ERixePing Kind)
{
	switch (Kind)
	{
	case ERixePing::Enemy: return LOCTEXT("Enemy", "Ennemi vu");
	case ERixePing::Danger: return LOCTEXT("Danger", "Danger possible");
	case ERixePing::Help: return LOCTEXT("Help", "Besoin d'aide");
	case ERixePing::Regroup: return LOCTEXT("Regroup", "Regroupement");
	case ERixePing::Defend: return LOCTEXT("Defend", "À défendre");
	case ERixePing::Reloading: return LOCTEXT("Reloading", "Je recharge");
	case ERixePing::WellPlayed: return LOCTEXT("WellPlayed", "Bien joué");
	case ERixePing::Thanks: return LOCTEXT("Thanks", "Merci");
	default: return LOCTEXT("Here", "Aller ici");
	}
}

ERixePing RixePings::Resolve(ERixePing Asked, bool bEnemyInSight)
{
	if (Asked == ERixePing::Auto) return bEnemyInSight ? ERixePing::Enemy : ERixePing::Here;
	if (Asked == ERixePing::Enemy && !bEnemyInSight) return ERixePing::Danger;
	return Asked;
}

int32 RixePings::Sector(const FVector2D& Direction, int32 Count, double DeadZone)
{
	if (Count <= 0 || Direction.Size() < DeadZone || Direction.IsNearlyZero())
	{
		return -1;
	}
	// 0 at the top, clockwise; each sector is centred on its own direction.
	const double Turn = FMath::Atan2(Direction.X, -Direction.Y) / UE_DOUBLE_TWO_PI;
	return ((FMath::RoundToInt32(Turn * Count) % Count) + Count) % Count;
}

int32 RixePings::TeamOf(const APawn* Pawn)
{
	const FByteProperty* Prop = RixeReflect::Find<FByteProperty>(Pawn, TEXT("Team Byte"));
	return Prop ? static_cast<int32>(Prop->GetPropertyValue_InContainer(Pawn)) : -1;
}

bool RixePings::IsAlive(const APawn* Pawn)
{
	if (!IsValid(Pawn))
	{
		return false;
	}
	double Hp = 0.0;
	const FBoolProperty* Dead = RixeReflect::Find<FBoolProperty>(Pawn, TEXT("bDeadRep"));
	return !(Dead && Dead->GetPropertyValue_InContainer(Pawn)) && !(RixeScore::ReadPawnHealth(Pawn, Hp) && Hp <= 0.0);
}

bool RixePings::InTeamMatch(const UWorld* World)
{
	const ARixeGameState* GS = World ? World->GetGameState<ARixeGameState>() : nullptr;
	return GS && GS->HasOfficiallyStarted() && !GS->bGunGame && GS->GetWinningTeam() == 0;
}

bool RixePings::Make(const APlayerController& Sender, ERixePing Asked, FRixePing& Out)
{
	UWorld* World = Sender.GetWorld();
	const APawn* Pawn = Sender.GetPawn();
	const int32 Team = TeamOf(Pawn);
	if (!InTeamMatch(World) || Team < 0 || !IsAlive(Pawn) || Asked >= ERixePing::Count)
	{
		return false;
	}
	Out.Sender = Sender.PlayerState;
	if (Asked == ERixePing::Help || Asked == ERixePing::Regroup ||
		Asked == ERixePing::Reloading || Asked == ERixePing::WellPlayed || Asked == ERixePing::Thanks)
	{
		Out.Kind = Asked;
		Out.Location = Pawn->GetActorLocation();
		return true;
	}

	const FVector Eye = Pawn->GetPawnViewLocation();
	const FVector Aim = Pawn->GetBaseAimRotation().Vector();
	// Bodies and what they carry never hide a place: only the map does.
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RixePing), true);
	TArray<const APawn*> Enemies;
	for (TActorIterator<APawn> It(World); It; ++It)
	{
		TArray<AActor*> Carried;
		It->GetAttachedActors(Carried, true, true);
		Params.AddIgnoredActor(*It);
		Params.AddIgnoredActors(Carried);
		const int32 Other = TeamOf(*It);
		if (Other >= 0 && Other != Team && IsAlive(*It))
		{
			Enemies.Add(*It);
		}
	}

	const APawn* Seen = nullptr;
	if (Asked == ERixePing::Auto || Asked == ERixePing::Enemy)
	{
		double Best = FMath::Cos(FMath::DegreesToRadians(AimAngle));
		for (const APawn* Enemy : Enemies)
		{
			// The head or the middle of the body: one of them must be in clear sight.
			for (const FVector& Point : { Enemy->GetPawnViewLocation(), Enemy->GetActorLocation() })
			{
				const FVector To = Point - Eye;
				const double Dot = FVector::DotProduct(To.GetSafeNormal(), Aim);
				if (Dot > Best && To.Size() <= Range && !World->LineTraceTestByChannel(Eye, Point, ECC_Visibility, Params))
				{
					Best = Dot;
					Seen = Enemy;
				}
			}
		}
	}
	Out.Kind = Resolve(Asked, Seen != nullptr);
	if (Seen)
	{
		Out.Location = Seen->GetActorLocation();
		return true;
	}
	FHitResult Hit;
	if (!World->LineTraceSingleByChannel(Hit, Eye, Eye + Aim * Range, ECC_Visibility, Params))
	{
		return false;	// the sky
	}
	Out.Location = Hit.ImpactPoint;
	return true;
}

void RixePings::Send(const APlayerController& Sender, const FRixePing& Ping)
{
	const int32 Team = TeamOf(Sender.GetPawn());
	for (FConstPlayerControllerIterator It = Sender.GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		const APlayerController* Other = It->Get();
		ARixePlayerState* State = Other ? Other->GetPlayerState<ARixePlayerState>() : nullptr;
		if (!State)
		{
			continue;
		}
		// Between two lives a player has no pawn of the match: the replicated team answers.
		const int32 OwnTeam = Other == &Sender ? Team : (TeamOf(Other->GetPawn()) >= 0 ? TeamOf(Other->GetPawn()) : State->RixeTeam);
		if (OwnTeam == Team)
		{
			State->ClientRixePing(Ping);
		}
	}
}

#undef LOCTEXT_NAMESPACE
