// RIXE loading-screen widgets: the screen itself and the page that customises it (spec 72).
#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

#include "RixeLoadingScreenSubsystem.h"

enum class ERixeLoadingMap : uint8 { Unknown, Arena, Depot, Estuaire, Range };
/** Only known packages are recognized; arbitrary private travel options never become text. */
FPS_API ERixeLoadingMap RixeLoadingMapFor(const FString& Destination);
/** Shared lobby/game packages are ambiguous on non-seamless loads; never guess a match. */
FPS_API ERixeLoadingMap RixeLoadingMapForTravel(const FString& Destination, bool bSeamless, bool bReturningToLobby);

/** Background, veil and loading text. Holds no reference: the caller keeps the texture alive. */
FPS_API TSharedRef<SWidget> RixeMakeLoadingView(TAttribute<UTexture2D*> Texture, TAttribute<FRixeLoadingFraming> Framing,
	const FString& Destination = FString(), bool bUltra = false, bool bReducedMotion = false);

class FPS_API SRixeLoadingPanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SRixeLoadingPanel) : _Screen(nullptr) {}
		SLATE_ARGUMENT(URixeLoadingScreenSubsystem*, Screen)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	/** Where keyboard and gamepad navigation starts. */
	TSharedPtr<SWidget> GetFirstControl() const { return FirstControl; }

	virtual bool SupportsKeyboardFocus() const override { return true; }
	/** The page is modal: nothing reaches the game or the menu underneath. */
	virtual FReply OnMouseButtonDown(const FGeometry&, const FPointerEvent&) override { return FReply::Handled(); }
	virtual FReply OnMouseButtonDoubleClick(const FGeometry&, const FPointerEvent&) override { return FReply::Handled(); }
	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;

private:
	TSharedPtr<SWidget> FirstControl;
	TWeakObjectPtr<URixeLoadingScreenSubsystem> Screen;
};
