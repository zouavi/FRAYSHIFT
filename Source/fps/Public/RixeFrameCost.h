// Switches off per-frame engine work whose result nothing in RIXE uses (game thread budget, docs/PHASE2_BENCHMARK.md).
// No gameplay, hit, replication or visual effect: see each function for why. The two exceptions are LetBulletsCross and
// LetShooterThrough, collision rules: they are here because this class already sees every bullet on every machine.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "RixeFrameCost.generated.h"

class USkeletalMeshComponent;

/** Watches the actors a match spawns, on every machine, and handles the two kinds below. */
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
	 * Bullets do not stop each other. The nine pellets of a Shotgun shot start at one point and a bullet is spent by the
	 * first thing it touches: they used each other up at the muzzle and the Shotgun hurt almost nobody. Characters,
	 * walls and everything else stop a bullet as before. Called when a bullet appears and again when it has hit.
	 */
	static void LetBulletsCross(AActor* Bullet);

	/**
	 * A bullet does not stop the character who fired it. The Blueprint makes the bullet ignore its shooter when the bullet
	 * moves, but nothing did the same when the shooter moves: walking forward, he bumped into the bullet that had just
	 * appeared in front of him. That bullet was spent at the muzzle and, for a client, the bump did not happen on the host:
	 * his position was corrected at each shot. Everybody else is still hit by the bullet, whoever of the two moves.
	 */
	static void LetShooterThrough(AActor* Bullet);

	/**
	 * Stops the tick of the weapon's hidden skeletal meshes: they have no animation, so each tick wrote the same
	 * reference pose again. Sockets (muzzle) and attached parts keep following the hand.
	 * Shown ones without animation tick a few times a second (rixe.perf.WeaponMeshInterval) instead of every frame: the
	 * tick also picks their level of detail, so it cannot stop.
	 */
	static void TrimWeapon(AActor* Weapon);

	/** True when nothing moves this mesh's bones: no animation, no clothing, no physics. */
	static bool IsStillMesh(const USkeletalMeshComponent* Mesh);

	/** True when ticking this mesh cannot change anything: hidden, no animation, no clothing, no physics. */
	static bool IsIdleMesh(const USkeletalMeshComponent* Mesh);

	/** True for a class derived from the Blueprint BP_ShooterWeaponBase. */
	static bool IsWeaponClass(const UClass* Class);

protected:
	/** Game and PIE worlds only (not the editor world). */
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	void Watch(AActor* Actor);

	/**
	 * A bullet that hits something movable stays for a moment, and its Blueprint gives it a physics profile that blocks
	 * every channel again: at close range the first pellets stopped the next ones in front of the target.
	 */
	UFUNCTION()
	void HandleBulletHit(AActor* SelfActor, AActor* OtherActor, FVector NormalImpulse, const FHitResult& Hit);

	FDelegateHandle SpawnHandle;
};
