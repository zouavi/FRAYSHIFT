#include "RixePadMenu.h"
#include "RixeMenuButtons.h"
#include "RixePresentation.h"

#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "Input/Events.h"
#include "InputCoreTypes.h"
#include "Layout/Children.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Types/NavigationMetaData.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SViewport.h"
#include "Widgets/SWindow.h"

/** The frame around the widget in use: the thin blue line of Slate cannot be seen on our buttons. */
class SRixePadFrame : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SRixePadFrame) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs)
	{
		SetVisibility(EVisibility::HitTestInvisible);
		ForceVolatile(true);
	}

	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override
	{
		if (const TSharedPtr<SWidget> Widget = Target.Pin())
		{
			const FGeometry& Around = Widget->GetPaintSpaceGeometry();
			constexpr float Out = 4.f;
			const FVector2f Min = FVector2f(AllottedGeometry.AbsoluteToLocal(Around.GetAbsolutePositionAtCoordinates(FVector2f(0.f, 0.f)))) - Out;
			const FVector2f Max = FVector2f(AllottedGeometry.AbsoluteToLocal(Around.GetAbsolutePositionAtCoordinates(FVector2f(1.f, 1.f)))) + Out;
			const TArray<FVector2f> Points = { Min, FVector2f(Max.X, Min.Y), Max, FVector2f(Min.X, Max.Y), Min };
			// Dark under white: seen on the dark panels, on the bright buttons and over the scenery.
			FSlateDrawElement::MakeLines(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(), Points, ESlateDrawEffect::None,
				RixePresentation::Ink, true, 6.f);
			FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 1, AllottedGeometry.ToPaintGeometry(), Points, ESlateDrawEffect::None,
				FLinearColor::White, true, 3.f);
		}
		return LayerId + 1;
	}

	TWeakPtr<SWidget> Target;
};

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

TSharedPtr<SWidget> FRixePadMenu::PanelOf(TSharedPtr<SWidget> Widget)
{
	while (Widget && !(Widget->SupportsKeyboardFocus() && Widget->GetType().ToString().StartsWith(TEXT("SRixe"))))
	{
		Widget = Widget->GetParentWidget();
	}
	return Widget;
}

void FRixePadMenu::KeepFocusIn(SWidget& Panel)
{
	if (!Panel.GetMetaData<FNavigationMetaData>())
	{
		const TSharedRef<FNavigationMetaData> Inside = MakeShared<FNavigationMetaData>();
		for (const EUINavigation Way : { EUINavigation::Left, EUINavigation::Right, EUINavigation::Up, EUINavigation::Down })
		{
			Inside->SetNavigationStop(Way);
		}
		Panel.AddMetadata(Inside);
	}
}

bool FRixePadMenu::EnterPanel(FSlateApplication& SlateApp)
{
	const TSharedPtr<SWidget> Focus = SlateApp.GetUserFocusedWidget(0);
	const TSharedPtr<SWidget> Panel = PanelOf(Focus);
	if (!Panel)
	{
		return false;
	}
	KeepFocusIn(*Panel);
	const TSharedPtr<SWidget> First = Focus == Panel ? FirstButton(Panel.ToSharedRef()) : nullptr;
	return First && SlateApp.SetUserFocus(0, First, EFocusCause::Navigation);
}

void FRixePadMenu::ShowFrame(const FSlateApplication& SlateApp)
{
	const TSharedPtr<SWidget> Focus = SlateApp.GetUserFocusedWidget(0);
	const bool bShown = bPad && !IsFocusFree(SlateApp) && Focus != PanelOf(Focus) && Focus->GetType() != TEXT("SObjectWidget");
	if (Frame)
	{
		Frame->Target = bShown ? Focus : nullptr;
	}
	if (!bShown || (Frame && Frame->IsParentValid()))
	{
		return;
	}
	// A new map empties the screen: the frame then comes back with the next menu, above every panel.
	RemoveFrame();
	SAssignNew(Frame, SRixePadFrame);
	Frame->Target = Focus;
	Menu->GetGameInstance()->GetGameViewportClient()->AddViewportWidgetContent(Frame.ToSharedRef(), 1000);
}

void FRixePadMenu::RemoveFrame()
{
	const UGameInstance* Game = Menu.IsValid() ? Menu->GetGameInstance() : nullptr;
	UGameViewportClient* Viewport = Game ? Game->GetGameViewportClient() : nullptr;
	if (Frame && Viewport)
	{
		Viewport->RemoveViewportWidgetContent(Frame.ToSharedRef());
	}
	Frame.Reset();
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
	if (bPad)
	{
		EnterPanel(SlateApp);
	}
	ShowFrame(SlateApp);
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
	return MovesFocus(Key) && (EnterPanel(SlateApp) || TakeFocus(SlateApp));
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
