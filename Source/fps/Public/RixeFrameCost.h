// Switches off per-frame engine work whose result nothing in RIXE uses (game thread budget, docs/PHASE2_BENCHMARK.md).
// No gameplay, hit, replication or visual effect: see each function for why.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RixeFrameCost.generated.h"

class USkeletalMeshComponent;

/** Watches the actors a match spawns, on every machine, and trims the two kinds below. */
UCLASS()
class FPS_API URixeFrameCostSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	/**
	 * Bullets are not obstacles for the bots' navigation. Both bullet meshes were flagged as such, so on a map with a
	 * dynamic navmesh (Depot) every shot rebuilt the tiles it crossed, twice. Collision is not touched.
	 */
	static void TrimBullet(AActor* Bullet);

	/**
	 * Stops the tick of the weapon's hidden skeletal meshes: they have no animation, so each tick wrote the same
	 * reference pose again. Sockets (muzzle) and attached parts keep following the hand.
	 */
	static void TrimWeapon(AActor* Weapon);

	/**
	 * Lets the engine move the hit bodies of the actor's skeletal meshes once per frame, just before the physics step,
	 * instead of at every transform and animation update (about twice per mesh and frame, each one on its own).
	 * Same bodies, same final pose at the physics step; only the batching changes. Console variable
	 * rixe.PawnKinematicDeferral 0 restores the engine default.
	 */
	static void DeferKinematicBodies(AActor* Owner);

	/** True when ticking this mesh cannot change anything: hidden, no animation, no clothing, no physics. */
	static bool IsIdleMesh(const USkeletalMeshComponent* Mesh);

	/** True for a class derived from the Blueprint BP_ShooterWeaponBase. */
	static bool IsWeaponClass(const UClass* Class);

protected:
	/** Game and PIE worlds only (not the editor world). */
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	void Watch(AActor* Actor);

	FDelegateHandle SpawnHandle;
};
