// RIXE death recap (spec 36.1): the rows, the text and the overlay.
#include "RixeDeathRecap.h"

#include "RixeMatchClock.h"
#include "RixePlayerState.h"
#include "RixePresentation.h"
#include "RixeTeamColours.h"
#include "Brushes/SlateColorBrush.h"
#include "Engine/World.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Rendering/DrawElements.h"
#include "Styling/CoreStyle.h"

// ---------------------------------------------------------------------------------------------------------------
// Rows and text

void FRixeDeathRecap::AddHit(TArray<FRixeRecapHit>& Rows, int32& Dropped, const FRixeRecapHit& Hit)
{
	if (Rows.Num() > 0)
	{
		FRixeRecapHit& Last = Rows.Last();
		if (Last.Source == Hit.Source && Last.Attacker == Hit.Attacker && Last.Weapon == Hit.Weapon && Last.bArea == Hit.bArea && Last.Zone == Hit.Zone
			&& Hit.LastTime - Last.LastTime <= RowGap && Last.Count < MAX_uint8)
		{
			Last.Lost += Hit.Lost;
			++Last.Count;
			Last.Metres = Hit.Metres;
			Last.LastTime = Hit.LastTime;
			return;
		}
	}
	if (Rows.Num() >= MaxRows)
	{
		Rows.RemoveAt(0);
		++Dropped;
	}
	FRixeRecapHit& Row = Rows.Add_GetRef(Hit);
	Row.Count = 1;
	Row.Time = static_cast<float>(Hit.LastTime);
}

FRixeDeathRecap FRixeDeathRecap::Make(const TArray<FRixeRecapHit>& Rows, int32 Dropped, double Now, const FString& CreditedTo)
{
	FRixeDeathRecap Recap;
	Recap.Hits = Rows;
	for (FRixeRecapHit& Row : Recap.Hits)
	{
		Row.Time = static_cast<float>(FMath::Max(0.0, Now - Row.Time));
	}
	Recap.Dropped = static_cast<uint8>(FMath::Clamp(Dropped, 0, 255));
	Recap.CreditedTo = CreditedTo;
	return Recap;
}

double FRixeDeathRecap::HealthLost(double PreviousHp, double Hp, double Damage)
{
	const double Left = FMath::Max(0.0, Hp);
	const double Before = PreviousHp >= 0.0 ? PreviousHp : Left + Damage;
	return FMath::Clamp(Before - Left, 0.0, FMath::Max(0.0, Damage));
}

namespace RixeRecapText
{
	static FString Who(const FRixeRecapHit& Hit)
	{
		switch (Hit.Source)
		{
		case ERixeHitSource::Self: return NSLOCTEXT("RixeDeathRecap", "HitSelf", "toi").ToString();
		case ERixeHitSource::World: return NSLOCTEXT("RixeDeathRecap", "LabelFallOrEnvironment151", "chute ou décor").ToString();
		default: return Hit.Attacker.IsEmpty() ? NSLOCTEXT("RixeDeathRecap", "LabelUnknownPlayer152", "joueur inconnu").ToString() : Hit.Attacker;
		}
	}

	static FString With(const FRixeRecapHit& Hit)
	{
		const FString Weapon = Hit.Weapon.IsNone() ? NSLOCTEXT("RixeDeathRecap", "LabelUnknownWeapon153", "arme inconnue").ToString() : Hit.Weapon.ToString();
		if (Hit.bArea) return Weapon + NSLOCTEXT("RixeDeathRecap", "HitArea", ", explosion").ToString();
		if (Hit.Zone == ERixeHitZone::Head) return Weapon + NSLOCTEXT("RixeDeathRecap", "LabelHeadshot154", ", tête").ToString();
		if (Hit.Zone == ERixeHitZone::Body) return Weapon + NSLOCTEXT("RixeDeathRecap", "HitBody", ", corps").ToString();
		return Weapon;
	}

	static FString HitLine(const FRixeRecapHit& Hit)
	{
		FString Line = FString::Printf(TEXT("-%.1f s   %s"), Hit.Time, *Who(Hit));
		if (Hit.Source != ERixeHitSource::World)
		{
			Line += FString::Printf(TEXT(" (%s)"), *With(Hit));
		}
		Line += FString::Format(*NSLOCTEXT("RixeDeathRecap", "Label0Hp155", "   -{0} PV").ToString(), {FString::FromInt(FMath::RoundToInt(Hit.Lost))});
		if (Hit.Count > 1)
		{
			Line += FString::Format(*NSLOCTEXT("RixeDeathRecap", "LabelIn0Hits156", " en {0} impacts").ToString(), {FString::FromInt(Hit.Count)});
		}
		if (Hit.Metres > 0.f)
		{
			Line += FString::Printf(TEXT("   ~%d m"), FMath::Max(1, FMath::RoundToInt(Hit.Metres)));
		}
		return Line;
	}
}

TArray<FString> FRixeDeathRecap::Lines() const
{
	using namespace RixeRecapText;
	TArray<FString> Out;
	if (Hits.IsEmpty())
	{
		return Out;
	}
	const FRixeRecapHit& Final = Hits.Last();
	switch (Final.Source)
	{
	case ERixeHitSource::Player:
		// "Last hit", not "eliminated by": other players may have done most of it.
		Out.Add(FString::Format(*NSLOCTEXT("RixeDeathRecap", "LabelFinalHit01157", "Dernier coup : {0} ({1})").ToString(), {Who(Final), With(Final)}));
		break;
	case ERixeHitSource::Self:
		Out.Add(NSLOCTEXT("RixeDeathRecap", "LabelFinalHitYourOwnShot158", "Dernier coup : ton propre tir").ToString());
		break;
	default:
		Out.Add(NSLOCTEXT("RixeDeathRecap", "LabelFinalHitFallOrEnvironment159", "Dernier coup : chute ou décor").ToString());
		break;
	}
	if (!CreditedTo.IsEmpty())
	{
		Out.Add(FString::Format(*NSLOCTEXT("RixeDeathRecap", "LabelEliminationCreditedTo0160", "Élimination comptée pour {0}").ToString(), {CreditedTo}));
	}
	const int32 First = FMath::Max(0, Hits.Num() - ShownRows);
	const int32 Older = First + Dropped;
	if (Older > 0)
	{
		Out.Add(FString::Format(*(Older > 1 ?
			NSLOCTEXT("RixeDeathRecap", "LabelEarlierHitsHidden0161Plural", "{0} plus anciens non affichés") :
			NSLOCTEXT("RixeDeathRecap", "LabelEarlierHitsHidden0161", "{0} plus ancien non affiché")).ToString(), {FString::FromInt(Older)}));
	}
	for (int32 i = First; i < Hits.Num(); ++i)
	{
		Out.Add(HitLine(Hits[i]));
	}

	// Each source's share, as soon as there are two.
	TArray<TPair<FString, float>> Shares;
	for (const FRixeRecapHit& Hit : Hits)
	{
		const FString Name = Who(Hit);
		TPair<FString, float>* Share = Shares.FindByPredicate([&Name](const TPair<FString, float>& S) { return S.Key == Name; });
		if (!Share)
		{
			Share = &Shares.Emplace_GetRef(Name, 0.f);
		}
		Share->Value += Hit.Lost;
	}
	if (Shares.Num() > 1)
	{
		Shares.StableSort([](const TPair<FString, float>& A, const TPair<FString, float>& B) { return A.Value > B.Value; });
		TArray<FString> Parts;
		for (int32 i = 0; i < FMath::Min(4, Shares.Num()); ++i)
		{
			Parts.Add(FString::Printf(TEXT("%s %d"), *Shares[i].Key, FMath::RoundToInt(Shares[i].Value)));
		}
		FString Line = NSLOCTEXT("RixeDeathRecap", "LabelHpLost162", "PV perdus : ").ToString() + FString::Join(Parts, TEXT(", "));
		if (Shares.Num() > 4)
		{
			Line += FString::Format(*NSLOCTEXT("RixeDeathRecap", "Label0More163", ", +{0} autres").ToString(), {FString::FromInt(Shares.Num() - 4)});
		}
		Out.Add(Line);
	}
	return Out;
}

// ---------------------------------------------------------------------------------------------------------------
// Overlay

void URixeDeathRecapWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::HitTestInvisible);
	ForceVolatile(true);
}

void URixeDeathRecapWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	const APlayerController* PC = GetOwningPlayer();
	ARixePlayerState* PS = PC ? PC->GetPlayerState<ARixePlayerState>() : nullptr;
	if (PS && PS->GetDeathRecap() && (PC->WasInputKeyJustPressed(EKeys::BackSpace) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Right)))
	{
		PS->CloseDeathRecap();
	}
}

int32 URixeDeathRecapWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	LayerId = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	const APlayerController* PC = GetOwningPlayer();
	const ARixePlayerState* PS = PC ? PC->GetPlayerState<ARixePlayerState>() : nullptr;
	const FRixeDeathRecap* Recap = PS ? PS->GetDeathRecap() : nullptr;
	const ARixeGameState* GS = GetWorld() ? GetWorld()->GetGameState<ARixeGameState>() : nullptr;
	if (!Recap || !GS || GS->GetWinningTeam() != 0 || !FSlateApplication::IsInitialized())
	{
		return LayerId;
	}
	FSlateRenderer* Renderer = FSlateApplication::Get().GetRenderer();
	TArray<FString> Lines = Recap->Lines();
	if (!Renderer || Lines.IsEmpty())
	{
		return LayerId;
	}
	Lines.Add(NSLOCTEXT("RixeDeathRecap", "LabelBackspaceOrBControllerClose164", "Retour arrière ou B (manette) : fermer").ToString());

	const TSharedRef<FSlateFontMeasure> Measure = Renderer->GetFontMeasureService();
	const FSlateFontInfo Title = FCoreStyle::GetDefaultFontStyle("Bold", 18), Other = FCoreStyle::GetDefaultFontStyle("Bold", 13);
	float Width = 0.f;
	for (int32 i = 0; i < Lines.Num(); ++i)
	{
		Width = FMath::Max(Width, static_cast<float>(Measure->Measure(Lines[i], i == 0 ? Title : Other).X));
	}
	const FVector2f Screen = AllottedGeometry.GetLocalSize();
	const FVector2f Size(Width + 32.f, 42.f + 23.f * (Lines.Num() - 1));
	const float Left = (Screen.X - Size.X) * 0.5f;
	const float Top = FMath::Clamp(Screen.Y * 0.58f, 0.f, FMath::Max(0.f, Screen.Y - Size.Y - 16.f));
	static const FSlateColorBrush White(FLinearColor::White);
	FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 1, AllottedGeometry.ToPaintGeometry(Size, FSlateLayoutTransform(FVector2f(Left, Top))),
		&White, ESlateDrawEffect::None, FLinearColor(0.004f, 0.01f, 0.02f, 0.88f));
	// The edge has the colour of the last attacker's team; the text says the same without it.
	FLinearColor Edge = RixePresentation::Signal;
	if (!GS->bGunGame && Recap->Hits.Num() > 0 && Recap->Hits.Last().Team >= 0)
	{
		const int32 Team = Recap->Hits.Last().Team;
		Edge = RixeColours::InterfaceColour(this, Team, RixeColours::Official(Team));
	}
	FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 2, AllottedGeometry.ToPaintGeometry(FVector2f(5.f, Size.Y), FSlateLayoutTransform(FVector2f(Left, Top))),
		&White, ESlateDrawEffect::None, Edge);
	float Y = Top + 6.f;
	for (int32 i = 0; i < Lines.Num(); ++i)
	{
		const FSlateFontInfo& Font = i == 0 ? Title : Other;
		const FVector2f TextSize(Measure->Measure(Lines[i], Font));
		const FLinearColor Colour = i == 0 ? FLinearColor::White : FLinearColor(0.75f, 0.9f, 1.f, i + 1 == Lines.Num() ? 0.75f : 1.f);
		FSlateDrawElement::MakeText(OutDrawElements, LayerId + 2,
			AllottedGeometry.ToPaintGeometry(TextSize, FSlateLayoutTransform(FVector2f((Screen.X - TextSize.X) * 0.5f, Y))),
			Lines[i], Font, ESlateDrawEffect::None, Colour);
		Y += i == 0 ? 30.f : 23.f;
	}
	return LayerId + 2;
}

void URixeDeathRecapSubsystem::PlayerControllerChanged(APlayerController* NewPlayerController)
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
	Widget = CreateWidget<URixeDeathRecapWidget>(NewPlayerController, URixeDeathRecapWidget::StaticClass(), TEXT("RixeDeathRecap"));
	if (Widget)
	{
		Widget->AddToPlayerScreen(3);	// above the other HUD widgets (0 to 2), under the scoreboard (4) and the menus (10)
	}
}
