// Automation tests of the graphics presets (no world, no rendering).
// Run: UnrealEditor-Cmd fps.uproject -ExecCmds="Automation RunTests RIXE.GraphicsPresets; Quit" -nullrhi -unattended
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "RixeCharacter.h"
#include "RixeGraphicsPresets.h"
#include "RixeGraphicsPanel.h"
#include "Engine/UserInterfaceSettings.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"

#if defined(RIXE_WITH_FSR)
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "SceneViewExtension.h"
#include "Rendering/SlateRenderer.h"
#include "TemporalUpscaler.h"

namespace
{
	// Inspect the game's actual view after the two providers have registered their upscalers.
	class FRixeGpuProbe final : public FSceneViewExtensionBase
	{
	public:
		explicit FRixeGpuProbe(const FAutoRegister& Register) : FSceneViewExtensionBase(Register) {}
		int32 GetPriority() const override { return -10000; }
		void BeginRenderViewFamily(FSceneViewFamily& Family) override
		{
			if (Family.Views.IsEmpty() || !Family.Views[0]->bIsGameView || Family.Views[0]->bIsSceneCapture) return;
			const auto* Interface = Family.GetTemporalUpscalerInterface();
			Provider = Interface ? Interface->GetDebugName() : TEXT("Unreal");
			++Views;
		}
		FString Provider;
		int32 Views = 0;
		int32 Draws = 0;
	};

	FAutoConsoleCommandWithWorld GpuCheck(TEXT("rixe.gfx.GpuCheck"),
		TEXT("Standalone, disposable profile only. Cycles GPU settings, logs rendered views and restores the initial modes."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			auto* G = World && World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<URixeGraphicsSubsystem>() : nullptr;
			if (!G || GIsEditor || !FParse::Param(FCommandLine::Get(), TEXT("RixeGpuTest"))) return;
			using E = ERixeUpscaler;
			using R = ERixeReflex;
			const E Initial = G->CurrentUpscaler();
			const R Original = G->CurrentReflex();
			auto Probe = FSceneViewExtensions::NewExtension<FRixeGpuProbe>();
			FSlateApplication::Get().GetRenderer()->OnSlateWindowRendered().AddSPLambda(&Probe.Get(), [P = &Probe.Get()](SWindow&) { ++P->Draws; });
			FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(G,
				[G, Probe, Initial, Original, bOriginalFI = false, Step = 0](float) mutable
			{
				if (Probe->Views < 12) return true;
				if (Step == 0) bOriginalFI = G->FrameGenerationEnabled();
				const float Scale = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage"))->GetFloat();
				UE_LOG(LogTemp, Display, TEXT("GPU check %d: view=%s scale=%.2f Reflex=%d available=%d FSR=%d XeSS=%d"),
					Step, *Probe->Provider, Scale, int32(G->CurrentReflex()), G->HasReflex(),
					G->SupportsUpscaler(E::FSR), G->SupportsUpscaler(E::XeSS));
				UE_LOG(LogTemp, Display, TEXT("GPU check FI=%d available=%d views=%d draws=%d"),
					G->FrameGenerationEnabled(), G->HasFrameGeneration(), Probe->Views, Probe->Draws);
				Probe->Draws = 0;
				Probe->Views = 0;
				switch (Step++)
				{
				case 0: G->SetReflex(R::On); G->SetUpscaler(E::FSR); break;
				case 1: G->SetReflex(R::Boost); G->SetUpscaler(E::XeSS); break;
				case 2: G->SetReflex(R::Off); G->SetUpscaler(E::Unreal); break;
				case 3: G->SetFrameGeneration(true); break;
				case 4: G->SetFrameGeneration(false); break;
				case 5: G->SetFrameGeneration(bOriginalFI); G->SetReflex(Original); G->SetUpscaler(Initial); break;
				default: return false;
				}
				return true;
			}));
		}));
}
#endif

namespace
{
	constexpr EAutomationTestFlags GfxTestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	FRixeGraphicsCaps GfxFullCaps()
	{
		FRixeGraphicsCaps C;
		C.MaxLevel = 4;
		C.bLumen = true;
		C.bVirtualShadowMaps = true;
		C.bHardwareRayTracing = true;
		return C;
	}

	int32 GfxSum(const FRixeGraphicsValues& V)
	{
		return V.ViewDistance + V.AntiAliasing + V.Shadows + V.GlobalIllumination + V.Reflections + V.PostProcess
			+ V.Textures + V.Effects + V.Foliage + V.Shading + V.Landscape;
	}

	FString GfxTestFile()
	{
		return FPaths::Combine(FPaths::AutomationTransientDir(), TEXT("RixeGraphics"), FGuid::NewGuid().ToString() + TEXT(".json"));
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeGraphicsMappingTest, "RIXE.GraphicsPresets.Mapping", GfxTestFlags)

bool FRixeGraphicsMappingTest::RunTest(const FString& Parameters)
{
	const TArray<FRixeGraphicsPresetInfo> Presets = URixeGraphicsSubsystem::GetPresets();
	TestEqual(TEXT("six presets, Custom is not one of them"), Presets.Num(), 6);
	const TCHAR* Names[] = { TEXT("Ultra performance"), TEXT("Performance"), TEXT("Équilibré"),
		TEXT("Qualité élevée"), TEXT("Très haute qualité"), TEXT("Ultra") };
	for (int32 I = 0; I < Presets.Num(); ++I)
	{
		TestEqual(FString::Printf(TEXT("name %d"), I), Presets[I].DisplayName, FString(Names[I]));
		TestEqual(FString::Printf(TEXT("only Equilibre is the default (%d)"), I), Presets[I].bIsDefault, I == 2);
	}
	TestEqual(TEXT("custom entry name"), FRixeGraphicsRules::DisplayName(ERixeGraphicsPreset::Custom), FString(TEXT("Personnalisé")));

	// The weapon model follows the preset: its own from Ultra performance to High, shared by High and Very high, best in Ultra.
	const int32 WeaponLevels[] = { 0, 1, 2, 3, 3, 4 };
	for (int32 I = 0; I < Presets.Num(); ++I)
	{
		TestEqual(FString::Printf(TEXT("weapon model of preset %d"), I), FRixeGraphicsRules::WeaponDetail(Presets[I].Values), WeaponLevels[I]);
	}

	// Strictly increasing cost from Ultra performance to Ultra.
	for (int32 I = 1; I < Presets.Num(); ++I)
	{
		TestTrue(FString::Printf(TEXT("preset %d costs more than %d"), I, I - 1),
			GfxSum(Presets[I].Values) > GfxSum(Presets[I - 1].Values) || Presets[I].Values.ResolutionScale > Presets[I - 1].Values.ResolutionScale);
	}

	// Ultra performance cuts the expensive groups hard.
	const FRixeGraphicsValues UP = FRixeGraphicsRules::PresetValues(ERixeGraphicsPreset::UltraPerformance);
	TestEqual(TEXT("UP shadows off"), UP.Shadows, 0);
	TestEqual(TEXT("UP GI off"), UP.GlobalIllumination, 0);
	TestEqual(TEXT("UP reflections off"), UP.Reflections, 0);
	TestEqual(TEXT("UP post-process low"), UP.PostProcess, 0);
	TestTrue(TEXT("UP reduced resolution"), UP.ResolutionScale < 100.f);

	for (const auto Preset : { ERixeGraphicsPreset::Performance, ERixeGraphicsPreset::Balanced })
	{
		const FRixeGraphicsValues V = FRixeGraphicsRules::PresetValues(Preset);
		const FString Label = FRixeGraphicsRules::DisplayName(Preset);
		TestEqual(Label + TEXT(" disables Lumen GI"), V.GlobalIllumination, 0);
		TestEqual(Label + TEXT(" keeps screen-space reflections"), V.Reflections, 1);
	}

	// Ultra is the best level everywhere at full resolution.
	const FRixeGraphicsValues U = FRixeGraphicsRules::PresetValues(ERixeGraphicsPreset::Ultra);
	TestEqual(TEXT("Ultra = cinematic everywhere"), GfxSum(U), 4 * 11);
	TestEqual(TEXT("Ultra full resolution"), U.ResolutionScale, 100.f);
	TestTrue(TEXT("Ultra asks for hardware ray tracing"), U.bHardwareRayTracing);
	for (const FRixeGraphicsPresetInfo& P : Presets)
	{
		if (P.Preset != ERixeGraphicsPreset::Ultra)
		{
			TestFalse(*FString::Printf(TEXT("%s without ray tracing"), *P.DisplayName), P.Values.bHardwareRayTracing);
		}
	}

	// Every preset keeps the tactical floors and needs no replacement on a fully capable PC.
	for (const FRixeGraphicsPresetInfo& P : Presets)
	{
		TestTrue(*FString::Printf(TEXT("%s view distance floor"), *P.DisplayName), P.Values.ViewDistance >= FRixeGraphicsRules::MinViewDistance);
		TestTrue(*FString::Printf(TEXT("%s effects floor"), *P.DisplayName), P.Values.Effects >= FRixeGraphicsRules::MinEffects);
		TArray<FRixeGraphicsFallback> F;
		const FRixeGraphicsValues R = FRixeGraphicsRules::Resolve(P.Values, GfxFullCaps(), F);
		TestTrue(*FString::Printf(TEXT("%s unchanged on full caps"), *P.DisplayName), R == P.Values && F.Num() == 0);
	}

	ERixeGraphicsPreset Parsed;
	TestTrue(TEXT("parse 0"), FRixeGraphicsRules::ParsePreset(TEXT("0"), Parsed) && Parsed == ERixeGraphicsPreset::UltraPerformance);
	TestTrue(TEXT("parse ultra"), FRixeGraphicsRules::ParsePreset(TEXT(" Ultra "), Parsed) && Parsed == ERixeGraphicsPreset::Ultra);
	TestTrue(TEXT("parse balanced"), FRixeGraphicsRules::ParsePreset(TEXT("balanced"), Parsed) && Parsed == ERixeGraphicsPreset::Balanced);
	TestFalse(TEXT("parse 7"), FRixeGraphicsRules::ParsePreset(TEXT("7"), Parsed));
	TestFalse(TEXT("parse junk"), FRixeGraphicsRules::ParsePreset(TEXT("epic"), Parsed));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeGraphicsDefaultTest, "RIXE.GraphicsPresets.Default", GfxTestFlags)

bool FRixeGraphicsDefaultTest::RunTest(const FString& Parameters)
{
	FRixeGraphicsState S;
	TestTrue(TEXT("new state is Equilibre"), S.Preset == ERixeGraphicsPreset::Balanced);
	const FString Path = GfxTestFile();
	TestFalse(TEXT("missing file = first install"), S.Load(Path));
	TestTrue(TEXT("first install is Equilibre"), S.Preset == ERixeGraphicsPreset::Balanced);
	TestTrue(TEXT("first install values"), S.Values == FRixeGraphicsRules::PresetValues(ERixeGraphicsPreset::Balanced));

	// A corrupt file falls back to the default instead of failing.
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path), true);
	FFileHelper::SaveStringToFile(TEXT("{ not json"), *Path);
	S.SelectPreset(ERixeGraphicsPreset::Ultra);
	TestFalse(TEXT("corrupt file rejected"), S.Load(Path));
	TestTrue(TEXT("corrupt file -> Equilibre"), S.Preset == ERixeGraphicsPreset::Balanced);
	IFileManager::Get().DeleteDirectory(*FPaths::GetPath(Path), false, true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeGraphicsDamagedFileTest, "RIXE.GraphicsPresets.DamagedFile", GfxTestFlags)

bool FRixeGraphicsDamagedFileTest::RunTest(const FString& Parameters)
{
	const FString Dir = FPaths::Combine(FPaths::AutomationTransientDir(), TEXT("RixeGraphicsDamaged"));
	const FString Path = FPaths::Combine(Dir, TEXT("graphics.json"));
	IFileManager::Get().DeleteDirectory(*Dir, false, true);
	auto Kept = [&Dir]()
	{
		TArray<FString> Found;
		IFileManager::Get().FindFiles(Found, *FPaths::Combine(Dir, TEXT("graphics.corrupt-*.json")), true, false);
		return Found.Num();
	};
	FRixeGraphicsState S;
	FString Err;
	TestTrue(TEXT("config"), S.SaveCustomConfig(TEXT("Tournoi"), FRixeGraphicsRules::PresetValues(ERixeGraphicsPreset::Performance), Err));
	TestTrue(TEXT("first save"), S.Save(Path));
	TestTrue(TEXT("second save keeps the first as a backup"), S.Save(Path));

	// Damaged: the configurations come back from the last valid copy and the damaged file is kept.
	FFileHelper::SaveStringToFile(TEXT("{ cut"), *Path);
	FRixeGraphicsState L;
	TestTrue(TEXT("restored from the backup"), L.Load(Path));
	TestEqual(TEXT("configurations kept"), L.CustomConfigs.Num(), 1);
	TestEqual(TEXT("damaged file kept aside"), Kept(), 1);
	TestTrue(TEXT("saving works again"), L.Save(Path));
	FRixeGraphicsState Again;
	TestTrue(TEXT("clean file"), Again.Load(Path) && Again.CustomConfigs.Num() == 1);

	// A damaged file never becomes the backup.
	FFileHelper::SaveStringToFile(TEXT("{ cut"), *Path);
	TestTrue(TEXT("save over a damaged file"), Again.Save(Path));
	FFileHelper::SaveStringToFile(TEXT("{ cut"), *Path);
	TestTrue(TEXT("the backup is still valid"), L.Load(Path) && L.CustomConfigs.Num() == 1);

	// A failed write is reported.
	IFileManager::Get().Delete(*Path);
	IFileManager::Get().MakeDirectory(*Path, true);
	TestFalse(TEXT("failed write reported"), L.Save(Path));
	IFileManager::Get().DeleteDirectory(*Dir, false, true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeSprintToggleSavedTest, "RIXE.GraphicsPresets.SprintToggle", GfxTestFlags)
bool FRixeSprintToggleSavedTest::RunTest(const FString&)
{
	FRixeGraphicsState S;
	TestFalse(TEXT("held key at first start"), S.bSprintToggle);
	S.bSprintToggle = true;
	S.SelectPreset(ERixeGraphicsPreset::Ultra);
	TestTrue(TEXT("a preset leaves it alone"), S.bSprintToggle);
	FString Json = S.ToJson();
	FRixeGraphicsState L;
	TestTrue(TEXT("read back"), L.FromJson(Json) && L.bSprintToggle);
	TestEqual(TEXT("the test removes the option"), Json.ReplaceInline(TEXT("\"SprintToggle\""), TEXT("\"Other\"")), 1);
	TestTrue(TEXT("a file from an older version"), L.FromJson(Json) && !L.bSprintToggle);
	L.bSprintToggle = true;
	L.ResetToDefault();
	TestFalse(TEXT("local data reset"), L.bSprintToggle);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeReflexSavedTest, "RIXE.GraphicsPresets.Reflex", GfxTestFlags)
bool FRixeReflexSavedTest::RunTest(const FString&)
{
	FRixeGraphicsState S, L;
	for (auto Mode : { ERixeUpscaler::XeSS, ERixeUpscaler::FSR, ERixeUpscaler::Unreal })
	{
		S.Upscaler = Mode;
		TestTrue(TEXT("provider round trip"), L.FromJson(S.ToJson()) && L.Upscaler == Mode);
	}
	S.bFrameGeneration = true;
	TestTrue(TEXT("frame generation saved"), L.FromJson(S.ToJson()) && L.bFrameGeneration);
	TestTrue(TEXT("legacy generation off"), L.FromJson(S.ToJson().Replace(TEXT("FrameGeneration"), TEXT("other"))) && !L.bFrameGeneration);
	S.Upscaler = ERixeUpscaler::FSR;
	TestTrue(TEXT("unknown provider"), L.FromJson(S.ToJson().Replace(TEXT("FSR"), TEXT("invalid"))) && L.Upscaler == ERixeUpscaler::Unreal);
	TestTrue(TEXT("default off"), S.Reflex == ERixeReflex::Off);
	for (auto Mode : { ERixeReflex::On, ERixeReflex::Boost, ERixeReflex::Off })
	{
		S.Reflex = Mode;
		S.SelectPreset(ERixeGraphicsPreset::Ultra);
		TestTrue(TEXT("independent of quality"), L.FromJson(S.ToJson()) && L.Reflex == Mode);
	}
	S.Reflex = ERixeReflex::Boost;
	TestTrue(TEXT("unknown mode"), L.FromJson(S.ToJson().Replace(TEXT("Boost"), TEXT("invalid"))) && L.Reflex == ERixeReflex::Off);
	TestTrue(TEXT("legacy file"), L.FromJson(S.ToJson().Replace(TEXT("Reflex"), TEXT("other"))) && L.Reflex == ERixeReflex::Off);
	S.ResetToDefault();
	TestFalse(TEXT("generation reset"), S.bFrameGeneration);
	TestTrue(TEXT("native reset"), S.Upscaler == ERixeUpscaler::Unreal);
	TestTrue(TEXT("reset"), S.Reflex == ERixeReflex::Off);
	if (GIsEditor || IsRunningCommandlet())
	{
		TestFalse(TEXT("hidden outside the game"), URixeGraphicsSubsystem::HasReflex());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeReducedMotionSavedTest, "RIXE.GraphicsPresets.ReducedMotion", GfxTestFlags)
bool FRixeReducedMotionSavedTest::RunTest(const FString&)
{
	FRixeGraphicsState S;
	TestFalse(TEXT("normal at first start"), S.bReducedMotion);
	S.bReducedMotion = true;
	S.SelectPreset(ERixeGraphicsPreset::UltraPerformance);
	TestTrue(TEXT("a preset leaves it alone"), S.bReducedMotion);
	FString Json = S.ToJson();
	FRixeGraphicsState L;
	TestTrue(TEXT("read back"), L.FromJson(Json) && L.bReducedMotion);
	TestEqual(TEXT("the test removes the option"), Json.ReplaceInline(TEXT("\"ReducedMotion\""), TEXT("\"Other\"")), 1);
	TestTrue(TEXT("a file from an older version"), L.FromJson(Json) && !L.bReducedMotion);
	L.bReducedMotion = true;
	L.ResetToDefault();
	TestFalse(TEXT("local data reset"), L.bReducedMotion);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeFramePacingSavedTest, "RIXE.GraphicsPresets.FramePacing", GfxTestFlags)
bool FRixeFramePacingSavedTest::RunTest(const FString&)
{
	FRixeGraphicsState S;
	TestFalse(TEXT("old or new profiles without an explicit choice keep engine pacing"), S.bFramePacingConfigured);
	TestEqual(TEXT("uncapped"), FRixeGraphicsRules::CleanFrameRateLimit(0), 0);
	TestEqual(TEXT("clamp low"), FRixeGraphicsRules::CleanFrameRateLimit(1), 30);
	TestEqual(TEXT("clamp high"), FRixeGraphicsRules::CleanFrameRateLimit(999), 360);
	FRixeGraphicsState L;
	TestTrue(TEXT("unconfigured round trip"), L.FromJson(S.ToJson()) && !L.bFramePacingConfigured);
	S.bFramePacingConfigured = true;
	S.FrameRateLimit = 144;
	S.bVSync = true;
	S.SelectPreset(ERixeGraphicsPreset::Ultra);
	TestTrue(TEXT("Ultra preserves pacing"), S.bFramePacingConfigured && S.FrameRateLimit == 144 && S.bVSync);
	S.SelectPreset(ERixeGraphicsPreset::UltraPerformance);
	TestTrue(TEXT("Ultra Performance preserves pacing"), S.FrameRateLimit == 144 && S.bVSync);
	TestTrue(TEXT("round trip"), L.FromJson(S.ToJson()) && L.bFramePacingConfigured && L.FrameRateLimit == 144 && L.bVSync);
	FString Legacy = S.ToJson();
	Legacy.ReplaceInline(TEXT("\"FrameRateLimit\""), TEXT("\"Other\""));
	TestTrue(TEXT("old state never applies stale pacing"), L.FromJson(Legacy) && !L.bFramePacingConfigured && L.FrameRateLimit == 0 && !L.bVSync);
	L.ResetToDefault();
	TestFalse(TEXT("state reset clears choice"), L.bFramePacingConfigured);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeViewMotionTest, "RIXE.Movement.ViewMotion", GfxTestFlags)
bool FRixeViewMotionTest::RunTest(const FString&)
{
	FRixeViewState Walking;
	Walking.Sway = Walking.Rise = 1.f;
	const FRixeViewMotion Walk = FRixeViewMotion::At(Walking, false);
	TestTrue(TEXT("walking moves the weapon"), Walk.Offset.Equals(FVector(0.f, 0.65f, 0.4f), 0.001f)
		&& Walk.Rotation.Equals(FRotator(0.f, 0.55f, 0.f), 0.001f));
	Walking.Breath = Walking.Land = 1.f;
	const FRixeViewMotion Still = FRixeViewMotion::At(Walking, true);
	TestTrue(TEXT("not when reduced"), Still.Offset.IsNearlyZero() && Still.Rotation.IsNearlyZero());
	FRixeViewState Reloading;
	Reloading.Tilt = 1.f;
	const FRixeViewMotion Reload = FRixeViewMotion::At(Reloading, false);
	const FRixeViewMotion Less = FRixeViewMotion::At(Reloading, true);
	TestTrue(TEXT("a reload still shows, smaller"), Less.Offset.Equals(Reload.Offset * FRixeViewMotion::ReducedShare, 0.001f)
		&& Less.Rotation.Equals(Reload.Rotation * FRixeViewMotion::ReducedShare, 0.001f) && !Less.Rotation.IsNearlyZero());

	FRixeViewState Sprinting;
	Sprinting.Carry = 1.f;
	const FRixeViewMotion Carry = FRixeViewMotion::At(Sprinting, false);
	const FRixeViewMotion CarryLess = FRixeViewMotion::At(Sprinting, true);
	TestTrue(TEXT("a sprint lowers the weapon"), Carry.Offset.Z < -1.f);
	TestTrue(TEXT("less when reduced"), CarryLess.Offset.Equals(Carry.Offset * FRixeViewMotion::ReducedShare, 0.001f)
		&& CarryLess.Rotation.Equals(Carry.Rotation * FRixeViewMotion::ReducedShare, 0.001f));
	TestTrue(TEXT("back before the shortest sprint-out delay"), FRixeViewMotion::CarryOut < 0.15f);

	TestTrue(TEXT("nothing to draw at rest"), FRixeViewState().IsRest() && !Walking.IsRest() && !Sprinting.IsRest());
	TestTrue(TEXT("no bend before and after a landing"), FRixeViewMotion::LandAt(0.f) == 0.f
		&& FRixeViewMotion::LandAt(FRixeViewMotion::LandTime) == 0.f && FRixeViewMotion::LandAt(10.f) == 0.f);
	TestTrue(TEXT("lowest in the first half"), FRixeViewMotion::LandAt(FRixeViewMotion::LandTime * 0.25f) > 0.99f
		&& FRixeViewMotion::LandAt(FRixeViewMotion::LandTime * 0.75f) < 0.5f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeInterfaceSizeTest, "RIXE.GraphicsPresets.InterfaceSize", GfxTestFlags)
bool FRixeInterfaceSizeTest::RunTest(const FString&)
{
	TestEqual(TEXT("under the range"), FRixeGraphicsRules::CleanInterfaceSize(10), 80);
	TestEqual(TEXT("over the range"), FRixeGraphicsRules::CleanInterfaceSize(500), 120);
	TestEqual(TEXT("nearest step"), FRixeGraphicsRules::CleanInterfaceSize(94), 90);

	FRixeGraphicsState S;
	TestEqual(TEXT("first start"), S.InterfaceSize, 100);
	S.InterfaceSize = 120;
	S.SelectPreset(ERixeGraphicsPreset::Ultra);
	TestEqual(TEXT("a preset leaves it alone"), S.InterfaceSize, 120);
	FRixeGraphicsState L;
	TestTrue(TEXT("json read back"), L.FromJson(S.ToJson()));
	TestEqual(TEXT("saved"), L.InterfaceSize, 120);

	FString Json = S.ToJson();
	TestEqual(TEXT("the test changes the size"), Json.ReplaceInline(TEXT("\"InterfaceSize\": 120"), TEXT("\"InterfaceSize\": 5000")), 1);
	TestTrue(TEXT("a size out of range does not lose the file"), L.FromJson(Json));
	TestEqual(TEXT("brought back into the range"), L.InterfaceSize, 120);
	TestEqual(TEXT("the test removes the size"), Json.ReplaceInline(TEXT("\"InterfaceSize\""), TEXT("\"Other\"")), 1);
	TestTrue(TEXT("a file from an older version"), L.FromJson(Json));
	TestEqual(TEXT("reads as the normal size"), L.InterfaceSize, 100);
	L.InterfaceSize = 80;
	L.ResetToDefault();
	TestEqual(TEXT("local data reset"), L.InterfaceSize, 100);

	// What the game viewport asks the engine, for one window size.
	UUserInterfaceSettings* Settings = GetMutableDefault<UUserInterfaceSettings>();
	TGuardValue<float> Restore(Settings->ApplicationScale, Settings->ApplicationScale);
	URixeGraphicsSubsystem::ShowInterfaceSize(100);
	const float Normal = Settings->GetDPIScaleBasedOnSize(FIntPoint(1920, 1080));
	URixeGraphicsSubsystem::ShowInterfaceSize(120);
	TestEqual(TEXT("everything is drawn 1.2 times larger"), Settings->GetDPIScaleBasedOnSize(FIntPoint(1920, 1080)), Normal * 1.2f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeGraphicsCustomTest, "RIXE.GraphicsPresets.CustomConfigs", GfxTestFlags)

bool FRixeGraphicsCustomTest::RunTest(const FString& Parameters)
{
	FRixeGraphicsState S;
	FString Err;
	// Start from a preset, edit one option, save under a name.
	FRixeGraphicsValues V = FRixeGraphicsRules::PresetValues(ERixeGraphicsPreset::Performance);
	V.Textures = 4;
	TestTrue(TEXT("save A"), S.SaveCustomConfig(TEXT("  Tournoi  "), V, Err));
	TestEqual(TEXT("name trimmed"), S.CustomConfigs[0].Name, FString(TEXT("Tournoi")));
	TestTrue(TEXT("save B"), S.SaveCustomConfig(TEXT("Portable"), FRixeGraphicsRules::PresetValues(ERixeGraphicsPreset::UltraPerformance), Err));
	TestEqual(TEXT("two configs"), S.CustomConfigs.Num(), 2);
	TestFalse(TEXT("empty name refused"), S.SaveCustomConfig(TEXT("   "), V, Err));
	TestFalse(TEXT("bad characters refused"), S.SaveCustomConfig(TEXT("a/b"), V, Err));
	TestFalse(TEXT("too long refused"), S.SaveCustomConfig(FString::ChrN(40, TEXT('x')), V, Err));

	// Overwrite keeps one entry (case-insensitive).
	V.Shadows = 0;
	V.bHardwareRayTracing = true;	// round trip of the ray tracing choice
	TestTrue(TEXT("overwrite"), S.SaveCustomConfig(TEXT("tournoi"), V, Err));
	TestEqual(TEXT("still two configs"), S.CustomConfigs.Num(), 2);
	TestEqual(TEXT("overwritten values"), S.CustomConfigs[0].Values.Shadows, 0);

	// Select, rename the active one, then rename conflicts.
	TestTrue(TEXT("select"), S.SelectCustomConfig(TEXT("TOURNOI")));
	TestTrue(TEXT("custom active"), S.Preset == ERixeGraphicsPreset::Custom && S.CustomName == TEXT("Tournoi") && S.Values == V);
	TestTrue(TEXT("rename"), S.RenameCustomConfig(TEXT("Tournoi"), TEXT("LAN"), Err));
	TestEqual(TEXT("active name follows the rename"), S.CustomName, FString(TEXT("LAN")));
	TestFalse(TEXT("rename onto an existing name"), S.RenameCustomConfig(TEXT("LAN"), TEXT("portable"), Err));
	TestFalse(TEXT("rename missing"), S.RenameCustomConfig(TEXT("nope"), TEXT("x"), Err));
	TestEqual(TEXT("missing configuration message"), Err, NSLOCTEXT("RixeGraphicsPanel", "LabelConfigurationNotFound185", "Configuration introuvable.").ToString());
	TestFalse(TEXT("select missing"), S.SelectCustomConfig(TEXT("nope")));

	// Round trip through the file.
	const FString Path = GfxTestFile();
	TestTrue(TEXT("save file"), S.Save(Path));
	FRixeGraphicsState L;
	TestTrue(TEXT("load file"), L.Load(Path));
	TestTrue(TEXT("preset kept"), L.Preset == ERixeGraphicsPreset::Custom);
	TestEqual(TEXT("active name kept"), L.CustomName, FString(TEXT("LAN")));
	TestTrue(TEXT("values kept"), L.Values == V);
	TestEqual(TEXT("configs kept"), L.CustomConfigs.Num(), 2);
	TestTrue(TEXT("config values kept"), L.CustomConfigs[1].Values == FRixeGraphicsRules::PresetValues(ERixeGraphicsPreset::UltraPerformance));

	// Delete the active config: its values stay active as unsaved custom values.
	TestTrue(TEXT("delete"), L.DeleteCustomConfig(TEXT("lan")));
	TestTrue(TEXT("unsaved custom"), L.Preset == ERixeGraphicsPreset::Custom && L.CustomName.IsEmpty() && L.Values == V);
	TestFalse(TEXT("delete twice"), L.DeleteCustomConfig(TEXT("lan")));

	// Restore a starting preset.
	L.SelectPreset(ERixeGraphicsPreset::High);
	TestTrue(TEXT("restore preset"), L.Preset == ERixeGraphicsPreset::High && L.Values == FRixeGraphicsRules::PresetValues(ERixeGraphicsPreset::High));
	TestTrue(TEXT("save preset"), L.Save(Path));
	FRixeGraphicsState L2;
	TestTrue(TEXT("reload preset"), L2.Load(Path) && L2.Preset == ERixeGraphicsPreset::High && L2.CustomConfigs.Num() == 1);

	// Limit on the number of configurations.
	FRixeGraphicsState M;
	for (int32 I = 0; I < FRixeGraphicsRules::MaxCustomConfigs; ++I)
	{
		M.SaveCustomConfig(FString::Printf(TEXT("c%d"), I), V, Err);
	}
	TestFalse(TEXT("limit"), M.SaveCustomConfig(TEXT("one more"), V, Err));
	IFileManager::Get().Delete(*Path);
	IFileManager::Get().Delete(*(Path + TEXT(".bak")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeGraphicsFallbackTest, "RIXE.GraphicsPresets.Fallback", GfxTestFlags)

bool FRixeGraphicsFallbackTest::RunTest(const FString& Parameters)
{
	const FRixeGraphicsValues Ultra = FRixeGraphicsRules::PresetValues(ERixeGraphicsPreset::Ultra);
	TArray<FRixeGraphicsFallback> F;

	// No Lumen: GI off, reflections down to screen space, both recorded.
	FRixeGraphicsCaps NoLumen = GfxFullCaps();
	NoLumen.bLumen = false;
	FRixeGraphicsValues R = FRixeGraphicsRules::Resolve(Ultra, NoLumen, F);
	TestEqual(TEXT("GI off without Lumen"), R.GlobalIllumination, 0);
	TestEqual(TEXT("SSR without Lumen"), R.Reflections, 1);
	TestTrue(TEXT("GI fallback recorded"), F.ContainsByPredicate([](const FRixeGraphicsFallback& X) { return X.Option == TEXT("GlobalIllumination"); }));
	TestTrue(TEXT("reflection fallback recorded"), F.ContainsByPredicate([](const FRixeGraphicsFallback& X) { return X.Option == TEXT("Reflections"); }));
	TestEqual(TEXT("other groups untouched"), R.Textures, 4);

	// No hardware ray tracing: software Lumen, recorded, level kept.
	FRixeGraphicsCaps NoRT = GfxFullCaps();
	NoRT.bHardwareRayTracing = false;
	R = FRixeGraphicsRules::Resolve(Ultra, NoRT, F);
	TestEqual(TEXT("GI level kept"), R.GlobalIllumination, 4);
	TestFalse(TEXT("ray tracing off without DXR"), R.bHardwareRayTracing);
	TestTrue(TEXT("one replacement: ray tracing"), F.Num() == 1 && F[0].Option == TEXT("HardwareRayTracing"));
	R = FRixeGraphicsRules::Resolve(FRixeGraphicsRules::PresetValues(ERixeGraphicsPreset::High), NoRT, F);
	TestEqual(TEXT("High needs no ray tracing"), F.Num(), 0);

	// No virtual shadow maps: recorded, level kept.
	FRixeGraphicsCaps NoVSM = GfxFullCaps();
	NoVSM.bVirtualShadowMaps = false;
	R = FRixeGraphicsRules::Resolve(Ultra, NoVSM, F);
	TestEqual(TEXT("shadow level kept"), R.Shadows, 4);
	TestTrue(TEXT("VSM fallback recorded"), F.Num() == 1 && F[0].Option == TEXT("Shadows"));
	R = FRixeGraphicsRules::Resolve(FRixeGraphicsRules::PresetValues(ERixeGraphicsPreset::UltraPerformance), NoVSM, F);
	TestEqual(TEXT("no shadows, nothing to replace"), F.Num(), 0);

	// Fewer levels on this path: Ultra clamped to the best real level, each clamp recorded.
	FRixeGraphicsCaps FourLevels = GfxFullCaps();
	FourLevels.MaxLevel = 3;
	R = FRixeGraphicsRules::Resolve(Ultra, FourLevels, F);
	TestTrue(TEXT("Ultra keeps ray tracing"), R.bHardwareRayTracing);
	R.bHardwareRayTracing = false;
	TestTrue(TEXT("Ultra = best available"), R == FRixeGraphicsRules::PresetValues(ERixeGraphicsPreset::VeryHigh));
	TestEqual(TEXT("11 clamps recorded"), F.Num(), 11);

	// Custom values below the tactical floors are raised; resolution clamped.
	FRixeGraphicsValues Low = FRixeGraphicsRules::PresetValues(ERixeGraphicsPreset::UltraPerformance);
	Low.ViewDistance = 0;
	Low.Effects = 0;
	Low.ResolutionScale = 10.f;
	R = FRixeGraphicsRules::Resolve(Low, GfxFullCaps(), F);
	TestEqual(TEXT("view distance floor"), R.ViewDistance, FRixeGraphicsRules::MinViewDistance);
	TestEqual(TEXT("effects floor"), R.Effects, FRixeGraphicsRules::MinEffects);
	TestEqual(TEXT("resolution floor"), R.ResolutionScale, FRixeGraphicsRules::MinResolutionScale);
	TestEqual(TEXT("three replacements"), F.Num(), 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeGraphicsPanelTest, "RIXE.GraphicsPresets.Panel", GfxTestFlags)

bool FRixeGraphicsPanelTest::RunTest(const FString& Parameters)
{
	if (!FSlateApplication::IsInitialized())
	{
		AddInfo(TEXT("No Slate application: panel test skipped."));
		return true;
	}
	// Without a subsystem the panel edits its choice only (nothing is applied).
	TSharedRef<SRixeGraphicsPanel> Panel = SNew(SRixeGraphicsPanel);
	const FRixeGraphicsValues Start = FRixeGraphicsRules::PresetValues(ERixeGraphicsPreset::Balanced);
	TestEqual(TEXT("Balanced uses temporal AA"), FRixeGraphicsRules::AntiAliasingMethod(Start.AntiAliasing), 2);
	TestEqual(TEXT("higher anti-aliasing levels keep TSR"), FRixeGraphicsRules::AntiAliasingMethod(2), 4);
	TestFalse(TEXT("opens with the essential options only"), Panel->IsShowingAllOptions());
	TestFalse(TEXT("nothing to undo"), Panel->CanUndo());
	Panel->ShowBenchmark(true);
	TestTrue(TEXT("benchmark view opens"), Panel->IsShowingBenchmark());
	Panel->SetBenchmarkTarget(120.f);
	TestEqual(TEXT("target kept"), Panel->GetBenchmarkTarget(), 120.f);
	Panel->ShowBenchmark(false);
	TestFalse(TEXT("back to the settings"), Panel->IsShowingBenchmark());
	Panel->ShowAllOptions(true);
	TestTrue(TEXT("all options shown"), Panel->IsShowingAllOptions());
	TestTrue(TEXT("choice starts at Equilibre values"), Panel->GetChoice() == Start);

	Panel->ChoosePreset(ERixeGraphicsPreset::Ultra);
	TestTrue(TEXT("a preset applies at once"), Panel->GetShown() == FRixeGraphicsRules::PresetValues(ERixeGraphicsPreset::Ultra));
	Panel->ChoosePreset(ERixeGraphicsPreset::Balanced);
	Panel->SetValue(2, 0);
	TestEqual(TEXT("a changed option is the custom choice"), Panel->GetPreset(), ERixeGraphicsPreset::Custom);
	TestTrue(TEXT("can be undone"), Panel->CanUndo());
	Panel->SetValue(2, Start.Shadows);
	TestEqual(TEXT("a preset's exact values are that preset again"), Panel->GetPreset(), ERixeGraphicsPreset::Balanced);

	Panel->SetValue(0, 0);
	TestEqual(TEXT("view distance stops at its floor"), Panel->GetChoice().ViewDistance, FRixeGraphicsRules::MinViewDistance);
	Panel->SetValue(7, 0);
	TestEqual(TEXT("effects stop at their floor"), Panel->GetChoice().Effects, FRixeGraphicsRules::MinEffects);
	Panel->SetValue(2, 9);
	TestEqual(TEXT("shadows stop at the best level"), Panel->GetChoice().Shadows, 4);
	Panel->SetValue(2, 0);
	TestEqual(TEXT("shadows can go to 0"), Panel->GetChoice().Shadows, 0);
	Panel->SetValue(FRixeGraphicsRules::NumGroups, 200);
	TestEqual(TEXT("resolution stops at 100"), Panel->GetChoice().ResolutionScale, 100.f);
	Panel->SetValue(FRixeGraphicsRules::NumGroups, 10);
	TestEqual(TEXT("resolution stops at 50"), Panel->GetChoice().ResolutionScale, 50.f);
	Panel->SetValue(FRixeGraphicsRules::RayTracingIndex, 1);
	TestTrue(TEXT("ray tracing switched on"), Panel->GetChoice().bHardwareRayTracing);
	Panel->SetValue(FRixeGraphicsRules::RayTracingIndex, 0);
	TestFalse(TEXT("ray tracing switched off"), Panel->GetChoice().bHardwareRayTracing);
	Panel->Undo();
	TestTrue(TEXT("undo puts back the opening choice"), Panel->GetChoice() == Start && Panel->GetPreset() == ERixeGraphicsPreset::Balanced);
	for (int32 G = 0; G <= FRixeGraphicsRules::RayTracingIndex; ++G)
	{
		TestFalse(*FString::Printf(TEXT("group %d has a name"), G), SRixeGraphicsPanel::GroupName(G).IsEmpty());
		TestFalse(*FString::Printf(TEXT("group %d has a help line"), G), SRixeGraphicsPanel::GroupHelp(G).IsEmpty());
	}
	TestEqual(TEXT("index of an option"), FRixeGraphicsRules::GroupIndex(TEXT("GlobalIllumination")), 3);
	TestEqual(TEXT("index of resolution"), FRixeGraphicsRules::GroupIndex(TEXT("ResolutionScale")), FRixeGraphicsRules::NumGroups);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeImageOptionsTest, "RIXE.GraphicsPresets.ImageOptions", GfxTestFlags)
bool FRixeImageOptionsTest::RunTest(const FString& Parameters)
{
	FRixeGraphicsState State, Loaded;
	State.ResetToDefault();
	FRixeGraphicsValues Values = FRixeGraphicsRules::PresetValues(ERixeGraphicsPreset::Ultra);
	Values.Shadows = 0;
	for (int32 I = FRixeGraphicsRules::ReconstructionIndex; I < FRixeGraphicsRules::OptionCount; ++I)
	{
		const auto Before = Values;
		FRixeGraphicsRules::ImageChoice(Values, I) = FRixeGraphicsRules::MaxImageChoice(I);
		TestTrue(TEXT("image edit creates a distinct custom choice"), !(Before == Values));
	}
	FString Error;
	State.MenuFrameRateLimit = 60;
	TestTrue(TEXT("save"), State.SaveCustomConfig(TEXT("Test"), Values, Error));
	TestTrue(TEXT("select"), State.SelectCustomConfig(TEXT("Test")));
	TestTrue(TEXT("restore"), Loaded.FromJson(State.ToJson()) && Loaded.Values == Values && Loaded.MenuFrameRateLimit == 60);
	Loaded.SelectPreset(ERixeGraphicsPreset::Ultra);
	TestTrue(TEXT("restore full shadows and clear overrides"), Loaded.Values.Shadows == 4 && Loaded.Values.Blur == 0);
	TestTrue(TEXT("return to named values"), Loaded.SelectCustomConfig(TEXT("Test")) && Loaded.Values == Values);
	FString Legacy = State.ToJson();
	Legacy.ReplaceInline(TEXT("\"Reconstruction\""), TEXT("\"Unknown\""));
	Legacy.ReplaceInline(TEXT("\"MenuFrameRateLimit\""), TEXT("\"Other\""));
	TestTrue(TEXT("absent fields reset even after another profile"), Loaded.FromJson(Legacy) && Loaded.Values.Reconstruction == 0
		&& Loaded.MenuFrameRateLimit == 0 && Loaded.Values.Shadows == 0 && Loaded.Values.Bloom == Values.Bloom);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeGraphicsBenchmarkTest, "RIXE.GraphicsPresets.Benchmark",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FRixeGraphicsBenchmarkTest::RunTest(const FString& Parameters)
{
	// Frame measure: 99 frames at 10 ms and one at 50 ms.
	TArray<double> Frames;
	Frames.Init(10.0, 99);
	Frames.Add(50.0);
	const FRixeBenchmarkResult M = FRixeGraphicsRules::MeasureFrames(ERixeGraphicsPreset::High, Frames);
	TestEqual(TEXT("frames counted"), M.Frames, 100);
	TestTrue(TEXT("average from the mean frame time"), FMath::IsNearlyEqual(M.AvgFps, 1000.f / 10.4f, 0.01f));
	TestTrue(TEXT("1% low from the 99th percentile"), FMath::IsNearlyEqual(M.Low1Fps, 20.f, 0.01f));
	TestTrue(TEXT("worst frame"), FMath::IsNearlyEqual(M.WorstFrameMs, 50.f, 0.01f));
	TestEqual(TEXT("no frames, no rate"), FRixeGraphicsRules::MeasureFrames(ERixeGraphicsPreset::High, TArray<double>()).AvgFps, 0.f);

	// Recommendation: the best-looking preset meeting average >= target and 1% low >= 75% of it.
	FRixeBenchmarkReport R;
	const float Avg[] = { 200.f, 150.f, 110.f, 95.f, 70.f, 40.f };
	const float Low[] = { 150.f, 120.f, 80.f, 40.f, 55.f, 30.f };
	for (int32 I = 0; I < 6; ++I)
	{
		FRixeBenchmarkResult& E = R.Results.AddDefaulted_GetRef();
		E.Preset = static_cast<ERixeGraphicsPreset>(I);
		E.Frames = 100;
		E.AvgFps = Avg[I];
		E.Low1Fps = Low[I];
	}
	TestEqual(TEXT("60 FPS: Tres haute qualite (Qualite elevee fails its 1% low, Ultra its average)"), FRixeGraphicsRules::RecommendPreset(R, 60.f), ERixeGraphicsPreset::VeryHigh);
	TestEqual(TEXT("100 FPS: Equilibre"), FRixeGraphicsRules::RecommendPreset(R, 100.f), ERixeGraphicsPreset::Balanced);
	TestEqual(TEXT("unreachable: Ultra performance"), FRixeGraphicsRules::RecommendPreset(R, 500.f), ERixeGraphicsPreset::UltraPerformance);
	TestEqual(TEXT("empty report: Ultra performance"), FRixeGraphicsRules::RecommendPreset(FRixeBenchmarkReport(), 60.f), ERixeGraphicsPreset::UltraPerformance);

	// Persistence: last and previous runs survive the file, the player's choice is untouched.
	R.When = FDateTime(2026, 12, 12, 10, 30, 0);
	R.ResX = 1920;
	R.ResY = 1080;
	R.SecondsPerPreset = 6.f;
	R.Scene = TEXT("Lvl_RixeRange");
	FRixeGraphicsState S;
	S.SelectPreset(ERixeGraphicsPreset::High);
	S.AddBenchmark(R);
	FRixeBenchmarkReport R2 = R;
	R2.Results[0].AvgFps = 210.f;
	S.AddBenchmark(R2);
	TestTrue(TEXT("previous run kept"), FMath::IsNearlyEqual(S.PreviousBenchmark.Results[0].AvgFps, 200.f));
	FRixeGraphicsState L;
	TestTrue(TEXT("json read back"), L.FromJson(S.ToJson()));
	TestEqual(TEXT("choice untouched"), L.Preset, ERixeGraphicsPreset::High);
	TestEqual(TEXT("six results"), L.LastBenchmark.Results.Num(), 6);
	TestTrue(TEXT("last run values"), FMath::IsNearlyEqual(L.LastBenchmark.Results[0].AvgFps, 210.f) && L.LastBenchmark.Results[3].Preset == ERixeGraphicsPreset::High);
	TestTrue(TEXT("previous run values"), FMath::IsNearlyEqual(L.PreviousBenchmark.Results[0].AvgFps, 200.f));
	TestTrue(TEXT("context kept"), L.LastBenchmark.ResX == 1920 && L.LastBenchmark.Scene == TEXT("Lvl_RixeRange") && L.LastBenchmark.When == R.When);

	// A damaged report is dropped without losing the choice.
	FString Json = S.ToJson();
	Json.ReplaceInline(TEXT("\"Low1Fps\""), TEXT("\"Broken\""));
	FRixeGraphicsState D;
	TestTrue(TEXT("file still read"), D.FromJson(Json));
	TestEqual(TEXT("choice kept"), D.Preset, ERixeGraphicsPreset::High);
	TestFalse(TEXT("damaged report dropped"), D.LastBenchmark.IsValid());

	S.ResetToDefault();
	TestFalse(TEXT("reset clears the runs"), S.LastBenchmark.IsValid() || S.PreviousBenchmark.IsValid());
	return true;
}

#endif
