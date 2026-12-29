// Settings of the radar and of the pings.
#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class URixeRadarSubsystem;

class SRixeRadarPanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SRixeRadarPanel) {}
		SLATE_ARGUMENT(TWeakObjectPtr<URixeRadarSubsystem>, Radar)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;

private:
	TWeakObjectPtr<URixeRadarSubsystem> Radar;
};
