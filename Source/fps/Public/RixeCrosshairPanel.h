// RIXE crosshair screen with live preview, opened from the pause menu (spec 21, issue 264).
#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class URixeCrosshairSubsystem;

class FPS_API SRixeCrosshairPanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SRixeCrosshairPanel) : _Crosshair(nullptr) {}
		SLATE_ARGUMENT(URixeCrosshairSubsystem*, Crosshair)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	/** Where keyboard and gamepad navigation starts. */
	TSharedPtr<SWidget> GetFirstControl() const { return FirstControl; }

	virtual bool SupportsKeyboardFocus() const override { return true; }
	/** The screen is modal: nothing reaches the game or the menu underneath. */
	virtual FReply OnMouseButtonDown(const FGeometry&, const FPointerEvent&) override { return FReply::Handled(); }
	virtual FReply OnMouseButtonDoubleClick(const FGeometry&, const FPointerEvent&) override { return FReply::Handled(); }
	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;

private:
	TSharedPtr<SWidget> FirstControl;
	TWeakObjectPtr<URixeCrosshairSubsystem> Crosshair;
};
