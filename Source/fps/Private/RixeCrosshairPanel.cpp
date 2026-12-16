// RIXE crosshair screen, see RixeCrosshairPanel.h.
#include "RixeCrosshairPanel.h"

#include "RixeCrosshair.h"

#include "InputCoreTypes.h"
#include "Styling/CoreStyle.h"
#include "RixePresentation.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "RixeCrosshairPanel"

namespace
{
	/** Paints the saved style with the same function as the in-game overlay. */
	class SRixeCrosshairPreview : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SRixeCrosshairPreview) {}
			SLATE_ARGUMENT(TWeakObjectPtr<URixeCrosshairSubsystem>, Crosshair)
		SLATE_END_ARGS()

		void Construct(const FArguments& InArgs)
		{
			Crosshair = InArgs._Crosshair;
			ForceVolatile(true);
			SetClipping(EWidgetClipping::ClipToBounds);
		}

		virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(480.f, 240.f); }

		virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling,
			FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override
		{
			return Crosshair.IsValid()
				? URixeCrosshairWidget::PaintCrosshair(Crosshair->GetStyle(), 0.f, 1.f, Geometry, Out, Layer)
				: Layer;
		}

	private:
		TWeakObjectPtr<URixeCrosshairSubsystem> Crosshair;
	};

	TSharedRef<STextBlock> RixeXhairText(TAttribute<FText> Text, int32 Size = 14)
	{
		return SNew(STextBlock).Text(Text).ColorAndOpacity(FLinearColor::White).Font(FCoreStyle::GetDefaultFontStyle("Regular", Size));
	}

	TSharedRef<SButton> RixeXhairButton(const FText& Text, TFunction<void()> Action)
	{
		return SNew(SButton).ButtonStyle(&RixePresentation::Button()).HAlign(HAlign_Center).VAlign(VAlign_Center).Text(Text)
			.OnClicked_Lambda([Action = MoveTemp(Action)]() { Action(); return FReply::Handled(); });
	}
}

void SRixeCrosshairPanel::Construct(const FArguments& InArgs)
{
	Crosshair = InArgs._Crosshair;
	if (!Crosshair.IsValid())
	{
		return;
	}
	const TWeakObjectPtr<URixeCrosshairSubsystem> C = Crosshair;
	auto Get = [C]() { return C.IsValid() ? C->GetStyle() : FRixeCrosshairStyle(); };
	auto Edit = [C](TFunctionRef<void(FRixeCrosshairStyle&)> Change)
	{
		if (C.IsValid())
		{
			FRixeCrosshairStyle S = C->GetStyle();
			Change(S);
			C->PreviewStyle(S);
		}
	};
	auto Save = [C]() { if (C.IsValid()) { C->SaveStyle(); } };

	TSharedRef<SVerticalBox> Page = SNew(SVerticalBox);
	auto Line = [&Page](const TSharedRef<SWidget>& Widget) { Page->AddSlot().AutoHeight().Padding(0.f, 3.f)[ Widget ]; };
	auto Buttons = [&Line](const FText& Label, TArray<TSharedRef<SWidget>> Widgets)
	{
		TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[ SNew(SBox).WidthOverride(170.f)[ RixeXhairText(Label) ] ];
		for (const TSharedRef<SWidget>& W : Widgets)
		{
			Row->AddSlot().AutoWidth().Padding(0.f, 0.f, 6.f, 0.f)[ W ];
		}
		Line(Row);
	};

	Line(RixePresentation::Title(LOCTEXT("Title", "Réticule")));
	Line(SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(0.12f, 0.14f, 0.18f, 1.f))
		.HAlign(HAlign_Center)[ SNew(SRixeCrosshairPreview).Crosshair(C) ]);

	auto Check = [&Line, Save](const FText& Label, TFunction<bool()> Read, TFunction<void(bool)> Write)
	{
		TSharedRef<SCheckBox> Box = SNew(SCheckBox)
			.IsChecked_Lambda([Read = MoveTemp(Read)]() { return Read() ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
			.OnCheckStateChanged_Lambda([Write = MoveTemp(Write), Save](ECheckBoxState State) { Write(State == ECheckBoxState::Checked); Save(); })
			[ RixeXhairText(Label) ];
		Line(Box);
		return Box;
	};
	FirstControl = Check(LOCTEXT("Enabled", "Afficher le réticule"), [C]() { return C.IsValid() && C->IsCrosshairEnabled(); },
		[C](bool b) { if (C.IsValid()) { C->SetCrosshairEnabled(b); } });

	Buttons(LOCTEXT("Shape", "Forme"), {
		RixeXhairButton(LOCTEXT("Cross", "Croix"), [Edit, Save]() { Edit([](FRixeCrosshairStyle& S) { S.Shape = ERixeCrosshairShape::Cross; }); Save(); }),
		RixeXhairButton(LOCTEXT("Round", "Rond"), [Edit, Save]() { Edit([](FRixeCrosshairStyle& S) { S.Shape = ERixeCrosshairShape::Round; }); Save(); }) });

	// Ranges match URixeCrosshairSubsystem::Sanitize.
	auto Slide = [&Line, Get, Edit, Save](const FText& Label, float Min, float Max, float FRixeCrosshairStyle::* Member)
	{
		Line(SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()[ SNew(SBox).WidthOverride(170.f)[ RixeXhairText(Label) ] ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(220.f)
				[
					SNew(SSlider).SliderBarColor(RixePresentation::Edge).SliderHandleColor(RixePresentation::Signal)
					.Value_Lambda([Get, Min, Max, Member]() { return (Get().*Member - Min) / (Max - Min); })
					.OnValueChanged_Lambda([Edit, Min, Max, Member](float V)
						{ Edit([&](FRixeCrosshairStyle& S) { S.*Member = Min + V * (Max - Min); }); })
					.OnMouseCaptureEnd_Lambda([Save]() { Save(); })
					.OnControllerCaptureEnd_Lambda([Save]() { Save(); })
				]
			]);
	};
	Slide(LOCTEXT("Size", "Taille"), 0.5f, 3.f, &FRixeCrosshairStyle::Size);
	Slide(LOCTEXT("Thickness", "Épaisseur"), 1.f, 8.f, &FRixeCrosshairStyle::Thickness);
	Slide(LOCTEXT("Gap", "Écartement (croix)"), 0.f, 40.f, &FRixeCrosshairStyle::Gap);
	Slide(LOCTEXT("Arm", "Longueur (croix)"), 2.f, 40.f, &FRixeCrosshairStyle::ArmLength);
	Slide(LOCTEXT("Diameter", "Diamètre (rond)"), 4.f, 80.f, &FRixeCrosshairStyle::CircleDiameter);
	Slide(LOCTEXT("Opacity", "Opacité"), 0.1f, 1.f, &FRixeCrosshairStyle::Opacity);

	// Names are written on the buttons: the choice never relies on colour alone.
	auto Colour = [Edit, Save](const FText& Name, FColor Value)
	{
		return StaticCastSharedRef<SWidget>(RixeXhairButton(Name,
			[Edit, Save, Value]() { Edit([Value](FRixeCrosshairStyle& S) { S.Color = FLinearColor(Value); }); Save(); }));
	};
	Buttons(LOCTEXT("Colour", "Couleur"), {
		Colour(LOCTEXT("Cyan", "Cyan"), FColor(0, 255, 255)), Colour(LOCTEXT("Yellow", "Jaune"), FColor(255, 235, 0)),
		Colour(LOCTEXT("Magenta", "Magenta"), FColor(255, 0, 255)), Colour(LOCTEXT("White", "Blanc"), FColor(255, 255, 255)),
		Colour(LOCTEXT("Green", "Vert"), FColor(0, 255, 60)), Colour(LOCTEXT("Red", "Rouge"), FColor(255, 40, 40)),
		Colour(LOCTEXT("Orange", "Orange"), FColor(255, 140, 0)) });

	Check(LOCTEXT("Dot", "Point central"), [Get]() { return Get().bCenterDot; },
		[Edit](bool b) { Edit([b](FRixeCrosshairStyle& S) { S.bCenterDot = b; }); });
	Check(LOCTEXT("Outline", "Contour"), [Get]() { return Get().bOutline; },
		[Edit](bool b) { Edit([b](FRixeCrosshairStyle& S) { S.bOutline = b; }); });
	Check(LOCTEXT("Halo", "Halo de contraste"), [Get]() { return Get().bHalo; },
		[Edit](bool b) { Edit([b](FRixeCrosshairStyle& S) { S.bHalo = b; }); });
	Check(LOCTEXT("Dynamic", "Réticule dynamique (déplacement et saut)"), [Get]() { return Get().bDynamic; },
		[Edit](bool b) { Edit([b](FRixeCrosshairStyle& S) { S.bDynamic = b; }); });

	auto Preset = [C](const FText& Label, const TCHAR* Name)
	{
		return StaticCastSharedRef<SWidget>(RixeXhairButton(Label, [C, Name]() { if (C.IsValid()) { C->ApplyPreset(Name); } }));
	};
	Buttons(LOCTEXT("Presets", "Préréglages"), { Preset(LOCTEXT("Classic", "Classique"), TEXT("classique")),
		Preset(LOCTEXT("DotPreset", "Point"), TEXT("point")), Preset(LOCTEXT("RoundPreset", "Rond"), TEXT("rond")),
		Preset(LOCTEXT("Precise", "Précis"), TEXT("precis")) });

	for (int32 Slot = 1; Slot <= URixeCrosshairSubsystem::NumProfiles; ++Slot)
	{
		Buttons(FText::Format(LOCTEXT("Profile", "Profil {0}"), Slot), {
			RixeXhairButton(LOCTEXT("SaveProfile", "Enregistrer"), [C, Slot]() { if (C.IsValid()) { C->SaveProfile(Slot); } }),
			RixeXhairButton(LOCTEXT("LoadProfile", "Charger"), [C, Slot]() { if (C.IsValid()) { C->LoadProfile(Slot); } }) });
	}

	Line(RixeXhairText(TAttribute<FText>::CreateLambda([C]()
		{
			return C.IsValid() && C->IsSaveFailed() ? LOCTEXT("NotSaved", "Réglages non enregistrés (écriture impossible).") : FText::GetEmpty();
		})));

	Line(SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth()[ RixeXhairButton(LOCTEXT("Reset", "Réinitialiser"), [C]() { if (C.IsValid()) { C->ResetToDefault(); } }) ]
		+ SHorizontalBox::Slot().AutoWidth().Padding(12.f, 0.f)[ RixeXhairButton(LOCTEXT("Back", "Retour"), [C]() { if (C.IsValid()) { C->ClosePanel(); } }) ]);

	ChildSlot
	[
		SNew(SBorder).BorderImage(RixePresentation::Panel())
		.HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(32.f)
		[
			SNew(SScrollBox) + SScrollBox::Slot()[ Page ]
		]
	];
}

FReply SRixeCrosshairPanel::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == EKeys::Escape || InKeyEvent.GetKey() == EKeys::Gamepad_FaceButton_Right)
	{
		if (Crosshair.IsValid())
		{
			Crosshair->ClosePanel();
		}
		return FReply::Handled();
	}
	// Arrows and D-pad navigate; any other key stops here.
	const FReply Reply = SCompoundWidget::OnKeyDown(MyGeometry, InKeyEvent);
	return Reply.IsEventHandled() ? Reply : FReply::Handled();
}

#undef LOCTEXT_NAMESPACE
