#include "RixeCrosshair.h"
#include "RixeCrosshairPanel.h"

#include "Engine/GameViewportClient.h"
#include "Framework/Application/SlateApplication.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Rendering/DrawElements.h"
#include "UObject/UnrealType.h"

namespace RixeCrosshair
{
	static const TCHAR* SlotName = TEXT("RixeCrosshair");

	/** Reads a numeric Blueprint variable of the local pawn (BP floats are doubles in UE5). */
	static bool ReadPawnNumber(const UObject* Obj, FName Name, double& Out)
	{
		if (!Obj)
		{
			return false;
		}
		if (const FDoubleProperty* D = FindFProperty<FDoubleProperty>(Obj->GetClass(), Name))
		{
			Out = D->GetPropertyValue_InContainer(Obj);
			return true;
		}
		if (const FFloatProperty* F = FindFProperty<FFloatProperty>(Obj->GetClass(), Name))
		{
			Out = F->GetPropertyValue_InContainer(Obj);
			return true;
		}
		return false;
	}

	static void AddLine(FSlateWindowElementList& Out, int32 Layer, const FGeometry& G, FVector2f A, FVector2f B,
		const FLinearColor& Color, float Thickness)
	{
		TArray<FVector2f> Points;
		Points.Add(A);
		Points.Add(B);
		FSlateDrawElement::MakeLines(Out, Layer, G.ToPaintGeometry(), MoveTemp(Points), ESlateDrawEffect::None, Color, true, Thickness);
	}

	static void AddCircle(FSlateWindowElementList& Out, int32 Layer, const FGeometry& G, FVector2f C, float Radius,
		const FLinearColor& Color, float Thickness)
	{
		constexpr int32 Segments = 40;
		TArray<FVector2f> Points;
		Points.Reserve(Segments + 1);
		for (int32 i = 0; i <= Segments; ++i)
		{
			const float A = 2.f * PI * i / Segments;
			Points.Add(C + FVector2f(FMath::Cos(A), FMath::Sin(A)) * Radius);
		}
		FSlateDrawElement::MakeLines(Out, Layer, G.ToPaintGeometry(), MoveTemp(Points), ESlateDrawEffect::None, Color, true, Thickness);
	}

	/** One pass of the whole crosshair with a given colour and extra thickness (outline / halo passes use more). */
	static void PaintPass(const FRixeCrosshairStyle& S, float Spread, const FGeometry& G, FSlateWindowElementList& Out,
		int32 Layer, const FLinearColor& Color, float Extra)
	{
		const FVector2f C = FVector2f(G.GetLocalSize()) * 0.5f;
		const float T = S.Thickness + Extra;
		if (S.Shape == ERixeCrosshairShape::Cross)
		{
			const float Gap = S.Gap * S.Size + Spread;
			const float Len = S.ArmLength * S.Size;
			// Extend the outline a little past both ends of each arm so it also frames the tips.
			const float In = Gap - Extra * 0.5f;
			const float OutR = Gap + Len + Extra * 0.5f;
			AddLine(Out, Layer, G, C + FVector2f(In, 0.f), C + FVector2f(OutR, 0.f), Color, T);
			AddLine(Out, Layer, G, C - FVector2f(In, 0.f), C - FVector2f(OutR, 0.f), Color, T);
			AddLine(Out, Layer, G, C + FVector2f(0.f, In), C + FVector2f(0.f, OutR), Color, T);
			AddLine(Out, Layer, G, C - FVector2f(0.f, In), C - FVector2f(0.f, OutR), Color, T);
		}
		else
		{
			AddCircle(Out, Layer, G, C, S.CircleDiameter * 0.5f * S.Size + Spread, Color, T);
		}
		if (S.bCenterDot)
		{
			const float H = (S.Thickness + Extra) * 0.5f;
			AddLine(Out, Layer, G, C - FVector2f(H, 0.f), C + FVector2f(H, 0.f), Color, S.Thickness + Extra);
		}
	}
}

// ---------------------------------------------------------------------------------------------- Widget

int32 URixeCrosshairWidget::PaintCrosshair(const FRixeCrosshairStyle& Style, float Spread, float AlphaScale,
	const FGeometry& Geometry, FSlateWindowElementList& OutDrawElements, int32 LayerId)
{
	const float Alpha = FMath::Clamp(Style.Opacity * AlphaScale, 0.f, 1.f);
	if (Alpha <= 0.01f)
	{
		return LayerId;
	}
	if (Style.bHalo)
	{
		RixeCrosshair::PaintPass(Style, Spread, Geometry, OutDrawElements, LayerId, FLinearColor(0.f, 0.f, 0.f, 0.35f * Alpha), 6.f);
		++LayerId;
	}
	if (Style.bOutline)
	{
		RixeCrosshair::PaintPass(Style, Spread, Geometry, OutDrawElements, LayerId, FLinearColor(0.f, 0.f, 0.f, Alpha), 2.f);
		++LayerId;
	}
	FLinearColor Main = Style.Color;
	Main.A = Alpha;
	RixeCrosshair::PaintPass(Style, Spread, Geometry, OutDrawElements, LayerId, Main, 0.f);
	return LayerId;
}

void URixeCrosshairWidget::NativeConstruct()
{
	Super::NativeConstruct();
	SetVisibility(ESlateVisibility::HitTestInvisible);
	ForceVolatile(true);
}

void URixeCrosshairWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	const URixeCrosshairSubsystem* Sub = GetOwningLocalPlayer() ? GetOwningLocalPlayer()->GetSubsystem<URixeCrosshairSubsystem>() : nullptr;
	const APawn* Pawn = GetOwningPlayerPawn();
	float TargetSpread = 0.f;
	float TargetAlpha = (Sub && Sub->IsCrosshairEnabled() && Pawn) ? 1.f : 0.f;

	if (Pawn)
	{
		// Aiming down sights hides the crosshair (BP_ShooterCharacter.RixeAdsAlpha: 0 = hip, 1 = sight).
		double Ads = 0.0;
		if (RixeCrosshair::ReadPawnNumber(Pawn, TEXT("RixeAdsAlpha"), Ads))
		{
			TargetAlpha *= 1.f - FMath::Clamp(static_cast<float>(Ads), 0.f, 1.f);
		}
		if (Sub && Sub->GetStyle().bDynamic)
		{
			const float Speed = Pawn->GetVelocity().Size2D();
			TargetSpread = FMath::GetMappedRangeValueClamped(FVector2f(100.f, 700.f), FVector2f(0.f, 8.f), Speed);
			if (const ACharacter* Char = Cast<ACharacter>(Pawn))
			{
				if (Char->GetCharacterMovement() && Char->GetCharacterMovement()->IsFalling())
				{
					TargetSpread += 8.f;
				}
			}
		}
	}
	CurrentSpread = FMath::FInterpTo(CurrentSpread, TargetSpread, InDeltaTime, 14.f);
	CurrentAlpha = FMath::FInterpTo(CurrentAlpha, TargetAlpha, InDeltaTime, 20.f);
}

int32 URixeCrosshairWidget::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	LayerId = Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	const URixeCrosshairSubsystem* Sub = GetOwningLocalPlayer() ? GetOwningLocalPlayer()->GetSubsystem<URixeCrosshairSubsystem>() : nullptr;
	if (!Sub)
	{
		return LayerId;
	}
	return PaintCrosshair(Sub->GetStyle(), CurrentSpread, CurrentAlpha, AllottedGeometry, OutDrawElements, LayerId + 1);
}

// ---------------------------------------------------------------------------------------------- Subsystem

void URixeCrosshairSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	LoadSettings();
}

void URixeCrosshairSubsystem::PlayerControllerChanged(APlayerController* NewPlayerController)
{
	Super::PlayerControllerChanged(NewPlayerController);
	EnsureWidget(NewPlayerController);
}

void URixeCrosshairSubsystem::EnsureWidget(APlayerController* PC)
{
	if (!PC || !PC->IsLocalController() || IsRunningDedicatedServer())
	{
		return;
	}
	if (Widget && Widget->GetOwningPlayer() == PC && Widget->IsInViewport())
	{
		return;
	}
	if (Widget)
	{
		Widget->RemoveFromParent();
	}
	Widget = CreateWidget<URixeCrosshairWidget>(PC, URixeCrosshairWidget::StaticClass(), TEXT("RixeCrosshair"));
	if (Widget)
	{
		// Low Z order: the HUD, menus and the sniper scope draw over it.
		Widget->AddToPlayerScreen(-10);
	}
}

FRixeCrosshairStyle URixeCrosshairSubsystem::Sanitize(const FRixeCrosshairStyle& In)
{
	FRixeCrosshairStyle S = In;
	S.Size = FMath::Clamp(S.Size, 0.5f, 3.f);
	S.Thickness = FMath::Clamp(S.Thickness, 1.f, 8.f);
	S.Gap = FMath::Clamp(S.Gap, 0.f, 40.f);
	S.ArmLength = FMath::Clamp(S.ArmLength, 2.f, 40.f);
	S.CircleDiameter = FMath::Clamp(S.CircleDiameter, 4.f, 80.f);
	S.Opacity = FMath::Clamp(S.Opacity, 0.1f, 1.f);
	S.Color.R = FMath::Clamp(S.Color.R, 0.f, 1.f);
	S.Color.G = FMath::Clamp(S.Color.G, 0.f, 1.f);
	S.Color.B = FMath::Clamp(S.Color.B, 0.f, 1.f);
	S.Color.A = 1.f;
	if (S.Shape != ERixeCrosshairShape::Cross && S.Shape != ERixeCrosshairShape::Round)
	{
		S.Shape = ERixeCrosshairShape::Cross;
	}
	return S;
}

void URixeCrosshairSubsystem::LoadSettings()
{
	Style = FRixeCrosshairStyle();
	Profiles.Init(FRixeCrosshairStyle(), NumProfiles);
	bEnabled = true;
	if (UGameplayStatics::DoesSaveGameExist(RixeCrosshair::SlotName, 0))
	{
		if (const URixeCrosshairSave* Save = Cast<URixeCrosshairSave>(UGameplayStatics::LoadGameFromSlot(RixeCrosshair::SlotName, 0)))
		{
			Style = Sanitize(Save->Active);
			bEnabled = Save->bEnabled;
			for (int32 i = 0; i < NumProfiles && i < Save->Profiles.Num(); ++i)
			{
				Profiles[i] = Sanitize(Save->Profiles[i]);
			}
		}
	}
}

void URixeCrosshairSubsystem::SaveSettings() const
{
	URixeCrosshairSave* Save = Cast<URixeCrosshairSave>(UGameplayStatics::CreateSaveGameObject(URixeCrosshairSave::StaticClass()));
	if (!Save)
	{
		return;
	}
	Save->Active = Style;
	Save->Profiles = Profiles;
	Save->bEnabled = bEnabled;
	bSaveFailed = !UGameplayStatics::SaveGameToSlot(Save, RixeCrosshair::SlotName, 0);
}

void URixeCrosshairSubsystem::SetStyle(const FRixeCrosshairStyle& NewStyle)
{
	Style = Sanitize(NewStyle);
	SaveSettings();
}

void URixeCrosshairSubsystem::SetCrosshairEnabled(bool bInEnabled)
{
	bEnabled = bInEnabled;
	SaveSettings();
}

void URixeCrosshairSubsystem::OpenPanel()
{
	UGameViewportClient* Viewport = GetLocalPlayer() ? GetLocalPlayer()->ViewportClient.Get() : nullptr;
	if (!Viewport)
	{
		return;
	}
	// A level change removes viewport widgets without telling us: always start from a new one.
	ClosePanel();
	Panel = SNew(SRixeCrosshairPanel).Crosshair(this);
	Viewport->AddViewportWidgetContent(Panel.ToSharedRef(), 100);
	FSlateApplication::Get().SetKeyboardFocus(Panel->GetFirstControl());
}

void URixeCrosshairSubsystem::ClosePanel()
{
	if (!Panel)
	{
		return;
	}
	if (UGameViewportClient* Viewport = GetLocalPlayer() ? GetLocalPlayer()->ViewportClient.Get() : nullptr)
	{
		Viewport->RemoveViewportWidgetContent(Panel.ToSharedRef());
	}
	Panel.Reset();
	SaveSettings();
}

void URixeCrosshairSubsystem::ResetToDefault()
{
	SetStyle(FRixeCrosshairStyle());
}

bool URixeCrosshairSubsystem::ApplyPreset(const FString& Name)
{
	FRixeCrosshairStyle S;
	const FString N = Name.ToLower();
	if (N == TEXT("classique") || N == TEXT("classic"))
	{
		// Default values.
	}
	else if (N == TEXT("point") || N == TEXT("dot"))
	{
		// A tiny ring around the centre dot reads as a single dot.
		S.Shape = ERixeCrosshairShape::Round;
		S.CircleDiameter = 4.f;
		S.Thickness = 3.f;
		S.bCenterDot = true;
		S.bDynamic = false;
	}
	else if (N == TEXT("rond") || N == TEXT("round") || N == TEXT("circle"))
	{
		S.Shape = ERixeCrosshairShape::Round;
		S.CircleDiameter = 24.f;
		S.Thickness = 2.f;
	}
	else if (N == TEXT("precis") || N == TEXT("precise"))
	{
		S.Shape = ERixeCrosshairShape::Cross;
		S.Gap = 3.f;
		S.ArmLength = 5.f;
		S.Thickness = 1.f;
		S.bCenterDot = false;
		S.bDynamic = false;
	}
	else
	{
		return false;
	}
	SetStyle(S);
	return true;
}

bool URixeCrosshairSubsystem::SaveProfile(int32 Slot)
{
	if (Slot < 1 || Slot > NumProfiles)
	{
		return false;
	}
	Profiles[Slot - 1] = Style;
	SaveSettings();
	return true;
}

bool URixeCrosshairSubsystem::LoadProfile(int32 Slot)
{
	if (Slot < 1 || Slot > NumProfiles)
	{
		return false;
	}
	SetStyle(Profiles[Slot - 1]);
	return true;
}

bool URixeCrosshairSubsystem::ParseOnOff(const FString& Text, bool& Out)
{
	const FString T = Text.ToLower();
	if (T == TEXT("on") || T == TEXT("oui") || T == TEXT("1") || T == TEXT("yes"))
	{
		Out = true;
		return true;
	}
	if (T == TEXT("off") || T == TEXT("non") || T == TEXT("0") || T == TEXT("no"))
	{
		Out = false;
		return true;
	}
	return false;
}

bool URixeCrosshairSubsystem::ParseColor(const FString& Text, FLinearColor& Out)
{
	// Named colours chosen to stay readable for common colour-vision deficiencies (cyan, yellow, magenta, white).
	static const TMap<FString, FColor> Named = {
		{ TEXT("cyan"), FColor(0, 255, 255) },
		{ TEXT("jaune"), FColor(255, 235, 0) },
		{ TEXT("yellow"), FColor(255, 235, 0) },
		{ TEXT("magenta"), FColor(255, 0, 255) },
		{ TEXT("blanc"), FColor(255, 255, 255) },
		{ TEXT("white"), FColor(255, 255, 255) },
		{ TEXT("vert"), FColor(0, 255, 60) },
		{ TEXT("green"), FColor(0, 255, 60) },
		{ TEXT("rouge"), FColor(255, 40, 40) },
		{ TEXT("red"), FColor(255, 40, 40) },
		{ TEXT("orange"), FColor(255, 140, 0) },
	};
	const FString T = Text.ToLower();
	if (const FColor* C = Named.Find(T))
	{
		Out = FLinearColor(*C);
		return true;
	}
	FString Hex = T;
	Hex.RemoveFromStart(TEXT("#"));
	if (Hex.Len() == 6)
	{
		for (TCHAR Ch : Hex)
		{
			if (!FChar::IsHexDigit(Ch))
			{
				return false;
			}
		}
		Out = FLinearColor(FColor::FromHex(Hex));
		return true;
	}
	return false;
}

FString URixeCrosshairSubsystem::Describe() const
{
	const FColor C = Style.Color.ToFColor(true);
	return FString::Printf(TEXT("Reticule %s : forme %s, taille %.1f, epaisseur %.0f, ecart %.0f, longueur %.0f, diametre %.0f, couleur #%02X%02X%02X, opacite %.2f, point %s, contour %s, halo %s, dynamique %s."),
		bEnabled ? TEXT("actif") : TEXT("masque"),
		Style.Shape == ERixeCrosshairShape::Round ? TEXT("rond") : TEXT("croix"),
		Style.Size, Style.Thickness, Style.Gap, Style.ArmLength, Style.CircleDiameter, C.R, C.G, C.B, Style.Opacity,
		Style.bCenterDot ? TEXT("on") : TEXT("off"), Style.bOutline ? TEXT("on") : TEXT("off"),
		Style.bHalo ? TEXT("on") : TEXT("off"), Style.bDynamic ? TEXT("on") : TEXT("off"));
}

bool URixeCrosshairSubsystem::HandleChatCommand(const FString& Line, FString& OutNote)
{
	TArray<FString> Parts;
	Line.TrimStartAndEnd().ParseIntoArrayWS(Parts);
	if (Parts.Num() == 0)
	{
		return false;
	}
	const FString Cmd = Parts[0].ToLower();
	if (Cmd != TEXT("/xhair") && Cmd != TEXT("/reticule"))
	{
		return false;
	}
	static const FString Help = TEXT("Usage : /xhair [forme rond|croix] [taille 0.5-3] [epaisseur 1-8] [ecart 0-40] [longueur 2-40] [diametre 4-80] [couleur nom|RRGGBB] [opacite 0.1-1] [point|contour|halo|dynamique on|off] [preset classique|point|rond|precis] [reset] [profil save|load 1-3] [on|off]");
	if (Parts.Num() == 1)
	{
		OutNote = Describe() + TEXT(" ") + Help;
		return true;
	}

	const FString Key = Parts[1].ToLower();
	const FString Val = Parts.Num() > 2 ? Parts[2] : FString();
	FRixeCrosshairStyle S = Style;
	bool bOk = true;
	bool bFlag = false;

	if (Key == TEXT("on") || Key == TEXT("off"))
	{
		SetCrosshairEnabled(Key == TEXT("on"));
		OutNote = Describe();
		return true;
	}
	if (Key == TEXT("reset"))
	{
		ResetToDefault();
		OutNote = TEXT("Reticule remis par defaut. ") + Describe();
		return true;
	}
	if (Key == TEXT("preset"))
	{
		OutNote = ApplyPreset(Val) ? Describe() : TEXT("Presets : classique, point, rond, precis.");
		return true;
	}
	if (Key == TEXT("profil") || Key == TEXT("profile"))
	{
		const FString Op = Val.ToLower();
		const int32 Slot = Parts.Num() > 3 ? FCString::Atoi(*Parts[3]) : 0;
		if (Op == TEXT("save") && SaveProfile(Slot))
		{
			OutNote = FString::Printf(TEXT("Reticule enregistre dans le profil %d."), Slot);
		}
		else if (Op == TEXT("load") && LoadProfile(Slot))
		{
			OutNote = FString::Printf(TEXT("Profil %d charge. "), Slot) + Describe();
		}
		else
		{
			OutNote = TEXT("Usage : /xhair profil save|load 1-3");
		}
		return true;
	}

	if (Val.IsEmpty())
	{
		OutNote = Help;
		return true;
	}
	const float Num = FCString::Atof(*Val);
	if (Key == TEXT("forme") || Key == TEXT("shape"))
	{
		const FString V = Val.ToLower();
		if (V == TEXT("rond") || V == TEXT("round"))
		{
			S.Shape = ERixeCrosshairShape::Round;
		}
		else if (V == TEXT("croix") || V == TEXT("cross"))
		{
			S.Shape = ERixeCrosshairShape::Cross;
		}
		else
		{
			bOk = false;
		}
	}
	else if (Key == TEXT("taille") || Key == TEXT("size")) { S.Size = Num; }
	else if (Key == TEXT("epaisseur") || Key == TEXT("thickness")) { S.Thickness = Num; }
	else if (Key == TEXT("ecart") || Key == TEXT("gap")) { S.Gap = Num; }
	else if (Key == TEXT("longueur") || Key == TEXT("length")) { S.ArmLength = Num; }
	else if (Key == TEXT("diametre") || Key == TEXT("diameter")) { S.CircleDiameter = Num; }
	else if (Key == TEXT("opacite") || Key == TEXT("opacity")) { S.Opacity = Num; }
	else if (Key == TEXT("couleur") || Key == TEXT("color")) { bOk = ParseColor(Val, S.Color); }
	else if (Key == TEXT("point") || Key == TEXT("dot")) { bOk = ParseOnOff(Val, bFlag); S.bCenterDot = bFlag; }
	else if (Key == TEXT("contour") || Key == TEXT("outline")) { bOk = ParseOnOff(Val, bFlag); S.bOutline = bFlag; }
	else if (Key == TEXT("halo")) { bOk = ParseOnOff(Val, bFlag); S.bHalo = bFlag; }
	else if (Key == TEXT("dynamique") || Key == TEXT("dynamic")) { bOk = ParseOnOff(Val, bFlag); S.bDynamic = bFlag; }
	else { bOk = false; }

	if (!bOk)
	{
		OutNote = Help;
		return true;
	}
	SetStyle(S);
	OutNote = Describe();
	return true;
}
