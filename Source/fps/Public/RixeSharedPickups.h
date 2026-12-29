// The weapons that lie on a map: taken or available for everybody at the same time.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RixeSharedPickups.generated.h"

/**
 * The template's pickup (BP_ShooterPickup, five in the Arena map) is not replicated: each machine hides it when it sees a
 * character walk on it, and shows it again after its own timer. A player who joined saw weapons that were already taken, and
 * a late or lost packet was enough to hide one on a single machine. The host alone gave the weapon, so the player walked on
 * a weapon that was not there. Here only the host decides: it sends the state through the actor's own hidden flag, which
 * every player receives, also when joining later. No message goes from the players to the host.
 */
UCLASS()
class FPS_API URixeSharedPickups : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& World) override;
	virtual void Tick(float DeltaTime) override;
	virtual bool IsTickable() const override { return Pickups.Num() > 0; }
	virtual TStatId GetStatId() const override;

	/** True for the template's pickup. It is a Blueprint without C++ parent: known by its parts and its "Enable Pickup". */
	static bool IsPickup(const AActor* Actor);

	/** The weapon can be seen on this machine. */
	static bool IsShown(const AActor& Pickup);

	/** Before the match starts. Host: sends the pickup to the players. Player: stops deciding when it is taken. */
	static void Prepare(AActor& Pickup, bool bHost);

	/** Host: gives the actor the state that its Blueprint gave to the mesh. Returns true when it changed. */
	static bool ShareState(AActor& Pickup);

	/** Player: the weapon is back, played like on the host. */
	static void ShowBack(AActor& Pickup);

protected:
	/** Game and PIE worlds only (not the editor world). */
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	struct FKnown
	{
		TWeakObjectPtr<AActor> Actor;
		bool bWasHidden = false;
	};
	TArray<FKnown> Pickups;
	bool bIsHost = false;
};
