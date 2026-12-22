#include "RixeSprintToggle.h"
#include "RixeGraphicsPresets.h"
#include "RixeReflect.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "UObject/UObjectIterator.h"

bool FRixeSprintLatch::Step(bool bAllowed, bool bPressed, bool bSprinting, bool bMoving, float DeltaTime)
{
	if (!bAllowed || !bSprinting)
	{
		bHeld = false;
	}
	else if (bPressed)
	{
		bHeld = !bHeld;	// a second press gives the key back to the player: letting it go ends the sprint
		Still = 0.f;
	}
	else if (bHeld)
	{
		Still = bMoving ? 0.f : Still + DeltaTime;
		bHeld = Still < StillSeconds;
	}
	return bHeld;
}

bool URixeSprintToggleSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	return !IsRunningDedicatedServer() && !IsRunningCommandlet();
}

void URixeSprintToggleSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &URixeSprintToggleSubsystem::Tick), 0.f);
}

void URixeSprintToggleSubsystem::Deinitialize()
{
	FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
	Super::Deinitialize();
}

bool URixeSprintToggleSubsystem::Tick(float DeltaTime)
{
	const UGameInstance* GI = GetGameInstance();
	const UWorld* World = GI ? GI->GetWorld() : nullptr;
	const URixeGraphicsSubsystem* Options = GI ? GI->GetSubsystem<URixeGraphicsSubsystem>() : nullptr;
	const APlayerController* PC = GI ? GI->GetFirstLocalPlayerController() : nullptr;
	const APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	UEnhancedInputLocalPlayerSubsystem* Input = PC ? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()) : nullptr;
	const bool bAllowed = Options && Options->IsSprintToggle() && Pawn && Pawn == Runner.Get() && Input
		&& !World->IsPaused() && !PC->ShouldShowMouseCursor();
	Runner = Pawn;	// a new life starts without the sprint of the last one
	if (!bAllowed)
	{
		Latch.Step(false, false, false, false, DeltaTime);
		return true;
	}
	if (!SprintAction.IsValid())
	{
		for (TObjectIterator<UInputAction> It; It; ++It)
		{
			if (It->GetName() == TEXT("IA_Sprint"))
			{
				SprintAction = *It;
				break;
			}
		}
		if (!SprintAction.IsValid())
		{
			return true;
		}
	}
	bool bPressed = false;
	for (const FKey& Key : Input->QueryKeysMappedToAction(SprintAction.Get()))	// follows the player's rebinding
	{
		bPressed |= PC->WasInputKeyJustPressed(Key);
	}
	const FBoolProperty* Sprinting = RixeReflect::Find<FBoolProperty>(Pawn, TEXT("RixeSprinting"));
	const bool bSprinting = Sprinting && Sprinting->GetPropertyValue_InContainer(Pawn);
	if (Latch.Step(true, bPressed, bSprinting, !Pawn->GetLastMovementInputVector().IsNearlyZero(), DeltaTime))
	{
		// For the next frame's input: without a gap, the Blueprint never sees the key let go.
		Input->InjectInputForAction(SprintAction.Get(), FInputActionValue(true), {}, {});
	}
	return true;
}
