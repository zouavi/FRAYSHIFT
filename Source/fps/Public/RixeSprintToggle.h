// Sprint on one press (spec 22.3): with the option on, a press on the sprint key keeps the sprint going without holding it.
// The character's Blueprint only knows "key held": this holds the sprint action for the player, through Enhanced Input.
// Local input only: the server applies the same sprint rules as with a held key.
#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "RixeSprintToggle.generated.h"

class APawn;
class UInputAction;

/** When one press of the key keeps the sprint going, and what ends it. No Unreal object, so it can be tested alone. */
struct FPS_API FRixeSprintLatch
{
	/** A player who stands still this long has finished the sprint. Short enough not to start again by surprise. */
	static constexpr float StillSeconds = 0.4f;

	/**
	 * One frame. bAllowed: option on, a pawn of one's own, no menu. bPressed: the key went down this frame. bSprinting: the
	 * character still sprints (firing, aiming and reloading end it). bMoving: a direction is held.
	 * Returns true while the sprint must be held for the player.
	 */
	bool Step(bool bAllowed, bool bPressed, bool bSprinting, bool bMoving, float DeltaTime);

	bool bHeld = false;

private:
	float Still = 0.f;
};

/** Not created on a dedicated server. The option itself is kept by URixeGraphicsSubsystem (graphics.json). */
UCLASS()
class FPS_API URixeSprintToggleSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** True while the sprint is held for the player. */
	bool IsHolding() const { return Latch.bHeld; }

private:
	bool Tick(float DeltaTime);

	FRixeSprintLatch Latch;
	TWeakObjectPtr<const APawn> Runner;
	TWeakObjectPtr<const UInputAction> SprintAction;
	FTSTicker::FDelegateHandle TickHandle;
};
