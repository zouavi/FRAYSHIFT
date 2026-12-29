#include "RixeVitals.h"
#include "RixeMatchClock.h"
#include "RixePing.h"
#include "RixeReflect.h"
#include "RixeScoreboard.h"
#include "Brushes/SlateColorBrush.h"
#include "Engine/World.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

FLinearColor RixeVitals::HealthColour(double Fraction)
{
	if (Fraction <= 0.25)
	{
		return FLinearColor(1.f, 0.06f, 0.04f);
	}
	return Fraction <= 0.5 ? FLinearColor(1.f, 0.36f, 0.02f) : FLinearColor(0.08f, 0.8f, 0.16f);
}

FString RixeVitals::AmmoText(int32 Rounds, int32 Capacity)
{
	return FString::Printf(TEXT("%d / %d"), FMath::Max(Rounds, 0), FMath::Max(Capacity, 0));
}

RixeVitals::FReading RixeVitals::Read(const APawn* Pawn)
{
	FReading Out;
	if (!RixePings::IsAlive(Pawn))
	{
		return Out;
	}
	const FNumericProperty* Max = RixeReflect::Find<FNumericProperty>(Pawn, TEXT("Max HP"));
	if (Max && Max->IsFloatingPoint() && RixeScore::ReadPawnHealth(Pawn, Out.Hp))
	{
		Out.MaxHp = Max->GetFloatingPointPropertyValue(Max->ContainerPtrToValuePtr<void>(Pawn));
		Out.bHealth = Out.MaxHp > 0.0;
	}
	const FObjectPropertyBase* Held = RixeReflect::Find<FObjectPropertyBase>(Pawn, TEXT("Current Weapon"));
	const UObject* Weapon = Held ? Held->GetObjectPropertyValue_InContainer(Pawn) : nullptr;
	const FIntProperty* Capacity = RixeReflect::Find<FIntProperty>(Weapon, TEXT("Mag Size"));
	const FIntProperty* Rounds = RixeReflect::Find<FIntProperty>(Weapon, TEXT("Current Bullets"));
	if (Capacity && Rounds)
	{
		Out.Capacity = Capacity->GetPropertyValue_InContainer(Weapon);
		Out.Rounds = Rounds->GetPropertyValue_InContainer(Weapon);
		Out.bAmmo = Out.Capacity > 0;
	}
	return Out;
}

void URixeVitalsWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::HitTestInvisible);
	ForceVolatile(true);
}

int32 URixeVitalsWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const int32 Layer = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled) + 1;
	const UWorld* World = GetWorld();
	const ARixeGameState* State = World ? World->GetGameState<ARixeGameState>() : nullptr;
	if (State && State->GetWinningTeam() != 0)
	{
		return Layer;
	}
	const RixeVitals::FReading Now = RixeVitals::Read(GetOwningPlayerPawn());
	const FVector2f Screen(AllottedGeometry.GetLocalSize());
	static const FSlateColorBrush White(FLinearColor::White);
	auto Box = [&](int32 At, const FVector2f& Corner, const FVector2f& Size, const FLinearColor& Colour)
	{
		FSlateDrawElement::MakeBox(OutDrawElements, At, AllottedGeometry.ToPaintGeometry(Size, FSlateLayoutTransform(Corner)), &White,
			ESlateDrawEffect::None, Colour);
	};
	// White digits with a dark edge: readable on a bright wall and on the held weapon.
	auto Text = [&](int32 At, const FString& Words, int32 Size, TFunctionRef<FVector2f(const FVector2f&)> Place)
	{
		FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle("Bold", Size);
		Font.OutlineSettings = FFontOutlineSettings(2, FLinearColor(0.f, 0.f, 0.f, 0.85f));
		const FVector2f Extent(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(Words, Font));
		const FVector2f Corner = Place(Extent);
		FSlateDrawElement::MakeText(OutDrawElements, At, AllottedGeometry.ToPaintGeometry(Extent, FSlateLayoutTransform(Corner)), Words, Font,
			ESlateDrawEffect::None, FLinearColor::White);
		return Corner;
	};

	const FLinearColor Backing(0.004f, 0.01f, 0.02f, 0.86f);
	if (Now.bHealth)
	{
		const double Fraction = FMath::Clamp(Now.Hp / Now.MaxHp, 0.0, 1.0);
		const FVector2f Size(320.f, 16.f);
		const FVector2f Corner((Screen.X - Size.X) * 0.5f, Screen.Y - 44.f);
		Box(Layer, Corner - FVector2f(3.f, 3.f), Size + FVector2f(6.f, 6.f), FLinearColor(0.005f, 0.008f, 0.012f, 0.8f));
		Box(Layer + 1, Corner, FVector2f(Size.X * static_cast<float>(Fraction), Size.Y), RixeVitals::HealthColour(Fraction));
		// Quarter marks stay fixed as health drains through the warning thresholds.
		for (int32 I = 1; I < 4; ++I)
		{
			Box(Layer + 2, Corner + FVector2f(Size.X * I * 0.25f - 1.f, 0.f), FVector2f(2.f, Size.Y), Backing);
		}
		// The number says the same as the colour, for a player who does not tell green from red.
		Text(Layer + 2, FString::FromInt(FMath::CeilToInt32(Now.Hp)), 17, [&](const FVector2f& Extent)
		{
			const FVector2f At(Corner.X - Extent.X - 12.f, Corner.Y + (Size.Y - Extent.Y) * 0.5f);
			Box(Layer, At - FVector2f(7.f, 0.f), Extent + FVector2f(14.f, 0.f), Backing);
			return At;
		});
	}
	if (Now.bAmmo)
	{
		Text(Layer + 2, RixeVitals::AmmoText(Now.Rounds, Now.Capacity), 26, [&](const FVector2f& Extent)
		{
			const FVector2f At(Screen.X - Extent.X - 40.f, Screen.Y - Extent.Y - 28.f);
			Box(Layer, At - FVector2f(12.f, 1.f), Extent + FVector2f(24.f, 2.f), Backing);
			return At;
		});
	}
	return Layer + 2;
}

void URixeVitalsSubsystem::PlayerControllerChanged(APlayerController* NewPlayerController)
{
	Super::PlayerControllerChanged(NewPlayerController);
	if (!NewPlayerController || !NewPlayerController->IsLocalController() || IsRunningDedicatedServer())
	{
		return;
	}
	if (Widget && Widget->GetOwningPlayer() == NewPlayerController && Widget->IsInViewport())
	{
		return;
	}
	if (Widget)
	{
		Widget->RemoveFromParent();
	}
	Widget = CreateWidget<URixeVitalsWidget>(NewPlayerController, URixeVitalsWidget::StaticClass(), TEXT("RixeVitals"));
	if (Widget)
	{
		Widget->AddToPlayerScreen(1);	// above the red hit frame (0), under the radar (2) and every panel
	}
}
