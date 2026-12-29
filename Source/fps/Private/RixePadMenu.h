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
 * A panel opened on top starts from its first button, keeps the focus inside and keeps its own B. A bright frame shows
 * the widget in use as long as the gamepad is the last thing used. Nothing here runs for a key of the keyboard.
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

	/** The RIXE panel (settings, friends, private match...) this widget is in, or is. */
	static TSharedPtr<SWidget> PanelOf(TSharedPtr<SWidget> Widget);

	/** The D-pad stays in this panel: without this, it also reaches the menu behind it. */
	static void KeepFocusIn(SWidget& Panel);

	/** Takes the frame off the screen, at the end of the game. */
	void RemoveFrame();

private:
	bool IsOtherWindow(const FSlateApplication& SlateApp) const;
	/** True when nothing holds the focus but the game itself. */
	bool IsFocusFree(const FSlateApplication& SlateApp) const;
	bool IsFocusInMenu(const FSlateApplication& SlateApp) const;
	bool TakeFocus(FSlateApplication& SlateApp);
	/** A panel that holds the focus itself, with none of its buttons, gives it to the first one. */
	bool EnterPanel(FSlateApplication& SlateApp);
	void ShowFrame(const FSlateApplication& SlateApp);

	TWeakObjectPtr<URixeMenuButtonsSubsystem> Menu;
	TWeakPtr<SWidget> LastFocus;
	TSharedPtr<class SRixePadFrame> Frame;
	/** The last thing used was the gamepad: the mouse and the keyboard keep the menu as it always was. */
	bool bPad = false;
};
