#include "RixeGraphicsPresets.h"
#include "RenderTimer.h"
#include "DynamicRHI.h"
#include "RixeGraphicsPanel.h"
#include "Algo/Count.h"
#include "RixeArtDirection.h"
#include "Misc/ConfigCacheIni.h"
#include "RixePresentation.h"
#include "RixeCareerSave.h"
#include "RixeSaveFile.h"

#include "Blueprint/GameViewportSubsystem.h"
#include "Blueprint/UserWidget.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/UserInterfaceSettings.h"
#include "Engine/World.h"
#include "UnrealClient.h"
#include "UnrealEngine.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/FileManager.h"
#include "Misc/CoreDelegates.h"
#include "HAL/IConsoleManager.h"
#include "Containers/Ticker.h"
#include "HAL/PlatformTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "RenderUtils.h"
#include "RHIShaderPlatform.h"
#if defined(RIXE_WITH_REFLEX)
#include "ReflexBlueprint.h"
#include "RHI.h"
#include "Performance/MaxTickRateHandlerModule.h"
#include "Features/IModularFeatures.h"
#if defined(RIXE_WITH_FSR)
#include "FFXFSRTemporalUpscaling.h"
#include "FFXFrameInterpolationModule.h"
#include "IFFXFrameInterpolation.h"
#endif
#include "DynamicRHI.h"
#endif
#include "Scalability.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

DEFINE_LOG_CATEGORY_STATIC(LogRixeGraphics, Log, All);

// ---------------------------------------------------------------------------------------------------------------
// Values

namespace
{
	struct FImageOption
	{
		const TCHAR* Key;
		int32 FRixeGraphicsValues::*Field;
		int32 Max;
	};
	constexpr FImageOption ImageOptions[] = {
		{TEXT("Reconstruction"), &FRixeGraphicsValues::Reconstruction, 2},
		{TEXT("Anisotropy"), &FRixeGraphicsValues::Anisotropy, 4},
		{TEXT("Bloom"), &FRixeGraphicsValues::Bloom, 3},
		{TEXT("Vignette"), &FRixeGraphicsValues::Vignette, 3},
		{TEXT("Occlusion"), &FRixeGraphicsValues::Occlusion, 1},
		{TEXT("Grain"), &FRixeGraphicsValues::Grain, 2},
		{TEXT("Fringe"), &FRixeGraphicsValues::Fringe, 2},
		{TEXT("Blur"), &FRixeGraphicsValues::Blur, 2},
	};
	static_assert(UE_ARRAY_COUNT(ImageOptions) == FRixeGraphicsRules::OptionCount - FRixeGraphicsRules::ReconstructionIndex);
}

int32& FRixeGraphicsRules::ImageChoice(FRixeGraphicsValues& Values, int32 Group)
{
	check(Group >= ReconstructionIndex && Group < OptionCount);
	return Values.*ImageOptions[Group - ReconstructionIndex].Field;
}

int32 FRixeGraphicsRules::MaxImageChoice(int32 Group)
{
	check(Group >= ReconstructionIndex && Group < OptionCount);
	return ImageOptions[Group - ReconstructionIndex].Max;
}

bool FRixeGraphicsValues::operator==(const FRixeGraphicsValues& O) const
{
	for (const auto& Option : ImageOptions)
	{
		if (this->*Option.Field != O.*Option.Field) { return false; }
	}
	return ViewDistance == O.ViewDistance && AntiAliasing == O.AntiAliasing && Shadows == O.Shadows
		&& GlobalIllumination == O.GlobalIllumination && Reflections == O.Reflections && PostProcess == O.PostProcess
		&& Textures == O.Textures && Effects == O.Effects && Foliage == O.Foliage && Shading == O.Shading
		&& Landscape == O.Landscape && FMath::IsNearlyEqual(ResolutionScale, O.ResolutionScale, 0.01f)
		&& bHardwareRayTracing == O.bHardwareRayTracing;
}

FString FRixeGraphicsValues::ToString() const
{
	return FString::Printf(TEXT("ViewDistance=%d AntiAliasing=%d Shadows=%d GI=%d Reflections=%d PostProcess=%d Textures=%d Effects=%d Foliage=%d Shading=%d Landscape=%d ResolutionScale=%.0f%% HardwareRayTracing=%d"),
		ViewDistance, AntiAliasing, Shadows, GlobalIllumination, Reflections, PostProcess, Textures, Effects, Foliage,
		Shading, Landscape, ResolutionScale, bHardwareRayTracing ? 1 : 0);
}

namespace
{
	struct FRixeGfxGroup
	{
		const TCHAR* Name;
		int32 FRixeGraphicsValues::* Field;
	};

	const FRixeGfxGroup GfxGroups[] =
	{
		{ TEXT("ViewDistance"), &FRixeGraphicsValues::ViewDistance },
		{ TEXT("AntiAliasing"), &FRixeGraphicsValues::AntiAliasing },
		{ TEXT("Shadows"), &FRixeGraphicsValues::Shadows },
		{ TEXT("GlobalIllumination"), &FRixeGraphicsValues::GlobalIllumination },
		{ TEXT("Reflections"), &FRixeGraphicsValues::Reflections },
		{ TEXT("PostProcess"), &FRixeGraphicsValues::PostProcess },
		{ TEXT("Textures"), &FRixeGraphicsValues::Textures },
		{ TEXT("Effects"), &FRixeGraphicsValues::Effects },
		{ TEXT("Foliage"), &FRixeGraphicsValues::Foliage },
		{ TEXT("Shading"), &FRixeGraphicsValues::Shading },
		{ TEXT("Landscape"), &FRixeGraphicsValues::Landscape },
	};

	FRixeGraphicsValues MakeGfx(int32 VD, int32 AA, int32 Sh, int32 GI, int32 Rf, int32 PP, int32 Tx, int32 FX, int32 Fo, int32 Sd, int32 La, float Res)
	{
		FRixeGraphicsValues V;
		V.ViewDistance = VD; V.AntiAliasing = AA; V.Shadows = Sh; V.GlobalIllumination = GI; V.Reflections = Rf;
		V.PostProcess = PP; V.Textures = Tx; V.Effects = FX; V.Foliage = Fo; V.Shading = Sd; V.Landscape = La;
		V.ResolutionScale = Res;
		return V;
	}

	void AddGfxFallback(TArray<FRixeGraphicsFallback>& Out, const FString& Option, const FString& Requested, const FString& Applied, const FString& Reason)
	{
		FRixeGraphicsFallback& F = Out.AddDefaulted_GetRef();
		F.Option = Option;
		F.Requested = Requested;
		F.Applied = Applied;
		F.Reason = Reason;
	}

	/** The last valid graphics.json, written before each save. */
	FString GraphicsBackupPath(const FString& Path)
	{
		return Path + TEXT(".bak");
	}

	// At most 20 named configurations and two small benchmark summaries. Bound both the
	// primary and its backup, including writes that would rotate or overwrite either file.
	constexpr int32 MaxGraphicsStateBytes = 256 * 1024;
	bool SupportsGraphicsVersion(const TSharedPtr<FJsonObject>& Root)
	{
		// Old files without an explicit version keep their existing compatibility path.
		double Version = 0.0;
		return !Root->HasField(TEXT("Version"))
			|| (Root->HasTypedField<EJson::Number>(TEXT("Version"))
				&& Root->TryGetNumberField(TEXT("Version"), Version) && Version == 1.0);
	}

	enum class EGfxFileRead : uint8 { Missing, Protected, Readable };
	EGfxFileRead ReadGraphicsFile(const FString& Path, FString& Json, TArray<uint8>* RawBytes = nullptr)
	{
		Json.Reset();
		if (RawBytes) { RawBytes->Reset(); }
		if (!IFileManager::Get().FileExists(*Path))
		{
			return EGfxFileRead::Missing;
		}
		bool bTooLarge = false;
		if (!RixeSaveFile::ReadText(Path, MaxGraphicsStateBytes, Json, bTooLarge, RawBytes))
		{
			// A size limit cannot prove corruption: the header might be a newer format.
			return EGfxFileRead::Protected;
		}
		TSharedPtr<FJsonObject> Root;
		if (FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Root)
			&& Root.IsValid() && !SupportsGraphicsVersion(Root))
		{
			return EGfxFileRead::Protected;
		}
		return EGfxFileRead::Readable;
	}

	TSharedRef<FJsonObject> ValuesToJson(const FRixeGraphicsValues& V)
	{
		TSharedRef<FJsonObject> O = MakeShared<FJsonObject>();
		for (const FRixeGfxGroup& G : GfxGroups)
		{
			O->SetNumberField(G.Name, V.*G.Field);
		}
		O->SetNumberField(TEXT("ResolutionScale"), V.ResolutionScale);
		for (const auto& Option : ImageOptions)
		{
			O->SetNumberField(Option.Key, V.*Option.Field);
		}
		O->SetBoolField(TEXT("HardwareRayTracing"), V.bHardwareRayTracing);
		return O;
	}

	bool ValuesFromJson(const TSharedPtr<FJsonObject>& O, FRixeGraphicsValues& Out)
	{
		if (!O.IsValid())
		{
			return false;
		}
		FRixeGraphicsValues V;
		for (const FRixeGfxGroup& G : GfxGroups)
		{
			int32 N = 0;
			if (!O->TryGetNumberField(G.Name, N))
			{
				return false;
			}
			V.*G.Field = N;
		}
		double Res = 0.0;
		if (!O->TryGetNumberField(TEXT("ResolutionScale"), Res))
		{
			return false;
		}
		V.ResolutionScale = static_cast<float>(Res);
		for (const auto& Option : ImageOptions)
		{
			int32 Index = 0;
			if (O->TryGetNumberField(Option.Key, Index) && Index >= 0 && Index <= Option.Max)
			{
				V.*Option.Field = Index;
			}
		}
		O->TryGetBoolField(TEXT("HardwareRayTracing"), V.bHardwareRayTracing);	// absent in files written before 12 Dec 2026
		Out = V;
		return true;
	}

	const TCHAR* PresetKey(ERixeGraphicsPreset P);

	TSharedRef<FJsonObject> BenchmarkToJson(const FRixeBenchmarkReport& B)
	{
		TSharedRef<FJsonObject> O = MakeShared<FJsonObject>();
		O->SetStringField(TEXT("When"), B.When.ToIso8601());
		O->SetNumberField(TEXT("ResX"), B.ResX);
		O->SetNumberField(TEXT("ResY"), B.ResY);
		O->SetNumberField(TEXT("Seconds"), B.SecondsPerPreset);
		O->SetStringField(TEXT("Scene"), B.Scene);
		TArray<TSharedPtr<FJsonValue>> List;
		for (const FRixeBenchmarkResult& R : B.Results)
		{
			TSharedRef<FJsonObject> E = MakeShared<FJsonObject>();
			E->SetStringField(TEXT("Preset"), PresetKey(R.Preset));
			E->SetNumberField(TEXT("Frames"), R.Frames);
			E->SetNumberField(TEXT("AvgFps"), R.AvgFps);
			E->SetNumberField(TEXT("Low1Fps"), R.Low1Fps);
			E->SetNumberField(TEXT("WorstFrameMs"), R.WorstFrameMs);
			List.Add(MakeShared<FJsonValueObject>(E));
		}
		O->SetArrayField(TEXT("Results"), List);
		return O;
	}

	// A damaged or partial report is dropped: the benchmark is only advice, never needed to play.
	FRixeBenchmarkReport BenchmarkFromJson(const TSharedPtr<FJsonObject>& O)
	{
		FRixeBenchmarkReport B;
		const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
		FString When;
		if (!O.IsValid() || !O->TryGetArrayField(TEXT("Results"), List) || !O->TryGetStringField(TEXT("When"), When) || !FDateTime::ParseIso8601(*When, B.When))
		{
			return FRixeBenchmarkReport();
		}
		double X = 0.0, Y = 0.0, S = 0.0;
		O->TryGetNumberField(TEXT("ResX"), X);
		O->TryGetNumberField(TEXT("ResY"), Y);
		O->TryGetNumberField(TEXT("Seconds"), S);
		O->TryGetStringField(TEXT("Scene"), B.Scene);
		B.ResX = static_cast<int32>(X);
		B.ResY = static_cast<int32>(Y);
		B.SecondsPerPreset = static_cast<float>(S);
		for (const TSharedPtr<FJsonValue>& Item : *List)
		{
			const TSharedPtr<FJsonObject>* E = nullptr;
			FString Key;
			if (!Item->TryGetObject(E) || !(*E)->TryGetStringField(TEXT("Preset"), Key))
			{
				return FRixeBenchmarkReport();
			}
			FRixeBenchmarkResult R;
			bool bKnown = false;
			for (uint8 I = 0; I < static_cast<uint8>(ERixeGraphicsPreset::Custom); ++I)
			{
				if (Key == PresetKey(static_cast<ERixeGraphicsPreset>(I)))
				{
					R.Preset = static_cast<ERixeGraphicsPreset>(I);
					bKnown = true;
				}
			}
			double Frames = 0.0, Avg = 0.0, Low = 0.0, Worst = 0.0;
			if (!bKnown || !(*E)->TryGetNumberField(TEXT("Frames"), Frames) || !(*E)->TryGetNumberField(TEXT("AvgFps"), Avg)
				|| !(*E)->TryGetNumberField(TEXT("Low1Fps"), Low) || !(*E)->TryGetNumberField(TEXT("WorstFrameMs"), Worst))
			{
				return FRixeBenchmarkReport();
			}
			R.Frames = static_cast<int32>(Frames);
			R.AvgFps = static_cast<float>(Avg);
			R.Low1Fps = static_cast<float>(Low);
			R.WorstFrameMs = static_cast<float>(Worst);
			B.Results.Add(R);
		}
		return B;
	}

	const TCHAR* PresetKey(ERixeGraphicsPreset P)
	{
		switch (P)
		{
		case ERixeGraphicsPreset::UltraPerformance: return TEXT("UltraPerformance");
		case ERixeGraphicsPreset::Performance: return TEXT("Performance");
		case ERixeGraphicsPreset::Balanced: return TEXT("Balanced");
		case ERixeGraphicsPreset::High: return TEXT("High");
		case ERixeGraphicsPreset::VeryHigh: return TEXT("VeryHigh");
		case ERixeGraphicsPreset::Ultra: return TEXT("Ultra");
		default: return TEXT("Custom");
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Rules

int32 FRixeGraphicsRules::AntiAliasingMethod(int32 Level)
{
	return Level <= 1 ? 2 /* temporal AA */ : 4 /* TSR */;
}

int32 FRixeGraphicsRules::WeaponDetail(const FRixeGraphicsValues& Values)
{
	return FMath::Clamp(Values.Shading, 0, 4);
}

FRixeGraphicsValues FRixeGraphicsRules::PresetValues(ERixeGraphicsPreset Preset)
{
	//                                                VD AA Sh GI Rf PP Tx FX Fo Sd La  Res
	switch (Preset)
	{
	// No shadows, no Lumen, screen-space reflections off, minimal post-process; view distance and effects stay at
	// their floors (1) so enemy silhouettes and gameplay effects are unchanged in meaning.
	case ERixeGraphicsPreset::UltraPerformance: return MakeGfx(1, 1, 0, 0, 0, 0, 1, 1, 0, 0, 0, 75.f);
	case ERixeGraphicsPreset::Performance:      return MakeGfx(1, 1, 1, 0, 1, 1, 2, 1, 1, 1, 1, 75.f);
	// Anti-aliasing 2, not 3: the same still picture on both maps for 2 ms less GPU time on a GTX 1070 (issue 251).
	// Shadows stay at 3: level 2 draws saw-tooth edges.
	case ERixeGraphicsPreset::High:             return MakeGfx(3, 2, 3, 2, 2, 3, 3, 3, 3, 3, 3, 100.f);
	case ERixeGraphicsPreset::VeryHigh:         return MakeGfx(3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 3, 100.f);
	// Ultra is the best the game can render, not tuned to one PC: every group at Cinematic, native resolution and
	// Lumen with hardware ray tracing; Resolve replaces only what this PC cannot run, and says so.
	case ERixeGraphicsPreset::Ultra:
	{
		FRixeGraphicsValues V = MakeGfx(4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 4, 100.f);
		V.bHardwareRayTracing = true;
		return V;
	}
	// UE 5.8 enables Lumen diffuse lighting at GI 1. Keep GI 0 and screen-space
	// reflections (1) on both Performance and Balanced (issue 251).
	case ERixeGraphicsPreset::Balanced:
	default:                                    return MakeGfx(2, 1, 1, 0, 1, 2, 2, 2, 2, 2, 2, 75.f);
	}
}

int32& FRixeGraphicsRules::GroupLevel(FRixeGraphicsValues& Values, int32 Group)
{
	check(Group >= 0 && Group < NumGroups);
	return Values.*GfxGroups[Group].Field;
}

int32 FRixeGraphicsRules::GroupLevel(const FRixeGraphicsValues& Values, int32 Group)
{
	check(Group >= 0 && Group < NumGroups);
	return Values.*GfxGroups[Group].Field;
}

int32 FRixeGraphicsRules::GroupIndex(const FString& Option)
{
	for (int32 I = 0; I < NumGroups; ++I)
	{
		if (Option == GfxGroups[I].Name)
		{
			return I;
		}
	}
	for (int32 I = 0; I < int32(UE_ARRAY_COUNT(ImageOptions)); ++I)
	{
		if (Option == ImageOptions[I].Key) { return ReconstructionIndex + I; }
	}
	return Option == TEXT("ResolutionScale") ? NumGroups : Option == TEXT("HardwareRayTracing") ? RayTracingIndex : INDEX_NONE;
}

FString FRixeGraphicsRules::DisplayName(ERixeGraphicsPreset Preset)
{
	return RixePresetText(Preset).ToString();
}

FText RixePresetText(ERixeGraphicsPreset Preset)
{
	switch (Preset)
	{
	case ERixeGraphicsPreset::UltraPerformance: return NSLOCTEXT("RixeGraphicsPresets", "LabelUltraPerformance192", "Ultra performance");
	case ERixeGraphicsPreset::Performance: return NSLOCTEXT("RixeGraphicsPresets", "LabelPerformance744", "Performance");
	case ERixeGraphicsPreset::Balanced: return NSLOCTEXT("RixeGraphicsPresets", "LabelBalanced193", "Équilibré");
	case ERixeGraphicsPreset::High: return NSLOCTEXT("RixeGraphicsPresets", "LabelHigh194", "Qualité élevée");
	case ERixeGraphicsPreset::VeryHigh: return NSLOCTEXT("RixeGraphicsPresets", "LabelVeryHigh195", "Très haute qualité");
	case ERixeGraphicsPreset::Ultra: return NSLOCTEXT("RixeGraphicsPresets", "LabelUltra745", "Ultra");
	default: return NSLOCTEXT("RixeGraphicsPresets", "LabelCustom196", "Personnalisé");
	}
}

bool FRixeGraphicsRules::ParsePreset(const FString& Text, ERixeGraphicsPreset& Out)
{
	const FString T = Text.TrimStartAndEnd().ToLower();
	if (T.IsNumeric())
	{
		const int32 N = FCString::Atoi(*T);
		if (N >= 0 && N <= static_cast<int32>(ERixeGraphicsPreset::Custom))
		{
			Out = static_cast<ERixeGraphicsPreset>(N);
			return true;
		}
		return false;
	}
	static const TPair<const TCHAR*, ERixeGraphicsPreset> Names[] =
	{
		{ TEXT("ultraperf"), ERixeGraphicsPreset::UltraPerformance },
		{ TEXT("ultraperformance"), ERixeGraphicsPreset::UltraPerformance },
		{ TEXT("perf"), ERixeGraphicsPreset::Performance },
		{ TEXT("performance"), ERixeGraphicsPreset::Performance },
		{ TEXT("balanced"), ERixeGraphicsPreset::Balanced },
		{ TEXT("equilibre"), ERixeGraphicsPreset::Balanced },
		{ TEXT("high"), ERixeGraphicsPreset::High },
		{ TEXT("veryhigh"), ERixeGraphicsPreset::VeryHigh },
		{ TEXT("ultra"), ERixeGraphicsPreset::Ultra },
		{ TEXT("custom"), ERixeGraphicsPreset::Custom },
	};
	for (const auto& P : Names)
	{
		if (T == P.Key)
		{
			Out = P.Value;
			return true;
		}
	}
	return false;
}

FRixeGraphicsValues FRixeGraphicsRules::Resolve(const FRixeGraphicsValues& Requested, const FRixeGraphicsCaps& Caps, TArray<FRixeGraphicsFallback>& OutFallbacks)
{
	OutFallbacks.Reset();
	FRixeGraphicsValues V = Requested;
	const int32 MaxLevel = FMath::Max(0, Caps.MaxLevel);

	for (const FRixeGfxGroup& G : GfxGroups)
	{
		int32& L = V.*G.Field;
		const int32 Clamped = FMath::Clamp(L, 0, MaxLevel);
		if (Clamped != L)
		{
			AddGfxFallback(OutFallbacks, G.Name, FString::FromInt(L), FString::FromInt(Clamped),
				NSLOCTEXT("RixeGraphicsPresets", "LabelLevelUnavailableWithThisRenderer197", "Niveau indisponible sur ce chemin de rendu").ToString());
			L = Clamped;
		}
	}

	for (const auto& Option : ImageOptions)
	{
		int32& Index = V.*Option.Field;
		if (Index < 0 || Index > Option.Max) { Index = 0; }
	}
	if (V.Fringe && V.PostProcess < 2)
	{
		AddGfxFallback(OutFallbacks, TEXT("Fringe"), NSLOCTEXT("RixeGraphicsPresets", "On", "Active").ToString(), NSLOCTEXT("RixeGraphicsPresets", "Off", "Sans").ToString(), NSLOCTEXT("RixeGraphicsPresets", "LabelRequiresHighOrBetterFilters198", "Filtres au moins élevés requis").ToString());
		V.Fringe = 0;
	}

	// Tactical visibility floors: lower levels cut skeletal mesh LODs / draw distance and particle spawn rates.
	if (V.ViewDistance < MinViewDistance && MinViewDistance <= MaxLevel)
	{
		AddGfxFallback(OutFallbacks, TEXT("ViewDistance"), FString::FromInt(V.ViewDistance), FString::FromInt(MinViewDistance),
			NSLOCTEXT("RixeGraphicsPresets", "LabelRaisedToKeepDistantOpponentsAndC199", "Relevé : adversaires et indices lointains restent affichés").ToString());
		V.ViewDistance = MinViewDistance;
	}
	if (V.Effects < MinEffects && MinEffects <= MaxLevel)
	{
		AddGfxFallback(OutFallbacks, TEXT("Effects"), FString::FromInt(V.Effects), FString::FromInt(MinEffects),
			NSLOCTEXT("RixeGraphicsPresets", "LabelRaisedToKeepSmokeExplosionsAndTr200", "Relevé : fumées, explosions et traçantes restent visibles").ToString());
		V.Effects = MinEffects;
	}

	const float Res = FMath::Clamp(V.ResolutionScale, MinResolutionScale, MaxResolutionScale);
	if (!FMath::IsNearlyEqual(Res, V.ResolutionScale, 0.01f))
	{
		AddGfxFallback(OutFallbacks, TEXT("ResolutionScale"), FString::Printf(TEXT("%.0f%%"), V.ResolutionScale),
			FString::Printf(TEXT("%.0f%%"), Res), NSLOCTEXT("RixeGraphicsPresets", "LabelOutsideSupportedRange201", "Hors de la plage prise en charge").ToString());
		V.ResolutionScale = Res;
	}

	// Lumen: GI uses it from level 1, reflections from level 2 (BaseScalability.ini).
	if (!Caps.bLumen)
	{
		if (V.GlobalIllumination > 0)
		{
			AddGfxFallback(OutFallbacks, TEXT("GlobalIllumination"), TEXT("Lumen"), NSLOCTEXT("RixeGraphicsPresets", "OffLevel", "Désactivée (niveau 0)").ToString(),
				NSLOCTEXT("RixeGraphicsPresets", "LabelGpuOrRendererDoesNotSupportLumen202", "Lumen non pris en charge par ce GPU ou ce chemin de rendu").ToString());
			V.GlobalIllumination = 0;
		}
		if (V.Reflections > 1)
		{
			AddGfxFallback(OutFallbacks, TEXT("Reflections"), TEXT("Lumen"), NSLOCTEXT("RixeGraphicsPresets", "LabelScreenSpaceReflectionsLevel1203", "Reflets en espace écran (niveau 1)").ToString(),
				NSLOCTEXT("RixeGraphicsPresets", "LabelGpuOrRendererDoesNotSupportLumen202", "Lumen non pris en charge par ce GPU ou ce chemin de rendu").ToString());
			V.Reflections = 1;
		}
	}
	if (V.bHardwareRayTracing && !(Caps.bHardwareRayTracing && Caps.bLumen && (V.GlobalIllumination > 0 || V.Reflections > 1)))
	{
		AddGfxFallback(OutFallbacks, TEXT("HardwareRayTracing"), NSLOCTEXT("RixeGraphicsPresets", "LabelLumenHardwareRayTracing204", "Lumen avec ray tracing matériel").ToString(),
			Caps.bLumen && (V.GlobalIllumination > 0 || V.Reflections > 1) ? NSLOCTEXT("RixeGraphicsPresets", "LabelSoftwareLumen205", "Lumen logiciel").ToString() : NSLOCTEXT("RixeGraphicsPresets", "Disabled", "Désactivé").ToString(),
			!Caps.bHardwareRayTracing ? NSLOCTEXT("RixeGraphicsPresets", "LabelGpuLacksDxrSupportOrDriverIsOutd206", "Carte graphique sans ray tracing matériel (DXR) ou pilote trop ancien").ToString()
				: NSLOCTEXT("RixeGraphicsPresets", "LabelNotNeededWithoutLumenGiOrReflect207", "Inutile sans éclairage global ni reflets Lumen").ToString());
		V.bHardwareRayTracing = false;
	}

	if (!Caps.bVirtualShadowMaps && V.Shadows >= 2)
	{
		AddGfxFallback(OutFallbacks, TEXT("Shadows"), NSLOCTEXT("RixeGraphicsPresets", "LabelVirtualShadows208", "Ombres virtuelles").ToString(), NSLOCTEXT("RixeGraphicsPresets", "LabelStandardShadows209", "Ombres classiques").ToString(),
			NSLOCTEXT("RixeGraphicsPresets", "LabelGpuOrRendererDoesNotSupportVirtu210", "Ombres virtuelles non prises en charge par ce GPU ou ce chemin de rendu").ToString());
	}
	return V;
}

FString FRixeGraphicsRules::CleanCustomName(const FString& Name)
{
	const FString T = Name.TrimStartAndEnd();
	if (T.IsEmpty() || T.Len() > MaxCustomNameLength)
	{
		return FString();
	}
	for (const TCHAR C : T)
	{
		if (!(FChar::IsAlnum(C) || C == TEXT(' ') || C == TEXT('-') || C == TEXT('_') || C == TEXT('\'') || C == TEXT('.')))
		{
			return FString();
		}
	}
	return T;
}

FRixeGraphicsCaps FRixeGraphicsCaps::Detect()
{
	FRixeGraphicsCaps C;
	const Scalability::FQualityLevels Counts = Scalability::GetQualityLevelCounts();
	const int32 Mins[] = { Counts.ViewDistanceQuality, Counts.AntiAliasingQuality, Counts.ShadowQuality,
		Counts.GlobalIlluminationQuality, Counts.ReflectionQuality, Counts.PostProcessQuality, Counts.TextureQuality,
		Counts.EffectsQuality, Counts.FoliageQuality, Counts.ShadingQuality, Counts.LandscapeQuality };
	int32 NumLevels = MAX_int32;
	for (const int32 N : Mins)
	{
		NumLevels = FMath::Min(NumLevels, N);
	}
	C.MaxLevel = FMath::Max(0, NumLevels - 1);

	static const auto* GIMethod = IConsoleManager::Get().FindTConsoleVariableDataInt(TEXT("r.DynamicGlobalIlluminationMethod"));
	C.bLumen = DoesPlatformSupportLumenGI(GMaxRHIShaderPlatform) && GIMethod && GIMethod->GetValueOnAnyThread() == 1;
	C.bVirtualShadowMaps = DoesPlatformSupportVirtualShadowMaps(GMaxRHIShaderPlatform);
	// Project and GPU allow it (r.RayTracing + r.RayTracing.EnableOnDemand, DXR); switched on per preset at runtime.
	C.bHardwareRayTracing = GIsRHIInitialized && IsRayTracingAllowed();
	return C;
}

const FRixeBenchmarkResult* FRixeBenchmarkReport::Find(ERixeGraphicsPreset Preset) const
{
	return Results.FindByPredicate([Preset](const FRixeBenchmarkResult& R) { return R.Preset == Preset; });
}

FRixeBenchmarkResult FRixeGraphicsRules::MeasureFrames(ERixeGraphicsPreset Preset, const TArray<double>& FrameMs)
{
	FRixeBenchmarkResult R;
	R.Preset = Preset;
	R.Frames = FrameMs.Num();
	if (FrameMs.Num() == 0)
	{
		return R;
	}
	TArray<double> Sorted = FrameMs;
	Sorted.Sort();
	double Sum = 0.0;
	for (const double F : FrameMs)
	{
		Sum += F;
	}
	const double Avg = Sum / FrameMs.Num();
	const double P99 = Sorted[FMath::Min(Sorted.Num() - 1, FMath::FloorToInt(Sorted.Num() * 0.99))];
	R.AvgFps = Avg > 0.0 ? static_cast<float>(1000.0 / Avg) : 0.f;
	R.Low1Fps = P99 > 0.0 ? static_cast<float>(1000.0 / P99) : 0.f;
	R.WorstFrameMs = static_cast<float>(Sorted.Last());
	return R;
}

ERixeGraphicsPreset FRixeGraphicsRules::RecommendPreset(const FRixeBenchmarkReport& Report, float TargetFps)
{
	ERixeGraphicsPreset Best = ERixeGraphicsPreset::UltraPerformance;
	for (const FRixeBenchmarkResult& R : Report.Results)
	{
		const bool bMeets = R.Frames > 0 && R.AvgFps >= TargetFps && R.Low1Fps >= TargetFps * RecommendLowRatio;
		if (bMeets && R.Preset < ERixeGraphicsPreset::Custom && R.Preset > Best)
		{
			Best = R.Preset;
		}
	}
	return Best;
}

// ---------------------------------------------------------------------------------------------------------------
// State

void FRixeGraphicsState::ResetToDefault()
{
	Preset = ERixeGraphicsPreset::Balanced;
	CustomName.Empty();
	Values = FRixeGraphicsRules::PresetValues(ERixeGraphicsPreset::Balanced);
	CustomConfigs.Reset();
	LastBenchmark = FRixeBenchmarkReport();
	PreviousBenchmark = FRixeBenchmarkReport();
	InterfaceSize = FRixeGraphicsRules::NormalInterfaceSize;
	bSprintToggle = false;
	bReducedMotion = false;
	bFramePacingConfigured = false;
	FrameRateLimit = 0;
	MenuFrameRateLimit = 0;
	bVSync = false;
	bFrameGeneration = false;
	Upscaler = ERixeUpscaler::Unreal;
	Reflex = ERixeReflex::Off;
}

int32 FRixeGraphicsRules::CleanInterfaceSize(int32 Percent)
{
	const int32 Inside = FMath::Clamp(Percent, MinInterfaceSize, MaxInterfaceSize);
	return FMath::DivideAndRoundNearest(Inside, InterfaceSizeStep) * InterfaceSizeStep;
}

int32 FRixeGraphicsRules::CleanFrameRateLimit(int32 Fps)
{
	return Fps <= 0 ? 0 : FMath::Clamp(Fps, 30, 360);
}

void FRixeGraphicsState::AddBenchmark(const FRixeBenchmarkReport& Report)
{
	PreviousBenchmark = LastBenchmark;
	LastBenchmark = Report;
}

void FRixeGraphicsState::SelectPreset(ERixeGraphicsPreset InPreset)
{
	if (InPreset == ERixeGraphicsPreset::Custom)
	{
		SelectCustomValues(Values);	// keeps the current values as the starting point
		return;
	}
	Preset = InPreset;
	CustomName.Empty();
	Values = FRixeGraphicsRules::PresetValues(InPreset);
}

void FRixeGraphicsState::SelectCustomValues(const FRixeGraphicsValues& InValues)
{
	Preset = ERixeGraphicsPreset::Custom;
	CustomName.Empty();
	Values = InValues;
}

int32 FRixeGraphicsState::FindCustomConfig(const FString& Name) const
{
	const FString T = Name.TrimStartAndEnd();
	return CustomConfigs.IndexOfByPredicate([&T](const FRixeGraphicsCustomConfig& C) { return C.Name.Equals(T, ESearchCase::IgnoreCase); });
}

bool FRixeGraphicsState::SelectCustomConfig(const FString& Name)
{
	const int32 I = FindCustomConfig(Name);
	if (I == INDEX_NONE)
	{
		return false;
	}
	Preset = ERixeGraphicsPreset::Custom;
	CustomName = CustomConfigs[I].Name;
	Values = CustomConfigs[I].Values;
	return true;
}

bool FRixeGraphicsState::SaveCustomConfig(const FString& Name, const FRixeGraphicsValues& InValues, FString& OutError)
{
	const FString Clean = FRixeGraphicsRules::CleanCustomName(Name);
	if (Clean.IsEmpty())
	{
		OutError = FString::Format(*NSLOCTEXT("RixeGraphicsPresets", "LabelInvalidName10CharactersLettersDi211", "Nom invalide (1 à {0} caractères : lettres, chiffres, espace, - _ ' .).").ToString(), {FString::FromInt(FRixeGraphicsRules::MaxCustomNameLength)});
		return false;
	}
	const int32 I = FindCustomConfig(Clean);
	if (I != INDEX_NONE)
	{
		CustomConfigs[I].Values = InValues;	// overwrite keeps the existing spelling
		return true;
	}
	if (CustomConfigs.Num() >= FRixeGraphicsRules::MaxCustomConfigs)
	{
		OutError = FString::Format(*NSLOCTEXT("RixeGraphicsPresets", "LabelMaximumOf0Configurations212", "{0} configurations au maximum.").ToString(), {FString::FromInt(FRixeGraphicsRules::MaxCustomConfigs)});
		return false;
	}
	FRixeGraphicsCustomConfig& C = CustomConfigs.AddDefaulted_GetRef();
	C.Name = Clean;
	C.Values = InValues;
	return true;
}

bool FRixeGraphicsState::RenameCustomConfig(const FString& OldName, const FString& NewName, FString& OutError)
{
	const int32 I = FindCustomConfig(OldName);
	if (I == INDEX_NONE)
	{
		OutError = NSLOCTEXT("RixeGraphicsPanel", "LabelConfigurationNotFound185", "Configuration introuvable.").ToString();
		return false;
	}
	const FString Clean = FRixeGraphicsRules::CleanCustomName(NewName);
	if (Clean.IsEmpty())
	{
		OutError = NSLOCTEXT("RixeGraphicsPresets", "LabelInvalidName213", "Nom invalide.").ToString();
		return false;
	}
	const int32 Other = FindCustomConfig(Clean);
	if (Other != INDEX_NONE && Other != I)
	{
		OutError = NSLOCTEXT("RixeGraphicsPresets", "LabelNameAlreadyInUse214", "Ce nom existe déjà.").ToString();
		return false;
	}
	if (CustomName.Equals(CustomConfigs[I].Name, ESearchCase::IgnoreCase))
	{
		CustomName = Clean;
	}
	CustomConfigs[I].Name = Clean;
	return true;
}

bool FRixeGraphicsState::DeleteCustomConfig(const FString& Name)
{
	const int32 I = FindCustomConfig(Name);
	if (I == INDEX_NONE)
	{
		return false;
	}
	if (CustomName.Equals(CustomConfigs[I].Name, ESearchCase::IgnoreCase))
	{
		CustomName.Empty();	// the values stay active as unsaved custom values
	}
	CustomConfigs.RemoveAt(I);
	return true;
}

FString FRixeGraphicsState::ToJson() const
{
	TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	Root->SetNumberField(TEXT("Version"), 1);
	Root->SetStringField(TEXT("Preset"), PresetKey(Preset));
	Root->SetStringField(TEXT("CustomName"), CustomName);
	Root->SetObjectField(TEXT("Values"), ValuesToJson(Values));
	Root->SetNumberField(TEXT("InterfaceSize"), InterfaceSize);
	Root->SetBoolField(TEXT("SprintToggle"), bSprintToggle);
	Root->SetBoolField(TEXT("ReducedMotion"), bReducedMotion);
	Root->SetNumberField(TEXT("MenuFrameRateLimit"), MenuFrameRateLimit);
	if (bFramePacingConfigured)
	{
		Root->SetNumberField(TEXT("FrameRateLimit"), FRixeGraphicsRules::CleanFrameRateLimit(FrameRateLimit));
		Root->SetBoolField(TEXT("VSync"), bVSync);
	}
	Root->SetBoolField(TEXT("FrameGeneration"), bFrameGeneration);
	Root->SetStringField(TEXT("Upscaler"), Upscaler == ERixeUpscaler::FSR ? TEXT("FSR") : Upscaler == ERixeUpscaler::XeSS ? TEXT("XeSS") : TEXT("Unreal"));
	Root->SetStringField(TEXT("Reflex"), Reflex == ERixeReflex::Boost ? TEXT("Boost") : Reflex == ERixeReflex::On ? TEXT("On") : TEXT("Off"));
	TArray<TSharedPtr<FJsonValue>> List;
	for (const FRixeGraphicsCustomConfig& C : CustomConfigs)
	{
		TSharedRef<FJsonObject> O = MakeShared<FJsonObject>();
		O->SetStringField(TEXT("Name"), C.Name);
		O->SetObjectField(TEXT("Values"), ValuesToJson(C.Values));
		List.Add(MakeShared<FJsonValueObject>(O));
	}
	Root->SetArrayField(TEXT("Custom"), List);
	if (LastBenchmark.IsValid() || PreviousBenchmark.IsValid())
	{
		TSharedRef<FJsonObject> Bench = MakeShared<FJsonObject>();
		if (LastBenchmark.IsValid())
		{
			Bench->SetObjectField(TEXT("Last"), BenchmarkToJson(LastBenchmark));
		}
		if (PreviousBenchmark.IsValid())
		{
			Bench->SetObjectField(TEXT("Previous"), BenchmarkToJson(PreviousBenchmark));
		}
		Root->SetObjectField(TEXT("Benchmark"), Bench);
	}

	FString Out;
	const TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Out);
	FJsonSerializer::Serialize(Root, Writer);
	return Out;
}

bool FRixeGraphicsState::FromJson(const FString& Json)
{
	TSharedPtr<FJsonObject> Root;
	if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Root) || !Root.IsValid() || !SupportsGraphicsVersion(Root))
	{
		return false;
	}
	FString Key;
	ERixeGraphicsPreset P = ERixeGraphicsPreset::Balanced;
	bool bKnown = false;
	if (Root->TryGetStringField(TEXT("Preset"), Key))
	{
		for (uint8 I = 0; I <= static_cast<uint8>(ERixeGraphicsPreset::Custom); ++I)
		{
			if (Key == PresetKey(static_cast<ERixeGraphicsPreset>(I)))
			{
				P = static_cast<ERixeGraphicsPreset>(I);
				bKnown = true;
			}
		}
	}
	FRixeGraphicsValues V;
	if (!bKnown || !ValuesFromJson(Root->GetObjectField(TEXT("Values")), V))
	{
		return false;
	}

	TArray<FRixeGraphicsCustomConfig> Configs;
	const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
	if (Root->TryGetArrayField(TEXT("Custom"), List))
	{
		for (const TSharedPtr<FJsonValue>& Item : *List)
		{
			const TSharedPtr<FJsonObject>* O = nullptr;
			FRixeGraphicsCustomConfig C;
			FString Name;
			if (Item->TryGetObject(O) && (*O)->TryGetStringField(TEXT("Name"), Name) && ValuesFromJson((*O)->GetObjectField(TEXT("Values")), C.Values))
			{
				C.Name = FRixeGraphicsRules::CleanCustomName(Name);
				const bool bDuplicate = Configs.ContainsByPredicate([&C](const FRixeGraphicsCustomConfig& E) { return E.Name.Equals(C.Name, ESearchCase::IgnoreCase); });
				if (!C.Name.IsEmpty() && !bDuplicate && Configs.Num() < FRixeGraphicsRules::MaxCustomConfigs)
				{
					Configs.Add(C);
				}
			}
		}
	}

	LastBenchmark = FRixeBenchmarkReport();
	PreviousBenchmark = FRixeBenchmarkReport();
	const TSharedPtr<FJsonObject>* Bench = nullptr;
	if (Root->TryGetObjectField(TEXT("Benchmark"), Bench))
	{
		const TSharedPtr<FJsonObject>* Run = nullptr;
		if ((*Bench)->TryGetObjectField(TEXT("Last"), Run))
		{
			LastBenchmark = BenchmarkFromJson(*Run);
		}
		if ((*Bench)->TryGetObjectField(TEXT("Previous"), Run))
		{
			PreviousBenchmark = BenchmarkFromJson(*Run);
		}
	}

	Preset = P;
	// A preset always takes its current table values (a later tuning reaches players who kept the preset).
	Values = P == ERixeGraphicsPreset::Custom ? V : FRixeGraphicsRules::PresetValues(P);
	CustomConfigs = MoveTemp(Configs);
	int32 Size = FRixeGraphicsRules::NormalInterfaceSize;	// absent in files written before 22 Dec 2026
	Root->TryGetNumberField(TEXT("InterfaceSize"), Size);
	InterfaceSize = FRixeGraphicsRules::CleanInterfaceSize(Size);
	bSprintToggle = false;	// absent in files written before 22 Dec 2026
	Root->TryGetBoolField(TEXT("SprintToggle"), bSprintToggle);
	bReducedMotion = false;
	Root->TryGetBoolField(TEXT("ReducedMotion"), bReducedMotion);
	MenuFrameRateLimit = 0;
	Root->TryGetNumberField(TEXT("MenuFrameRateLimit"), MenuFrameRateLimit);
	MenuFrameRateLimit = FRixeGraphicsRules::CleanFrameRateLimit(MenuFrameRateLimit);
	FrameRateLimit = 0;
	bVSync = false;
	bFramePacingConfigured = Root->TryGetNumberField(TEXT("FrameRateLimit"), FrameRateLimit) && Root->TryGetBoolField(TEXT("VSync"), bVSync);
	FrameRateLimit = bFramePacingConfigured ? FRixeGraphicsRules::CleanFrameRateLimit(FrameRateLimit) : 0;
	bVSync = bFramePacingConfigured && bVSync;
	FString Mode;
	bFrameGeneration = false;
	Root->TryGetBoolField(TEXT("FrameGeneration"), bFrameGeneration);
	FString Provider;
	Root->TryGetStringField(TEXT("Upscaler"), Provider);
	Upscaler = Provider == TEXT("FSR") ? ERixeUpscaler::FSR : Provider == TEXT("XeSS") ? ERixeUpscaler::XeSS : ERixeUpscaler::Unreal;
	Root->TryGetStringField(TEXT("Reflex"), Mode);
	Reflex = Mode == TEXT("Boost") ? ERixeReflex::Boost : Mode == TEXT("On") ? ERixeReflex::On : ERixeReflex::Off;
	CustomName.Empty();
	FString Name;
	if (P == ERixeGraphicsPreset::Custom && Root->TryGetStringField(TEXT("CustomName"), Name) && FindCustomConfig(Name) != INDEX_NONE)
	{
		CustomName = CustomConfigs[FindCustomConfig(Name)].Name;
	}
	return true;
}

bool FRixeGraphicsState::Load(const FString& Path)
{
	bKeepFile = false;
	FString Json;
	const EGfxFileRead MainRead = ReadGraphicsFile(Path, Json);
	if (MainRead == EGfxFileRead::Protected)
	{
		// Never move or replace a file that cannot be read safely or belongs to an unsupported version.
		UE_LOG(LogRixeGraphics, Warning, TEXT("Graphics settings cannot be read safely: file preserved for this session."));
		ResetToDefault();
		bKeepFile = true;
		return false;
	}
	if (MainRead == EGfxFileRead::Readable)
	{
		if (FromJson(Json))
		{
			return true;
		}
		// Rename damaged data, rather than doing another unbounded read to keep a copy.
		const FString Kept = RixeSaveFile::MoveAside(Path, TEXT("corrupt"));
		UE_LOG(LogRixeGraphics, Warning, TEXT("Damaged graphics settings file, kept as '%s'."), *FPaths::GetCleanFilename(Kept));
		bKeepFile = Kept.IsEmpty();
	}
	const EGfxFileRead BackupRead = ReadGraphicsFile(GraphicsBackupPath(Path), Json);
	if (BackupRead == EGfxFileRead::Readable && FromJson(Json))
	{
		UE_LOG(LogRixeGraphics, Warning, TEXT("Graphics settings restored from the last valid copy."));
		return true;
	}
	bKeepFile |= BackupRead == EGfxFileRead::Protected;
	ResetToDefault();
	return false;
}

bool FRixeGraphicsState::Save(const FString& Path) const
{
	if (bKeepFile)
	{
		return false;
	}
	const FString NewJson = ToJson();
	if (FTCHARToUTF8(*NewJson).Length() > MaxGraphicsStateBytes)
	{
		return false;
	}
	// A caller can create a state and save without loading first, or a file may have changed.
	// Recheck both destinations to guard against downgrading an unsupported format or
	// rotating a file too large to read. Reuse the exact bounded bytes, not a second file read.
	FString Old, BackupJson;
	TArray<uint8> OldBytes;
	const EGfxFileRead MainRead = ReadGraphicsFile(Path, Old, &OldBytes);
	const EGfxFileRead BackupRead = ReadGraphicsFile(GraphicsBackupPath(Path), BackupJson);
	if (MainRead == EGfxFileRead::Protected || BackupRead == EGfxFileRead::Protected)
	{
		return false;
	}
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path), true);
	FRixeGraphicsState Check;
	if (MainRead == EGfxFileRead::Readable && Check.FromJson(Old)
		&& !RixeSaveFile::Write(GraphicsBackupPath(Path), OldBytes))
	{
		return false;
	}
	return RixeSaveFile::WriteText(Path, NewJson);
}

// ---------------------------------------------------------------------------------------------------------------
// Subsystem

bool URixeGraphicsSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	return !IsRunningDedicatedServer() && Super::ShouldCreateSubsystem(Outer);
}

FString URixeGraphicsSubsystem::StatePath()
{
	return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("RixeLocal"), TEXT("graphics.json"));
}

static void ApplyFrameGeneration(bool bEnable);

void URixeGraphicsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	if (UGameViewportSubsystem* Viewport = UGameViewportSubsystem::Get())
	{
		WidgetAddedHandle = Viewport->OnWidgetAdded.AddUObject(this, &URixeGraphicsSubsystem::HandleWidgetAdded);
		WidgetRemovedHandle = Viewport->OnWidgetRemoved.AddUObject(this, &URixeGraphicsSubsystem::HandleWidgetRemoved);
	}
	Caps = FRixeGraphicsCaps::Detect();
	const bool bLoaded = State.Load(StatePath());
	if (GIsEditor)
	{
		// In the editor (PIE) the scalability belongs to the editor: only an explicit choice applies it.
		Applied = FRixeGraphicsRules::Resolve(State.Values, Caps, Fallbacks);
		return;
	}
	UE_LOG(LogRixeGraphics, Log, TEXT("Graphics: %s (%s), %d saved configuration(s)"), *GetActive().DisplayName,
		bLoaded ? TEXT("saved choice") : TEXT("first start, default preset"), State.CustomConfigs.Num());
	// Standalone creates the game instance during UGameEngine::Init. Until it returns,
	// ApplyNonResolutionSettings skips scalability and SaveSettings persists the old levels.
	if (GEngine && !GEngine->IsInitialized())
	{
		Applied = FRixeGraphicsRules::Resolve(State.Values, Caps, Fallbacks);
		FCoreDelegates::GetOnPostEngineInit().AddWeakLambda(this, [this]()
		{
			RestoreDisplay();
			ApplyAndSave();
			if (State.bFrameGeneration)
			{
				// The swap chain presenter is attached at first draw, after post-engine init.
				FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this, Frames = 0](float) mutable
				{
					if (!State.bFrameGeneration || Bench.IsValid() || FrameGenerationEnabled()) return false;
					if (!HasFrameGeneration()) return ++Frames < 120;
					ApplyFrameGeneration(true);
					return false;
				}));
			}
		});
		return;
	}
	RestoreDisplay();
	ApplyAndSave();
}

FRixeDisplayChange URixeGraphicsSubsystem::MakeDisplayChange()
{
	// Shown without going through the settings object. In a window the engine still copies the new size there and
	// confirms it (UGameEngine::OnViewportResized): the ticker of TryDisplay puts the old mode back, so that a save
	// made during the attempt still writes the old one.
	auto Show = [](const FRixeDisplayMode& Mode)
	{
		const UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings();
		UGameUserSettings::RequestResolutionChange(Mode.Size.X, Mode.Size.Y, Mode.Window, false,
			Settings ? Settings->GetClosestMonitorIndex() : INDEX_NONE);
	};
	auto Save = [](const FRixeDisplayMode& Mode)
	{
		if (UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings())
		{
			Settings->SetScreenResolution(Mode.Size);
			Settings->SetFullscreenMode(Mode.Window);
			Settings->ApplyResolutionSettings(false);
			Settings->ConfirmVideoMode();
			Settings->SaveSettings();
		}
	};
	return FRixeDisplayChange(FPaths::Combine(FPaths::GetPath(StatePath()), TEXT("display-before.txt")), Show, Save);
}

FRixeDisplayMode URixeGraphicsSubsystem::CurrentDisplay()
{
	FRixeDisplayMode Mode;
	Mode.Window = GSystemResolution.WindowMode;
	Mode.Size = FIntPoint(GSystemResolution.ResX, GSystemResolution.ResY);
	const FViewport* Viewport = GEngine && GEngine->GameViewport ? GEngine->GameViewport->Viewport : nullptr;
	if (Mode.Window != EWindowMode::Fullscreen && Viewport && Viewport->GetSizeXY().GetMin() > 0)
	{
		Mode.Size = Viewport->GetSizeXY();	// a window dragged by its border, or the whole screen
	}
	return Mode;
}

bool URixeGraphicsSubsystem::TryDisplay(const FRixeDisplayMode& Wanted)
{
	// In the editor the window belongs to the editor.
	const FRixeDisplayMode Working = CurrentDisplay();
	if (GIsEditor || Bench.IsValid() || !Display.Try(Working, Wanted, FPlatformTime::Seconds()))
	{
		return false;
	}
	UE_LOG(LogRixeGraphics, Log, TEXT("Display: trying %s, was %s"), *Wanted.ToString(), *Working.ToString());
	// Core ticker: runs in real time, also while the game is paused by the menu.
	DisplayTicker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this, Working](float)
	{
		if (Display.Tick(FPlatformTime::Seconds()))
		{
			DisplayTicker.Reset();
			EndDisplayChange(TEXT("no answer, old display back"));
			return false;
		}
		UGameUserSettings* Settings = UGameUserSettings::GetGameUserSettings();
		if (Settings && (Settings->GetScreenResolution() != Working.Size || Settings->GetFullscreenMode() != Working.Window))
		{
			Settings->SetScreenResolution(Working.Size);
			Settings->SetFullscreenMode(Working.Window);
			Settings->ConfirmVideoMode();	// only the values: the window keeps the mode being tried
		}
		return true;
	}));
	RefreshPanel();
	return true;
}

void URixeGraphicsSubsystem::KeepDisplay()
{
	if (Display.Keep())
	{
		EndDisplayChange(TEXT("new display kept"));
	}
}

void URixeGraphicsSubsystem::RevertDisplay()
{
	if (Display.Revert())
	{
		EndDisplayChange(TEXT("refused, old display back"));
	}
}

void URixeGraphicsSubsystem::EndDisplayChange(const TCHAR* Result)
{
	UE_LOG(LogRixeGraphics, Log, TEXT("Display: %s"), Result);
	if (DisplayTicker.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(DisplayTicker);
		DisplayTicker.Reset();
	}
	RefreshPanel();
}

void URixeGraphicsSubsystem::RestoreDisplay()
{
	if (Display.RestoreAfterStop())
	{
		UE_LOG(LogRixeGraphics, Warning, TEXT("Display: the last run ended during an attempt, old display back"));
	}
}

namespace
{
	// TSR costs about 5 ms of GPU time more than temporal AA on the reference GTX 1070 (issue 251), so the low
	// anti-aliasing levels (Ultra performance to Balanced) use temporal AA; higher levels keep TSR.
	void SyncAntiAliasingMethod(const FRixeGraphicsValues& V)
	{
		if (IConsoleVariable* CVar = IConsoleManager::Get().FindConsoleVariable(TEXT("r.AntiAliasingMethod")))
		{
			const int32 Method = V.Reconstruction == 1 ? 2 : V.Reconstruction == 2 ? 4 :
				FRixeGraphicsRules::AntiAliasingMethod(V.AntiAliasing);
			const EConsoleVariableFlags SetBy = static_cast<EConsoleVariableFlags>(CVar->GetFlags() & ECVF_SetByMask);
			if (CVar->GetInt() != Method)
			{
				// The prototype game instance sets it from the console: write at that priority or the call is ignored.
				CVar->Set(Method, FMath::Max(SetBy, ECVF_SetByCode));
			}
			UE_LOG(LogRixeGraphics, Log, TEXT("Image r.AntiAliasingMethod requested=%d actual=%d"), Method, CVar->GetInt());
		}
	}

	// Restore the actual tier even when the group index did not change.
	// Keep scalability priority so another quality change can still update these CVars.
	void SyncImageOptions(const FRixeGraphicsValues& V)
	{
		auto Tier = [](const TCHAR* Group, int32 Level, const TCHAR* Key, int32 Override)
		{
			if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(Key))
			{
				const FString Section = FString(Group) + TEXT("@") + (Level == 4 ? FString(TEXT("Cine")) : FString::FromInt(Level));
				int32 Value = Override;
				if (Override == INDEX_NONE && !GConfig->GetInt(*Section, Key, Value, GScalabilityIni))
				{
					UE_LOG(LogRixeGraphics, Warning, TEXT("Missing %s in %s"), Key, *Section);
					return;
				}
				if (Var->GetInt() != Value) { Var->Set(Value, ECVF_SetByScalability); }
				UE_LOG(LogRixeGraphics, Log, TEXT("Image %s requested=%d actual=%d"), Key, Value, Var->GetInt());
			}
		};
		Tier(TEXT("ShadowQuality"), V.Shadows, TEXT("r.ShadowQuality"), V.Shadows == 0 ? 0 : INDEX_NONE);
		Tier(TEXT("TextureQuality"), V.Textures, TEXT("r.MaxAnisotropy"), V.Anisotropy ? 1 << V.Anisotropy : INDEX_NONE);
		Tier(TEXT("PostProcessQuality"), V.PostProcess, TEXT("r.AmbientOcclusionLevels"), V.Occlusion ? 0 : INDEX_NONE);
		Tier(TEXT("PostProcessQuality"), V.PostProcess, TEXT("r.MotionBlurQuality"), V.Blur ? 3 : 0);
	}

	// The view-distance sections of DefaultScalability.ini also hold this variable (the cooker reads the supported levels
	// there); code outranks them, so the weapons follow the materials level alone.
	void SyncWeaponDetail(const FRixeGraphicsValues& V)
	{
		if (IConsoleVariable* CVar = IConsoleManager::Get().FindConsoleVariable(TEXT("r.StaticMesh.MinLodQualityLevel")))
		{
			const EConsoleVariableFlags SetBy = static_cast<EConsoleVariableFlags>(CVar->GetFlags() & ECVF_SetByMask);
			const int32 Level = FRixeGraphicsRules::WeaponDetail(V);
			if (CVar->GetInt() != Level || SetBy < ECVF_SetByCode)
			{
				CVar->Set(Level, FMath::Max(SetBy, ECVF_SetByCode));
			}
		}
	}

	// The prototype BP_RixeGameInstance.ApplyGraphicsPrefs runs before this subsystem and sets the Lumen switches from
	// the console, which outranks the scalability groups. When that happened, set them again (same priority) to what
	// the resolved GI / reflection levels mean, so the active preset really decides (BaseScalability.ini values).
	void SyncLumenOverrides(const FRixeGraphicsValues& V)
	{
		const TPair<const TCHAR*, bool> Switches[] =
		{
			{ TEXT("r.Lumen.DiffuseIndirect.Allow"), V.GlobalIllumination >= 1 },
			{ TEXT("r.Lumen.Reflections.Allow"), V.Reflections >= 2 },
		};
		for (const auto& Sw : Switches)
		{
			IConsoleVariable* CVar = IConsoleManager::Get().FindConsoleVariable(Sw.Key);
			if (!CVar)
			{
				continue;
			}
			const EConsoleVariableFlags SetBy = static_cast<EConsoleVariableFlags>(CVar->GetFlags() & ECVF_SetByMask);
			if (SetBy > ECVF_SetByScalability && CVar->GetInt() != (Sw.Value ? 1 : 0))
			{
				CVar->Set(Sw.Value ? 1 : 0, SetBy);
				UE_LOG(LogRixeGraphics, Log, TEXT("  %s=%d (overrode an earlier console setting)"), Sw.Key, Sw.Value ? 1 : 0);
			}
		}
	}
}

namespace
{
	// Ray tracing runs only while a setting asks for it: r.RayTracing.Enable (needs r.RayTracing.EnableOnDemand)
	// and Lumen's hardware path. Set by code, above the ini and scalability values.
	void ApplyRayTracing(bool bOn)
	{
		for (const TCHAR* Name : { TEXT("r.RayTracing.Enable"), TEXT("r.Lumen.HardwareRayTracing") })
		{
			if (IConsoleVariable* CVar = IConsoleManager::Get().FindConsoleVariable(Name))
			{
				if (CVar->GetInt() != (bOn ? 1 : 0))
				{
					CVar->Set(bOn ? 1 : 0, ECVF_SetByCode);
				}
			}
		}
		// Ultra-of-Ultra: with hardware ray tracing, light every ray hit (GI and reflections) instead of reading the
		// Lumen surface cache. Highest quality the engine offers, and the most expensive.
		if (IConsoleVariable* Mode = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Lumen.HardwareRayTracing.LightingMode")))
		{
			if (Mode->GetInt() != (bOn ? 1 : 0))
			{
				Mode->Set(bOn ? 1 : 0, ECVF_SetByCode);
			}
		}
	}
}

// Benchmark run state (spec 30.2), see StartBenchmark.
struct URixeGraphicsSubsystem::FBenchRun
{
	float Seconds = 6.f;
	int32 Step = 0;				// 0-5: preset being measured
	double StepStart = 0.0;
	TArray<double> Frames;
	FRixeBenchmarkReport Report;
	FTSTicker::FDelegateHandle Ticker;
	// Frame limit and vertical sync, lifted while measuring and put back afterwards.
	struct FSavedCVar { IConsoleVariable* CVar = nullptr; FString Value; };
	TArray<FSavedCVar> Saved;

	// At the priority the variable already has, so the write is always accepted.
	static void Set(IConsoleVariable* CVar, const TCHAR* Value)
	{
		CVar->Set(Value, static_cast<EConsoleVariableFlags>(CVar->GetFlags() & ECVF_SetByMask));
	}

	// To call after every ApplyToEngine: UGameUserSettings writes the player's limit and vsync back each time.
	void Uncap() const
	{
		for (const FSavedCVar& S : Saved)
		{
			Set(S.CVar, TEXT("0"));
		}
	}
	void Restore() const
	{
		for (const FSavedCVar& S : Saved)
		{
			Set(S.CVar, *S.Value);
		}
	}
};

void URixeGraphicsSubsystem::Deinitialize()
{
	FCoreDelegates::GetOnPostEngineInit().RemoveAll(this);
	RevertDisplay();
	if (Bench.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(Bench->Ticker);
		Bench->Restore();
		Bench.Reset();
	}
	CloseGraphicsPanel();
	FrameLimitedMenu.Reset();
	SyncMenuLimit();
	ShowInterfaceSize(FRixeGraphicsRules::NormalInterfaceSize);	// in the editor, the setting outlives the game
	if (UGameViewportSubsystem* Viewport = UGameViewportSubsystem::Get())
	{
		Viewport->OnWidgetAdded.Remove(WidgetAddedHandle);
		Viewport->OnWidgetRemoved.Remove(WidgetRemovedHandle);
	}
	Super::Deinitialize();
}

void URixeGraphicsSubsystem::HandleWidgetAdded(UWidget* Widget, ULocalPlayer* Player)
{
	// The event is engine wide: with several players in the editor, each game only handles its own menu.
	UUserWidget* Menu = Cast<UUserWidget>(Widget);
	if (Menu && Menu->GetGameInstance() == GetGameInstance())
	{
		if (Menu->GetClass()->GetName() == TEXT("WBP_RixeMenu_C"))
		{
			FrameLimitedMenu = Menu;
			SyncMenuLimit();
		}
		AddToMenu(Menu);
	}
}

void URixeGraphicsSubsystem::HandleWidgetRemoved(UWidget* Widget)
{
	// The prototype menu's other graphics options (WBP_RixeMenu.ApplyGfx) may set the Lumen switches again from
	// the console: when the menu closes, the active preset takes them back.
	const UUserWidget* Menu = Cast<UUserWidget>(Widget);
	if (Menu && Menu->GetGameInstance() == GetGameInstance() && Menu->GetClass()->GetName() == TEXT("WBP_RixeMenu_C"))
	{
		if (FrameLimitedMenu.Get() == Menu)
		{
			FrameLimitedMenu.Reset();
			SyncMenuLimit();
		}
		SyncLumenOverrides(Applied);
		SyncAntiAliasingMethod(Applied);
		SyncImageOptions(Applied);
	}
}

namespace
{
	bool GpuSwitch(const TCHAR* Name)
	{
		const IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(Name);
		return Var && Var->GetInt() != 0;
	}

	void SelectUpscaler(ERixeUpscaler Mode, float BaseScale)
	{
		if (GIsEditor || IsRunningDedicatedServer() || IsRunningCommandlet()) return;
		using E = ERixeUpscaler;
		using G = URixeGraphicsSubsystem;
		const E Previous = G::CurrentUpscaler();
		if (!G::SupportsUpscaler(Mode)) Mode = E::Unreal;
		if (Previous == E::Unreal && Mode == E::Unreal) return;

		// Release the current provider before changing resolution or enabling another.
#if defined(RIXE_WITH_FSR)
		auto& Console = IConsoleManager::Get();
		IConsoleVariable* FSR = Console.FindConsoleVariable(TEXT("r.FidelityFX.FSR.Enabled"));
		if (FSR && FSR->GetInt()) FSR->Set(0, ECVF_SetByCode);
#endif
		// Avoid a static DLL import. UE must be able to start with the Intel plugin disabled.
		auto* XeSS = IConsoleManager::Get().FindConsoleVariable(TEXT("r.XeSS.Enabled"));
		if (XeSS && XeSS->GetInt()) XeSS->Set(0, ECVF_SetByCode);
		IConsoleVariable* Scale = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage"));
		Scale->Set(BaseScale, static_cast<EConsoleVariableFlags>(Scale->GetFlags() & ECVF_SetByMask));
		if (Mode == E::XeSS && XeSS && G::CurrentUpscaler() == E::Unreal)
		{
			// XeSS 3.2.2 publishes the SDK's resolution for the configured Quality mode.
			const float Percent = IConsoleManager::Get().FindConsoleVariable(TEXT("r.XeSS.OptimalScreenPercentage"))->GetFloat();
			Scale->Set(Percent, static_cast<EConsoleVariableFlags>(Scale->GetFlags() & ECVF_SetByMask));
			XeSS->Set(1, ECVF_SetByCode);
		}
#if defined(RIXE_WITH_FSR)
		if (Mode == E::FSR && FSR && G::CurrentUpscaler() == E::Unreal)
		{
			Console.FindConsoleVariable(TEXT("r.FidelityFX.FSR.QualityMode"))->Set(1, ECVF_SetByCode);
			FSR->Set(1, ECVF_SetByCode);
		}
#endif
	}
}

bool URixeGraphicsSubsystem::SupportsUpscaler(ERixeUpscaler Mode)
{
	if (Mode == ERixeUpscaler::Unreal) return true;
#if defined(RIXE_WITH_REFLEX)
	if (GIsEditor || IsRunningDedicatedServer() || IsRunningCommandlet() || !GDynamicRHI ||
		RHIGetInterfaceType() != ERHIInterfaceType::D3D12 || !GpuSwitch(TEXT("r.TemporalAA.Upscaler")) ||
		!GpuSwitch(TEXT("r.TemporalAA.Upsampling")) || GpuSwitch(TEXT("r.NGX.DLSS.Enable")) ||
		GpuSwitch(TEXT("r.XeFG.Enabled"))) return false;
	if (Mode == ERixeUpscaler::XeSS)
	{
		auto& Console = IConsoleManager::Get();
		const auto* Quality = Console.FindConsoleVariable(TEXT("r.XeSS.Quality"));
		const auto* Scale = Console.FindConsoleVariable(TEXT("r.XeSS.OptimalScreenPercentage"));
		return FModuleManager::Get().IsModuleLoaded(TEXT("XeSSCore")) && GpuSwitch(TEXT("r.XeSS.Supported"))
			&& Quality && Quality->GetInt() == 3 && Scale && Scale->GetFloat() > 0.f && Scale->GetFloat() < 100.f;
	}
#if defined(RIXE_WITH_FSR)
	if (Mode == ERixeUpscaler::FSR)
	{
		auto* Module = FModuleManager::GetModulePtr<IFFXFSRTemporalUpscalingModule>(TEXT("FFXFSRTemporalUpscaling"));
		if (!Module || !Module->GetTemporalUpscaler() || !Module->IsPlatformSupported(GMaxRHIShaderPlatform)) return false;
		const float Fraction = Module->GetResolutionFraction(1);
		return Fraction > 0.f && Fraction < 1.f;
	}
#endif
#endif
	return false;
}

ERixeUpscaler URixeGraphicsSubsystem::CurrentUpscaler()
{
#if defined(RIXE_WITH_FSR)
	if (GpuSwitch(TEXT("r.FidelityFX.FSR.Enabled"))) return ERixeUpscaler::FSR;
#endif
	if (GpuSwitch(TEXT("r.XeSS.Enabled"))) return ERixeUpscaler::XeSS;
	return ERixeUpscaler::Unreal;
}

void URixeGraphicsSubsystem::SetUpscaler(ERixeUpscaler Mode)
{
	if (!SupportsUpscaler(Mode)) return;
	SelectUpscaler(Mode, Applied.ResolutionScale);
	State.Upscaler = CurrentUpscaler();
	SaveState();
}

void URixeGraphicsSubsystem::ApplyToEngine(const FRixeGraphicsValues& Values, bool bPersist)
{
	if (GEngine)
	{
		if (UGameUserSettings* S = GEngine->GetGameUserSettings())
		{
			S->SetViewDistanceQuality(Values.ViewDistance);
			S->SetAntiAliasingQuality(Values.AntiAliasing);
			S->SetShadowQuality(Values.Shadows);
			S->SetGlobalIlluminationQuality(Values.GlobalIllumination);
			S->SetReflectionQuality(Values.Reflections);
			S->SetPostProcessingQuality(Values.PostProcess);
			S->SetTextureQuality(Values.Textures);
			S->SetVisualEffectQuality(Values.Effects);
			S->SetFoliageQuality(Values.Foliage);
			S->SetShadingQuality(Values.Shading);
			S->SetLandscapeQuality(Values.Landscape);
			S->SetResolutionScaleValueEx(Values.ResolutionScale);
			if (State.bFramePacingConfigured)
			{
				S->SetFrameRateLimit(static_cast<float>(State.FrameRateLimit));
				S->SetVSyncEnabled(State.bVSync);
			}
			// Not ApplySettings: resolution, window mode and refresh rate are never changed by a preset.
			S->ApplyNonResolutionSettings();
			if (bPersist)
			{
				S->SaveSettings();
			}
		}
	}
	SyncLumenOverrides(Values);
	SyncAntiAliasingMethod(Values);
	SyncImageOptions(Values);
	if (UWorld* World = GetWorld())
	{
		if (auto* Art = World->GetSubsystem<URixeArtDirection>()) { Art->ApplyImageOptions(Values); }
	}
	SyncWeaponDetail(Values);
	SelectUpscaler(bPersist ? State.Upscaler : ERixeUpscaler::Unreal, Values.ResolutionScale);
	ApplyFrameGeneration(bPersist && State.bFrameGeneration);
	ApplyRayTracing(Values.bHardwareRayTracing);
	SyncMenuLimit();
}

bool URixeGraphicsSubsystem::SaveState()
{
	bSaveFailed = !State.Save(StatePath());
	if (bSaveFailed)
	{
		UE_LOG(LogRixeGraphics, Warning, TEXT("Could not save the graphics choice."));
	}
	return !bSaveFailed;
}

bool URixeGraphicsSubsystem::HasFrameGeneration()
{
#if defined(RIXE_WITH_FSR)
	if (GIsEditor || IsRunningDedicatedServer() || IsRunningCommandlet() || !GDynamicRHI ||
		RHIGetInterfaceType() != ERHIInterfaceType::D3D12 || GMaxRHIFeatureLevel < ERHIFeatureLevel::SM6 ||
		!GEngine || !GEngine->GameViewport || !GEngine->GameViewport->Viewport ||
		GpuSwitch(TEXT("r.FidelityFX.FI.OverrideSwapChainDX12")) || GpuSwitch(TEXT("r.XeFG.Enabled")) ||
		GpuSwitch(TEXT("r.XeFG.OverrideSwapChain")) || GpuSwitch(TEXT("r.Streamline.DLSSG.Enable"))) return false;

	// The RHI fallback only reports timings when a presenter exists for the actual game viewport.
	auto* Module = FModuleManager::GetModulePtr<IFFXFrameInterpolationModule>(TEXT("FFXFrameInterpolation"));
	float Ms, FPS;
	return Module && Module->GetImpl() && Module->GetImpl()->GetAverageFrameTimes(Ms, FPS);
#else
	return false;
#endif
}

bool URixeGraphicsSubsystem::FrameGenerationEnabled()
{
	return GpuSwitch(TEXT("r.FidelityFX.FI.Enabled"));
}

static void ApplyFrameGeneration(bool bEnable)
{
#if defined(RIXE_WITH_FSR)
	if (GIsEditor || IsRunningDedicatedServer() || IsRunningCommandlet()) return;
	if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(TEXT("r.FidelityFX.FI.Enabled")))
	{
		Var->Set(bEnable && URixeGraphicsSubsystem::HasFrameGeneration() ? 1 : 0, ECVF_SetByCode);
	}
#endif
}

void URixeGraphicsSubsystem::SetFrameGeneration(bool bEnable)
{
	if (bEnable && !HasFrameGeneration()) return;
	ApplyFrameGeneration(bEnable);
	State.bFrameGeneration = FrameGenerationEnabled();
	SaveState();
}

bool URixeGraphicsSubsystem::HasReflex()
{
#if defined(RIXE_WITH_REFLEX)
	return !GIsEditor && !IsRunningDedicatedServer() && !IsRunningCommandlet() && GDynamicRHI
		&& (RHIGetInterfaceType() == ERHIInterfaceType::D3D12 || RHIGetInterfaceType() == ERHIInterfaceType::D3D11)
		&& IsRHIDeviceNVIDIA() && !GpuSwitch(TEXT("r.XeLL.Enabled"))
		&& UReflexBlueprintLibrary::GetReflexAvailable();
#else
	return false;
#endif
}

ERixeReflex URixeGraphicsSubsystem::CurrentReflex()
{
#if defined(RIXE_WITH_REFLEX)
	if (HasReflex())
	{
		// GetReflexMode reads the first handler even when it is an unavailable XeLL handler.
		for (auto* Handler : IModularFeatures::Get().GetModularFeatureImplementations<IMaxTickRateHandlerModule>(
			IMaxTickRateHandlerModule::GetModularFeatureName()))
		{
			if (!Handler->GetAvailable() || !Handler->GetEnabled()) continue;
			switch (static_cast<EReflexMode>(Handler->GetFlags()))
			{
			case EReflexMode::EnabledPlusBoost: return ERixeReflex::Boost;
			case EReflexMode::Enabled: return ERixeReflex::On;
			default: break;
			}
		}
	}
#endif
	return ERixeReflex::Off;
}

static void ApplyReflex(ERixeReflex Mode)
{
#if defined(RIXE_WITH_REFLEX)
	if (URixeGraphicsSubsystem::HasReflex())
	{
		UReflexBlueprintLibrary::SetReflexMode(Mode == ERixeReflex::Boost ? EReflexMode::EnabledPlusBoost :
			Mode == ERixeReflex::On ? EReflexMode::Enabled : EReflexMode::Disabled);
		UE_LOG(LogRixeGraphics, Log, TEXT("Reflex requested: %d"), static_cast<int32>(Mode));
	}
#endif
}

void URixeGraphicsSubsystem::SetReflex(ERixeReflex Mode)
{
	if (HasReflex())
	{
		ApplyReflex(Mode);
		State.Reflex = Mode;
		SaveState();
	}
}

void URixeGraphicsSubsystem::ApplyAndSave()
{
	Caps = FRixeGraphicsCaps::Detect();
	Applied = FRixeGraphicsRules::Resolve(State.Values, Caps, Fallbacks);
	ApplyToEngine(Applied, true);
	ApplyReflex(State.Reflex);
	ShowInterfaceSize(State.InterfaceSize);
	RefreshMenuLabel();
	RefreshQuickFramePacing();
	SaveState();
	OnSettingsApplied.Broadcast();
	UE_LOG(LogRixeGraphics, Log, TEXT("Applied %s: %s"), *GetActive().DisplayName, *Applied.ToString());
	for (const FRixeGraphicsFallback& F : Fallbacks)
	{
		UE_LOG(LogRixeGraphics, Log, TEXT("  %s: %s -> %s (%s)"), *F.Option, *F.Requested, *F.Applied, *F.Reason);
	}
}

// ---------------------------------------------------------------------------------------------------------------
// Benchmark (spec 30.2)


bool URixeGraphicsSubsystem::StartBenchmark(float SecondsPerPreset)
{
	if (Bench.IsValid())
	{
		return false;
	}
	Bench = MakeShared<FBenchRun>();
	Bench->Seconds = FMath::Clamp(SecondsPerPreset, 2.f, 30.f);
	Bench->Report.When = FDateTime::Now();
	Bench->Report.SecondsPerPreset = Bench->Seconds;
	if (const UGameInstance* GI = GetGameInstance())
	{
		if (const UWorld* World = GI->GetWorld())
		{
			Bench->Report.Scene = World->GetMapName();
			Bench->Report.Scene.RemoveFromStart(World->StreamingLevelsPrefix);
		}
		if (const UGameViewportClient* Viewport = GI->GetGameViewportClient())
		{
			FVector2D Size;
			Viewport->GetViewportSize(Size);
			Bench->Report.ResX = FMath::RoundToInt(Size.X);
			Bench->Report.ResY = FMath::RoundToInt(Size.Y);
		}
	}
	for (const TCHAR* Name : { TEXT("t.MaxFPS"), TEXT("r.VSync") })
	{
		if (IConsoleVariable* CVar = IConsoleManager::Get().FindConsoleVariable(Name))
		{
			FBenchRun::FSavedCVar& S = Bench->Saved.AddDefaulted_GetRef();
			S.CVar = CVar;
			S.Value = CVar->GetString();
		}
	}
	UE_LOG(LogRixeGraphics, Log, TEXT("Benchmark started: %s, %dx%d, %.0f s per preset."), *Bench->Report.Scene, Bench->Report.ResX, Bench->Report.ResY, Bench->Seconds);
	Bench->StepStart = FPlatformTime::Seconds();
	Bench->Ticker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float Delta) { return TickBenchmark(Delta); }));
	FRixeGraphicsCaps BenchCaps = FRixeGraphicsCaps::Detect();
	TArray<FRixeGraphicsFallback> Ignored;
	ApplyToEngine(FRixeGraphicsRules::Resolve(FRixeGraphicsRules::PresetValues(ERixeGraphicsPreset::UltraPerformance), BenchCaps, Ignored), false);
	Bench->Uncap();
	return true;
}

bool URixeGraphicsSubsystem::TickBenchmark(float Delta)
{
	if (!Bench.IsValid())
	{
		return false;
	}
	const double Elapsed = FPlatformTime::Seconds() - Bench->StepStart;
	if (Elapsed > BenchmarkWarmUp)
	{
		Bench->Frames.Add(Delta * 1000.0);
	}
	if (Elapsed < BenchmarkWarmUp + Bench->Seconds)
	{
		return true;
	}
	const ERixeGraphicsPreset Done = static_cast<ERixeGraphicsPreset>(Bench->Step);
	const FRixeBenchmarkResult R = FRixeGraphicsRules::MeasureFrames(Done, Bench->Frames);
	Bench->Report.Results.Add(R);
	UE_LOG(LogRixeGraphics, Display, TEXT("BENCH %s: frames=%d avgFPS=%.1f 1%%low=%.1f worstFrame=%.2fms"),
		*FRixeGraphicsRules::DisplayName(Done), R.Frames, R.AvgFps, R.Low1Fps, R.WorstFrameMs);
	++Bench->Step;
	if (Bench->Step >= static_cast<int32>(ERixeGraphicsPreset::Custom))
	{
		FinishBenchmark(true);
		return false;
	}
	Bench->Frames.Reset();
	Bench->StepStart = FPlatformTime::Seconds();
	TArray<FRixeGraphicsFallback> Ignored;
	ApplyToEngine(FRixeGraphicsRules::Resolve(FRixeGraphicsRules::PresetValues(static_cast<ERixeGraphicsPreset>(Bench->Step)), FRixeGraphicsCaps::Detect(), Ignored), false);
	Bench->Uncap();
	return true;
}

void URixeGraphicsSubsystem::CancelBenchmark()
{
	if (Bench.IsValid())
	{
		UE_LOG(LogRixeGraphics, Log, TEXT("Benchmark cancelled."));
		FinishBenchmark(false);
	}
}

void URixeGraphicsSubsystem::FinishBenchmark(bool bCompleted)
{
	const TSharedPtr<FBenchRun> Run = Bench;
	Bench.Reset();
	FTSTicker::GetCoreTicker().RemoveTicker(Run->Ticker);
	Run->Restore();
	if (bCompleted)
	{
		State.AddBenchmark(Run->Report);
		UE_LOG(LogRixeGraphics, Display, TEXT("Benchmark done: recommended at 60 FPS: %s."),
			*FRixeGraphicsRules::DisplayName(FRixeGraphicsRules::RecommendPreset(Run->Report, 60.f)));
	}
	ApplyAndSave();	// the player's own choice, unchanged; also writes the report
	if (Panel.IsValid())
	{
		Panel->Refresh();
	}
	OnBenchmarkFinished.Broadcast();
}

bool URixeGraphicsSubsystem::GetBenchmarkProgress(ERixeGraphicsPreset& OutPreset, float& OutFraction) const
{
	if (!Bench.IsValid())
	{
		return false;
	}
	OutPreset = static_cast<ERixeGraphicsPreset>(Bench->Step);
	const float Per = BenchmarkWarmUp + Bench->Seconds;
	const float InStep = FMath::Clamp(static_cast<float>(FPlatformTime::Seconds() - Bench->StepStart) / Per, 0.f, 1.f);
	OutFraction = (Bench->Step + InStep) / static_cast<float>(ERixeGraphicsPreset::Custom);
	return true;
}

TArray<FRixeGraphicsPresetInfo> URixeGraphicsSubsystem::GetPresets()
{
	TArray<FRixeGraphicsPresetInfo> Out;
	for (uint8 I = 0; I < static_cast<uint8>(ERixeGraphicsPreset::Custom); ++I)
	{
		FRixeGraphicsPresetInfo& Info = Out.AddDefaulted_GetRef();
		Info.Preset = static_cast<ERixeGraphicsPreset>(I);
		Info.DisplayName = FRixeGraphicsRules::DisplayName(Info.Preset);
		Info.Values = FRixeGraphicsRules::PresetValues(Info.Preset);
		Info.bIsDefault = Info.Preset == ERixeGraphicsPreset::Balanced;
	}
	return Out;
}

FRixeGraphicsValues URixeGraphicsSubsystem::GetPresetValues(ERixeGraphicsPreset Preset)
{
	return FRixeGraphicsRules::PresetValues(Preset);
}

FRixeGraphicsActive URixeGraphicsSubsystem::ApplyPreset(ERixeGraphicsPreset Preset)
{
	CancelBenchmark();
	State.SelectPreset(Preset);
	ApplyAndSave();
	return GetActive();
}

FRixeGraphicsActive URixeGraphicsSubsystem::ApplyCustomValues(const FRixeGraphicsValues& Values)
{
	CancelBenchmark();
	State.SelectCustomValues(Values);
	ApplyAndSave();
	return GetActive();
}

bool URixeGraphicsSubsystem::ApplyCustomConfig(const FString& Name, FRixeGraphicsActive& OutActive)
{
	CancelBenchmark();
	if (!State.SelectCustomConfig(Name))
	{
		OutActive = GetActive();
		return false;
	}
	ApplyAndSave();
	OutActive = GetActive();
	return true;
}

FRixeGraphicsActive URixeGraphicsSubsystem::GetActive() const
{
	FRixeGraphicsActive A;
	A.Preset = State.Preset;
	A.CustomName = State.CustomName;
	A.DisplayName = State.CustomName.IsEmpty() ? FRixeGraphicsRules::DisplayName(State.Preset)
		: FString::Printf(TEXT("%s : %s"), *FRixeGraphicsRules::DisplayName(ERixeGraphicsPreset::Custom), *State.CustomName);
	A.Requested = State.Values;
	A.Applied = Applied;
	A.Fallbacks = Fallbacks;
	A.Caps = Caps;
	return A;
}

bool URixeGraphicsSubsystem::SaveCustomConfig(const FString& Name, const FRixeGraphicsValues& Values, FString& OutError)
{
	const FRixeGraphicsState Before = State;
	if (!State.SaveCustomConfig(Name, Values, OutError))
	{
		return false;
	}
	if (!SaveState())
	{
		State = Before;
		OutError = NSLOCTEXT("RixeGraphicsPresets", "LabelCouldNotSaveConfiguration220", "Configuration non enregistrée (écriture impossible).").ToString();
		return false;
	}
	return true;
}

bool URixeGraphicsSubsystem::RenameCustomConfig(const FString& OldName, const FString& NewName, FString& OutError)
{
	const FRixeGraphicsState Before = State;
	if (!State.RenameCustomConfig(OldName, NewName, OutError))
	{
		return false;
	}
	if (!SaveState())
	{
		State = Before;
		OutError = NSLOCTEXT("RixeGraphicsPresets", "LabelCouldNotRenameConfiguration221", "Configuration non renommée (écriture impossible).").ToString();
		return false;
	}
	RefreshMenuLabel();
	return true;
}

bool URixeGraphicsSubsystem::DeleteCustomConfig(const FString& Name)
{
	const FRixeGraphicsState Before = State;
	if (!State.DeleteCustomConfig(Name))
	{
		return false;
	}
	if (!SaveState())
	{
		State = Before;
		return false;
	}
	RefreshMenuLabel();
	return true;
}

void URixeGraphicsSubsystem::ShowInterfaceSize(int32 Percent)
{
	// The game viewport multiplies its own scale (from the window size) by this one, for every widget it holds.
	GetMutableDefault<UUserInterfaceSettings>()->ApplicationScale = FRixeGraphicsRules::CleanInterfaceSize(Percent) / 100.f;
}

void URixeGraphicsSubsystem::SetInterfaceSize(int32 Percent)
{
	State.InterfaceSize = FRixeGraphicsRules::CleanInterfaceSize(Percent);
	ShowInterfaceSize(State.InterfaceSize);
	SaveState();
	UE_LOG(LogRixeGraphics, Log, TEXT("Interface size %d %%"), State.InterfaceSize);
}

void URixeGraphicsSubsystem::SetSprintToggle(bool bToggle)
{
	State.bSprintToggle = bToggle;
	SaveState();
	UE_LOG(LogRixeGraphics, Log, TEXT("Sprint: %s"), bToggle ? TEXT("one press") : TEXT("held key"));
}

void URixeGraphicsSubsystem::SetMotionReduced(bool bReduced)
{
	State.bReducedMotion = bReduced;
	SaveState();
	if (const UGameInstance* Game = GetGameInstance())
	{
		RixePresentation::SoftenHitFrames(*Game, bReduced);
	}
	UE_LOG(LogRixeGraphics, Log, TEXT("Movement of the weapon and damage frame: %s"), bReduced ? TEXT("reduced") : TEXT("normal"));
}

int32 URixeGraphicsSubsystem::GetFrameRateLimit() const
{
	if (State.bFramePacingConfigured)
	{
		return State.FrameRateLimit;
	}
	const UGameUserSettings* S = GEngine ? GEngine->GetGameUserSettings() : nullptr;
	return S ? FMath::RoundToInt(S->GetFrameRateLimit()) : 0;
}

bool URixeGraphicsSubsystem::IsVSyncEnabled() const
{
	const UGameUserSettings* S = GEngine ? GEngine->GetGameUserSettings() : nullptr;
	return State.bFramePacingConfigured ? State.bVSync : S && S->IsVSyncEnabled();
}

int32 URixeGraphicsSubsystem::GetActiveFrameRateLimit() const
{
	static const IConsoleVariable* const Limit = IConsoleManager::Get().FindConsoleVariable(TEXT("t.MaxFPS"));
	return Limit ? FMath::RoundToInt(Limit->GetFloat()) : GetFrameRateLimit();
}

bool URixeGraphicsSubsystem::IsVSyncActive() const
{
	static const IConsoleVariable* const Sync = IConsoleManager::Get().FindConsoleVariable(TEXT("r.VSync"));
	return Sync ? Sync->GetInt() != 0 : IsVSyncEnabled();
}

void URixeGraphicsSubsystem::SyncMenuLimit()
{
	if (!GEngine || Bench.IsValid()) { return; }
	const bool bMenu = FrameLimitedMenu.IsValid() && State.MenuFrameRateLimit > 0;
	if (bMenu || bMenuLimitApplied)
	{
		const int32 GameLimit = GetFrameRateLimit();
		const int32 MenuLimit = GameLimit > 0 ? FMath::Min(GameLimit, State.MenuFrameRateLimit) : State.MenuFrameRateLimit;
		GEngine->SetMaxFPS(static_cast<float>(bMenu ? MenuLimit : GameLimit));
		bMenuLimitApplied = bMenu;
	}
}

void URixeGraphicsSubsystem::SetMenuFrameRateLimit(int32 Limit)
{
	CancelBenchmark();
	State.MenuFrameRateLimit = FRixeGraphicsRules::CleanFrameRateLimit(Limit);
	SyncMenuLimit();
	SaveState();
}

void URixeGraphicsSubsystem::SetFramePacing(int32 Limit, bool bVSync)
{
	CancelBenchmark();
	State.bFramePacingConfigured = true;
	State.FrameRateLimit = FRixeGraphicsRules::CleanFrameRateLimit(Limit);
	State.bVSync = bVSync;
	ApplyAndSave();
	UE_LOG(LogRixeGraphics, Log, TEXT("Frame pacing: requested %d FPS, vsync %d; engine %d FPS, vsync %d"),
		State.FrameRateLimit, State.bVSync, GetActiveFrameRateLimit(), IsVSyncActive());
}

void URixeGraphicsSubsystem::ResetToFirstInstall()
{
	CancelBenchmark();
	State.ResetToDefault();
	State.bFramePacingConfigured = true; // explicit reset also restores engine frame pacing defaults
	State.bKeepFile = false;	// the player asked for everything to go
	ApplyAndSave();
}

void URixeGraphicsSubsystem::ReloadFromDisk()
{
	CancelBenchmark();
	State.Load(StatePath());
	ApplyAndSave();
}

// ---------------------------------------------------------------------------------------------------------------
// Console commands (testing and support; the menu uses the Blueprint API)

namespace
{
	URixeGraphicsSubsystem* FindGraphics(UWorld* World)
	{
		UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
		return GI ? GI->GetSubsystem<URixeGraphicsSubsystem>() : nullptr;
	}

	void LogActive(const FRixeGraphicsActive& A)
	{
		UE_LOG(LogRixeGraphics, Display, TEXT("Active: %s"), *A.DisplayName);
		UE_LOG(LogRixeGraphics, Display, TEXT("  requested: %s"), *A.Requested.ToString());
		UE_LOG(LogRixeGraphics, Display, TEXT("  applied:   %s"), *A.Applied.ToString());
		const Scalability::FQualityLevels E = Scalability::GetQualityLevels();
		UE_LOG(LogRixeGraphics, Display, TEXT("  engine:    ViewDistance=%d AntiAliasing=%d Shadows=%d GI=%d Reflections=%d PostProcess=%d Textures=%d Effects=%d Foliage=%d Shading=%d Landscape=%d ResolutionScale=%.0f%%"),
			E.ViewDistanceQuality, E.AntiAliasingQuality, E.ShadowQuality, E.GlobalIlluminationQuality, E.ReflectionQuality,
			E.PostProcessQuality, E.TextureQuality, E.EffectsQuality, E.FoliageQuality, E.ShadingQuality, E.LandscapeQuality,
			E.ResolutionQuality);
		const IConsoleVariable* LumenGI = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Lumen.DiffuseIndirect.Allow"));
		const IConsoleVariable* LumenRefl = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Lumen.Reflections.Allow"));
		UE_LOG(LogRixeGraphics, Display, TEXT("  cvars:     r.Lumen.DiffuseIndirect.Allow=%d r.Lumen.Reflections.Allow=%d"),
			LumenGI ? LumenGI->GetInt() : -1, LumenRefl ? LumenRefl->GetInt() : -1);
		const IConsoleVariable* Weapons = IConsoleManager::Get().FindConsoleVariable(TEXT("r.StaticMesh.MinLodQualityLevel"));
		UE_LOG(LogRixeGraphics, Display, TEXT("  weapon models: level %d of 4"), Weapons ? Weapons->GetInt() : -1);
		const IConsoleVariable* RTEnable = IConsoleManager::Get().FindConsoleVariable(TEXT("r.RayTracing.Enable"));
		const IConsoleVariable* LumenHWRT = IConsoleManager::Get().FindConsoleVariable(TEXT("r.Lumen.HardwareRayTracing"));
		UE_LOG(LogRixeGraphics, Display, TEXT("  ray tracing: r.RayTracing.Enable=%d r.Lumen.HardwareRayTracing=%d IsRayTracingEnabled=%d"),
			RTEnable ? RTEnable->GetInt() : -1, LumenHWRT ? LumenHWRT->GetInt() : -1, IsRayTracingEnabled() ? 1 : 0);
		UE_LOG(LogRixeGraphics, Display, TEXT("  support: MaxLevel=%d Lumen=%d VirtualShadowMaps=%d HardwareRayTracing=%d"),
			A.Caps.MaxLevel, A.Caps.bLumen, A.Caps.bVirtualShadowMaps, A.Caps.bHardwareRayTracing);
		for (const FRixeGraphicsFallback& F : A.Fallbacks)
		{
			UE_LOG(LogRixeGraphics, Display, TEXT("  replaced %s: %s -> %s (%s)"), *F.Option, *F.Requested, *F.Applied, *F.Reason);
		}
	}

	FAutoConsoleCommandWithWorldAndArgs GfxPresetCmd(
		TEXT("rixe.gfx.Preset"),
		TEXT("rixe.gfx.Preset <0-5|ultraperf|perf|balanced|high|veryhigh|ultra|custom> : applies a graphics preset"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			URixeGraphicsSubsystem* G = FindGraphics(World);
			ERixeGraphicsPreset P;
			if (!G || Args.Num() < 1 || !FRixeGraphicsRules::ParsePreset(Args[0], P))
			{
				UE_LOG(LogRixeGraphics, Warning, TEXT("Usage: rixe.gfx.Preset <0-5|ultraperf|perf|balanced|high|veryhigh|ultra|custom>"));
				return;
			}
			LogActive(G->ApplyPreset(P));
		}));

#if !UE_BUILD_SHIPPING
	// Test-only sweep (not the player benchmark of spec 30.2): applies the six presets one after another, holds each
	// for S seconds (first second ignored), logs average FPS, worst-1% frame time and max frame time, then quits if asked.
	struct FGfxSweep
	{
		TWeakObjectPtr<UWorld> World;
		float Hold = 10.f;
		bool bQuit = false;
		int32 Index = -1;
		double Started = 0.0;
		TArray<double> Frames;
		double GameMs = 0, RenderMs = 0, GpuMs = 0;
		int32 GpuSamples = 0;
		FTSTicker::FDelegateHandle Handle;

		void Next()
		{
			++Index;
			Frames.Reset();
			GameMs = RenderMs = GpuMs = 0;
			GpuSamples = 0;
			Started = FPlatformTime::Seconds();
			if (Index < static_cast<int32>(ERixeGraphicsPreset::Custom))
			{
				if (URixeGraphicsSubsystem* G = FindGraphics(World.Get()))
				{
					LogActive(G->ApplyPreset(static_cast<ERixeGraphicsPreset>(Index)));
				}
			}
		}

		bool Tick(float Delta)
		{
			if (!World.IsValid())
			{
				return false;
			}
			const double Elapsed = FPlatformTime::Seconds() - Started;
			if (Elapsed > 1.0)
			{
				Frames.Add(Delta * 1000.0);
				GameMs += FPlatformTime::ToMilliseconds(GGameThreadTime);
				RenderMs += FPlatformTime::ToMilliseconds(GRenderThreadTime);
				if (const uint32 Cycles = RHIGetGPUFrameCycles())
				{
					GpuMs += FPlatformTime::ToMilliseconds(Cycles);
					++GpuSamples;
				}
			}
			if (Elapsed < Hold)
			{
				return true;
			}
			if (Frames.Num() > 0)
			{
				TArray<double> Sorted = Frames;
				Sorted.Sort();
				double Sum = 0.0;
				for (const double F : Frames) { Sum += F; }
				const double Avg = Sum / Frames.Num();
				const double P99 = Sorted[FMath::Min(Sorted.Num() - 1, FMath::FloorToInt(Sorted.Num() * 0.99))];
				UE_LOG(LogRixeGraphics, Display, TEXT("SweepTiming game=%.3f render=%.3f gpu=%.3f gpuSamples=%d median=%.3f"),
					GameMs / Frames.Num(), RenderMs / Frames.Num(), GpuSamples ? GpuMs / GpuSamples : -1., GpuSamples, Sorted[Sorted.Num() / 2]);
				const int32 Spikes = Algo::CountIf(Frames, [](double Ms) { return Ms > 50.; });
				UE_LOG(LogRixeGraphics, Display, TEXT("Frames over 50 ms: %d"), Spikes);
				UE_LOG(LogRixeGraphics, Display, TEXT("SWEEP %s: frames=%d avgFPS=%.1f avgFrame=%.2fms worst1%%Frame=%.2fms (1%%low=%.1fFPS) maxFrame=%.2fms"),
					*FRixeGraphicsRules::DisplayName(static_cast<ERixeGraphicsPreset>(Index)), Frames.Num(), 1000.0 / Avg, Avg, P99, 1000.0 / P99, Sorted.Last());
			}
			Next();
			if (Index >= static_cast<int32>(ERixeGraphicsPreset::Custom))
			{
				if (URixeGraphicsSubsystem* G = FindGraphics(World.Get()))
				{
					G->ApplyPreset(ERixeGraphicsPreset::Balanced);
				}
				if (bQuit && GEngine)
				{
					GEngine->Exec(World.Get(), TEXT("quit"));
				}
				return false;
			}
			return true;
		}
	};

	// Test-only: runs the player benchmark (same code as the "Tester les performances" button) and quits if asked.
	FAutoConsoleCommandWithWorldAndArgs GfxBenchCmd(
		TEXT("rixe.gfx.Bench"),
		TEXT("rixe.gfx.Bench [seconds=6] [quit] : test only, runs the built-in benchmark of the graphics screen"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			URixeGraphicsSubsystem* G = FindGraphics(World);
			if (!G)
			{
				return;
			}
			if (Args.Contains(TEXT("quit")))
			{
				TWeakObjectPtr<UWorld> WeakWorld = World;
				G->OnBenchmarkFinished.AddLambda([WeakWorld]()
				{
					if (GEngine && WeakWorld.IsValid())
					{
						GEngine->Exec(WeakWorld.Get(), TEXT("quit"));
					}
				});
			}
			G->StartBenchmark(Args.Num() > 0 && FCString::Atof(*Args[0]) > 0.f ? FCString::Atof(*Args[0]) : 6.f);
		}));

	FAutoConsoleCommandWithWorldAndArgs GfxSweepCmd(
		TEXT("rixe.gfx.Sweep"),
		TEXT("rixe.gfx.Sweep [seconds=10] [quit] : test only, measures each preset in turn, then back to Equilibre"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			TSharedRef<FGfxSweep> Sweep = MakeShared<FGfxSweep>();
			Sweep->World = World;
			Sweep->Hold = Args.Num() > 0 ? FMath::Max(2.f, FCString::Atof(*Args[0])) : 10.f;
			Sweep->bQuit = Args.Contains(TEXT("quit"));
			Sweep->Next();
			FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Sweep](float Delta) { return Sweep->Tick(Delta); }));
		}));
#endif

	FAutoConsoleCommandWithWorldAndArgs GfxInterfaceCmd(
		TEXT("rixe.gfx.Interface"),
		TEXT("rixe.gfx.Interface <80-120> : size of the menus, the HUD and their texts, in percent"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			URixeGraphicsSubsystem* G = FindGraphics(World);
			if (G && Args.Num() == 1 && Args[0].IsNumeric())
			{
				G->SetInterfaceSize(FCString::Atoi(*Args[0]));
			}
		}));

	FAutoConsoleCommandWithWorldAndArgs GfxShowCmd(
		TEXT("rixe.gfx.Show"),
		TEXT("rixe.gfx.Show : logs the active graphics preset, its applied values and any replacement"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
		{
			if (URixeGraphicsSubsystem* G = FindGraphics(World))
			{
				LogActive(G->GetActive());
			}
		}));

	FAutoConsoleCommandWithWorldAndArgs GfxListCmd(
		TEXT("rixe.gfx.List"),
		TEXT("rixe.gfx.List : lists the graphics presets and saved custom configurations"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>&, UWorld* World)
		{
			for (const FRixeGraphicsPresetInfo& Info : URixeGraphicsSubsystem::GetPresets())
			{
				UE_LOG(LogRixeGraphics, Display, TEXT("%d %s%s: %s"), static_cast<int32>(Info.Preset), *Info.DisplayName,
					Info.bIsDefault ? TEXT(" (default)") : TEXT(""), *Info.Values.ToString());
			}
			if (URixeGraphicsSubsystem* G = FindGraphics(World))
			{
				for (const FRixeGraphicsCustomConfig& C : G->GetCustomConfigs())
				{
					UE_LOG(LogRixeGraphics, Display, TEXT("custom \"%s\": %s"), *C.Name, *C.Values.ToString());
				}
			}
		}));
}
