// RIXE loading-screen widgets, see RixeLoadingScreenPanel.h.
#include "RixeLoadingScreenPanel.h"

#include "RixeLoadingImage.h"

#include "Engine/Texture2D.h"
#include "InputCoreTypes.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateBrush.h"
#include "Widgets/Images/SThrobber.h"
#include "RixePresentation.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "RixeLoadingPanel"

namespace
{
	/** "Cover" framing: fills the area, keeps the proportions, then the veil on top. */
	class SRixeLoadingImage : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SRixeLoadingImage) {}
			SLATE_ATTRIBUTE(UTexture2D*, Texture)
			SLATE_ATTRIBUTE(FRixeLoadingFraming, Framing)
		SLATE_END_ARGS()

		void Construct(const FArguments& InArgs)
		{
			Texture = InArgs._Texture;
			Framing = InArgs._Framing;
			ForceVolatile(true);
		}

		virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(480.f, 270.f); }

		virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling,
			FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override
		{
			const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
			FSlateDrawElement::MakeBox(Out, Layer, Geometry.ToPaintGeometry(), White, ESlateDrawEffect::None,
				FLinearColor(0.012f, 0.016f, 0.028f, 1.f));
			UTexture2D* Image = Texture.Get(nullptr);
			if (!Image)
			{
				return Layer;
			}
			const FRixeLoadingFraming Value = Framing.Get(FRixeLoadingFraming());
			Brush.SetResourceObject(Image);
			Brush.ImageSize = FVector2D(Image->GetSizeX(), Image->GetSizeY());
			Brush.SetUVRegion(RixeLoadingImage::CoverUV(FVector2f(Brush.ImageSize), FVector2f(Geometry.GetLocalSize()),
				Value.Zoom, Value.Pan));
			FSlateDrawElement::MakeBox(Out, Layer + 1, Geometry.ToPaintGeometry(), &Brush);
			FSlateDrawElement::MakeBox(Out, Layer + 2, Geometry.ToPaintGeometry(), White, ESlateDrawEffect::None,
				FLinearColor(0.f, 0.f, 0.f, Value.Veil));
			return Layer + 2;
		}

	private:
		TAttribute<UTexture2D*> Texture;
		TAttribute<FRixeLoadingFraming> Framing;
		mutable FSlateBrush Brush;
	};

	TSharedRef<STextBlock> RixeLoadingText(const TAttribute<FText>& Text, int32 Size = 14)
	{
		return SNew(STextBlock).Text(Text).ColorAndOpacity(FLinearColor::White).Font(FCoreStyle::GetDefaultFontStyle("Regular", Size));
	}
}

TSharedRef<SWidget> RixeMakeLoadingView(TAttribute<UTexture2D*> Texture, TAttribute<FRixeLoadingFraming> Framing,
	const FString& Destination)
{
	// Only show known destinations. A travel URL can contain private session options.
	FString Map = Destination;
	int32 Options;
	if (Map.FindChar('?', Options))
	{
		Map.LeftInline(Options);
	}
	FText Heading = LOCTEXT("Brand", "FRAYSHIFT");
	if (Map.EndsWith(TEXT("Lvl_RixeDepot")))
	{
		Heading = LOCTEXT("Depot", "D…P‘T");
	}
	else if (Map.EndsWith(TEXT("Lvl_ArenaShooter")))
	{
		Heading = LOCTEXT("Arena", "AR»NE");
	}
	else if (Map.EndsWith(TEXT("Lvl_RixeRange")))
	{
		Heading = LOCTEXT("Range", "STAND DE TIR");
	}

	return SNew(SOverlay)
		+ SOverlay::Slot()[ SNew(SRixeLoadingImage).Texture(Texture).Framing(Framing) ]
		+ SOverlay::Slot().VAlign(VAlign_Bottom)
		[
			SNew(SBorder).BorderImage(RixePresentation::Panel()).Padding(FMargin(32, 18))
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().VAlign(VAlign_Center)
				[ RixePresentation::Title(Heading) ]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[ RixeLoadingText(LOCTEXT("Loading", "Chargement de la partie"), 14) ]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(15, 0, 0, 0)
				[ SNew(SThrobber).NumPieces(3) ]
			]
		];
}

void SRixeLoadingPanel::Construct(const FArguments& InArgs)
{
	Screen = InArgs._Screen;
	if (!Screen.IsValid())
	{
		return;
	}
	const TWeakObjectPtr<URixeLoadingScreenSubsystem> S = Screen;

	auto Button = [S](const FText& Text, TFunction<void(URixeLoadingScreenSubsystem&)> Action)
	{
		return SNew(SButton).ButtonStyle(&RixePresentation::Button()).HAlign(HAlign_Center).VAlign(VAlign_Center).Text(Text)
			.OnClicked_Lambda([S, Action = MoveTemp(Action)]() { if (S.IsValid()) { Action(*S); } return FReply::Handled(); });
	};
	TSharedRef<SVerticalBox> Page = SNew(SVerticalBox);
	auto Line = [&Page](const TSharedRef<SWidget>& Widget) { Page->AddSlot().AutoHeight().Padding(0.f, 4.f)[ Widget ]; };

	const TSharedRef<SButton> Choose = Button(LOCTEXT("Choose", "Choisir une image"),
		[](URixeLoadingScreenSubsystem& Sub) { Sub.ChooseFile(); });
	FirstControl = Choose;

	Line(RixePresentation::Title(LOCTEXT("Title", "√âcran de chargement")));
	Line(SNew(SBox).WidthOverride(640.f).HeightOverride(360.f)
	[
		RixeMakeLoadingView(
			TAttribute<UTexture2D*>::CreateLambda([S]() { return S.IsValid() ? S->GetShownTexture() : nullptr; }),
			TAttribute<FRixeLoadingFraming>::CreateLambda([S]() { return S.IsValid() ? S->GetFraming() : FRixeLoadingFraming(); }))
	]);
	Line(RixeLoadingText(TAttribute<FText>::CreateLambda([S]() { return S.IsValid() ? S->GetStatus() : FText::GetEmpty(); })));

	const TSharedRef<SButton> Confirm = Button(LOCTEXT("Confirm", "Valider"), [](URixeLoadingScreenSubsystem& Sub) { Sub.Confirm(); });
	const TSharedRef<SButton> Cancel = Button(LOCTEXT("Cancel", "Annuler"), [](URixeLoadingScreenSubsystem& Sub) { Sub.Cancel(); });
	const TAttribute<bool> Pending = TAttribute<bool>::CreateLambda([S]() { return S.IsValid() && S->HasCandidate(); });
	Confirm->SetEnabled(Pending);
	Cancel->SetEnabled(Pending);
	Line(SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth()[ Choose ]
		+ SHorizontalBox::Slot().AutoWidth().Padding(8.f, 0.f)[ Confirm ]
		+ SHorizontalBox::Slot().AutoWidth()[ Cancel ]
		+ SHorizontalBox::Slot().AutoWidth().Padding(8.f, 0.f)
		[ Button(LOCTEXT("Default", "Fond par d√©faut"), [](URixeLoadingScreenSubsystem& Sub) { Sub.RemoveImage(); }) ]);

	// One slider per framing value; the value is written when the slider is released.
	auto Slide = [&Line, S](const FText& Label, float Min, float Max, TFunction<float&(FRixeLoadingFraming&)> Field)
	{
		auto Save = [S]() { if (S.IsValid()) { S->SaveFraming(); } };
		Line(SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth()[ SNew(SBox).WidthOverride(190.f)[ RixeLoadingText(Label) ] ]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(260.f)
				[
					SNew(SSlider).SliderBarColor(RixePresentation::Edge).SliderHandleColor(RixePresentation::Signal)
					.Value_Lambda([S, Min, Max, Field]()
					{
						FRixeLoadingFraming F = S.IsValid() ? S->GetFraming() : FRixeLoadingFraming();
						return (Field(F) - Min) / (Max - Min);
					})
					.OnValueChanged_Lambda([S, Min, Max, Field](float V)
					{
						if (S.IsValid())
						{
							FRixeLoadingFraming F = S->GetFraming();
							Field(F) = Min + V * (Max - Min);
							S->SetFraming(F);
						}
					})
					.OnMouseCaptureEnd_Lambda(Save)
					.OnControllerCaptureEnd_Lambda(Save)
				]
			]);
	};
	Slide(LOCTEXT("Veil", "Assombrissement"), 0.f, 0.9f, [](FRixeLoadingFraming& F) -> float& { return F.Veil; });
	Slide(LOCTEXT("Zoom", "Zoom"), 1.f, RixeLoadingImage::MaxZoom, [](FRixeLoadingFraming& F) -> float& { return F.Zoom; });
	Slide(LOCTEXT("PanX", "Position horizontale"), -1.f, 1.f, [](FRixeLoadingFraming& F) -> float& { return F.Pan.X; });
	Slide(LOCTEXT("PanY", "Position verticale"), -1.f, 1.f, [](FRixeLoadingFraming& F) -> float& { return F.Pan.Y; });

	Line(SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth()
		[ Button(LOCTEXT("Recentre", "Recentrer"), [](URixeLoadingScreenSubsystem& Sub)
			{
				FRixeLoadingFraming F = Sub.GetFraming();
				F.Zoom = 1.f;
				F.Pan = FVector2f::ZeroVector;
				Sub.SetFraming(F);
				Sub.SaveFraming();
			}) ]
		+ SHorizontalBox::Slot().AutoWidth().Padding(8.f, 0.f)
		[ Button(LOCTEXT("Back", "Retour"), [](URixeLoadingScreenSubsystem& Sub) { Sub.ClosePanel(); }) ]);
	Line(RixeLoadingText(LOCTEXT("Privacy", "L'image reste sur ce PC : elle n'est jamais envoy√©e ni incluse dans les sauvegardes export√©es.")));

	ChildSlot
	[
		SNew(SBorder).BorderImage(RixePresentation::Panel())
		.HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(32.f)
		[
			SNew(SScrollBox) + SScrollBox::Slot()[ Page ]
		]
	];
}

FReply SRixeLoadingPanel::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == EKeys::Escape || InKeyEvent.GetKey() == EKeys::Gamepad_FaceButton_Right)
	{
		if (Screen.IsValid())
		{
			Screen->ClosePanel();
		}
		return FReply::Handled();
	}
	// Arrows and D-pad navigate; any other key stops here.
	const FReply Reply = SCompoundWidget::OnKeyDown(MyGeometry, InKeyEvent);
	return Reply.IsEventHandled() ? Reply : FReply::Handled();
}

#undef LOCTEXT_NAMESPACE
