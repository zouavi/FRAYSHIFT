// RIXE phase 2, audit S7: character base that uses URixeCharacterMovement.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "RixeCharacter.generated.h"

class ARixeDoor;

/** Parent class of BP_FirstPersonCharacter; swaps the movement component class and owns interactions. */
UCLASS()
class FPS_API ARixeCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	virtual void Tick(float DeltaSeconds) override;
	/** Server: a new pawn is moved to the safest start of its team (URixeSpawnSelector). */
	virtual void PossessedBy(AController* NewController) override;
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

	void AnimateView(float DeltaSeconds);

	/** Server: reach and line-of-sight check from the server's own view point of this pawn. */
	bool RixeServerCanReach(const ARixeDoor* Door) const;

	double RixeLastInteractServerTime = -1000.0;
	double RixeLastInteractLocalTime = -1000.0;
};
