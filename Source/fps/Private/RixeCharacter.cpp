#include "RixeCharacter.h"
#include "RixeCharacterMovement.h"
#include "RixeDoor.h"
#include "RixeMatchClock.h"
#include "RixeScoreboard.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "GameFramework/GameStateBase.h"

ARixeCharacter::ARixeCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<URixeCharacterMovement>(ACharacter::CharacterMovementComponentName))
{
}

namespace
{
	/** The pawn and everything attached to it (weapons), ignored by interaction traces. */
	void RixeAddSelfToIgnore(const AActor* Self, FCollisionQueryParams& Params)
	{
		Params.AddIgnoredActor(Self);
		TArray<AActor*> Attached;
		Self->GetAttachedActors(Attached, true, true);
		Params.AddIgnoredActors(Attached);
	}
}

bool ARixeCharacter::RixeIsActionAllowed(int32 WinningTeam, bool bHasHealth, double Health)
{
	return WinningTeam == 0 && (!bHasHealth || Health > 0.0);
}

ARixeDoor* ARixeCharacter::RixeFindInteractDoor() const
{
	const UWorld* World = GetWorld();
	if (!World || !Controller)
	{
		return nullptr;
	}

	FVector ViewLoc;
	FRotator ViewRot;
	Controller->GetPlayerViewPoint(ViewLoc, ViewRot); // camera on the owning client

	FCollisionQueryParams Params(SCENE_QUERY_STAT(RixeInteract), false);
	RixeAddSelfToIgnore(this, Params);

	FHitResult Hit;
	const FVector End = ViewLoc + ViewRot.Vector() * RixeInteractReach;
	if (!World->SweepSingleByChannel(Hit, ViewLoc, End, FQuat::Identity, ECC_Visibility,
			FCollisionShape::MakeSphere(RixeInteractTraceRadius), Params))
	{
		return nullptr;
	}
	return Cast<ARixeDoor>(Hit.GetActor());
}

void ARixeCharacter::RixeInteract()
{
	if (!IsLocallyControlled())
	{
		return;
	}
	// Local anti-spam so a held or repeated key does not flood the reliable RPC; the server enforces its own limit.
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now - RixeLastInteractLocalTime < RixeInteractMinInterval)
	{
		return;
	}

	ARixeDoor* Door = RixeFindInteractDoor();
	if (!Door)
	{
		return;
	}
	RixeLastInteractLocalTime = Now;
	ServerRixeInteract(Door);
}

bool ARixeCharacter::ServerRixeInteract_Validate(ARixeDoor* Door)
{
	// Nothing in the request can be malformed (a null or far door is simply refused below): never kick for lag.
	return true;
}

void ARixeCharacter::ServerRixeInteract_Implementation(ARixeDoor* Door)
{
	if (!Door || !Controller || IsPendingKillPending())
	{
		return;
	}
	const UWorld* World = GetWorld();
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	const double Now = GameState ? GameState->GetServerWorldTimeSeconds() : (World ? World->GetTimeSeconds() : 0.0);
	if (Now - RixeLastInteractServerTime < RixeInteractMinInterval)
	{
		return; // per-player anti-spam
	}
	// Every attempt counts for the rate limit, so refused requests cannot be spammed into traces.
	RixeLastInteractServerTime = Now;
	const ARixeGameState* MatchState = Cast<ARixeGameState>(GameState);
	double Health = 0.0;
	const bool bHasHealth = RixeScore::ReadPawnHealth(this, Health);
	// A modified client can send this after it died or after the match ended: same gate as the other actions.
	if (!RixeIsActionAllowed(MatchState ? MatchState->GetWinningTeam() : 0, bHasHealth, Health) || !RixeServerCanReach(Door))
	{
		return;
	}
	Door->RixeServerToggle(this); // per-door anti-spam and lock checked there
}

bool ARixeCharacter::RixeServerCanReach(const ARixeDoor* Door) const
{
	const UWorld* World = GetWorld();
	if (!World || !Door->Leaf)
	{
		return false;
	}

	// The server has no camera for remote players: use its own eye point of this pawn.
	const FVector Eye = GetPawnViewLocation();

	FVector Closest;
	float Dist = Door->Leaf->GetClosestPointOnCollision(Eye, Closest);
	if (Dist < 0.f)
	{
		// No collision body: fall back to the leaf bounds.
		const FBox Box = Door->Leaf->Bounds.GetBox();
		Closest = Box.GetClosestPointTo(Eye);
		Dist = FVector::Dist(Eye, Closest);
	}
	if (Dist > RixeInteractReach + RixeInteractServerTolerance)
	{
		return false;
	}

	// Line of sight to the leaf through world geometry (pawns do not block the use of a door).
	// Same channel as the client trace; other pawns in the way are skipped (a few retries at most).
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RixeInteractServer), false);
	RixeAddSelfToIgnore(this, Params);
	for (int32 Attempt = 0; Attempt < 4; ++Attempt)
	{
		FHitResult Hit;
		if (!World->LineTraceSingleByChannel(Hit, Eye, Closest, ECC_Visibility, Params))
		{
			return true; // nothing between the eye and the leaf surface
		}
		AActor* HitActor = Hit.GetActor();
		if (HitActor == Door)
		{
			return true;
		}
		if (!Cast<APawn>(HitActor))
		{
			return false; // wall or other geometry in the way
		}
		Params.AddIgnoredActor(HitActor);
	}
	return false;
}
