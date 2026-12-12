#include "RixeCharacterMovement.h"
#include "RixeScoreboard.h"
#include "GameFramework/Character.h"
#include "Components/CapsuleComponent.h"

namespace
{
	// Custom flag bits of FSavedMove_Character (FLAG_Custom_0 and FLAG_Custom_1).
	constexpr uint8 RixeFlagSprint = FSavedMove_Character::FLAG_Custom_0;
	constexpr uint8 RixeFlagAds = FSavedMove_Character::FLAG_Custom_1;

	class FSavedMove_Rixe : public FSavedMove_Character
	{
	public:
		using Super = FSavedMove_Character;

		bool bSavedSprint = false;
		bool bSavedAds = false;
		float SavedStartAdsAlpha = 0.f;
		// Slide state at the start of the move (restored for combined moves and replays).
		bool bSavedStartSliding = false;
		float SavedStartSlideElapsed = 0.f;
		float SavedStartSlideCooldown = 0.f;
		// Mantle state at the start of the move.
		bool bSavedStartMantling = false;
		float SavedStartMantleElapsed = 0.f;
		float SavedStartMantleWindow = 0.f;
		FVector SavedMantleStart = FVector::ZeroVector;
		FVector SavedMantleRise = FVector::ZeroVector;
		FVector SavedMantleTarget = FVector::ZeroVector;

		void SaveSlideStart(const URixeCharacterMovement& Move)
		{
			bSavedStartSliding = Move.bRixeSliding;
			SavedStartSlideElapsed = Move.RixeSlideElapsed;
			SavedStartSlideCooldown = Move.RixeSlideCooldownLeft;
			bSavedStartMantling = Move.bRixeMantling;
			SavedStartMantleElapsed = Move.RixeMantleElapsed;
			SavedStartMantleWindow = Move.RixeMantleWindowLeft;
			SavedMantleStart = Move.RixeMantleStart;
			SavedMantleRise = Move.RixeMantleRise;
			SavedMantleTarget = Move.RixeMantleTarget;
		}

		void RestoreSlideStart(URixeCharacterMovement& Move) const
		{
			Move.bRixeSliding = bSavedStartSliding;
			Move.RixeSlideElapsed = SavedStartSlideElapsed;
			Move.RixeSlideCooldownLeft = SavedStartSlideCooldown;
			Move.bRixeMantling = bSavedStartMantling;
			Move.RixeMantleElapsed = SavedStartMantleElapsed;
			Move.RixeMantleWindowLeft = SavedStartMantleWindow;
			Move.RixeMantleStart = SavedMantleStart;
			Move.RixeMantleRise = SavedMantleRise;
			Move.RixeMantleTarget = SavedMantleTarget;
		}

		void CopyStartState(const FSavedMove_Rixe& Old)
		{
			bSavedStartSliding = Old.bSavedStartSliding;
			SavedStartSlideElapsed = Old.SavedStartSlideElapsed;
			SavedStartSlideCooldown = Old.SavedStartSlideCooldown;
			bSavedStartMantling = Old.bSavedStartMantling;
			SavedStartMantleElapsed = Old.SavedStartMantleElapsed;
			SavedStartMantleWindow = Old.SavedStartMantleWindow;
			SavedMantleStart = Old.SavedMantleStart;
			SavedMantleRise = Old.SavedMantleRise;
			SavedMantleTarget = Old.SavedMantleTarget;
		}

		virtual void Clear() override
		{
			Super::Clear();
			bSavedSprint = false;
			bSavedAds = false;
			SavedStartAdsAlpha = 0.f;
			bSavedStartSliding = false;
			SavedStartSlideElapsed = 0.f;
			SavedStartSlideCooldown = 0.f;
			bSavedStartMantling = false;
			SavedStartMantleElapsed = 0.f;
			SavedStartMantleWindow = 0.f;
			SavedMantleStart = SavedMantleRise = SavedMantleTarget = FVector::ZeroVector;
		}

		virtual uint8 GetCompressedFlags() const override
		{
			uint8 Result = Super::GetCompressedFlags();
			if (bSavedSprint) { Result |= RixeFlagSprint; }
			if (bSavedAds) { Result |= RixeFlagAds; }
			return Result;
		}

		virtual bool CanCombineWith(const FSavedMovePtr& NewMove, ACharacter* InCharacter, float MaxDelta) const override
		{
			const FSavedMove_Rixe* Other = static_cast<const FSavedMove_Rixe*>(NewMove.Get());
			if (bSavedSprint != Other->bSavedSprint || bSavedAds != Other->bSavedAds
				|| bSavedStartSliding || Other->bSavedStartSliding
				|| bSavedStartMantling || Other->bSavedStartMantling
				|| SavedStartMantleWindow > 0.f || Other->SavedStartMantleWindow > 0.f)
			{
				return false;
			}
			return Super::CanCombineWith(NewMove, InCharacter, MaxDelta);
		}

		virtual void SetMoveFor(ACharacter* C, float InDeltaTime, FVector const& NewAccel, FNetworkPredictionData_Client_Character& ClientData) override
		{
			Super::SetMoveFor(C, InDeltaTime, NewAccel, ClientData);
			if (const URixeCharacterMovement* Move = Cast<URixeCharacterMovement>(C->GetCharacterMovement()))
			{
				bSavedSprint = Move->bRixeWantsSprint;
				bSavedAds = Move->bRixeWantsAds;
				SavedStartAdsAlpha = Move->RixeAdsAlpha;
				SaveSlideStart(*Move);
			}
		}

		virtual void CombineWith(const FSavedMove_Character* OldMove, ACharacter* C, APlayerController* PC, const FVector& OldStartLocation) override
		{
			Super::CombineWith(OldMove, C, PC, OldStartLocation);
			// The combined move is performed again from the pending move's start: rewind the ADS blend too,
			// otherwise it advances twice and this move records the wrong start value.
			const FSavedMove_Rixe* Old = static_cast<const FSavedMove_Rixe*>(OldMove);
			SavedStartAdsAlpha = Old->SavedStartAdsAlpha;
			CopyStartState(*Old);
			if (URixeCharacterMovement* Move = Cast<URixeCharacterMovement>(C->GetCharacterMovement()))
			{
				Move->RixeAdsAlpha = SavedStartAdsAlpha;
				RestoreSlideStart(*Move);
			}
		}

		virtual void PrepMoveFor(ACharacter* C) override
		{
			Super::PrepMoveFor(C);
			if (URixeCharacterMovement* Move = Cast<URixeCharacterMovement>(C->GetCharacterMovement()))
			{
				// Replays after a correction start from the blend value this move started with.
				Move->bRixeWantsSprint = bSavedSprint;
				Move->bRixeWantsAds = bSavedAds;
				Move->RixeAdsAlpha = SavedStartAdsAlpha;
				RestoreSlideStart(*Move);
			}
		}
	};

	class FNetworkPredictionData_Client_Rixe : public FNetworkPredictionData_Client_Character
	{
	public:
		explicit FNetworkPredictionData_Client_Rixe(const UCharacterMovementComponent& ClientMovement)
			: FNetworkPredictionData_Client_Character(ClientMovement)
		{
		}

		virtual FSavedMovePtr AllocateNewMove() override
		{
			return FSavedMovePtr(new FSavedMove_Rixe());
		}
	};
}

URixeCharacterMovement::URixeCharacterMovement()
{
}

void URixeCharacterMovement::RixeSetMoveInputs(bool bSprint, bool bAds, bool bSprintBlocked, float MoveMul, float AdsTime)
{
	bRixeSpeedControl = true;
	bRixeSprintBlocked = bSprintBlocked;
	RixeMoveMul = MoveMul > 0.f ? MoveMul : 1.f;
	RixeAdsTime = FMath::Max(AdsTime, 0.01f);

	const APawn* Pawn = PawnOwner;
	if (Pawn && Pawn->IsLocallyControlled())
	{
		bRixeWantsSprint = bSprint;
		bRixeWantsAds = bAds;
		bRixeSrvSprintAllowed = true;
		bRixeSrvAds = false;
	}
	else
	{
		// Server copy of a remote player: intent comes from the moves, this is the server's own view.
		bRixeSrvSprintAllowed = bSprint && !bSprintBlocked;
		bRixeSrvAds = bAds;
	}
}

bool URixeCharacterMovement::RixeEffectiveAds() const
{
	return bRixeWantsAds || bRixeSrvAds;
}

bool URixeCharacterMovement::RixeSprintActive() const
{
	if (!bRixeWantsSprint || !bRixeSrvSprintAllowed || bRixeSprintBlocked || RixeEffectiveAds())
	{
		return false;
	}
	// Forward-only rule (same test as BP RixeSprintDirOk): moving within 45 degrees of facing.
	const FVector Vel2D(Velocity.X, Velocity.Y, 0.f);
	if (Vel2D.Size() < RixeSprintDirMinSpeed || !UpdatedComponent)
	{
		return true;
	}
	return FVector::DotProduct(Vel2D.GetSafeNormal(), UpdatedComponent->GetForwardVector()) >= 0.7071f;
}

float URixeCharacterMovement::GetMaxSpeed() const
{
	const bool bGroundOrAir = MovementMode == MOVE_Walking || MovementMode == MOVE_NavWalking || MovementMode == MOVE_Falling;
	if (bRixeSliding)
	{
		return RixeSlideMaxSpeed;
	}
	if (!bRixeSpeedControl || !bGroundOrAir || IsCrouching())
	{
		return Super::GetMaxSpeed();
	}
	const float Base = RixeSprintActive() ? RixeSprintSpeed : RixeWalkSpeed;
	return FMath::Lerp(Base, RixeAdsSpeed, FMath::Clamp(RixeAdsAlpha, 0.f, 1.f)) * RixeMoveMul;
}

bool URixeCharacterMovement::ClientUpdatePositionAfterServerUpdate()
{
	// Replaying saved moves writes their old sprint/ADS intent; the player's current intent must survive.
	const bool bSprint = bRixeWantsSprint;
	const bool bAds = bRixeWantsAds;
	const bool bResult = Super::ClientUpdatePositionAfterServerUpdate();
	bRixeWantsSprint = bSprint;
	bRixeWantsAds = bAds;
	return bResult;
}

void URixeCharacterMovement::UpdateFromCompressedFlags(uint8 Flags)
{
	Super::UpdateFromCompressedFlags(Flags);
	bRixeWantsSprint = (Flags & RixeFlagSprint) != 0;
	bRixeWantsAds = (Flags & RixeFlagAds) != 0;
}

bool URixeCharacterMovement::RixeServerOwnerIsDead() const
{
	double Health = 0.0;
	return CharacterOwner && CharacterOwner->HasAuthority()
		&& RixeScore::ReadPawnHealth(CharacterOwner, Health) && Health <= 0.0;
}

bool URixeCharacterMovement::CanAttemptJump() const
{
	return !RixeServerOwnerIsDead() && Super::CanAttemptJump();
}

void URixeCharacterMovement::UpdateCharacterStateBeforeMovement(float DeltaSeconds)
{
	if (RixeServerOwnerIsDead())
	{
		// No input for a dead pawn: no walking, sprint, slide or mantle.
		Acceleration = FVector::ZeroVector;
		bRixeWantsSprint = false;
		bRixeWantsAds = false;
		RixeMantleWindowLeft = 0.f;
	}
	// Simulated proxies get crouch and velocity by replication; only the owner and the server run the slide.
	const bool bRunsSlide = CharacterOwner && CharacterOwner->GetLocalRole() != ROLE_SimulatedProxy;
	// Evaluated before Super crouches: crouch pressed while still standing and sprinting.
	const bool bCouldSlide = bRunsSlide && bRixeSpeedControl && !bRixeSliding && RixeSlideCooldownLeft <= 0.f
		&& bWantsToCrouch && !IsCrouching() && IsMovingOnGround() && RixeSprintActive()
		&& FVector(Velocity.X, Velocity.Y, 0.f).Size() >= RixeSlideMinStartSpeed;

	Super::UpdateCharacterStateBeforeMovement(DeltaSeconds);
	// The blend advances with the move's own delta time, so client and server replay the same values.
	const float Step = RixeEffectiveAds()
		? DeltaSeconds / RixeAdsTime
		: -DeltaSeconds / (RixeAdsTime * RixeAdsOutFactor);
	RixeAdsAlpha = FMath::Clamp(RixeAdsAlpha + Step, 0.f, 1.f);

	if (bRunsSlide)
	{
		RixeUpdateSlide(DeltaSeconds, bCouldSlide);

		// Mantle: a jump press arms the check for a short window (the jump itself may already have
		// started this frame); the move's own jump flag drives it on both machines.
		if (!bRixeMantling && bRixeSpeedControl)
		{
			if (CharacterOwner->bPressedJump)
			{
				RixeMantleWindowLeft = RixeMantleWindow;
			}
			if (RixeMantleWindowLeft > 0.f)
			{
				if (RixeTryStartMantle())
				{
					RixeMantleWindowLeft = 0.f;
				}
				else
				{
					RixeMantleWindowLeft = FMath::Max(RixeMantleWindowLeft - DeltaSeconds, 0.f);
				}
			}
		}
	}
}

bool URixeCharacterMovement::RixeTryStartMantle()
{
	if (!UpdatedComponent || !CharacterOwner || bRixeSliding || IsCrouching()
		|| (MovementMode != MOVE_Walking && MovementMode != MOVE_Falling)
		|| HasAnimRootMotion() || CurrentRootMotion.HasActiveRootMotionSources())
	{
		return false;
	}
	const UCapsuleComponent* Capsule = CharacterOwner->GetCapsuleComponent();
	UWorld* World = GetWorld();
	if (!Capsule || !World)
	{
		return false;
	}

	// The player must push forward (within 45 degrees of facing).
	FVector Fwd = UpdatedComponent->GetForwardVector();
	Fwd.Z = 0.f;
	Fwd = Fwd.GetSafeNormal();
	const FVector Accel2D(Acceleration.X, Acceleration.Y, 0.f);
	if (Fwd.IsNearlyZero() || Accel2D.IsNearlyZero() || FVector::DotProduct(Accel2D.GetSafeNormal(), Fwd) < 0.7071f)
	{
		return false;
	}

	const float Radius = Capsule->GetScaledCapsuleRadius();
	const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
	const FVector Loc = UpdatedComponent->GetComponentLocation();
	const float FeetZ = Loc.Z - HalfHeight;
	const FCollisionShape Shape = FCollisionShape::MakeCapsule(Radius, HalfHeight);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(RixeMantle), false, CharacterOwner);
	FCollisionResponseParams ResponseParams;
	InitCollisionParams(Params, ResponseParams);
	const ECollisionChannel Channel = UpdatedComponent->GetCollisionObjectType();

	// 1. A near-vertical wall straight ahead, within reach.
	FHitResult WallHit;
	if (!World->SweepSingleByChannel(WallHit, Loc, Loc + Fwd * RixeMantleReach, FQuat::Identity, Channel, Shape, Params, ResponseParams)
		|| !WallHit.bBlockingHit || WallHit.bStartPenetrating
		|| FMath::Abs(WallHit.ImpactNormal.Z) > 0.3f
		|| FVector::DotProduct(-FVector(WallHit.ImpactNormal.X, WallHit.ImpactNormal.Y, 0.f).GetSafeNormal(), Fwd) < 0.7071f)
	{
		return false;
	}

	// 2. A walkable top surface just behind the wall face, between the min and max heights.
	const FVector LedgeXY = FVector(WallHit.ImpactPoint.X, WallHit.ImpactPoint.Y, 0.f) + Fwd * (Radius + 5.f);
	const FVector DownStart(LedgeXY.X, LedgeXY.Y, FeetZ + RixeMantleMaxHeight + 5.f);
	const FVector DownEnd(LedgeXY.X, LedgeXY.Y, FeetZ + RixeMantleMinHeight);
	FHitResult LedgeHit;
	if (!World->LineTraceSingleByChannel(LedgeHit, DownStart, DownEnd, Channel, Params, ResponseParams)
		|| !LedgeHit.bBlockingHit || LedgeHit.bStartPenetrating || !IsWalkable(LedgeHit))
	{
		return false;
	}
	const float LedgeZ = LedgeHit.ImpactPoint.Z;

	// 3. The capsule fits on the ledge, and both legs of the path (up, then forward) are clear.
	const float CenterZ = LedgeZ + HalfHeight + 2.f;
	const FVector Rise(Loc.X, Loc.Y, FMath::Max(CenterZ, Loc.Z));
	const FVector Target(LedgeXY.X, LedgeXY.Y, CenterZ);
	FHitResult PathHit;
	if (World->SweepSingleByChannel(PathHit, Loc, Rise, FQuat::Identity, Channel, Shape, Params, ResponseParams)
		|| World->SweepSingleByChannel(PathHit, Rise, Target, FQuat::Identity, Channel, Shape, Params, ResponseParams)
		|| World->OverlapBlockingTestByChannel(Target, FQuat::Identity, Channel, Shape, Params, ResponseParams))
	{
		return false;
	}

	bRixeMantling = true;
	RixeMantleElapsed = 0.f;
	RixeMantleStart = Loc;
	RixeMantleRise = Rise;
	RixeMantleTarget = Target;
	Velocity = FVector::ZeroVector;
	SetMovementMode(MOVE_Custom, RixeCustomModeMantle);
	return true;
}

void URixeCharacterMovement::RixeEndMantle(bool bOnLedge)
{
	bRixeMantling = false;
	RixeMantleElapsed = 0.f;
	if (bOnLedge)
	{
		FVector Dir = RixeMantleTarget - RixeMantleRise;
		Dir.Z = 0.f;
		Velocity = Dir.GetSafeNormal() * RixeMantleExitSpeed;
		SetMovementMode(MOVE_Walking);
	}
	else
	{
		SetMovementMode(MOVE_Falling);
	}
}

void URixeCharacterMovement::OnMovementModeChanged(EMovementMode PreviousMovementMode, uint8 PreviousCustomMode)
{
	Super::OnMovementModeChanged(PreviousMovementMode, PreviousCustomMode);
	// Leaving the mantle mode by any other path (death, teleport, correction) clears the mantle.
	if (bRixeMantling && !(MovementMode == MOVE_Custom && CustomMovementMode == RixeCustomModeMantle))
	{
		bRixeMantling = false;
		RixeMantleElapsed = 0.f;
	}
}

void URixeCharacterMovement::PhysCustom(float DeltaTime, int32 Iterations)
{
	if (CustomMovementMode != RixeCustomModeMantle)
	{
		Super::PhysCustom(DeltaTime, Iterations);
		return;
	}
	if (!bRixeMantling || !UpdatedComponent || DeltaTime < MIN_TICK_TIME)
	{
		// Mantle state lost (for example a replay that started before the mantle): fall normally.
		if (!bRixeMantling)
		{
			SetMovementMode(MOVE_Falling);
		}
		return;
	}

	// Fixed path: straight up to the ledge height, then forward onto the ledge.
	const float UpDist = FVector::Dist(RixeMantleStart, RixeMantleRise);
	const float FwdDist = FVector::Dist(RixeMantleRise, RixeMantleTarget);
	const float UpTime = UpDist / FMath::Max(RixeMantleUpSpeed, 1.f);
	const float FwdTime = FwdDist / FMath::Max(RixeMantleForwardSpeed, 1.f);
	const float Total = FMath::Max(UpTime + FwdTime, MIN_TICK_TIME);

	RixeMantleElapsed = FMath::Min(RixeMantleElapsed + DeltaTime, Total);
	const FVector Desired = RixeMantleElapsed <= UpTime
		? FMath::Lerp(RixeMantleStart, RixeMantleRise, UpTime > 0.f ? RixeMantleElapsed / UpTime : 1.f)
		: FMath::Lerp(RixeMantleRise, RixeMantleTarget, FwdTime > 0.f ? (RixeMantleElapsed - UpTime) / FwdTime : 1.f);

	const FVector OldLoc = UpdatedComponent->GetComponentLocation();
	const FVector Delta = Desired - OldLoc;
	FHitResult Hit(1.f);
	SafeMoveUpdatedComponent(Delta, UpdatedComponent->GetComponentQuat(), true, Hit);
	Velocity = (UpdatedComponent->GetComponentLocation() - OldLoc) / DeltaTime;

	if (Hit.bBlockingHit && Hit.Time < 1.f && (Delta * (1.f - Hit.Time)).Size() > 1.f)
	{
		// Something moved into the path (another player, a door): stop and fall, never pass through.
		RixeEndMantle(false);
		return;
	}
	if (RixeMantleElapsed >= Total)
	{
		RixeEndMantle(true);
	}
}

void URixeCharacterMovement::RixeUpdateSlide(float DeltaSeconds, bool bCouldSlide)
{
	const float Speed2D = FVector(Velocity.X, Velocity.Y, 0.f).Size();
	if (bRixeSliding)
	{
		RixeSlideElapsed += DeltaSeconds;
		// Releasing crouch, leaving the ground, slowing down or the time limit ends the slide.
		if (!IsCrouching() || !IsMovingOnGround() || Speed2D < RixeSlideEndSpeed || RixeSlideElapsed >= RixeSlideMaxTime)
		{
			RixeEndSlide();
		}
		return;
	}

	RixeSlideCooldownLeft = FMath::Max(RixeSlideCooldownLeft - DeltaSeconds, 0.f);
	if (bCouldSlide && IsCrouching() && Speed2D > KINDA_SMALL_NUMBER)
	{
		bRixeSliding = true;
		RixeSlideElapsed = 0.f;
		const float EntrySpeed = FMath::Max(Speed2D, FMath::Min(Speed2D * RixeSlideBoost, RixeSlideMaxSpeed));
		const float Scale = EntrySpeed / Speed2D;
		Velocity.X *= Scale;
		Velocity.Y *= Scale;
	}
}

void URixeCharacterMovement::RixeEndSlide()
{
	bRixeSliding = false;
	RixeSlideElapsed = 0.f;
	RixeSlideCooldownLeft = RixeSlideCooldown;
}

void URixeCharacterMovement::CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration)
{
	if (!bRixeSliding || !IsMovingOnGround() || HasAnimRootMotion() || CurrentRootMotion.HasOverrideVelocity())
	{
		Super::CalcVelocity(DeltaTime, Friction, bFluid, BrakingDeceleration);
		return;
	}

	// Slide: constant deceleration, limited steering towards the input direction, no speed gain from input.
	FVector Vel2D(Velocity.X, Velocity.Y, 0.f);
	float Speed = Vel2D.Size();
	if (Speed <= KINDA_SMALL_NUMBER)
	{
		return;
	}
	FVector Dir = Vel2D / Speed;
	const FVector Accel2D(Acceleration.X, Acceleration.Y, 0.f);
	if (!Accel2D.IsNearlyZero())
	{
		const FVector Wanted = Accel2D.GetSafeNormal();
		const float Angle = FMath::Acos(FMath::Clamp(FVector::DotProduct(Dir, Wanted), -1.f, 1.f));
		const float MaxStep = FMath::DegreesToRadians(RixeSlideSteerRate) * DeltaTime;
		if (Angle > KINDA_SMALL_NUMBER)
		{
			const float Sign = FVector::CrossProduct(Dir, Wanted).Z >= 0.f ? 1.f : -1.f;
			Dir = Dir.RotateAngleAxisRad(Sign * FMath::Min(Angle, MaxStep), FVector::UpVector);
		}
	}
	Speed = FMath::Max(Speed - RixeSlideDecel * DeltaTime, 0.f);
	Velocity.X = Dir.X * Speed;
	Velocity.Y = Dir.Y * Speed;
}

FNetworkPredictionData_Client* URixeCharacterMovement::GetPredictionData_Client() const
{
	if (ClientPredictionData == nullptr)
	{
		URixeCharacterMovement* MutableThis = const_cast<URixeCharacterMovement*>(this);
		MutableThis->ClientPredictionData = new FNetworkPredictionData_Client_Rixe(*this);
	}
	return ClientPredictionData;
}
