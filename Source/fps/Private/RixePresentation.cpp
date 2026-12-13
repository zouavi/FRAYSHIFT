#include "RixePresentation.h"

#include "Engine/Texture2D.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace RixePresentation
{
	const FButtonStyle& Button()
	{
		static const FButtonStyle Style = FButtonStyle(FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("Button"))
			.SetNormal(FSlateRoundedBoxBrush(FLinearColor(0.025f, 0.052f, 0.085f), 3.f, Edge, 1.f))
			.SetHovered(FSlateRoundedBoxBrush(FLinearColor(0.02f, 0.15f, 0.17f), 3.f, Signal, 1.5f))
			.SetPressed(FSlateRoundedBoxBrush(Ink, 3.f, Signal, 2.f))
			.SetDisabled(FSlateRoundedBoxBrush(FLinearColor(0.03f, 0.04f, 0.055f), 3.f))
			.SetNormalForeground(FLinearColor::White)
			.SetHoveredForeground(FLinearColor::White)
			.SetPressedForeground(Signal);
		return Style;
	}

	const FSlateBrush* Panel()
	{
		static const FSlateRoundedBoxBrush Brush(Ink, 6.f, Edge, 1.f);
		return &Brush;
	}

	TSharedRef<SWidget> Title(const FText& Label)
	{
		FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle("Bold", 22);
		Font.LetterSpacing = 70;
		auto Stripe = [](float Height, FLinearColor Colour)
		{
			return SNew(SBox).WidthOverride(5.f).HeightOverride(Height)
			[
				SNew(SBorder).Padding(0.f).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
				.BorderBackgroundColor(Colour)
			];
		};
		return SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)[Stripe(26.f, Signal)]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(3.f, 0.f, 12.f, 0.f)
			[Stripe(16.f, FLinearColor(0.14f, 0.42f, 0.58f))]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[SNew(STextBlock).Text(Label.ToUpper()).Font(Font).ColorAndOpacity(FLinearColor::White)]
			+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center).Padding(16.f, 0.f)
			[
				SNew(SBox).HeightOverride(1.f)
				[SNew(SBorder).Padding(0.f).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(Edge)]
			];
	}
}

namespace RixePresentation
{
	// A single cached brush for the entire menu. No tick or additional asset downloads.
	static UTexture2D* MenuArt()
	{
		static TWeakObjectPtr<UTexture2D> Cache;
		if (Cache.IsValid())
		{
			return Cache.Get();
		}
		constexpr int32 W = 768, H = 480;
		TArray<FColor> Pixels;
		Pixels.Reserve(W * H);
		for (int32 Y = 0; Y < H; ++Y)
		{
			for (int32 X = 0; X < W; ++X)
			{
				const float U = float(X) / W;
				const float V = float(Y) / H;
				const float D = U + V * 0.32f;
				const float Falloff = U * U * (1.f - V * 0.65f);
				float Light = 0.24f + Falloff;
				if ((D > 0.91f && D < 0.98f) || (D > 1.f && D < 1.07f))
				{
					Light += 0.68f * Falloff;
				}
				if (D > 1.09f && (X + Y / 2) % 8 == 0)
				{
					Light += 0.28f;
				}
				if (X % 24 == 0 && Y % 24 == 0)
				{
					Light += 0.42f;
				}
				FColor Colour(6 + 8 * Light, 12 + 30 * Light, 22 + 37 * Light);
				if (Y < 3)
				{
					Colour = X < W / 5 ? FColor(72, 245, 213) : FColor(29, 86, 102);
				}
				Pixels.Add(Colour);
			}
		}
		UTexture2D* Art = UTexture2D::CreateTransient(W, H, PF_B8G8R8A8, NAME_None,
			TConstArrayView64<uint8>(reinterpret_cast<const uint8*>(Pixels.GetData()), Pixels.Num() * sizeof(FColor)));
		if (Art)
		{
			Art->UpdateResource();
			Cache = Art;
		}
		return Art;
	}

	void Apply(UUserWidget& Screen)
	{
		const FString ClassName = Screen.GetClass()->GetName();
		const bool bMenu = ClassName == TEXT("WBP_RixeMenu_C");
		if (!Screen.WidgetTree)
		{
			return;
		}
		if (ClassName == TEXT("UI_ShooterBulletCounter_C"))
		{
			if (auto* Health = Cast<UProgressBar>(Screen.WidgetTree->FindWidget(TEXT("LifeBar"))))
			{
				FProgressBarStyle Style = Health->GetWidgetStyle();
				Style.SetBackgroundImage(FSlateRoundedBoxBrush(Ink, 2.f, Edge, 1.f));
				Style.SetFillImage(FSlateRoundedBoxBrush(FLinearColor::White, 2.f));
				Health->SetWidgetStyle(Style);
				Health->SetFillColorAndOpacity(Signal);
			}
			return;
		}
		if (!bMenu && ClassName != TEXT("WBP_RixeHUD_C"))
		{
			return;
		}
		Screen.WidgetTree->ForEachWidget([bMenu](UWidget* Widget)
		{
			const FString Name = Widget->GetName();
			if (auto* Border = Cast<UBorder>(Widget))
			{
				if (Name == TEXT("Card"))
				{
					if (UTexture2D* Art = MenuArt())
					{
						FSlateBrush Brush;
						Brush.SetResourceObject(Art);
						Brush.DrawAs = ESlateBrushDrawType::Image;
						Border->SetBrush(Brush);
						Border->SetBrushColor(FLinearColor::White);
					}
				}
				else if (Name == TEXT("ScoreBox"))
				{
					Border->SetBrush(FSlateRoundedBoxBrush(Ink, 3.f, Edge, 1.f));
					Border->SetBrushColor(FLinearColor::White);
				}
			}
			else if (auto* Control = Cast<UButton>(Widget))
			{
				// Blueprint owns the selection tint. Keep it and the original hit areas.
				FButtonStyle Style = Control->GetStyle();
				const bool bTab = Name.StartsWith(TEXT("Tab"));
				const bool bPrimary = Name == TEXT("BtnResume") || Name == TEXT("BtnHost");
				const FLinearColor Fill = bTab ? FLinearColor(0.018f, 0.032f, 0.046f) :
					bPrimary ? FLinearColor(0.012f, 0.17f, 0.165f) : FLinearColor(0.025f, 0.052f, 0.085f);
				const FLinearColor Rim = Name == TEXT("BtnQuit") ? FLinearColor(0.75f, 0.13f, 0.08f) :
					bPrimary ? Signal : Edge;
				Style.SetNormal(FSlateRoundedBoxBrush(Fill, 3.f, Rim, 1.f));
				Style.SetHovered(FSlateRoundedBoxBrush(Fill * 1.3f, 3.f, Signal, 2.f));
				Style.SetPressed(FSlateRoundedBoxBrush(Ink, 3.f, Signal, 2.f));
				Control->SetStyle(Style);
			}
			else if (auto* Text = Cast<UTextBlock>(Widget))
			{
				if (Name == TEXT("Title") || Name.StartsWith(TEXT("Hdr")))
				{
					FSlateFontInfo Font = Text->GetFont();
					Font.LetterSpacing = Name == TEXT("Title") ? 100 : 130;
					Text->SetFont(Font);
					Text->SetColorAndOpacity(Signal);
					if (Name == TEXT("Title"))
					{
						Text->SetText(FText::FromString(TEXT("FRAYSHIFT")));
					}
				}
				else if (!bMenu)
				{
					Text->SetShadowOffset(FVector2D(0.f, 1.f));
					Text->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.8f));
				}
			}
		});
	}
}
