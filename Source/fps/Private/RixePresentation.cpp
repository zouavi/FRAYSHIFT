#include "RixePresentation.h"
#include "RixeGraphicsPresets.h"
#include "RixeMatchClock.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

#include "Engine/Texture2D.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "UObject/UnrealType.h"
#include "UObject/UObjectIterator.h"
#include "GameFramework/Pawn.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/PanelWidget.h"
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

	const FButtonStyle& PrimaryButton()
	{
		static const FButtonStyle Style = FButtonStyle(Button())
			.SetNormal(FSlateRoundedBoxBrush(FLinearColor(0.008f, 0.18f, 0.17f), 3.f, Signal, 2.f))
			.SetHovered(FSlateRoundedBoxBrush(FLinearColor(0.012f, 0.26f, 0.24f), 3.f, FLinearColor::White, 2.f));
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
	UTexture2D* MenuArt()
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
				// Layered skyline with a solar disc and reflected light, confined to the free edge.
				if (U > 0.61f)
				{
					const float Dx = (U - 0.852f)*1.6f;
					const float Dy = V - 0.405f;
					const float Radius = FMath::Sqrt(Dx*Dx+Dy*Dy);
					const float Halo = FMath::Max(0.f, 1.f-Radius*3.1f);
					FColor Scene(10+47*Halo, 35+94*Halo, 55+89*Halo);
					if (Radius < 0.122f && (Dy < 0.f || Y%8 < 6))
						Scene = FColor(255,196-170*Dy,106-200*Dy);
					for (int Layer=0; Layer<3; ++Layer)
					{
						const int Step = 19 + Layer*11;
						const int Block = (X+37*Layer)/Step;
						const int Roof = 200 + Layer*61 + ((Block*137+Layer*51)%83);
						const int Local = (X+37*Layer)%Step;
						if (Y >= Roof || (Local == 4 && Y > Roof-29))
						{
							Scene = FColor(17-5*Layer, 64-20*Layer, 81-23*Layer);
							if (Local<2) Scene = FColor(45,105,117);
							if (Y>Roof+6 && Y%9<2 && Local%7<4 && (Block+Y/9)%4==0)
								Scene = Block%3 ? FColor(59,152,163) : FColor(237,162,94);
						}
					}
					const float Mix = FMath::SmoothStep(0.61f,0.8f,U)*FMath::SmoothStep(0.04f,0.32f,V)*
						(1.f-FMath::SmoothStep(0.67f,0.96f,V));
					Colour = FColor(FMath::Lerp(float(Colour.R),float(Scene.R),Mix),
						FMath::Lerp(float(Colour.G),float(Scene.G),Mix),FMath::Lerp(float(Colour.B),float(Scene.B),Mix));
				}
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

	// Use class defaults, never cached loadout or attachment modifiers.
	static void AddComparison(UWidgetTree& Tree)
	{
		auto* Page = Cast<UVerticalBox>(Tree.FindWidget(TEXT("PageArsenal")));
		if (!Page || Tree.FindWidget(TEXT("BaseComparison"))) return;
		auto* Grid = Tree.ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass(), TEXT("BaseComparison"));
		Grid->SetVisibility(ESlateVisibility::HitTestInvisible);
		auto* Backing = Tree.ConstructWidget<UBorder>();
		Backing->SetBrush(FSlateRoundedBoxBrush(Ink, 4.f, Edge, 1.f));
		Backing->SetPadding(FMargin(10.f,4.f));
		Backing->SetVisibility(ESlateVisibility::HitTestInvisible);
		Backing->SetContent(Grid);
		Page->AddChildToVerticalBox(Backing)->SetPadding(FMargin(0.f, 4.f, 0.f, 0.f));
		const TCHAR* Ids[] = { TEXT("AR"), TEXT("SMG"), TEXT("LMG"), TEXT("DMR"),
			TEXT("Sniper"), TEXT("Shotgun"), TEXT("Pistol"), TEXT("Revolver") };
		const FText Names[] = { NSLOCTEXT("RixePresentation", "LabelAssaultRifle548", "Fusil d'assaut"), NSLOCTEXT("RixePresentation", "LabelSmg549", "Mitraillette"), NSLOCTEXT("RixePresentation", "LabelMachineGun550", "Mitrailleuse"), NSLOCTEXT("RixePresentation", "LabelMarksmanRifle551", "Fusil tactique"),
			NSLOCTEXT("RixePresentation", "LabelSniperRifle552", "Précision"), NSLOCTEXT("RixePresentation", "LabelShotgun553", "Pompe"), NSLOCTEXT("RixePresentation", "LabelPistol554", "Pistolet"), NSLOCTEXT("RixePresentation", "LabelRevolver755", "Revolver") };
		for (int Index = 0; Index < UE_ARRAY_COUNT(Ids); ++Index)
		{
			const FString Path = FString::Printf(TEXT("/Game/Rixe/Weapons/Blueprints/BP_Rixe_%s.BP_Rixe_%s_C"),Ids[Index],Ids[Index]);
			UClass* Type = LoadClass<UObject>(nullptr,*Path);
			if (!Type) continue;
			auto Read = [Type](const TCHAR* Key)
			{
				auto* Field = FindFProperty<FNumericProperty>(Type,Key);
				if (!Field) return 0.;
				const void* Data = Field->ContainerPtrToValuePtr<void>(Type->GetDefaultObject());
				return Field->IsFloatingPoint() ? Field->GetFloatingPointPropertyValue(Data) : double(Field->GetSignedIntPropertyValue(Data));
			};
			const double Interval = Read(TEXT("Refire Rate"));
			const double Damage = Read(TEXT("RixeDamage"));
			const int Count = int(Read(TEXT("RixePellets")));
			if (Interval <= 0 || Damage <= 0 || Count < 1) continue;
			const FString Prefix = Count > 1 ? FString::Printf(TEXT("%d × "),Count) : FString();
			auto* Tile = Tree.ConstructWidget<UVerticalBox>();
			Grid->AddChildToHorizontalBox(Tile)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
			auto* Size = Tree.ConstructWidget<USizeBox>();
			Size->SetWidthOverride(96);
			Size->SetHeightOverride(40);
			auto* Image = Tree.ConstructWidget<UImage>(UImage::StaticClass(), *FString::Printf(TEXT("Portrait%s"), Ids[Index]));
			Size->SetContent(Image);
			Tile->AddChildToVerticalBox(Size)->SetHorizontalAlignment(HAlign_Center);
			auto* Label = Tree.ConstructWidget<UTextBlock>();
			Label->SetJustification(ETextJustify::Center);
			Label->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 11));
			Label->SetColorAndOpacity(FLinearColor(.73f,.86f,.91f));
			// Preserve FText history so existing tiles refresh when the player changes language.
			Label->SetText(FText::Format(NSLOCTEXT("RixePresentation", "Label01Min23Pts555", "{0}\n{1}/min   {2}{3} pts"),
				Names[Index], FText::AsCultureInvariant(FString::Printf(TEXT("%.0f"), 60./Interval)),
				FText::AsCultureInvariant(Prefix), FText::AsCultureInvariant(FString::Printf(TEXT("%.0f"), Damage))));
			Tile->AddChildToVerticalBox(Label);
		}
	}

	void SoftenHitFrame(UUserWidget& Screen, bool bSoft)
	{
		// The animation of the Blueprint drives the opacity of the whole overlay: only its four edges are free.
		if (const UPanelWidget* Frame = Screen.WidgetTree ? Cast<UPanelWidget>(Screen.WidgetTree->FindWidget(TEXT("DamageOverlay"))) : nullptr)
		{
			for (UWidget* Side : Frame->GetAllChildren())
			{
				Side->SetRenderOpacity(bSoft ? SoftHitFrame : 1.f);
			}
		}
	}

	void SoftenHitFrames(const UGameInstance& Game, bool bSoft)
	{
		for (TObjectIterator<UUserWidget> It; It; ++It)
		{
			if (!It->IsTemplate() && It->GetClass()->GetName() == TEXT("UI_ShooterBulletCounter_C") && It->GetGameInstance() == &Game)
			{
				SoftenHitFrame(**It, bSoft);
			}
		}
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
			// URixeVitalsWidget draws the ammunition and the health; the hit frame and the scope stay in this widget.
			for (const TCHAR* Name : { TEXT("SizeBox_1"), TEXT("SizeBox_46") })
			{
				if (UWidget* Old = Screen.WidgetTree->FindWidget(Name))
				{
					Old->SetVisibility(ESlateVisibility::Collapsed);
				}
			}
			const UGameInstance* Game = Screen.GetGameInstance();
			const URixeGraphicsSubsystem* Options = Game ? Game->GetSubsystem<URixeGraphicsSubsystem>() : nullptr;
			SoftenHitFrame(Screen, Options && Options->IsMotionReduced());
			return;
		}
		if (!bMenu && ClassName != TEXT("WBP_RixeHUD_C"))
		{
			return;
		}
		if (bMenu) AddComparison(*Screen.WidgetTree);
		else if (const UWorld* World = Screen.GetWorld())
		{
			if (const auto* State = World->GetGameState<ARixeGameState>())
			{
				State->ApplyToHud(Screen);
			}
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
					Border->SetBrush(FSlateRoundedBoxBrush(Ink, 4.f, FLinearColor(0.20f, 0.36f, 0.42f), 2.f));
					Border->SetBrushColor(FLinearColor::White);
				}
			}
			else if (auto* Control = Cast<UButton>(Widget))
			{
				// Blueprint owns the selection tint. Keep it and the original hit areas.
				FButtonStyle Style = Control->GetStyle();
				const bool bTab = Name.StartsWith(TEXT("Tab"));
				const bool bPrimary = Name == TEXT("BtnResume") || Name == TEXT("BtnHost");
				if (bPrimary)
				{
					Style.SetNormal(PrimaryButton().Normal).SetHovered(PrimaryButton().Hovered);
					Control->SetStyle(Style);
					return;
				}
				const FLinearColor Fill = bTab ? FLinearColor(0.018f, 0.044f, 0.042f) :
					FLinearColor(0.025f, 0.052f, 0.085f);
				const FLinearColor Rim = Name == TEXT("BtnQuit") ? FLinearColor(0.75f, 0.13f, 0.08f) :
					Edge;
				Style.SetNormal(FSlateRoundedBoxBrush(Fill, 3.f, Rim, 1.f));
				Style.SetHovered(FSlateRoundedBoxBrush(Fill * 1.3f, 3.f, Signal, 2.f));
				Style.SetPressed(FSlateRoundedBoxBrush(Ink, 3.f, Signal, 2.f));
				Control->SetStyle(Style);
			}
			else if (auto* Text = Cast<UTextBlock>(Widget))
			{
				if (Name == TEXT("Title") || Name.StartsWith(TEXT("Hdr")) || (bMenu && Name.StartsWith(TEXT("Lbl"))))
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
					// The score box ends just above 76 and the clock starts at ClockTop: the label stays between them.
					if (auto* Slot = Name == TEXT("TxtTeam") ? Cast<UCanvasPanelSlot>(Text->Slot) : nullptr)
					{
						Slot->SetPosition(FVector2D(Slot->GetPosition().X, TeamLabelTop));
					}
					Text->SetShadowOffset(FVector2D(0.f, 1.f));
					Text->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.8f));
				}
			}
		});
	}
}
