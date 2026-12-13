// RIXE visual sound indicator, see RixeSoundIndicator.h.
#include "RixeSoundIndicator.h"

#include "RixeAudio.h"

#include "Engine/GameInstance.h"
#include "GameFramework/PlayerController.h"
#include "Rendering/DrawElements.h"

ERixeIndicatorCategory RixeSoundMarkers::CategoryOf(ERixeSound Sound)
{
	if (Sound >= ERixeSound::ShotPistol && Sound <= ERixeSound::ShotLauncher)
	{
		return ERixeIndicatorCategory::Shots;
	}
	switch (Sound)
	{
	case ERixeSound::Footstep:
	case ERixeSound::Jump:
	case ERixeSound::Land:
	case ERixeSound::Slide:
	case ERixeSound::Mantle:		return ERixeIndicatorCategory::Steps;
	case ERixeSound::ReloadStart:
	case ERixeSound::ReloadEnd:		return ERixeIndicatorCategory::Reloads;
	case ERixeSound::Explosion:		return ERixeIndicatorCategory::Explosions;
	case ERixeSound::DoorOpen:
	case ERixeSound::DoorClose:
	case ERixeSound::Pickup:		return ERixeIndicatorCategory::Interactions;
	default:						return ERixeIndicatorCategory::Count;
	}
}

float RixeSoundMarkers::Audibility(float Distance, float Level, bool bOccluded)
{
	// Linear fall-off, the engine's default for the attenuation the audio uses.
	const float Fade = 1.f - FMath::Clamp((Distance - InnerRadius) / Falloff, 0.f, 1.f);
	return Level * Fade * (bOccluded ? OcclusionVolume : 1.f);
}

int32 RixeSoundMarkers::Sector(float ViewYaw, const FVector& Listener, const FVector& Source)
{
	const FVector Delta = Source - Listener;
	const float Relative = FMath::UnwindDegrees(static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Delta.Y, Delta.X))) - ViewYaw);
	return (FMath::RoundToInt32(Relative / 45.f) + 8) % 8;
}

void RixeSoundMarkers::Add(TArray<FRixeSoundMarker>& Markers, ERixeIndicatorCategory Category, int32 Sector, float Audibility, double Now)
{
	Markers.RemoveAll([Now](const FRixeSoundMarker& M) { return M.Until <= Now; });
	if (Category == ERixeIndicatorCategory::Count || Audibility < Threshold)
	{
		return;
	}
	const int32 Strength = Audibility >= 0.4f ? 3 : (Audibility >= 0.15f ? 2 : 1);
	for (FRixeSoundMarker& M : Markers)
	{
		if (M.Category == Category && M.Sector == Sector)
		{
			M.Strength = FMath::Max(M.Strength, Strength);
			M.Until = Now + Lifetime;
			return;
		}
	}
	Markers.Add({ Category, Sector, Strength, Now + Lifetime });
}

void URixeSoundIndicatorWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

int32 URixeSoundIndicatorWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	LayerId = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	const URixeAudioSubsystem* Audio = GetGameInstance() ? GetGameInstance()->GetSubsystem<URixeAudioSubsystem>() : nullptr;
	const URixeSoundPrefs* Prefs = Audio ? Audio->FindPrefs() : nullptr;
	if (!Prefs || !Prefs->bIndicator)
	{
		return LayerId;
	}
	const FVector2f Screen = FVector2f(AllottedGeometry.GetLocalSize());
	const double Now = FPlatformTime::Seconds();
	++LayerId;
	for (const FRixeSoundMarker& M : Audio->GetMarkers())
	{
		if (M.Until <= Now || !Prefs->Shows(M.Category))
		{
			continue;
		}
		const float Angle = M.Sector * PI / 4.f;
		const FVector2f Out(FMath::Sin(Angle), -FMath::Cos(Angle));
		const FVector2f Side(-Out.Y, Out.X);
		// Each category sits on its own ring so that simultaneous sounds do not cover each other.
		const FVector2f Centre = Screen * 0.5f + Out * (Screen.Y * Prefs->Radius + static_cast<int32>(M.Category) * 14.f * Prefs->Size);
		const float R = (5.f + 3.f * M.Strength) * Prefs->Size;
		auto At = [&](float Along, float Across) { return Centre + Out * (Along * R) + Side * (Across * R); };

		TArray<FVector2f> P;
		switch (M.Category)
		{
		case ERixeIndicatorCategory::Steps:			// a zigzag
			P = { At(-0.5f, -1.f), At(0.5f, -0.33f), At(-0.5f, 0.33f), At(0.5f, 1.f) };
			break;
		case ERixeIndicatorCategory::Shots:			// triangle pointing at the source
			P = { At(1.f, 0.f), At(-0.6f, 0.9f), At(-0.6f, -0.9f), At(1.f, 0.f) };
			break;
		case ERixeIndicatorCategory::Reloads:		// square
			P = { At(0.7f, 0.7f), At(-0.7f, 0.7f), At(-0.7f, -0.7f), At(0.7f, -0.7f), At(0.7f, 0.7f) };
			break;
		case ERixeIndicatorCategory::Explosions:	// star
			for (int32 i = 0; i <= 10; ++i)
			{
				const float A = i * PI / 5.f;
				const float K = (i % 2) ? 0.5f : 1.3f;
				P.Add(At(FMath::Cos(A) * K, FMath::Sin(A) * K));
			}
			break;
		default:									// diamond
			P = { At(1.f, 0.f), At(0.f, 0.7f), At(-1.f, 0.f), At(0.f, -0.7f), At(1.f, 0.f) };
			break;
		}
		const float Alpha = Prefs->Opacity * FMath::Clamp(static_cast<float>((M.Until - Now) / 0.3), 0.f, 1.f);
		const float Thickness = (1.f + M.Strength) * Prefs->Size;
		const FPaintGeometry Geometry = AllottedGeometry.ToPaintGeometry();
		// Black under white: readable on any background, without relying on colour.
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId, Geometry, P, ESlateDrawEffect::None, FLinearColor(0.f, 0.f, 0.f, Alpha), true, Thickness + 3.f);
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 1, Geometry, P, ESlateDrawEffect::None, FLinearColor(1.f, 1.f, 1.f, Alpha), true, Thickness);
	}
	return LayerId + 1;
}

void URixeSoundIndicatorSubsystem::PlayerControllerChanged(APlayerController* NewPlayerController)
{
	Super::PlayerControllerChanged(NewPlayerController);
	if (Widget)
	{
		Widget->RemoveFromParent();
		Widget = nullptr;
	}
	if (!NewPlayerController || IsRunningDedicatedServer())
	{
		return;
	}
	Widget = CreateWidget<URixeSoundIndicatorWidget>(NewPlayerController, URixeSoundIndicatorWidget::StaticClass(), TEXT("RixeSoundIndicator"));
	if (Widget)
	{
		Widget->AddToPlayerScreen(-5);
	}
}
