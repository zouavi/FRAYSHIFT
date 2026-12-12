// RIXE phase 2, audit S7 (owner approval 1 Dec 2026): movement speed predicted inside CharacterMovement.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "RixeCharacterMovement.generated.h"

/**
 * Character movement whose maximum speed follows RIXE sprint and ADS rules inside the
 * CharacterMovement prediction loop, instead of a MaxWalkSpeed value changed by RPC.
 *
 * The owning client sends its sprint and aim intent with every saved move (custom compressed
 * flags), and both machines advance the ADS blend with the move's own delta time, so the server
 * replays exactly what the client predicted. The server still applies its own rules: sprint only
 * when its copy of the pawn allows it, and aiming speed when either side says the player aims.
 *
 * Only active after Blueprint calls RixeSetMoveInputs (bots keep the engine behaviour).
 * Rules and values: DECISIONS_GAMEPLAY_2026-11-25.md sections 1 and 3.
 */
UCLASS(ClassGroup = Movement, meta = (BlueprintSpawnableComponent))
class FPS_API URixeCharacterMovement : public UCharacterMovementComponent
{
	GENERATED_BODY()

public:
	URixeCharacterMovement();

	/**
	 * Called by Blueprint whenever sprint, aim or the weapon changes, on the owning client and on the server.
	 * On the locally controlled pawn the booleans are the player's intent (sent with each move).
	 * On the server copy of a remote pawn they are the server's own view, used to validate the intent.
	 */
	UFUNCTION(BlueprintCallable, Category = "RIXE|Movement")
	void RixeSetMoveInputs(bool bSprint, bool bAds, bool bSprintBlocked, float MoveMul, float AdsTime);

	/** Current ADS blend used for speed (0 = hip, 1 = fully aimed). */
	UFUNCTION(BlueprintPure, Category = "RIXE|Movement")
	float RixeGetAdsAlpha() const { return RixeAdsAlpha; }

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "RIXE|Movement")
	float RixeWalkSpeed = 600.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "RIXE|Movement")
	float RixeSprintSpeed = 900.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "RIXE|Movement")
	float RixeAdsSpeed = 420.f;

	/** Aim-out takes this fraction of the aim-in time (decision record: 0.85). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "RIXE|Movement")
	float RixeAdsOutFactor = 0.85f;

	/** Minimum horizontal speed below which the forward-only sprint check is skipped. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "RIXE|Movement")
	float RixeSprintDirMinSpeed = 50.f;

	// --- Slide (phase 2 item 3, spec 43.3). Provisional values, see SUIVI_PHASES_RIXE.md. ---
	// Crouch pressed while sprinting on the ground starts a slide. It uses the normal crouch capsule
	// (no special hitbox, no invulnerability) and runs inside the predicted move, so the server
	// replays it from the same inputs; the server only allows it when its own sprint rules allow sprint.

	/** True while sliding. */
	UFUNCTION(BlueprintPure, Category = "RIXE|Movement")
	bool RixeIsSliding() const { return bRixeSliding; }

	/** Minimum horizontal speed to start a slide (cm/s). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "RIXE|Movement")
	float RixeSlideMinStartSpeed = 700.f;

	/** Entry speed = current speed x this factor, capped by RixeSlideMaxSpeed. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "RIXE|Movement")
	float RixeSlideBoost = 1.15f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "RIXE|Movement")
	float RixeSlideMaxSpeed = 1050.f;

	/** Constant deceleration while sliding on flat ground (cm/s^2). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "RIXE|Movement")
	float RixeSlideDecel = 900.f;

	/** Maximum turn rate of the slide direction towards the input direction (degrees per second). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "RIXE|Movement")
	float RixeSlideSteerRate = 60.f;

	/** The slide ends below this speed or after RixeSlideMaxTime seconds. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "RIXE|Movement")
	float RixeSlideEndSpeed = 350.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "RIXE|Movement")
	float RixeSlideMaxTime = 0.9f;

	/** Delay after a slide ends before the next one can start (prevents slide/jump chains). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "RIXE|Movement")
	float RixeSlideCooldown = 0.8f;

	bool bRixeSliding = false;
	float RixeSlideElapsed = 0.f;
	float RixeSlideCooldownLeft = 0.f;

	// --- Mantle (phase 2 item 3, spec 43.3). Provisional values, see SUIVI_PHASES_RIXE.md. ---
	// Jump pressed while moving forward into a wall whose top is a walkable ledge within reach
	// climbs onto it. The server runs the same traces against its own geometry and replays the
	// same predicted move; the capsule stays the normal standing capsule (no invulnerability).

	/** Custom movement mode used while mantling. */
	static constexpr uint8 RixeCustomModeMantle = 1;

	/** True while mantling. */
	UFUNCTION(BlueprintPure, Category = "RIXE|Movement")
	bool RixeIsMantling() const { return bRixeMantling; }

	/** Ledge height above the feet: below the minimum the normal step-up or jump is enough (cm). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "RIXE|Movement")
	float RixeMantleMinHeight = 50.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "RIXE|Movement")
	float RixeMantleMaxHeight = 140.f;

	/** Maximum gap between the capsule and the wall (cm). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "RIXE|Movement")
	float RixeMantleReach = 45.f;

	/** A jump press keeps the mantle check armed this long (covers a jump towards a ledge). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "RIXE|Movement")
	float RixeMantleWindow = 0.35f;

	/** Rise and forward speeds of the mantle path (cm/s): duration follows the ledge height. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "RIXE|Movement")
	float RixeMantleUpSpeed = 450.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "RIXE|Movement")
	float RixeMantleForwardSpeed = 500.f;

	/** Horizontal speed kept when the mantle ends on the ledge (cm/s). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "RIXE|Movement")
	float RixeMantleExitSpeed = 300.f;

	bool bRixeMantling = false;
	float RixeMantleElapsed = 0.f;
	float RixeMantleWindowLeft = 0.f;
	FVector RixeMantleStart = FVector::ZeroVector;
	FVector RixeMantleRise = FVector::ZeroVector;
	FVector RixeMantleTarget = FVector::ZeroVector;

	/**
	 * Server: true when the owner's "Current HP" is 0 or less. Death only disables the local input, so a modified
	 * client could keep sending moves: the server ignores them (the body still falls and keeps its momentum).
	 */
	bool RixeServerOwnerIsDead() const;

	virtual bool CanAttemptJump() const override;

	// Intent carried by saved moves (client sets it, server reads it from the move flags).
	bool bRixeWantsSprint = false;
	bool bRixeWantsAds = false;

	// Server-side view for remote pawns (true/false defaults keep the local pawn unaffected).
	bool bRixeSrvSprintAllowed = true;
	bool bRixeSrvAds = false;

	bool bRixeSprintBlocked = false;
	bool bRixeSpeedControl = false;
	float RixeMoveMul = 1.f;
	float RixeAdsTime = 0.27f;
	float RixeAdsAlpha = 0.f;

	virtual float GetMaxSpeed() const override;
	virtual void UpdateFromCompressedFlags(uint8 Flags) override;
	virtual void UpdateCharacterStateBeforeMovement(float DeltaSeconds) override;
	virtual void CalcVelocity(float DeltaTime, float Friction, bool bFluid, float BrakingDeceleration) override;
	virtual bool ClientUpdatePositionAfterServerUpdate() override;
	virtual class FNetworkPredictionData_Client* GetPredictionData_Client() const override;
	virtual void PhysCustom(float DeltaTime, int32 Iterations) override;
	virtual void OnMovementModeChanged(EMovementMode PreviousMovementMode, uint8 PreviousCustomMode) override;

	bool RixeEffectiveAds() const;
	bool RixeSprintActive() const;
	void RixeUpdateSlide(float DeltaSeconds, bool bCouldSlide);
	void RixeEndSlide();
	bool RixeTryStartMantle();
	void RixeEndMantle(bool bOnLedge);
};
