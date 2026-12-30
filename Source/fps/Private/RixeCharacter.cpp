#include "RixeCharacter.h"
#include "RixeCharacterMovement.h"
#include "RixeDoor.h"
#include "RixeGraphicsPresets.h"
#include "RixeMatchClock.h"
#include "RixeReflect.h"
#include "RixeScoreboard.h"
#include "RixeSpawnSelector.h"

#include "GameFramework/PlayerController.h"
#include "Camera/CameraComponent.h"
#include "Blueprint/UserWidget.h"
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
#include "Net/UnrealNetwork.h"

// Off unless the build asks for it, like in RixeTestCommands.cpp.
#ifndef RIXE_TEST_AIM
#define RIXE_TEST_AIM 0
#endif

DEFINE_LOG_CATEGORY_STATIC(LogRixeWeapon, Log, All);

ARixeCharacter::ARixeCharacter(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<URixeCharacterMovement>(ACharacter::CharacterMovementComponentName))
{
}

void ARixeCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(ARixeCharacter, bPracticePawn, COND_InitialOnly);
}

void ARixeCharacter::BeginPlay()
{
	// A replacement can arrive before the clock update on the separate GameState channel.
	if (HasAuthority()) bPracticePawn = ARixeGameState::InPrematch(GetWorld());
	Super::BeginPlay();
	if (bPracticePawn)
	{
		// No invisible bodies, hits, pickup overlaps or movement information through collisions.
		for (UPrimitiveComponent* Part : TInlineComponentArray<UPrimitiveComponent*>(this))
		{
			Part->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
			Part->SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Ignore);
			Part->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
		}
	}
}

void ARixeCharacter::EndPlay(const EEndPlayReason::Type Reason)
{
	// A scope is a viewport widget and can otherwise outlive the pawn that enabled it.
	if (bPracticePawn)
	{
		if (const auto* Field = RixeReflect::Find<FObjectPropertyBase>(this, TEXT("RixeScopeUI")))
		{
			if (auto* Scope = Cast<UUserWidget>(Field->GetObjectPropertyValue_InContainer(this)); IsValid(Scope))
				Scope->SetVisibility(ESlateVisibility::Collapsed);
		}
	}
	Super::EndPlay(Reason);
}

bool ARixeCharacter::IsNetRelevantFor(const AActor* RealViewer, const AActor* ViewTarget, const FVector& SrcLocation) const
{
	const ARixeGameState* GS = GetWorld()->GetGameState<ARixeGameState>();
	if (GS && !GS->HasOfficiallyStarted())
	{
		const APlayerController* PC = Cast<APlayerController>(RealViewer);
		return PC && (PC == GetController() || GS->CanObserve(PC->GetPawn(), this));
	}
	return Super::IsNetRelevantFor(RealViewer, ViewTarget, SrcLocation);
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
		if (bPracticePawn) RixeOwnHeldWeapons();
		RixeShareTakenWeapon();
	}
	if (IsPlayerControlled() && IsLocallyControlled() && !IsActorBeingDestroyed())
	{
		AnimateView(DeltaSeconds);
	}
}

namespace
{
	/**
	 * Lens used to draw the player's own arms and weapon when not aiming, in degrees. Wider than the one of the
	 * Blueprint (used at the sight): the weapon takes less of the screen. Nothing moves in the world, so the start
	 * of a bullet, which is the muzzle on the host, stays where it was.
	 */
	float RixeHipLens = 82.f;
	/** The weapon in a sprint: low, across the body. */
	FVector RixeCarryOffset(-2.f, -2.f, -4.5f);
	FRotator RixeCarryTurn(-5.f, -7.f, -14.f);

#if RIXE_TEST_AIM
	FAutoConsoleCommand RixeViewTune(TEXT("rixe.test.view"),
		TEXT("Test only: LENS [X Y Z PITCH YAW ROLL], the lens of the weapon at the hip and its place in a sprint."),
		FConsoleCommandWithArgsDelegate::CreateLambda([](const TArray<FString>& Args)
		{
			if (Args.Num() > 0)
			{
				RixeHipLens = FMath::Clamp(FCString::Atof(*Args[0]), 40.f, 130.f);
			}
			if (Args.Num() > 6)
			{
				RixeCarryOffset = FVector(FCString::Atof(*Args[1]), FCString::Atof(*Args[2]), FCString::Atof(*Args[3]));
				RixeCarryTurn = FRotator(FCString::Atof(*Args[4]), FCString::Atof(*Args[5]), FCString::Atof(*Args[6]));
			}
		}));
#endif
}

FRixeViewMotion FRixeViewMotion::At(FRixeViewState S, bool bReduced)
{
	if (bReduced)
	{
		S.Draw *= ReducedShare;
		S.Tilt *= ReducedShare;
		S.Carry *= ReducedShare;
		S.Land = S.Sway = S.Rise = S.Breath = 0.f;
	}
	FRixeViewMotion Motion;
	Motion.Offset = FVector(-1.6f * S.Draw, 0.65f * S.Sway - 2.f * S.Tilt,
		0.4f * S.Rise - 4.f * S.Draw - 1.1f * S.Tilt - 1.6f * S.Land + 0.1f * S.Breath) + RixeCarryOffset * S.Carry;
	Motion.Rotation = FRotator(3.f * S.Tilt - 4.f * S.Draw - 1.2f * S.Land + 0.15f * S.Breath, 0.55f * S.Sway,
		-10.f * S.Tilt + 3.f * S.Draw) + RixeCarryTurn * S.Carry;
	return Motion;
}

float FRixeViewMotion::LandAt(float Seconds)
{
	const float Share = Seconds / LandTime;
	return Share > 0.f && Share < 1.f ? FMath::Sin(UE_PI * FMath::Sqrt(Share)) : 0.f;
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
	const bool bGround = Movement->IsMovingOnGround();
	const float Gait = bGround ? FMath::Clamp(Speed / 700.f, 0.f, 1.f) : 0.f;
	StrideWeight = FMath::Lerp(StrideWeight, Gait, 1.f - FMath::Exp(-11.f * DeltaSeconds));
	StridePhase = FMath::Fmod(StridePhase + Speed * DeltaSeconds * 0.021f, 2.f * PI);
	EquipTime = FMath::Min(EquipTime + DeltaSeconds, 0.32f);
	FRixeViewState State;
	State.Draw = 1.f - FMath::SmoothStep(0.f, 0.32f, EquipTime);
	ReloadBlend = FMath::FInterpConstantTo(ReloadBlend, bReload ? 1.f : 0.f, DeltaSeconds, 4.f);
	State.Tilt = FMath::SmoothStep(0.f, 1.f, ReloadBlend);
	// The weapon is back in place before the end of the shortest sprint-out delay, so no shot starts from the low pose.
	const bool bCarry = Movement->RixeSprintActive() && Speed > 300.f && !Movement->RixeIsSliding() && !bReload;
	CarryBlend = FMath::FInterpConstantTo(CarryBlend, bCarry ? 1.f : 0.f, DeltaSeconds,
		1.f / (bCarry ? FRixeViewMotion::CarryIn : FRixeViewMotion::CarryOut));
	State.Carry = FMath::SmoothStep(0.f, 1.f, CarryBlend);
	// A step down a stair bends nothing; a jump on the spot lands at about 420 cm/s or more.
	LandAge += DeltaSeconds;
	if (!bGround)
	{
		FallSpeed = -GetVelocity().Z;
	}
	else if (FallSpeed > 0.f)
	{
		LandKick = FMath::GetMappedRangeValueClamped(FVector2f(250.f, 900.f), FVector2f(0.f, 1.f), FallSpeed);
		LandAge = FallSpeed = 0.f;
	}
	State.Land = LandKick * FRixeViewMotion::LandAt(LandAge);
	BreathPhase = FMath::Fmod(BreathPhase + DeltaSeconds * 1.5f, 2.f * PI);
	State.Breath = FMath::Sin(BreathPhase) * (1.f - StrideWeight);
	const float Weight = 1.f - FMath::Clamp(Movement->RixeGetAdsAlpha(), 0.f, 1.f);
	State.Sway = FMath::Sin(StridePhase) * StrideWeight;
	State.Rise = FMath::Cos(2.f * StridePhase) * StrideWeight;
	const UGameInstance* Game = GetGameInstance();
	const URixeGraphicsSubsystem* Options = Game ? Game->GetSubsystem<URixeGraphicsSubsystem>() : nullptr;
	const FRixeViewMotion Motion = FRixeViewMotion::At(State, Options && Options->IsMotionReduced());
	UCameraComponent* Camera = ViewCamera.Get();
	if (Camera)
	{
		// The sight keeps the lens it was made for.
		Camera->SetFirstPersonFieldOfView(FMath::Lerp(CastChecked<UCameraComponent>(Camera->GetArchetype())->FirstPersonFieldOfView, RixeHipLens, Weight));
	}
	if (Weight <= KINDA_SMALL_NUMBER || State.IsRest())
	{
		return;
	}
	// The first-person camera is socketed to the arms. Preserve its world pose
	// while moving the model, then restore its exact socket offset next tick.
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
	if (ARixeGameState::InPrematch(GetWorld())) return;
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
	bool bRetriedSeam = false;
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
		// Both closed leaves can share the closest point. The sphere on the client
		// and this ray can pick different leaves. Retry just inside the selected
		// leaf, keeping every wall and the other door in the query.
		if (!bRetriedSeam && Cast<ARixeDoor>(HitActor) && Hit.ImpactPoint.Equals(Closest, 0.5))
		{
			bRetriedSeam = true;
			Closest += (Door->Leaf->Bounds.Origin - Closest).GetSafeNormal();
			continue;
		}
		if (!Cast<APawn>(HitActor))
		{
			return false; // wall or other geometry in the way
		}
		Params.AddIgnoredActor(HitActor);
	}
	return false;
}
