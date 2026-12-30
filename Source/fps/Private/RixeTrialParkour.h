#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "RixeCharacterMovement.h"

// Solo-only deterministic wall contact. No state in the competitive movement component.
struct FTrialFlowState
{
	enum class EResult : uint8 { Normal, Run, Jump };
	bool bActive=false, bHasUsedWall=false, bWasJump=false;
	float Elapsed=0;
	FVector LastNormal=FVector::ZeroVector;

	void Reset() { *this={}; }
	EResult Step(float Delta,FVector& V,FVector Normal,bool bGrounded,bool bFalling,bool bJump,bool bEnabled);
};

struct FTrialParkour
{
	FTrialFlowState Contact;
	TWeakObjectPtr<ACharacter> Pawn;
	struct FSettings
	{
		float Gravity=1, AirControl=0, Friction=0, Brake=0, BrakeAir=0, MaxWalk=0, MaxAcceleration=0;
		float Walk=0, Sprint=0, SlideMax=0, SlideDecel=0, SlideCooldown=0, SlideMaxTime=0;
		float MantleHeight=0, MantleReach=0, MantleExit=0;
		bool bValid=false;
	} Saved;
	void Attach(ACharacter* C);
	void Update(ACharacter* C,float Delta,bool bEnabled);
	void ResetContact();
	void Restore();
};
