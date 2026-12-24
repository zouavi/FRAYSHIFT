#pragma once

#include "CoreMinimal.h"
#include "Styling/SlateTypes.h"

class UUserWidget;
class SWidget;
class UTexture2D;

namespace RixePresentation
{
	inline const FLinearColor Signal(0.08f, 0.88f, 0.76f);
	inline const FLinearColor Ink(0.006f, 0.013f, 0.025f, 0.97f);
	inline const FLinearColor Edge(0.075f, 0.15f, 0.21f);

	/** Top middle of the HUD, from top to bottom: the score box (it ends at 76), the team of the player, the clock. */
	inline constexpr float TeamLabelTop = 79.f;
	inline constexpr float ClockTop = 106.f;
	/** A Gun Game shows neither the score box nor the team: the clock takes their place. */
	inline constexpr float GunGameClockTop = 16.f;

	const FButtonStyle& Button();
	const FSlateBrush* Panel();
	TSharedRef<SWidget> Title(const FText& Label);
	UTexture2D* MenuArt();
	void Apply(UUserWidget& Screen);
}
