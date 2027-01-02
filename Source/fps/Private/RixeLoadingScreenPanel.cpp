// RIXE loading-screen widgets, see RixeLoadingScreenPanel.h.
#include "RixeLoadingScreenPanel.h"

#include "RixeLoadingImage.h"

#include "Engine/Texture2D.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Internationalization/PolyglotTextData.h"
#include "Misc/PackageName.h"
#if !UE_BUILD_SHIPPING
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#endif
#include "InputCoreTypes.h"
#include "HAL/PlatformTime.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateTypes.h"
#include "RixePresentation.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SScaleBox.h"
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
		SLATE_BEGIN_ARGS(SRixeLoadingImage) : _DiagnosticMap(-1) {}
			SLATE_ATTRIBUTE(UTexture2D*, Texture)
			SLATE_ATTRIBUTE(FRixeLoadingFraming, Framing)
			SLATE_ARGUMENT(int32, DiagnosticMap)
		SLATE_END_ARGS()

		void Construct(const FArguments& InArgs)
		{
			Texture = InArgs._Texture;
			Framing = InArgs._Framing;
#if !UE_BUILD_SHIPPING
			DiagnosticMap = InArgs._DiagnosticMap;
			bDiagnostics = FParse::Param(FCommandLine::Get(), TEXT("RixeLoadingDiagnostics"));
#endif
			ForceVolatile(Texture.IsBound() || Framing.IsBound());
		}

		virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(480.f, 270.f); }

		virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling,
			FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override
		{
			const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
			FSlateDrawElement::MakeBox(Out, Layer, Geometry.ToPaintGeometry(), White, ESlateDrawEffect::None,
				FLinearColor(0.012f, 0.016f, 0.028f, 1.f));
			UTexture2D* Image = Texture.Get(nullptr);
#if !UE_BUILD_SHIPPING
			if (bDiagnostics && !bPaintLogged && Geometry.GetLocalSize().X > 0 && Geometry.GetLocalSize().Y > 0)
			{
				bPaintLogged = true;
				UE_LOG(LogTemp, Display, TEXT("RixeLoadingPaint map=%d image=%dx%d viewport=%dx%d"), DiagnosticMap,
					Image ? Image->GetSizeX() : 0, Image ? Image->GetSizeY() : 0,
					FMath::RoundToInt(Geometry.GetLocalSize().X), FMath::RoundToInt(Geometry.GetLocalSize().Y));
			}
#endif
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
#if !UE_BUILD_SHIPPING
		int32 DiagnosticMap = -1;
		bool bDiagnostics = false;
		mutable bool bPaintLogged = false;
#endif
	};

	TSharedRef<STextBlock> RixeLoadingText(const TAttribute<FText>& Text, int32 Size = 14)
	{
		return SNew(STextBlock).Text(Text).ColorAndOpacity(FLinearColor::White).Font(FCoreStyle::GetDefaultFontStyle("Regular", Size));
	}
}

ERixeLoadingMap RixeLoadingMapFor(const FString& Destination)
{
	FString Map=Destination;
	int32 Options;
	if (Map.FindChar(TEXT('?'),Options)) Map.LeftInline(Options);
	const FString Short=FPackageName::GetShortName(Map);
	if (Short==TEXT("Lvl_ArenaShooter") && (Map==Short || Map==TEXT("/Game/Variant_Shooter/Lvl_ArenaShooter"))) return ERixeLoadingMap::Arena;
	if (Short==TEXT("Lvl_RixeDepot") && (Map==Short || Map==TEXT("/Game/Rixe/Maps/Lvl_RixeDepot"))) return ERixeLoadingMap::Depot;
	if (Short==TEXT("Lvl_RixeEstuaire") && (Map==Short || Map==TEXT("/Game/Rixe/Maps/Lvl_RixeEstuaire"))) return ERixeLoadingMap::Estuaire;
	if (Short==TEXT("Lvl_RixeRange") && (Map==Short || Map==TEXT("/Game/Rixe/Maps/Lvl_RixeRange"))) return ERixeLoadingMap::Range;
	return ERixeLoadingMap::Unknown;
}

ERixeLoadingMap RixeLoadingMapForTravel(const FString& Destination, bool bSeamless, bool bReturningToLobby)
{
	if (bReturningToLobby) return ERixeLoadingMap::Unknown;
	const ERixeLoadingMap Map=RixeLoadingMapFor(Destination);
	// UE5.8 passes only URL.Map to both delegates. Arena/Depot are also lobby
	// packages, so an ordinary LoadMap cannot establish that a match is starting.
	if (!bSeamless && (Map==ERixeLoadingMap::Arena || Map==ERixeLoadingMap::Depot)) return ERixeLoadingMap::Unknown;
	return Map;
}

namespace
{
	FText LoadingMode(const FString& Destination, ERixeLoadingMap Map)
	{
		// PreLoadMap supplies only a package. A mode is not inferred from a map
		// or current world; show it only when the explicit travel option exists.
		TArray<FString> Parts;
		Destination.ParseIntoArray(Parts,TEXT("?"),false);
		if (Parts.Num()<2) return FText::GetEmpty();
		bool bGunGame=false, bDomination=false;
		for (int32 I=1;I<Parts.Num();++I)
		{
			if (Parts[I]==TEXT("RixeHome") || Parts[I]==TEXT("RixeLobbyReturn")) return FText::GetEmpty();
			bGunGame|=Parts[I]==TEXT("GunGame") || Parts[I]==TEXT("GunGame=1");
			bDomination|=Parts[I]==TEXT("Domination");
		}
		auto Text=[](const TCHAR* Key,const TCHAR* En,const TCHAR* Fr,const TCHAR* Zh,const TCHAR* Ja)
		{
			FPolyglotTextData Data(ELocalizedTextSourceCategory::Engine,TEXT("RixeLoadingModes"),Key,En,TEXT("en"));
			Data.AddLocalizedString(TEXT("fr"),Fr);
			Data.AddLocalizedString(TEXT("zh-Hans"),Zh);
			Data.AddLocalizedString(TEXT("zh-CN"),Zh);
			Data.AddLocalizedString(TEXT("ja"),Ja);
			return Data.GetText();
		};
		if (bGunGame && (Map==ERixeLoadingMap::Arena || Map==ERixeLoadingMap::Depot))
			return Text(TEXT("GunGame"),TEXT("GUN GAME"),TEXT("JEU D'ARMES"),TEXT("枪械游戏"),TEXT("ガンゲーム"));
		if (bDomination && Map==ERixeLoadingMap::Arena)
			return Text(TEXT("Domination"),TEXT("DOMINATION"),TEXT("DOMINATION"),TEXT("据点争夺"),TEXT("ドミネーション"));
		return FText::GetEmpty();
	}

	// Two static gradients, no background blur, material or extra texture.
	// Keep the map photo visible and ensure text contrast even on white photos.
	class SRixeLoadingChrome : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SRixeLoadingChrome) {}
		SLATE_END_ARGS()
		void Construct(const FArguments&) {}
		virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D::ZeroVector; }
		virtual int32 OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&,
			FSlateWindowElementList& Out,int32 Layer,const FWidgetStyle&,bool) const override
		{
			const FVector2f Size=G.GetLocalSize();
			const FLinearColor Ink(.008f,.009f,.018f,.86f);
			const FLinearColor Clear(.008f,.009f,.018f,0.f);
			FSlateDrawElement::MakeGradient(Out,Layer,G.ToPaintGeometry(),{
				{FVector2f::ZeroVector,Ink},{Size*.32f,FLinearColor(.008f,.009f,.018f,.67f)},
				{Size*.66f,Clear},{Size,Clear}},Orient_Horizontal);
			FSlateDrawElement::MakeGradient(Out,Layer+1,G.ToPaintGeometry(),{
				{FVector2f::ZeroVector,Clear},{Size*.76f,Clear},
				{Size,FLinearColor(.008f,.009f,.018f,.90f)}},Orient_Vertical);
			return Layer+1;
		}
	};

	// Explicitly indeterminate, fixed-width travelling segment, never a fake
	// fill percentage. Reduced-motion mode displays a quiet static rail.
	class SRixeLoadingRail : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SRixeLoadingRail) : _ReducedMotion(false) {}
			SLATE_ARGUMENT(bool,ReducedMotion)
		SLATE_END_ARGS()
		void Construct(const FArguments& Args)
		{
			bReducedMotion=Args._ReducedMotion;
			ForceVolatile(!bReducedMotion);
		}
		virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(180,8); }
		virtual int32 OnPaint(const FPaintArgs&,const FGeometry& G,const FSlateRect&,
			FSlateWindowElementList& Out,int32 Layer,const FWidgetStyle&,bool) const override
		{
			// MakeBox does not multiply the brush tint automatically (SBorder
			// passes it explicitly). The old rounded brush calls therefore drew
			// white in the real loading renderer. Use the same plain WhiteBrush
			// and explicit vertex tint already proven by the orange title stripe.
			const FSlateBrush* White=FCoreStyle::Get().GetBrush("WhiteBrush");
			const FVector2f Size=G.GetLocalSize();
			if (Size.X<=4.f || Size.Y<=4.f) return Layer;
			auto Rect=[&](int32 Z,const FVector2f& Extent,const FVector2f& Offset,const FLinearColor& Tint)
			{
				FSlateDrawElement::MakeBox(Out,Z,G.ToPaintGeometry(Extent,FSlateLayoutTransform(Offset)),
					White,ESlateDrawEffect::None,Tint);
			};
			// A fine neutral rim, dark interior and orange segment; never depend
			// on a rounded-box shader during MoviePlayer's separate Slate pass.
			Rect(Layer,Size,FVector2f::ZeroVector,FLinearColor(.29f,.30f,.37f,.90f));
			Rect(Layer+1,Size-FVector2f(2.f,2.f),FVector2f(1.f,1.f),FLinearColor(.012f,.014f,.023f,.96f));
			if (!bReducedMotion && Size.X>6.f && Size.Y>4.f)
			{
				const float Width=(Size.X-4.f)*.20f;
				const double Phase=FMath::Fmod(FPlatformTime::Seconds(),2.4)/2.4;
				const float Ping=1.f-FMath::Abs(float(Phase*2.-1.));
				const float X=2.f+(Size.X-4.f-Width)*Ping;
				Rect(Layer+2,FVector2f(Width,Size.Y-4.f),FVector2f(X,2.f),FLinearColor(1.f,.27f,.055f,1.f));
			}
			return Layer+2;
		}
	private:
		bool bReducedMotion=false;
	};
}

TSharedRef<SWidget> RixeMakeLoadingView(TAttribute<UTexture2D*> Texture, TAttribute<FRixeLoadingFraming> Framing,
	const FString& Destination, bool bUltra, bool bReducedMotion)
{
	const FText Brand=LOCTEXT("Brand","FRAYSHIFT");
	const auto Map=RixeLoadingMapFor(Destination);
	FText Heading;
	switch (Map)
	{
	case ERixeLoadingMap::Arena: Heading=LOCTEXT("Arena","ARÈNE"); break;
	case ERixeLoadingMap::Depot: Heading=LOCTEXT("Depot","DÉPÔT"); break;
	case ERixeLoadingMap::Estuaire: Heading=INVTEXT("ESTUAIRE"); break;
	case ERixeLoadingMap::Range: Heading=LOCTEXT("Range","STAND DE TIR"); break;
	default: break;
	}
	const FText Mode=LoadingMode(Destination,Map);
	const FLinearColor Signal(1.f,.27f,.055f);
	const FSlateBrush* White=FCoreStyle::Get().GetBrush("WhiteBrush");
	FPolyglotTextData Generic(ELocalizedTextSourceCategory::Engine,TEXT("RixeLoadingModes"),TEXT("GenericLoading"),TEXT("Loading"),TEXT("en"));
	Generic.AddLocalizedString(TEXT("fr"),TEXT("Chargement"));
	Generic.AddLocalizedString(TEXT("zh-Hans"),TEXT("加载中"));
	Generic.AddLocalizedString(TEXT("zh-CN"),TEXT("加载中"));
	Generic.AddLocalizedString(TEXT("ja"),TEXT("読み込み中"));
	const FText Loading=Map==ERixeLoadingMap::Unknown ? Generic.GetText() : LOCTEXT("Loading","Chargement de la partie");
	auto Font=[](int32 Size,int32 Spacing)
	{
		auto F=FCoreStyle::GetDefaultFontStyle("Bold",Size);
		F.LetterSpacing=Spacing;
		return F;
	};
	auto Text=[&](const FText& Label,int32 Size,int32 Spacing)
	{
		return SNew(STextBlock).Text(Label).ColorAndOpacity(FLinearColor(.97f,.96f,.95f))
			.Font(Font(Size,Spacing)).ShadowOffset(FVector2D(1,2)).ShadowColorAndOpacity(FLinearColor::Black);
	};
	TSharedRef<SWidget> Header=SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left)
		[Text(Brand,bUltra ? 37 : 34,110)]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(0,12,0,0)
		[SNew(SBox).WidthOverride(bUltra ? 160.f : 106.f).HeightOverride(2.f)
			[SNew(SBorder).BorderImage(White).BorderBackgroundColor(Signal).Padding(0)]]
		+ SVerticalBox::Slot().AutoHeight().Padding(0,30,0,0)
		[
			SNew(SHorizontalBox).Visibility(Heading.IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Fill).Padding(0,8,15,8)
			[SNew(SBox).WidthOverride(5.f)[SNew(SBorder).BorderImage(White).BorderBackgroundColor(Signal).Padding(0)]]
			+ SHorizontalBox::Slot().FillWidth(1)
			[SNew(SScaleBox).Stretch(EStretch::ScaleToFit).StretchDirection(EStretchDirection::DownOnly).HAlign(HAlign_Left)
				[Text(Heading,bUltra ? 82 : 68,40)]]
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(20,5,0,0)
		[SNew(SHorizontalBox).Visibility(Mode.IsEmpty() ? EVisibility::Collapsed : EVisibility::HitTestInvisible)
			+ SHorizontalBox::Slot().AutoWidth()[Text(Mode,21,220)]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(15,0,0,0)
			[SNew(SBox).WidthOverride(135.f).HeightOverride(1.f)
				[SNew(SBorder).BorderImage(White).BorderBackgroundColor(FLinearColor(.64f,.60f,.59f,.66f)).Padding(0)]]];
	return SNew(SOverlay)
		+ SOverlay::Slot()[SNew(SRixeLoadingImage).Texture(Texture).Framing(Framing).DiagnosticMap(static_cast<int32>(Map))]
		+ SOverlay::Slot()[SNew(SRixeLoadingChrome).Visibility(EVisibility::HitTestInvisible)]
		+ SOverlay::Slot()
		[
			SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
			[
				SNew(SBox).WidthOverride(1280.f).HeightOverride(720.f)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Left).Padding(50,38,0,0)
					[SNew(SBox).WidthOverride(925.f)[Header]]
					+ SVerticalBox::Slot().FillHeight(1.f)[SNew(SBox)]
					+ SVerticalBox::Slot().AutoHeight().Padding(48,0,48,32)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(0,0,20,0)
						[SNew(SBox).HeightOverride(8.f)[SNew(SRixeLoadingRail).ReducedMotion(bReducedMotion)]]
						+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
						[Text(Loading,18,70)]
					]
				]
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

	Line(RixePresentation::Title(LOCTEXT("Title", "Écran de chargement")));
	Line(SNew(SBox).WidthOverride(640.f).HeightOverride(360.f)
	[
		RixeMakeLoadingView(
			TAttribute<UTexture2D*>::CreateLambda([S]() { return S.IsValid() ? S->GetPreviewTexture() : nullptr; }),
			TAttribute<FRixeLoadingFraming>::CreateLambda([S]() { return S.IsValid() ? S->GetPreviewFraming() : FRixeLoadingFraming(); }),
			FString(), S->IsUltraLoading(), S->IsLoadingMotionReduced())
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
		[ Button(LOCTEXT("Default", "Fond par défaut"), [](URixeLoadingScreenSubsystem& Sub) { Sub.RemoveImage(); }) ]);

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
					.IsEnabled_Lambda([S]() { return S.IsValid() && S->GetShownTexture() != nullptr; })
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
	Line(RixeLoadingText(LOCTEXT("Privacy", "L'image reste sur ce PC : elle n'est jamais envoyée ni incluse dans les sauvegardes exportées.")));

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
