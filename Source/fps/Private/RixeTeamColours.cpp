// RIXE ally and enemy colours (spec 88), see RixeTeamColours.h.
#include "RixeTeamColours.h"

#include "RixePlayerState.h"
#include "RixeReflect.h"
#include "RixeTeamColourPanel.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/MeshComponent.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Components/WidgetComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/UObjectIterator.h"

const TCHAR* const URixeColourPrefs::SlotName = TEXT("RixeColours");

namespace
{
	const FLinearColor RixeRed(0.85f, 0.07f, 0.05f);
	const FLinearColor RixeBlue(0.05f, 0.22f, 0.95f);
	// Allies green, enemies red on the health bars and the radar (owner decision, 24 Dec 2026).
	const FLinearColor RixeMarkAlly(0.08f, 0.8f, 0.16f);
	const FLinearColor RixeMarkEnemy(1.f, 0.1f, 0.06f);

	// Provisional tolerances of the contrast check (CIELAB distances).
	constexpr float MinPairDistance = 40.f;		// below, ally and enemy look alike: refused
	constexpr float MinEnemyShare = 0.85f;		// of the official red's distance to the backgrounds: below, refused
	constexpr float WarnPairDistance = 30.f;	// under a colour blindness: warned

	enum class ERixeVision : uint8 { Normal, Protan, Deutan, Tritan };

	/** Machado et al. 2009 simulation, full severity, on linear RGB. */
	FLinearColor Simulate(const FLinearColor& C, ERixeVision Vision)
	{
		static const float M[3][3][3] = {
			{ { 0.152286f, 1.052583f, -0.204868f }, { 0.114503f, 0.786281f, 0.099216f }, { -0.003882f, -0.048116f, 1.051998f } },
			{ { 0.367322f, 0.860646f, -0.227968f }, { 0.280085f, 0.672501f, 0.047413f }, { -0.011820f, 0.042940f, 0.968881f } },
			{ { 1.255528f, -0.076749f, -0.178779f }, { -0.078411f, 0.930809f, 0.147602f }, { 0.004733f, 0.691367f, 0.303900f } } };
		if (Vision == ERixeVision::Normal)
		{
			return C;
		}
		const float (&R)[3][3] = M[static_cast<int32>(Vision) - 1];
		auto Row = [&C, &R](int32 I) { return FMath::Clamp(R[I][0] * C.R + R[I][1] * C.G + R[I][2] * C.B, 0.f, 1.f); };
		return FLinearColor(Row(0), Row(1), Row(2));
	}

	FVector3f Lab(const FLinearColor& C)
	{
		auto F = [](float T) { return T > 0.008856f ? FMath::Pow(T, 1.f / 3.f) : 7.787f * T + 16.f / 116.f; };
		const float X = F((0.4124564f * C.R + 0.3575761f * C.G + 0.1804375f * C.B) / 0.95047f);
		const float Y = F(0.2126729f * C.R + 0.7151522f * C.G + 0.0721750f * C.B);
		const float Z = F((0.0193339f * C.R + 0.1191920f * C.G + 0.9503041f * C.B) / 1.08883f);
		return FVector3f(116.f * Y - 16.f, 500.f * (X - Y), 200.f * (Y - Z));
	}

	float Distance(const FLinearColor& A, const FLinearColor& B, ERixeVision Vision)
	{
		return FVector3f::Distance(Lab(Simulate(A, Vision)), Lab(Simulate(B, Vision)));
	}

	/** How far a colour is from the closest of a dark, a middle and a light background. */
	float Visibility(const FLinearColor& C, ERixeVision Vision)
	{
		float Best = TNumericLimits<float>::Max();
		for (const float Grey : { 0.02f, 0.18f, 0.5f })
		{
			Best = FMath::Min(Best, Distance(C, FLinearColor(Grey, Grey, Grey), Vision));
		}
		return Best;
	}

	int32 RixeColourPawnTeam(const APawn* Pawn)
	{
		static const FName TeamByte(TEXT("Team Byte"));
		const FByteProperty* Prop = RixeReflect::Find<FByteProperty>(Pawn, TeamByte);
		return Prop ? Prop->GetPropertyValue_InContainer(Pawn) : -1;
	}

	/** Team of the local player, or -1 while unknown. */
	int32 ViewerTeam(const UWorld* World)
	{
		const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
		if (!PC || !PC->IsLocalController())
		{
			return -1;
		}
		const ARixePlayerState* PS = PC->GetPlayerState<ARixePlayerState>();
		return PS && PS->RixeTeam >= 0 ? PS->RixeTeam : RixeColourPawnTeam(PC->GetPawn());
	}

	/** The overhead health bars of a character. */
	void FindHealthBars(const AActor* Character, TArray<TWeakObjectPtr<UProgressBar>>& Out)
	{
		static const FName HealthBarClass(TEXT("WBP_RixeHealthBar_C"));
		TInlineComponentArray<UWidgetComponent*> Widgets(Character);
		for (UWidgetComponent* Component : Widgets)
		{
			UUserWidget* Widget = Component->GetUserWidgetObject();
			if (!Widget || !Widget->WidgetTree || Widget->GetClass()->GetFName() != HealthBarClass)
			{
				continue;
			}
			if (UProgressBar* Bar = Cast<UProgressBar>(Widget->WidgetTree->FindWidget(TEXT("Bar"))))
			{
				Out.Add(Bar);
			}
		}
	}
}

void URixeColourPrefs::Sanitize()
{
	if (Preset >= static_cast<uint8>(ERixeColourPreset::Count))
	{
		Preset = 0;
	}
	auto Hue = [](float In, float Default) { return FMath::IsFinite(In) ? FMath::Clamp(In, 0.f, 359.f) : Default; };
	AllyHue = Hue(AllyHue, 220.f);
	EnemyHue = Hue(EnemyHue, 30.f);
}

FLinearColor RixeColours::Official(int32 Team)
{
	return Team == 1 ? RixeBlue : RixeRed;
}

FLinearColor RixeColours::HueColour(float Hue)
{
	return FLinearColor(Hue, 0.94f, 0.9f).HSVToLinearRGB();
}

RixeColours::FPair RixeColours::PresetPair(ERixeColourPreset Preset)
{
	switch (Preset)
	{
	case ERixeColourPreset::Deuteranopia: return { RixeBlue, FLinearColor(0.95f, 0.45f, 0.f) };
	case ERixeColourPreset::Protanopia: return { RixeBlue, FLinearColor(0.9f, 0.72f, 0.f) };
	case ERixeColourPreset::Tritanopia: return { FLinearColor(0.f, 0.6f, 0.65f), FLinearColor(0.9f, 0.05f, 0.25f) };
	default: return { RixeBlue, RixeRed };
	}
}

RixeColours::FPair RixeColours::PairOf(const URixeColourPrefs& Prefs)
{
	if (Prefs.GetPreset() == ERixeColourPreset::Custom)
	{
		return { HueColour(Prefs.AllyHue), HueColour(Prefs.EnemyHue) };
	}
	return PresetPair(Prefs.GetPreset());
}

RixeColours::EVerdict RixeColours::Check(const FPair& Pair)
{
	if (Distance(Pair.Ally, Pair.Enemy, ERixeVision::Normal) < MinPairDistance
		|| Visibility(Pair.Enemy, ERixeVision::Normal) < MinEnemyShare * Visibility(RixeRed, ERixeVision::Normal))
	{
		return EVerdict::Refused;
	}
	// The official red's weakest case, under protanopia, is the floor for the other visions.
	const float Floor = 0.9f * Visibility(RixeRed, ERixeVision::Protan);
	for (const ERixeVision Vision : { ERixeVision::Protan, ERixeVision::Deutan, ERixeVision::Tritan })
	{
		if (Distance(Pair.Ally, Pair.Enemy, Vision) < WarnPairDistance || Visibility(Pair.Enemy, Vision) < Floor)
		{
			return EVerdict::Warning;
		}
	}
	return EVerdict::Ok;
}

FLinearColor RixeColours::ForTeam(const FPair& Pair, int32 Team, int32 Viewer)
{
	return Team == Viewer ? Pair.Ally : Pair.Enemy;
}

bool RixeColours::HudLabelColour(FName Widget, const FPair& Pair, int32 Viewer, FLinearColor& Out)
{
	// TxtTeam names the viewer's own team; LblRed and LblBlue head the two scores.
	if (Widget == TEXT("TxtTeam"))
	{
		Out = Pair.Ally;
		return true;
	}
	const bool bRed = Widget == TEXT("LblRed");
	if (bRed || Widget == TEXT("LblBlue"))
	{
		Out = ForTeam(Pair, bRed ? 0 : 1, Viewer);
		return true;
	}
	return false;
}

FLinearColor RixeColours::InterfaceColour(const UObject* WorldContext, int32 Team, const FLinearColor& Default)
{
	const UWorld* World = WorldContext && GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	URixeTeamColoursSubsystem* Sub = GI ? GI->GetSubsystem<URixeTeamColoursSubsystem>() : nullptr;
	FPair Pair;
	const int32 Viewer = ViewerTeam(World);
	return Sub && Viewer >= 0 && Sub->GetActivePair(Pair) ? ForTeam(Pair, Team, Viewer) : Default;
}

RixeColours::FPair RixeColours::MarkerPair()
{
	return { RixeMarkAlly, RixeMarkEnemy };
}

FLinearColor RixeColours::MarkerColour(const UObject* WorldContext, int32 Team, int32 Viewer)
{
	return InterfaceColour(WorldContext, Team, ForTeam(MarkerPair(), Team, Viewer));
}

bool URixeTeamColoursSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	return !IsRunningDedicatedServer() && !IsRunningCommandlet();
}

void URixeTeamColoursSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	// After actors and timers: the health bars set their own colour from a Blueprint timer.
	TickHandle = FWorldDelegates::OnWorldPostActorTick.AddUObject(this, &URixeTeamColoursSubsystem::HandlePostActorTick);
}

void URixeTeamColoursSubsystem::Deinitialize()
{
	FWorldDelegates::OnWorldPostActorTick.Remove(TickHandle);
	ClosePanel();
	Super::Deinitialize();
}

URixeColourPrefs* URixeTeamColoursSubsystem::GetPrefs()
{
	if (!Prefs)
	{
		if (UGameplayStatics::DoesSaveGameExist(URixeColourPrefs::SlotName, 0))
		{
			Prefs = Cast<URixeColourPrefs>(UGameplayStatics::LoadGameFromSlot(URixeColourPrefs::SlotName, 0));
		}
		if (!Prefs)
		{
			Prefs = NewObject<URixeColourPrefs>(this);
		}
		Prefs->Sanitize();
	}
	return Prefs;
}

void URixeTeamColoursSubsystem::SavePrefs()
{
	GetPrefs()->Sanitize();
	bSaveFailed = !UGameplayStatics::SaveGameToSlot(Prefs, URixeColourPrefs::SlotName, 0);
}

void URixeTeamColoursSubsystem::ResetPrefs()
{
	Prefs = NewObject<URixeColourPrefs>(this);
	SavePrefs();
}

void URixeTeamColoursSubsystem::ReloadPrefs()
{
	Prefs = nullptr;
	GetPrefs();
}

bool URixeTeamColoursSubsystem::GetActivePair(RixeColours::FPair& Out)
{
	const URixeColourPrefs* P = GetPrefs();
	if (P->GetPreset() == ERixeColourPreset::Official)
	{
		return false;
	}
	Out = RixeColours::PairOf(*P);
	// The predefined palettes each serve one vision; only a custom choice can be refused.
	return P->GetPreset() != ERixeColourPreset::Custom || RixeColours::Check(Out) != RixeColours::EVerdict::Refused;
}

void URixeTeamColoursSubsystem::HandlePostActorTick(UWorld* World, ELevelTick TickType, float DeltaSeconds)
{
	if (!World || !World->IsGameWorld() || World->GetGameInstance() != GetGameInstance())
	{
		return;
	}
	RixeColours::FPair Pair;
	if (GetActivePair(Pair))
	{
		Apply(World, Pair);
	}
	else
	{
		if (bApplied)
		{
			Restore(World);
		}
		TintBars(World, RixeColours::MarkerPair());
	}
}

void URixeTeamColoursSubsystem::TintBars(UWorld* World, const RixeColours::FPair& Pair)
{
	const int32 Viewer = ViewerTeam(World);
	if (Viewer < 0)
	{
		return;
	}
	const double Now = FPlatformTime::Seconds();
	if (Now >= NextBarPrune)
	{
		NextBarPrune = Now + 5.0;
		for (auto It = Bars.CreateIterator(); It; ++It)
		{
			if (!It.Key().IsValid())
			{
				It.RemoveCurrent();
			}
		}
	}
	for (TActorIterator<ACharacter> It(World); It; ++It)
	{
		const int32 Team = RixeColourPawnTeam(*It);
		if (Team < 0)
		{
			continue;
		}
		FBars& Known = Bars.FindOrAdd(*It);
		// The widget appears a moment after its character, and may be made again.
		if ((Known.Found.IsEmpty() || !Known.Found[0].IsValid()) && Now >= Known.NextSearch)
		{
			Known.NextSearch = Now + 0.25;
			Known.Found.Reset();
			FindHealthBars(*It, Known.Found);
		}
		const FLinearColor Colour = RixeColours::ForTeam(Pair, Team, Viewer);
		for (const TWeakObjectPtr<UProgressBar>& Weak : Known.Found)
		{
			UProgressBar* Bar = Weak.Get();
			if (Bar && !Bar->GetFillColorAndOpacity().Equals(Colour))
			{
				Bar->SetFillColorAndOpacity(Colour);
			}
		}
	}
}

void URixeTeamColoursSubsystem::Apply(UWorld* World, const RixeColours::FPair& Pair)
{
	const int32 Viewer = ViewerTeam(World);
	if (Viewer < 0)
	{
		return;
	}
	bApplied = true;
	// Materials of respawned characters and labels of a closed HUD.
	if (const double Now = FPlatformTime::Seconds(); Now >= NextPrune)
	{
		NextPrune = Now + 5.0;
		for (auto It = Tints.CreateIterator(); It; ++It)
		{
			if (!It.Key().IsValid())
			{
				It.RemoveCurrent();
			}
		}
		for (auto It = Labels.CreateIterator(); It; ++It)
		{
			if (!It.Key().IsValid())
			{
				It.RemoveCurrent();
			}
		}
	}
	static const FName Tint(TEXT("Paint Tint"));
	for (TActorIterator<ACharacter> It(World); It; ++It)
	{
		const int32 Team = RixeColourPawnTeam(*It);
		if (Team < 0)
		{
			continue;
		}
		const FLinearColor Colour = RixeColours::ForTeam(Pair, Team, Viewer);
		TInlineComponentArray<UMeshComponent*> Meshes(*It);
		for (UMeshComponent* Mesh : Meshes)
		{
			for (int32 i = 0; i < Mesh->GetNumMaterials(); ++i)
			{
				UMaterialInstanceDynamic* Material = Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(i));
				FLinearColor Current;
				if (!Material || !Material->GetVectorParameterValue(FMaterialParameterInfo(Tint), Current))
				{
					continue;
				}
				FTint* Known = Tints.Find(Material);
				if (!Known)
				{
					Known = &Tints.Add(Material, { Current, Current });
				}
				else if (!Current.Equals(Known->Set))
				{
					Known->Original = Current;	// the game set the official colour again
				}
				Known->Set = Colour;
				if (!Current.Equals(Colour))
				{
					Material->SetVectorParameterValue(Tint, Colour);
				}
			}
		}
	}
	TintBars(World, Pair);
	TintHud(World, Pair, Viewer);
}

void URixeTeamColoursSubsystem::TintHud(UWorld* World, const RixeColours::FPair& Pair, int32 Viewer)
{
	// The search walks every widget of the process: only for a new world, a closed HUD, or four times a second.
	const double Now = FPlatformTime::Seconds();
	if (HudWorld.Get() != World || HudLabels.IsEmpty() || Now >= NextHudSearch
		|| HudLabels.ContainsByPredicate([](const TWeakObjectPtr<UTextBlock>& Label) { return !Label.IsValid(); }))
	{
		static const FName HudClass(TEXT("WBP_RixeHUD_C"));
		HudWorld = World;
		NextHudSearch = Now + 0.25;
		HudLabels.Reset();
		for (TObjectIterator<UUserWidget> It; It; ++It)
		{
			if (It->GetClass()->GetFName() != HudClass || It->GetWorld() != World || !It->WidgetTree)
			{
				continue;
			}
			It->WidgetTree->ForEachWidget([this, &Pair, Viewer](UWidget* Widget)
			{
				UTextBlock* Text = Cast<UTextBlock>(Widget);
				FLinearColor Colour;
				if (Text && RixeColours::HudLabelColour(Text->GetFName(), Pair, Viewer, Colour))
				{
					HudLabels.Add(Text);
				}
			});
		}
	}
	for (const TWeakObjectPtr<UTextBlock>& Label : HudLabels)
	{
		UTextBlock* Text = Label.Get();
		FLinearColor Colour;
		if (!Text || !RixeColours::HudLabelColour(Text->GetFName(), Pair, Viewer, Colour))
		{
			continue;
		}
		const FLinearColor Current = Text->GetColorAndOpacity().GetSpecifiedColor();
		FTint* Known = Labels.Find(Text);
		if (!Known)
		{
			Known = &Labels.Add(Text, { Current, Current });
		}
		else if (!Current.Equals(Known->Set))
		{
			Known->Original = Current;	// the HUD set its own colour again
		}
		Colour.A = Current.A;
		Known->Set = Colour;
		if (!Current.Equals(Colour))
		{
			Text->SetColorAndOpacity(FSlateColor(Colour));
		}
	}
}

void URixeTeamColoursSubsystem::Restore(UWorld* World)
{
	bApplied = false;
	for (const TPair<TWeakObjectPtr<UMaterialInstanceDynamic>, FTint>& Pair : Tints)
	{
		if (UMaterialInstanceDynamic* Material = Pair.Key.Get())
		{
			Material->SetVectorParameterValue(TEXT("Paint Tint"), Pair.Value.Original);
		}
	}
	Tints.Reset();
	for (const TPair<TWeakObjectPtr<UTextBlock>, FTint>& Pair : Labels)
	{
		if (UTextBlock* Text = Pair.Key.Get())
		{
			Text->SetColorAndOpacity(FSlateColor(Pair.Value.Original));
		}
	}
	Labels.Reset();
}

void URixeTeamColoursSubsystem::OpenPanel()
{
	UGameViewportClient* Viewport = GetGameInstance() ? GetGameInstance()->GetGameViewportClient() : nullptr;
	if (!Viewport)
	{
		return;
	}
	// A level change removes viewport widgets without telling us: always start from a new one.
	ClosePanel();
	Panel = SNew(SRixeTeamColourPanel).Colours(this);
	Viewport->AddViewportWidgetContent(Panel.ToSharedRef(), 100);
	FSlateApplication::Get().SetKeyboardFocus(Panel);
}

void URixeTeamColoursSubsystem::ClosePanel()
{
	if (!Panel)
	{
		return;
	}
	if (UGameViewportClient* Viewport = GetGameInstance() ? GetGameInstance()->GetGameViewportClient() : nullptr)
	{
		Viewport->RemoveViewportWidgetContent(Panel.ToSharedRef());
	}
	Panel.Reset();
}
