#include "RixePadMenu.h"
#include "RixeMenuButtons.h"

#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "Input/Events.h"
#include "InputCoreTypes.h"
#include "Layout/Children.h"
#include "Widgets/SViewport.h"
#include "Widgets/SWindow.h"

bool FRixePadMenu::MovesFocus(const FKey& Key)
{
	return Key == EKeys::Gamepad_DPad_Up || Key == EKeys::Gamepad_DPad_Down || Key == EKeys::Gamepad_DPad_Left ||
		Key == EKeys::Gamepad_DPad_Right || Key == EKeys::Gamepad_FaceButton_Bottom ||
		Key == EKeys::Gamepad_LeftStick_Up || Key == EKeys::Gamepad_LeftStick_Down ||
		Key == EKeys::Gamepad_LeftStick_Left || Key == EKeys::Gamepad_LeftStick_Right;
}

TSharedPtr<SWidget> FRixePadMenu::FirstButton(const TSharedRef<SWidget>& Root)
{
	if (!Root->GetVisibility().IsVisible() || !Root->IsEnabled())
	{
		return nullptr;
	}
	if (Root->GetType() == TEXT("SButton") && Root->SupportsKeyboardFocus())
	{
		return Root;
	}
	FChildren* Children = Root->GetChildren();
	for (int32 Index = 0; Children && Index < Children->Num(); ++Index)
	{
		if (TSharedPtr<SWidget> Found = FirstButton(Children->GetChildAt(Index)))
		{
			return Found;
		}
	}
	return nullptr;
}

bool FRixePadMenu::IsOtherWindow(const FSlateApplication& SlateApp) const
{
	const UGameInstance* Game = Menu.IsValid() ? Menu->GetGameInstance() : nullptr;
	UGameViewportClient* Viewport = Game ? Game->GetGameViewportClient() : nullptr;
	if (!Viewport)
	{
		return true;
	}
	// Several games can share this application in the editor: only the one in front answers.
	const TSharedPtr<SWindow> Active = SlateApp.GetActiveTopLevelRegularWindow();
	return Active.IsValid() && Active != Viewport->GetWindow();
}

bool FRixePadMenu::IsFocusFree(const FSlateApplication& SlateApp) const
{
	const TSharedPtr<SWidget> Focus = SlateApp.GetUserFocusedWidget(0);
	return !Focus.IsValid() || Focus == Menu->GetGameInstance()->GetGameViewportClient()->GetGameViewportWidget() ||
		Focus->GetType() == TEXT("SWindow");
}

bool FRixePadMenu::IsFocusInMenu(const FSlateApplication& SlateApp) const
{
	const TSharedPtr<SWidget> Root = Menu->GetPadRoot();
	for (TSharedPtr<SWidget> Widget = SlateApp.GetUserFocusedWidget(0); Root && Widget; Widget = Widget->GetParentWidget())
	{
		if (Widget == Root)
		{
			return true;
		}
	}
	return false;
}

bool FRixePadMenu::TakeFocus(FSlateApplication& SlateApp)
{
	const TSharedPtr<SWidget> Root = Menu->GetPadRoot();
	if (!Root || !IsFocusFree(SlateApp))
	{
		return false;
	}
	// The place left by a panel that has closed, then the button the menu starts from, then any button.
	for (const TSharedPtr<SWidget>& Wanted : { LastFocus.Pin(), Menu->GetPadStart(), FirstButton(Root.ToSharedRef()) })
	{
		FWidgetPath Path;
		if (Wanted && Wanted->IsEnabled() && SlateApp.FindPathToWidget(Wanted.ToSharedRef(), Path) &&
			Path.ContainsWidget(&*Root) && SlateApp.SetUserFocus(0, Path, EFocusCause::Navigation))
		{
			return true;
		}
	}
	return false;
}

void FRixePadMenu::Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor)
{
	if (IsOtherWindow(SlateApp))
	{
		return;
	}
	if (!Menu->GetPadRoot())
	{
		LastFocus.Reset();	// the next menu starts from its first button, not from "Quit"
		return;
	}
	if (!bPad)
	{
		return;
	}
	if (IsFocusInMenu(SlateApp))
	{
		LastFocus = SlateApp.GetUserFocusedWidget(0);
	}
	else
	{
		TakeFocus(SlateApp);
	}
}

bool FRixePadMenu::HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (!Key.IsGamepadKey())
	{
		bPad = false;
		return false;
	}
	if (IsOtherWindow(SlateApp))
	{
		return false;
	}
	bPad = true;
	const bool bVisible = Menu->IsMenuVisible();
	if (Key == EKeys::Gamepad_Special_Right && !InKeyEvent.IsRepeat())
	{
		// With the focus elsewhere, a panel or a text box is in use: it closes first, with B.
		return (IsFocusFree(SlateApp) || (bVisible && IsFocusInMenu(SlateApp))) && Menu->ShowPauseMenu(!bVisible);
	}
	if (Key == EKeys::Gamepad_FaceButton_Right && bVisible && (IsFocusFree(SlateApp) || IsFocusInMenu(SlateApp)))
	{
		if (!InKeyEvent.IsRepeat())
		{
			Menu->ShowPauseMenu(false);
		}
		return true;	// never crouches behind the menu
	}
	return MovesFocus(Key) && TakeFocus(SlateApp);
}

bool FRixePadMenu::HandleAnalogInputEvent(FSlateApplication& SlateApp, const FAnalogInputEvent& InAnalogInputEvent)
{
	if (InAnalogInputEvent.GetKey().IsGamepadKey() && FMath::Abs(InAnalogInputEvent.GetAnalogValue()) > 0.5f)
	{
		bPad = true;
	}
	return false;
}

bool FRixePadMenu::HandleMouseMoveEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent)
{
	if (!MouseEvent.GetCursorDelta().IsNearlyZero())
	{
		bPad = false;
	}
	return false;
}
