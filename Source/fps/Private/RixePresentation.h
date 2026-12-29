#pragma once

#include "CoreMinimal.h"
#include "Styling/SlateTypes.h"

class UGameInstance;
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

	/** The friends and private match panels use the small default text: about 9 pixels high at 720p without this. */
	inline constexpr float PanelScale = 1.4f;

	/** Opacity of the damage frame with the reduced setting: less of a flash, but the player still sees every hit. */
	inline constexpr float SoftHitFrame = 0.35f;

	const FButtonStyle& Button();
	const FButtonStyle& PrimaryButton();
	const FSlateBrush* Panel();
	TSharedRef<SWidget> Title(const FText& Label);
	UTexture2D* MenuArt();
	void Apply(UUserWidget& Screen);
	/** Damage frame of one in-match widget, then of every one already open in this game (setting changed in a match). */
	void SoftenHitFrame(UUserWidget& Screen, bool bSoft);
	void SoftenHitFrames(const UGameInstance& Game, bool bSoft);
}
