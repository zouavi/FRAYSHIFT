// RIXE "Couleurs d'équipe" screen (spec 88): palettes, custom hues and a preview, opened from the menu.
#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class URixeTeamColoursSubsystem;

class SRixeTeamColourPanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SRixeTeamColourPanel) {}
		SLATE_ARGUMENT(TWeakObjectPtr<URixeTeamColoursSubsystem>, Colours)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);
	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;

private:
	TWeakObjectPtr<URixeTeamColoursSubsystem> Colours;
};
