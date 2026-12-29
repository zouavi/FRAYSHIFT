// RIXE death recap (spec 36.1): after a death, this player alone sees who hit them, with what, when and from how far.
// Only what the server recorded is shown; what it does not know is said, never guessed.
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "RixeDeathRecap.generated.h"

/** Where a hit came from. */
UENUM()
enum class ERixeHitSource : uint8
{
	Player,		// another player or a bot
	Self,		// the victim's own shot or explosion
	World		// a fall or the scenery: no attacker known
};

UENUM()
enum class ERixeHitZone : uint8
{
	Unknown,
	Body,
	Head
};

/** Consecutive hits from one attacker with the same weapon and hit zone. */
USTRUCT()
struct FPS_API FRixeRecapHit
{
	GENERATED_BODY()

	/** Empty when unknown. */
	UPROPERTY()
	FString Attacker;

	/** Team of another player at the hit, for the colour of the line only; -1 when there is none. */
	UPROPERTY()
	int8 Team = -1;

	/** AR, SMG, ... None when unknown. */
	UPROPERTY()
	FName Weapon;

	UPROPERTY()
	ERixeHitSource Source = ERixeHitSource::World;

	/** An explosion, not a direct shot. */
	UPROPERTY()
	bool bArea = false;

	UPROPERTY()
	ERixeHitZone Zone = ERixeHitZone::Unknown;

	/** Health really lost, not the weapon's damage value. */
	UPROPERTY()
	float Lost = 0.f;

	UPROPERTY()
	uint8 Count = 1;

	/** Between the two players at the last hit, in metres; 0 when unknown. */
	UPROPERTY()
	float Metres = 0.f;

	/** First hit of the row: server world time while recorded, seconds before the death once sent. */
	UPROPERTY()
	float Time = 0.f;

	/** Server only: last hit of the row. */
	double LastTime = 0.0;
};

/** What the server sends to the player who died. */
USTRUCT()
struct FPS_API FRixeDeathRecap
{
	GENERATED_BODY()

	/** Oldest first; the last one killed. */
	UPROPERTY()
	TArray<FRixeRecapHit> Hits;

	/** Older rows left out of Hits. */
	UPROPERTY()
	uint8 Dropped = 0;

	/** The enemy who got the elimination although the last hit was not theirs; empty otherwise. */
	UPROPERTY()
	FString CreditedTo;

	/** Rows kept per life. */
	static constexpr int32 MaxRows = 12;
	/** Rows shown. */
	static constexpr int32 ShownRows = 5;
	/** Longest gap between two hits of one row, in seconds. */
	static constexpr double RowGap = 1.5;

	/** Server: adds a hit at Hit.LastTime, to the last row when it continues it. */
	static void AddHit(TArray<FRixeRecapHit>& Rows, int32& Dropped, const FRixeRecapHit& Hit);

	/** Server: the message for a death now. */
	static FRixeDeathRecap Make(const TArray<FRixeRecapHit>& Rows, int32 Dropped, double Now, const FString& CreditedTo);

	/** Health lost by a hit; PreviousHp < 0 when unknown. 0 for a hit that did nothing (a refused one). */
	static double HealthLost(double PreviousHp, double Hp, double Damage);

	/** The text on screen, title first. */
	TArray<FString> Lines() const;
};

/** Draws the last recap for a few seconds, until the player respawns or closes it (Backspace). Never takes input. */
UCLASS()
class FPS_API URixeDeathRecapWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
};

/** Adds the recap to each local player's screen (same pattern as the scoreboard). */
UCLASS()
class FPS_API URixeDeathRecapSubsystem : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

public:
	virtual void PlayerControllerChanged(APlayerController* NewPlayerController) override;

private:
	UPROPERTY(Transient)
	TObjectPtr<URixeDeathRecapWidget> Widget;
};
