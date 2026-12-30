#include "RixeTrialParkour.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EnhancedPlayerInput.h"
#include "InputAction.h"
#include "GameFramework/PlayerController.h"

FTrialFlowState::EResult FTrialFlowState::Step(float Dt,FVector& V,FVector N,bool Grounded,bool Falling,bool Jump,bool Enabled)
{
	const bool bEdge=Jump && !bWasJump;
	bWasJump=Jump;
	if (!Enabled || Grounded || !Falling || !FMath::IsFinite(Dt) || Dt<=0 || Dt>.25f || V.ContainsNaN())
	{
		bActive=false; Elapsed=0;
		if (Grounded || !Enabled) { bHasUsedWall=false; LastNormal=FVector::ZeroVector; }
		return EResult::Normal;
	}
	if (N.ContainsNaN() || FMath::Abs(N.Z)>.25f || N.SizeSquared2D()<.5)
	{
		bActive=false; Elapsed=0; return EResult::Normal;
	}
	N=FVector(N.X,N.Y,0).GetSafeNormal();
	const FVector Planar(V.X,V.Y,0);
	const double Speed=Planar.Size();
	const double Dot=FVector::DotProduct(Planar,N);
	const FVector Tangent=(Planar-Dot*N).GetSafeNormal();
	if (Speed<350 || Tangent.IsNearlyZero() || FMath::Abs(Dot)>Speed*.70)
	{
		bActive=false; Elapsed=0; return EResult::Normal;
	}
	const bool bSame=bHasUsedWall && FVector::DotProduct(N,LastNormal)>.75;
	if (bActive && !bSame) {bActive=false; Elapsed=0;}
	const bool bWasActive=bActive;
	if (!bActive)
	{
		if (bSame) return EResult::Normal;
		bActive=true; bHasUsedWall=true; LastNormal=N; Elapsed=0;
	}
	if (Elapsed+Dt>1.3f) {bActive=false; return EResult::Normal;}
	Elapsed+=Dt;
	const double Along=FMath::Clamp(FMath::Abs(FVector::DotProduct(Planar,Tangent)),350.,1450.);
	if (bEdge && bWasActive)
	{
		bActive=false;
		const FVector Away=Tangent*FMath::Max(700.,Along)+N*440.;
		V=Away.GetClampedToMaxSize(1500.);
		V.Z=480.;
		return EResult::Jump;
	}
	const double Vertical=FMath::Clamp(V.Z,-80.,120.);
	V=Tangent*Along-N*28.;
	V.Z=Vertical;
	return EResult::Run;
}

void FTrialParkour::Attach(ACharacter* C)
{
	if (Pawn.Get()==C && Saved.bValid) return;
	Restore();
	if (!C) return;
	auto* M=Cast<URixeCharacterMovement>(C->GetCharacterMovement());
	if (!M) return;
	Pawn=C;
	Saved.Gravity=M->GravityScale; Saved.AirControl=M->AirControl; Saved.Friction=M->GroundFriction;
	Saved.Brake=M->BrakingDecelerationWalking; Saved.BrakeAir=M->BrakingDecelerationFalling;
	Saved.MaxWalk=M->MaxWalkSpeed; Saved.MaxAcceleration=M->MaxAcceleration;
	Saved.Walk=M->RixeWalkSpeed; Saved.Sprint=M->RixeSprintSpeed;
	Saved.SlideMax=M->RixeSlideMaxSpeed; Saved.SlideDecel=M->RixeSlideDecel;
	Saved.SlideCooldown=M->RixeSlideCooldown; Saved.SlideMaxTime=M->RixeSlideMaxTime;
	Saved.MantleHeight=M->RixeMantleMaxHeight; Saved.MantleReach=M->RixeMantleReach;
	Saved.MantleExit=M->RixeMantleExitSpeed; Saved.bValid=true;
	// Values are a first tuning pass; never change class defaults or PvP/network rules.
	M->AirControl=.55f; M->GroundFriction=4.5f; M->BrakingDecelerationWalking=650;
	M->BrakingDecelerationFalling=0; M->MaxAcceleration=2400;
	M->MaxWalkSpeed=750; M->RixeWalkSpeed=750; M->RixeSprintSpeed=1250;
	M->RixeSlideMaxSpeed=1450; M->RixeSlideDecel=400;
	M->RixeSlideCooldown=.2f; M->RixeSlideMaxTime=1.6f;
	M->RixeMantleMaxHeight=180; M->RixeMantleReach=60; M->RixeMantleExitSpeed=700;
}

void FTrialParkour::ResetContact()
{
	Contact.Reset();
	if (ACharacter* C=Pawn.Get()) if (auto* M=C->GetCharacterMovement()) if(Saved.bValid) M->GravityScale=Saved.Gravity;
}

void FTrialParkour::Restore()
{
	if (ACharacter* C=Pawn.Get())
	{
		if (auto* M=Cast<URixeCharacterMovement>(C->GetCharacterMovement()); M && Saved.bValid)
		{
			M->GravityScale=Saved.Gravity; M->AirControl=Saved.AirControl; M->GroundFriction=Saved.Friction;
			M->BrakingDecelerationWalking=Saved.Brake; M->BrakingDecelerationFalling=Saved.BrakeAir;
			M->MaxWalkSpeed=Saved.MaxWalk; M->MaxAcceleration=Saved.MaxAcceleration;
			M->RixeWalkSpeed=Saved.Walk; M->RixeSprintSpeed=Saved.Sprint; M->RixeSlideMaxSpeed=Saved.SlideMax;
			M->RixeSlideDecel=Saved.SlideDecel; M->RixeSlideCooldown=Saved.SlideCooldown; M->RixeSlideMaxTime=Saved.SlideMaxTime;
			M->RixeMantleMaxHeight=Saved.MantleHeight; M->RixeMantleReach=Saved.MantleReach; M->RixeMantleExitSpeed=Saved.MantleExit;
		}
	}
	Saved={}; Pawn.Reset(); Contact.Reset();
}

void FTrialParkour::Update(ACharacter* C,float Delta,bool bEnabled)
{
	if (!bEnabled || !C || !C->IsLocallyControlled() || C->GetNetMode()!=NM_Standalone) {Restore();return;}
	Attach(C);
	auto* M=Cast<URixeCharacterMovement>(C->GetCharacterMovement());
	if (!M || !Saved.bValid) return;
	FVector V=M->Velocity, N=FVector::ZeroVector;
	// In air, retain earned horizontal momentum rather than clipping back to walk speed
	// when sprint intent ends. Ground movement still uses the normal parkour walk/sprint targets.
	const float AirMomentum=float(FMath::Clamp(V.Size2D(),750.,1450.));
	M->MaxWalkSpeed=M->RixeWalkSpeed=M->IsFalling() ? AirMomentum : 750.f;
	M->RixeSprintSpeed=M->IsFalling() ? FMath::Max(1250.f,AirMomentum) : 1250.f;
	if (M->IsFalling() && !M->RixeIsMantling() && V.Size2D()>=350.)
	{
		const FVector Dir=FVector(V.X,V.Y,0).GetSafeNormal();
		const FVector Side(-Dir.Y,Dir.X,0);
		const double Reach=C->GetCapsuleComponent()->GetScaledCapsuleRadius()+65.;
		const FVector Start=C->GetActorLocation();
		const FCollisionQueryParams Params(SCENE_QUERY_STAT(TrialWall),false,C);
		double BestDistance=Reach+1.;
		for (double Sign : {-1.,1.})
		{
			FHitResult Hit;
			if (C->GetWorld()->LineTraceSingleByChannel(Hit,Start,Start+Side*Reach*Sign,ECC_Visibility,Params) &&
				Hit.GetActor() && Hit.GetActor()->ActorHasTag(TEXT("RixeTrialWallRun")) &&
				FMath::Abs(Hit.ImpactNormal.Z)<=.25)
			{
				// Prefer the existing wall so two contacts don't flip side each frame.
				const double Cost=Hit.Distance-(Contact.bActive && FVector::DotProduct(Hit.ImpactNormal,Contact.LastNormal)>.75 ? 120. : 0.);
				if (Cost<BestDistance) {BestDistance=Cost; N=Hit.ImpactNormal;}
			}
		}
	}
	// Character::bPressedJump can be consumed before this post-physics tick when
    // airborne. Read the actual Enhanced Input jump action as well (rebinding
    // is respected; no hardcoded Space key and never active in PvP).
    bool bJumpIntent=C->bPressedJump;
    if (const auto* PC=Cast<APlayerController>(C->GetController()))
    {
        if (const auto* Input=Cast<UEnhancedPlayerInput>(PC->PlayerInput))
        {
            static TWeakObjectPtr<UInputAction> JumpAction;
            if(!JumpAction.IsValid()) JumpAction=LoadObject<UInputAction>(nullptr,TEXT("/Game/Input/Actions/IA_Jump.IA_Jump"));
            if(JumpAction.IsValid()) bJumpIntent |= Input->GetActionValue(JumpAction.Get()).Get<bool>();
        }
    }
    const auto Result=Contact.Step(Delta,V,N,M->IsMovingOnGround(),M->IsFalling() && !M->RixeIsMantling(),bJumpIntent,true);
	M->GravityScale=Result==FTrialFlowState::EResult::Run ? Saved.Gravity*.15f : Saved.Gravity;
	if(Result==FTrialFlowState::EResult::Run) M->Velocity=V;
	else if(Result==FTrialFlowState::EResult::Jump) C->LaunchCharacter(V,true,true);
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrialParkourStateTest,"RIXE.Trial.ParkourState",EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FTrialParkourStateTest::RunTest(const FString&)
{
	using R=FTrialFlowState::EResult;
	FTrialFlowState S;
	FVector V(1000,0,-200), Wall(0,1,0);
	TestTrue(TEXT("Disabled code is inert"),S.Step(.016f,V,Wall,false,true,false,false)==R::Normal && V==FVector(1000,0,-200));
	TestTrue(TEXT("First airborne contact keeps tangent velocity"),S.Step(.016f,V,Wall,false,true,false,true)==R::Run && FMath::IsNearlyEqual(V.X,1000.) && FMath::IsNearlyEqual(V.Z,-80.));
	TestTrue(TEXT("Jump produces outward/upward velocity"),S.Step(.016f,V,Wall,false,true,true,true)==R::Jump && V.Y>0 && V.Z==480 && V.Size2D()<=1500.001);
	V=FVector(1000,0,0);
	TestTrue(TEXT("Same wall doesn't recharge in air"),S.Step(.016f,V,Wall,false,true,false,true)==R::Normal);
	TestTrue(TEXT("Opposite wall can be used"),S.Step(.016f,V,-Wall,false,true,false,true)==R::Run);
	S.Step(.016f,V,Wall,true,false,false,true);
	V=FVector(1000,0,0);
	TestTrue(TEXT("Landing recharges wall contact"),S.Step(.016f,V,Wall,false,true,false,true)==R::Run);
	for (int32 Hz : {30,60,144})
	{
		S.Reset(); R Result=R::Normal;
		for (int32 I=0; I<Hz*2; ++I) {V=FVector(1000,0,-30); Result=S.Step(1.f/Hz,V,Wall,false,true,false,true);}
		TestTrue(TEXT("Wall duration expires, no instant same-wall reattach"),Result==R::Normal);
	}
	return true;
}
#endif
