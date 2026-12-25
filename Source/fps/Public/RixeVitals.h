// The player's own health bar (bottom centre) and ammunition in digits (bottom right), owner decision of 24 Dec 2026.
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "RixeVitals.generated.h"

namespace RixeVitals
{
	/** Green, orange from half of the health down, red from a quarter down. */
	FPS_API FLinearColor HealthColour(double Fraction);

	/** "24 / 30": rounds left in the magazine, then its capacity. */
	FPS_API FString AmmoText(int32 Rounds, int32 Capacity);

	struct FReading
	{
		double Hp = 0.0;
		double MaxHp = 0.0;
		int32 Rounds = 0;
		int32 Capacity = 0;
		bool bHealth = false;
		bool bAmmo = false;
	};

	/** What a living character shows; nothing for a dead one or for a pawn without health. */
	FPS_API FReading Read(const APawn* Pawn);
}

/** Draws only: it never changes the health or the ammunition. */
UCLASS()
class FPS_API URixeVitalsWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeConstruct() override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
};

UCLASS()
class FPS_API URixeVitalsSubsystem : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

public:
	virtual void PlayerControllerChanged(APlayerController* NewPlayerController) override;

private:
	UPROPERTY(Transient)
	TObjectPtr<URixeVitalsWidget> Widget;
};
