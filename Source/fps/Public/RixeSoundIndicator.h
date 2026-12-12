// RIXE visual sound indicator (spec 76): direction and strength of the sounds the character can hear, for deaf
// players or noisy places. It never shows more than the audio: same range and same wall muffling, the direction
// in eight sectors and the strength in three steps, no position, no distance, no identity.
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "RixeSoundPrefs.h"
#include "RixeSoundIndicator.generated.h"

struct FRixeSoundMarker
{
	ERixeIndicatorCategory Category = ERixeIndicatorCategory::Steps;
	/** 0 ahead, then clockwise: 2 right, 4 behind, 6 left. */
	int32 Sector = 0;
	/** 1 faint to 3 loud. */
	int32 Strength = 1;
	double Until = 0.0;
};

namespace RixeSoundMarkers
{
	/** The attenuation of the sounds in the world (also used by the audio). */
	inline constexpr float InnerRadius = 250.f;
	inline constexpr float Falloff = 3500.f;
	inline constexpr float OcclusionVolume = 0.55f;
	/** Quieter than this is not shown. */
	inline constexpr float Threshold = 0.03f;
	inline constexpr double Lifetime = 0.8;

	/** Count when the sound has no indicator. */
	FPS_API ERixeIndicatorCategory CategoryOf(ERixeSound Sound);

	/** Loudness at the listener, 0 when out of earshot. */
	FPS_API float Audibility(float Distance, float Level, bool bOccluded);

	FPS_API int32 Sector(float ViewYaw, const FVector& Listener, const FVector& Source);

	/** Adds or refreshes a marker: one per category and sector. Silent sounds add nothing. */
	FPS_API void Add(TArray<FRixeSoundMarker>& Markers, ERixeIndicatorCategory Category, int32 Sector, float Audibility, double Now);
}

/** Non-interactive overlay: the markers around the screen centre, one shape per category (not colour alone). */
UCLASS()
class FPS_API URixeSoundIndicatorWidget : public UUserWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeConstruct() override;
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
};

/** Adds the indicator overlay to each local player's screen (same pattern as the match clock). */
UCLASS()
class FPS_API URixeSoundIndicatorSubsystem : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

public:
	virtual void PlayerControllerChanged(APlayerController* NewPlayerController) override;

private:
	UPROPERTY(Transient)
	TObjectPtr<URixeSoundIndicatorWidget> Widget;
};
