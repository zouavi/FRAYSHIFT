// RIXE "Sons" screen, opened from the Audio tab of the pause menu: spec 77 choices and spec 76 indicator settings.
#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class URixeAudioSubsystem;

class FPS_API SRixeSoundPanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SRixeSoundPanel) : _Audio(nullptr) {}
		SLATE_ARGUMENT(URixeAudioSubsystem*, Audio)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;

private:
	TWeakObjectPtr<URixeAudioSubsystem> Audio;
};
