#include "RixeCharacter.h"
#include "RixeCharacterMovement.h"
#include "RixeDoor.h"
#include "RixeGraphicsPresets.h"
#include "RixeMatchClock.h"
#include "RixeReflect.h"
#include "RixeScoreboard.h"
#include "RixeSpawnSelector.h"

#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "UObject/UnrealType.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "GameFramework/GameStateBase.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Net/Core/PushModel/PushModel.h"

// Off unless the build asks for it, like in RixeTestCommands.cpp.
#ifndef RIXE_TEST_AIM
#define RIXE_TEST_AIM 0
#endif

DEFINE_LOG_CATEGORY_STATIC(LogRixeWeapon, Log, All);

ARixeCharacter::ARixeCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<URixeCharacterMovement>(ACharacter::CharacterMovementComponentName))
{
}

void ARixeCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	if (URixeSpawnSelector* Selector = GetWorld() ? GetWorld()->GetSubsystem<URixeSpawnSelector>() : nullptr)
	{
		Selector->PlaceNewPawn(this, NewController);
	}
}

void ARixeCharacter::PostNetReceive()
{
	Super::PostNetReceive();
	RixeOwnHeldWeapons();
}

void ARixeCharacter::RixeOwnHeldWeapons()
{
	static const FName OwnedWeapons(TEXT("Owned Weapons"));
	const FArrayProperty* List = RixeReflect::Find<FArrayProperty>(this, OwnedWeapons);
	const FObjectPropertyBase* Item = List ? CastField<FObjectPropertyBase>(List->Inner) : nullptr;
	if (!Item)
	{
		return;
	}
	FScriptArrayHelper_InContainer Weapons(List, this);
	for (int32 i = 0; i < Weapons.Num(); ++i)
	{
		AActor* Weapon = Cast<AActor>(Item->GetObjectPropertyValue(Weapons.GetRawPtr(i)));
		if (IsValid(Weapon) && !Weapon->GetOwner())
		{
			Weapon->SetOwner(this);
			UE_LOG(LogRixeWeapon, Log, TEXT("%s arrived before its player %s: owner set"), *Weapon->GetName(), *GetName());
		}
	}
}

void ARixeCharacter::RixeShareTakenWeapon()
{
	static const FName OwnedWeapons(TEXT("Owned Weapons"));
	static const FName CurrentWeapon(TEXT("Current Weapon"));
	static const FName SharedIndex(TEXT("RixeWeaponIdxRep"));
	const FArrayProperty* List = RixeReflect::Find<FArrayProperty>(this, OwnedWeapons);
	const FObjectPropertyBase* Item = List ? CastField<FObjectPropertyBase>(List->Inner) : nullptr;
	const FObjectPropertyBase* Current = RixeReflect::Find<FObjectPropertyBase>(this, CurrentWeapon);
	const FIntProperty* Index = RixeReflect::Find<FIntProperty>(this, SharedIndex);
	if (!Item || !Current || !Index)
	{
		return;
	}
	FScriptArrayHelper_InContainer Weapons(List, this);
	const int32 Before = RixeKnownWeapons;
	RixeKnownWeapons = Weapons.Num();
	if (Before == 0 || RixeKnownWeapons <= Before)
	{
		return;	// nothing new, or the equipment of the start, which comes with its own index
	}
	const int32 Last = RixeKnownWeapons - 1;
	const UObject* Taken = Item->GetObjectPropertyValue(Weapons.GetRawPtr(Last));
	const int32 Shared = Index->GetPropertyValue_InContainer(this);
	if (Taken && Shared != Last && Current->GetObjectPropertyValue_InContainer(this) == Taken)
	{
#if RIXE_TEST_AIM
		static const bool bOldIndex = FParse::Param(FCommandLine::Get(), TEXT("RixeOldTakenIndex"));
		if (bOldIndex)	// Tools/net_convergence_test.py --old-taken-index shows what happens without this function
		{
			UE_LOG(LogRixeWeapon, Log, TEXT("%s took %s: index %d kept for the test"), *GetName(), *Taken->GetName(), Shared);
			return;
		}
#endif
		Index->SetPropertyValue_InContainer(this, Last);
		MARK_PROPERTY_DIRTY(this, Index);
		ForceNetUpdate();
		UE_LOG(LogRixeWeapon, Log, TEXT("%s took %s: index %d -> %d for everybody"), *GetName(), *Taken->GetName(), Shared, Last);
	}
}

void ARixeCharacter::Tick(float DeltaSeconds)
{
	// Remove only our own additive pose before the existing Blueprint updates the arms.
	if (USkeletalMeshComponent* Arms = ViewArms.Get(); bPoseActive && Arms && Arms->GetRelativeTransform().Equals(LastPose))
	{
		Arms->SetRelativeTransform(RestPose);
		if (UCameraComponent* Camera = ViewCamera.Get(); Camera && Camera->GetRelativeTransform().Equals(LastCamera))
		{
			Camera->SetRelativeTransform(RestCamera);
		}
	}
	bPoseActive = false;
	Super::Tick(DeltaSeconds);
	if (HasAuthority() && !IsActorBeingDestroyed())
	{
		RixeShareTakenWeapon();
	}
	if (IsPlayerControlled() && IsLocallyControlled() && !IsActorBeingDestroyed())
	{
		AnimateView(DeltaSeconds);
	}
}

FRixeViewMotion FRixeViewMotion::At(float Draw, float Tilt, float Sway, float Rise, bool bReduced)
{
	if (bReduced)
	{
		Draw *= ReducedShare;
		Tilt *= ReducedShare;
		Sway = Rise = 0.f;
	}
	FRixeViewMotion Motion;
	Motion.Offset = FVector(-1.6f * Draw, 0.65f * Sway - 2.f * Tilt, 0.4f * Rise - 4.f * Draw - 1.1f * Tilt);
	Motion.Rotation = FRotator(3.f * Tilt - 4.f * Draw, 0.55f * Sway, -10.f * Tilt + 3.f * Draw);
	return Motion;
}

void ARixeCharacter::AnimateView(float DeltaSeconds)
{
	USkeletalMeshComponent* Arms = ViewArms.Get();
	if (!Arms)
	{
		const FObjectPropertyBase* Field = FindFProperty<FObjectPropertyBase>(GetClass(), TEXT("FirstPersonMesh"));
		Arms = Field ? Cast<USkeletalMeshComponent>(Field->GetObjectPropertyValue_InContainer(this)) : nullptr;
		if (!IsValid(Arms) || Arms == GetMesh())
		{
			return;
		}
		ViewCamera.Reset();
		for (UCameraComponent* Camera : TInlineComponentArray<UCameraComponent*>(this))
		{
			if (Camera->IsAttachedTo(Arms))
			{
				ViewCamera = Camera;
				break;
			}
		}
		ViewArms = Arms;
	}

	static const FName CurrentWeapon(TEXT("Current Weapon"));
	static const FName Reloading(TEXT("RixeReloading"));
	const FObjectPropertyBase* ItemField = RixeReflect::Find<FObjectPropertyBase>(this, CurrentWeapon);
	AActor* Item = ItemField ? Cast<AActor>(ItemField->GetObjectPropertyValue_InContainer(this)) : nullptr;
	if (!IsValid(Item))
	{
		LastVisualItem.Reset();
		return;
	}
	if (Item != LastVisualItem.Get())
	{
		LastVisualItem = Item;
		EquipTime = 0.f;
		ReloadBlend = 0.f;
	}
	const FBoolProperty* Reload = RixeReflect::Find<FBoolProperty>(Item, Reloading);
	const bool bReload = Reload && Reload->GetPropertyValue_InContainer(Item);
	const auto* Movement = Cast<URixeCharacterMovement>(GetCharacterMovement());
	if (!Movement)
	{
		return;
	}

	// Distance-driven gait, soft entry and recovery, and a short eased equip arc.
	const float Speed = GetVelocity().Size2D();
	const float Gait = Movement->IsMovingOnGround() ? FMath::Clamp(Speed / 700.f, 0.f, 1.f) : 0.f;
	StrideWeight = FMath::Lerp(StrideWeight, Gait, 1.f - FMath::Exp(-11.f * DeltaSeconds));
	StridePhase = FMath::Fmod(StridePhase + Speed * DeltaSeconds * 0.021f, 2.f * PI);
	EquipTime = FMath::Min(EquipTime + DeltaSeconds, 0.32f);
	const float Draw = 1.f - FMath::SmoothStep(0.f, 0.32f, EquipTime);
	ReloadBlend = FMath::FInterpConstantTo(ReloadBlend, bReload ? 1.f : 0.f, DeltaSeconds, 4.f);
	const float Tilt = FMath::SmoothStep(0.f, 1.f, ReloadBlend);
	const float Weight = 1.f - FMath::Clamp(Movement->RixeGetAdsAlpha(), 0.f, 1.f);
	const float Sway = FMath::Sin(StridePhase) * StrideWeight;
	const float Rise = FMath::Cos(2.f * StridePhase) * StrideWeight;
	const UGameInstance* Game = GetGameInstance();
	const URixeGraphicsSubsystem* Options = Game ? Game->GetSubsystem<URixeGraphicsSubsystem>() : nullptr;
	const FRixeViewMotion Motion = FRixeViewMotion::At(Draw, Tilt, Sway, Rise, Options && Options->IsMotionReduced());
	if (Weight <= KINDA_SMALL_NUMBER || Draw + Tilt + StrideWeight <= KINDA_SMALL_NUMBER)
	{
		return;
	}
	// The first-person camera is socketed to the arms. Preserve its world pose
	// while moving the model, then restore its exact socket offset next tick.
	UCameraComponent* Camera = ViewCamera.Get();
	if (Camera)
	{
		RestCamera = Camera->GetRelativeTransform();
	}
	const FQuat Basis = Arms->GetAttachParent() ? Arms->GetAttachParent()->GetComponentQuat().Inverse() * GetActorQuat() : FQuat::Identity;
	RestPose = Arms->GetRelativeTransform();
	LastPose = RestPose;
	LastPose.AddToTranslation(Basis.RotateVector(Motion.Offset * Weight));
	// Rotate about the viewer instead of sweeping the arms around the feet.
	const FQuat Delta = Basis * (Motion.Rotation * Weight).Quaternion() * Basis.Inverse();
	if (Camera && Arms->GetAttachParent())
	{
		const FVector Pivot = Arms->GetAttachParent()->GetComponentTransform().InverseTransformPosition(Camera->GetComponentLocation());
		const FVector Lever = Pivot - RestPose.GetTranslation();
		LastPose.AddToTranslation(Lever - Delta.RotateVector(Lever));
	}
	LastPose.SetRotation(Delta * RestPose.GetRotation());
	{
		FScopedPreventAttachedComponentMove KeepView(Camera);
		Arms->SetRelativeTransform(LastPose);
	}
	if (Camera)
	{
		LastCamera = Camera->GetRelativeTransform();
	}
	bPoseActive = true;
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
