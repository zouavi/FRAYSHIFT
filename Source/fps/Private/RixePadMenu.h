#pragma once

#include "CoreMinimal.h"
#include "Framework/Application/IInputProcessor.h"
#include "InputCoreTypes.h"
#include "UObject/WeakObjectPtr.h"

class SWidget;
class URixeMenuButtonsSubsystem;

/**
 * The menus with a gamepad (spec 73): Start opens and closes the pause menu, B closes it, and the first move of the
 * D-pad or of the left stick puts the focus on a button. Slate does the rest: it moves the focus and A presses the button.
 * Panels opened on top keep their own focus and their own B. Nothing here runs for a key of the keyboard.
 */
class FRixePadMenu : public IInputProcessor
{
public:
	explicit FRixePadMenu(URixeMenuButtonsSubsystem& InMenu) : Menu(&InMenu) {}

	virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override;
	virtual bool HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override;
	virtual bool HandleAnalogInputEvent(FSlateApplication& SlateApp, const FAnalogInputEvent& InAnalogInputEvent) override;
	virtual bool HandleMouseMoveEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override;
	virtual const TCHAR* GetDebugName() const override { return TEXT("RixePadMenu"); }

	/** The keys that move the focus or press a button: the first one only shows where the focus is. */
	static bool MovesFocus(const FKey& Key);

	/** The first button, in reading order, that is visible, enabled and can take the focus. */
	static TSharedPtr<SWidget> FirstButton(const TSharedRef<SWidget>& Root);

private:
	bool IsOtherWindow(const FSlateApplication& SlateApp) const;
	/** True when nothing holds the focus but the game itself. */
	bool IsFocusFree(const FSlateApplication& SlateApp) const;
	bool IsFocusInMenu(const FSlateApplication& SlateApp) const;
	bool TakeFocus(FSlateApplication& SlateApp);

	TWeakObjectPtr<URixeMenuButtonsSubsystem> Menu;
	TWeakPtr<SWidget> LastFocus;
	/** The last thing used was the gamepad: the mouse and the keyboard keep the menu as it always was. */
	bool bPad = false;
};
