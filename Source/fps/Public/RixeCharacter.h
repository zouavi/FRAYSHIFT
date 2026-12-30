// RIXE phase 2, audit S7: character base that uses URixeCharacterMovement.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "RixeCharacter.generated.h"

class ARixeDoor;

/** How far into each of its movements the weapon on the screen is. */
struct FRixeViewState
{
	/** 0 to 1: taking the weapon out, reloading, carrying it low in a sprint, bending after a fall. */
	float Draw = 0.f;
	float Tilt = 0.f;
	float Carry = 0.f;
	float Land = 0.f;
	/** -1 to 1: the walk, and the breath of a player who stands still. */
	float Sway = 0.f;
	float Rise = 0.f;
	float Breath = 0.f;

	bool IsRest() const
	{
		return FMath::Max3(FMath::Abs(Draw) + FMath::Abs(Tilt), FMath::Abs(Carry) + FMath::Abs(Land),
			FMath::Abs(Sway) + FMath::Abs(Rise) + FMath::Abs(Breath)) <= KINDA_SMALL_NUMBER;
	}
};

/** How far the player's own arms and weapon move on the screen. Only what is drawn: the view, the aim and the shots don't move. */
struct FPS_API FRixeViewMotion
{
	FVector Offset = FVector::ZeroVector;
	FRotator Rotation = FRotator::ZeroRotator;

	/** Share of the draw, reload and sprint movements that is left when the player asks for less movement (spec 75.3). */
	static constexpr float ReducedShare = 0.3f;

	/** Seconds to lower the weapon in a sprint, and to have it back: less than the shortest sprint-out delay (150 ms). */
	static constexpr float CarryIn = 0.22f;
	static constexpr float CarryOut = 0.12f;
	static constexpr float LandTime = 0.34f;

	static FRixeViewMotion At(FRixeViewState State, bool bReduced);

	/** Bend after a fall that ended Seconds ago, 0 to 1: down quickly, back slowly. */
	static float LandAt(float Seconds);
};

/** Parent class of BP_FirstPersonCharacter; swaps the movement component class and owns interactions. */
UCLASS()
class FPS_API ARixeCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	virtual void Tick(float DeltaSeconds) override;
	virtual bool IsNetRelevantFor(const AActor* RealViewer, const AActor* ViewTarget, const FVector& SrcLocation) const override;
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(Replicated)
	bool bPracticePawn = false;
	/** Server: a new pawn is moved to the safest start of its team (URixeSpawnSelector). */
	virtual void PossessedBy(AController* NewController) override;
	/** Client: runs before the Blueprint reacts to the received weapons (see RixeOwnHeldWeapons). */
	virtual void PostNetReceive() override;
	/**
	 * Server: tells everybody which weapon is in hand after a weapon was taken on the map. "Add Weapon Class" adds it to
	 * "Owned Weapons" and equips it, but leaves "RixeWeaponIdxRep", the index that the other machines follow, on the old
	 * weapon: the player and all the others kept seeing, and hearing, the weapon from before. Called every frame.
	 */
	void RixeShareTakenWeapon();
	ARixeCharacter(const FObjectInitializer& ObjectInitializer);

	// --- Interaction (phase 2 item 3, spec 43.3). Provisional Claude defaults, see SUIVI section 57. ---

	/**
	 * Owning client (or listen host): traces along the view and asks the server to use the door in
	 * front of the player. The server re-checks everything; the client never sends a door state.
	 * Bind this to the interact input action in Blueprint.
	 */
	UFUNCTION(BlueprintCallable, Category = "RIXE|Interaction")
	void RixeInteract();

	/** Local query (for a HUD prompt): the door the player would use now, or null. */
	UFUNCTION(BlueprintPure, Category = "RIXE|Interaction")
	ARixeDoor* RixeFindInteractDoor() const;

	/**
	 * The rule every action follows (BP_ShooterPlayerController.RixeCanAct): the match is running and the
	 * player is alive. A pawn without a "Current HP" variable counts as alive.
	 */
	static bool RixeIsActionAllowed(int32 WinningTeam, bool bHasHealth, double Health);

	/** Reach of the interaction trace from the view point, in cm. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "RIXE|Interaction")
	float RixeInteractReach = 200.f;

	/** Extra reach accepted by the server (camera/eye offset, latency), in cm. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "RIXE|Interaction")
	float RixeInteractServerTolerance = 50.f;

	/** Radius of the client sweep, so the door does not need pixel-exact aim, in cm. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "RIXE|Interaction")
	float RixeInteractTraceRadius = 12.f;

	/** Server: minimum time between two accepted interactions of this player (anti-spam), in seconds. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "RIXE|Interaction")
	float RixeInteractMinInterval = 0.2f;

protected:
	UFUNCTION(Server, Reliable, WithValidation)
	void ServerRixeInteract(ARixeDoor* Door);

private:
	// Apply the viewmodel pose relative to the pose supplied by the Blueprint each frame.
	TWeakObjectPtr<USkeletalMeshComponent> ViewArms;
	TWeakObjectPtr<AActor> LastVisualItem;
	TWeakObjectPtr<class UCameraComponent> ViewCamera;
	FTransform RestCamera;
	FTransform LastCamera;
	bool bPoseActive = false;
	FTransform RestPose;
	FTransform LastPose;
	float EquipTime = 0.f;
	float ReloadBlend = 0.f;
	float StridePhase = 0.f;
	float StrideWeight = 0.f;
	float CarryBlend = 0.f;
	float BreathPhase = 0.f;
	/** Speed of the fall while in the air; then how hard it ended, 0 to 1, and how long ago. */
	float FallSpeed = 0.f;
	float LandKick = 0.f;
	float LandAge = 0.f;

	void AnimateView(float DeltaSeconds);

	/**
	 * Client: this pawn becomes the owner of the weapons it holds that have none yet. A weapon can arrive before its
	 * pawn; the engine then fills in its owner after the pawn's own notifies. "Activate Weapon" (BP_ShooterWeaponBase)
	 * tells the pawn through GetOwner: the call was lost, and the player had no arms, weapon or ammunition on the screen.
	 */
	void RixeOwnHeldWeapons();

	/** Server: length of "Owned Weapons" at the last look, to see that a weapon was added. */
	int32 RixeKnownWeapons = 0;

	/** Server: reach and line-of-sight check from the server's own view point of this pawn. */
	bool RixeServerCanReach(const ARixeDoor* Door) const;
#if WITH_DEV_AUTOMATION_TESTS
	friend class FRixeDoorSeamTest;
#endif

	double RixeLastInteractServerTime = -1000.0;
	double RixeLastInteractLocalTime = -1000.0;
};
