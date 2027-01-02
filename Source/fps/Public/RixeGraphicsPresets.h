// Graphics presets (spec section 30.1, DECISIONS_SETTINGS_LICENSE_2026-11-28 section 3): six presets plus a separate
// "Personnalise" (custom) entry with named saved configurations. Presets only set rendering scalability and the
// 3D resolution scale: never gameplay, collisions, network rules or anything that carries tactical information.
#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "RixeDisplayChange.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "RixeGraphicsPresets.generated.h"

enum class ERixeUpscaler : uint8 { Unreal, FSR, XeSS };
enum class ERixeReflex : uint8 { Off, On, Boost };

class SRixeGraphicsPanel;
class SWidget;
class UTextBlock;
class UUserWidget;
class UWidget;
class ULocalPlayer;

/** The six presets, in menu order, plus Custom (not a seventh preset: the player's own values). */
UENUM(BlueprintType)
enum class ERixeGraphicsPreset : uint8
{
	UltraPerformance,
	Performance,
	Balanced,		// "Equilibre": default on first install
	High,			// "Qualite elevee"
	VeryHigh,		// "Tres haute qualite"
	Ultra,
	Custom,			// "Personnalise"
};

/** Concrete settings: Unreal scalability groups (0 Low .. 4 Cinematic) and the 3D resolution scale in percent. */
USTRUCT(BlueprintType)
struct FPS_API FRixeGraphicsValues
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RIXE|Graphics") int32 ViewDistance = 2;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RIXE|Graphics") int32 AntiAliasing = 2;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RIXE|Graphics") int32 Shadows = 2; // UE 5.8 group 0 disables dynamic shadows.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RIXE|Graphics") int32 GlobalIllumination = 2;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RIXE|Graphics") int32 Reflections = 2;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RIXE|Graphics") int32 PostProcess = 2;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RIXE|Graphics") int32 Textures = 2;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RIXE|Graphics") int32 Effects = 2;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RIXE|Graphics") int32 Foliage = 2;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RIXE|Graphics") int32 Shading = 2;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RIXE|Graphics") int32 Landscape = 2;
	/** 3D resolution in percent of the screen resolution (the HUD stays at full resolution). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RIXE|Graphics") float ResolutionScale = 100.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RIXE|Graphics") int32 Reconstruction = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RIXE|Graphics") int32 Anisotropy = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RIXE|Graphics") int32 Bloom = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RIXE|Graphics") int32 Vignette = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RIXE|Graphics") int32 Occlusion = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RIXE|Graphics") int32 Grain = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RIXE|Graphics") int32 Fringe = 0;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RIXE|Graphics") int32 Blur = 0;

	/** Lumen with hardware ray tracing (GI and reflections), on GPUs that support it. Ultra only by default. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RIXE|Graphics") bool bHardwareRayTracing = false;

	bool operator==(const FRixeGraphicsValues& O) const;
	bool operator!=(const FRixeGraphicsValues& O) const { return !(*this == O); }
	FString ToString() const;
};

/** An option that was not applied as requested, and what replaced it (shown to the player, spec 30.1). */
USTRUCT(BlueprintType)
struct FPS_API FRixeGraphicsFallback
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "RIXE|Graphics") FString Option;
	UPROPERTY(BlueprintReadOnly, Category = "RIXE|Graphics") FString Requested;
	UPROPERTY(BlueprintReadOnly, Category = "RIXE|Graphics") FString Applied;
	UPROPERTY(BlueprintReadOnly, Category = "RIXE|Graphics") FString Reason;
};

/** What this PC and rendering path really support (read from the RHI; injected by the tests). */
USTRUCT(BlueprintType)
struct FPS_API FRixeGraphicsCaps
{
	GENERATED_BODY()

	/** Highest scalability level of every group (4 = Cinematic with the engine's five levels). */
	UPROPERTY(BlueprintReadOnly, Category = "RIXE|Graphics") int32 MaxLevel = 4;
	/** Lumen global illumination and reflections (used from scalability level 2 = High). */
	UPROPERTY(BlueprintReadOnly, Category = "RIXE|Graphics") bool bLumen = true;
	/** Virtual shadow maps (used from shadow level 2); otherwise classic shadow maps. */
	UPROPERTY(BlueprintReadOnly, Category = "RIXE|Graphics") bool bVirtualShadowMaps = true;
	/** Hardware ray tracing can be switched on at runtime (DXR GPU, project r.RayTracing + EnableOnDemand). */
	UPROPERTY(BlueprintReadOnly, Category = "RIXE|Graphics") bool bHardwareRayTracing = false;

	static FRixeGraphicsCaps Detect();
};

/** One entry of the preset list for the menu. */
USTRUCT(BlueprintType)
struct FPS_API FRixeGraphicsPresetInfo
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "RIXE|Graphics") ERixeGraphicsPreset Preset = ERixeGraphicsPreset::Balanced;
	UPROPERTY(BlueprintReadOnly, Category = "RIXE|Graphics") FString DisplayName;
	UPROPERTY(BlueprintReadOnly, Category = "RIXE|Graphics") FRixeGraphicsValues Values;
	UPROPERTY(BlueprintReadOnly, Category = "RIXE|Graphics") bool bIsDefault = false;
};

/** The active selection with the values really applied (after the support checks) and every replacement. */
USTRUCT(BlueprintType)
struct FPS_API FRixeGraphicsActive
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "RIXE|Graphics") ERixeGraphicsPreset Preset = ERixeGraphicsPreset::Balanced;
	UPROPERTY(BlueprintReadOnly, Category = "RIXE|Graphics") FString DisplayName;
	/** Name of the saved custom configuration in use; empty for a preset or for unsaved custom values. */
	UPROPERTY(BlueprintReadOnly, Category = "RIXE|Graphics") FString CustomName;
	UPROPERTY(BlueprintReadOnly, Category = "RIXE|Graphics") FRixeGraphicsValues Requested;
	UPROPERTY(BlueprintReadOnly, Category = "RIXE|Graphics") FRixeGraphicsValues Applied;
	UPROPERTY(BlueprintReadOnly, Category = "RIXE|Graphics") TArray<FRixeGraphicsFallback> Fallbacks;
	UPROPERTY(BlueprintReadOnly, Category = "RIXE|Graphics") FRixeGraphicsCaps Caps;
};

/** A named custom configuration. */
USTRUCT(BlueprintType)
struct FPS_API FRixeGraphicsCustomConfig
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "RIXE|Graphics") FString Name;
	UPROPERTY(BlueprintReadOnly, Category = "RIXE|Graphics") FRixeGraphicsValues Values;
};

/** One preset measured by the built-in benchmark (spec 30.2). Frame rates are frames really rendered. */
USTRUCT(BlueprintType)
struct FPS_API FRixeBenchmarkResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "RIXE|Graphics") ERixeGraphicsPreset Preset = ERixeGraphicsPreset::Balanced;
	UPROPERTY(BlueprintReadOnly, Category = "RIXE|Graphics") int32 Frames = 0;
	UPROPERTY(BlueprintReadOnly, Category = "RIXE|Graphics") float AvgFps = 0.f;
	/** 1 % low: the frame rate of the 99th-percentile frame time. */
	UPROPERTY(BlueprintReadOnly, Category = "RIXE|Graphics") float Low1Fps = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "RIXE|Graphics") float WorstFrameMs = 0.f;
};

/** A complete benchmark run: where, at which resolution, and the six presets. */
USTRUCT(BlueprintType)
struct FPS_API FRixeBenchmarkReport
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "RIXE|Graphics") TArray<FRixeBenchmarkResult> Results;
	UPROPERTY(BlueprintReadOnly, Category = "RIXE|Graphics") FDateTime When;
	UPROPERTY(BlueprintReadOnly, Category = "RIXE|Graphics") int32 ResX = 0;
	UPROPERTY(BlueprintReadOnly, Category = "RIXE|Graphics") int32 ResY = 0;
	UPROPERTY(BlueprintReadOnly, Category = "RIXE|Graphics") float SecondsPerPreset = 0.f;
	/** Map the test ran on. */
	UPROPERTY(BlueprintReadOnly, Category = "RIXE|Graphics") FString Scene;

	bool IsValid() const { return Results.Num() > 0; }
	const FRixeBenchmarkResult* Find(ERixeGraphicsPreset Preset) const;
};

/** Pure rules: preset table, support checks and tactical-visibility floors. No engine state. */
struct FPS_API FRixeGraphicsRules
{
	static constexpr int32 MinViewDistance = 1;	// distant enemies, props and cues stay drawn
	static constexpr int32 MinEffects = 1;		// smoke, explosions, tracers and objective signals stay visible
	static constexpr float MinResolutionScale = 50.f;
	static constexpr float MaxResolutionScale = 100.f;
	static constexpr int32 MaxCustomConfigs = 20;

	// Size of the menus, the HUD and their texts, in percent of the normal size (spec 22.3, 30.5).
	static constexpr int32 MinInterfaceSize = 80;
	static constexpr int32 MaxInterfaceSize = 120;
	static constexpr int32 InterfaceSizeStep = 10;
	static constexpr int32 NormalInterfaceSize = 100;
	/** The nearest offered size. */
	static int32 CleanInterfaceSize(int32 Percent);
	/** 0 means uncapped; otherwise a supported positive limit. */
	static int32 CleanFrameRateLimit(int32 Fps);

	static constexpr int32 MaxCustomNameLength = 32;

	static constexpr int32 NumGroups = 11;	// index NumGroups = resolution scale, NumGroups + 1 = hardware ray tracing
	static constexpr int32 RayTracingIndex = NumGroups + 1;
	enum : int32
	{
		ReconstructionIndex = RayTracingIndex + 1,
		AnisotropyIndex, BloomIndex, VignetteIndex, OcclusionIndex, GrainIndex, FringeIndex, BlurIndex, OptionCount
	};
	static int32& ImageChoice(FRixeGraphicsValues& Values, int32 Group);
	static int32 MaxImageChoice(int32 Group);

	/** A preset is recommended when its average reaches the target and its 1 % low reaches this share of it. */
	static constexpr float RecommendLowRatio = 0.75f;

	static FRixeGraphicsValues PresetValues(ERixeGraphicsPreset Preset);
	/** r.AntiAliasingMethod value for an anti-aliasing quality level. */
	static int32 AntiAliasingMethod(int32 Level);
	/**
	 * r.StaticMesh.MinLodQualityLevel: which model of the weapons is drawn, 0 (Ultra performance) to 4 (Ultra). It
	 * follows the materials level, the one that tells the presets apart; the meshes hold one model per level.
	 */
	static int32 WeaponDetail(const FRixeGraphicsValues& Values);
	/** Scalability level of group 0..NumGroups-1, in the order of FRixeGraphicsValues. */
	static int32& GroupLevel(FRixeGraphicsValues& Values, int32 Group);
	static int32 GroupLevel(const FRixeGraphicsValues& Values, int32 Group);
	/** Index of an FRixeGraphicsFallback::Option (NumGroups for ResolutionScale), INDEX_NONE if unknown. */
	static int32 GroupIndex(const FString& Option);
	static FString DisplayName(ERixeGraphicsPreset Preset);
	/** Accepts 0-5, 6/custom, or a short name (ultraperf, perf, balanced, high, veryhigh, ultra). */
	static bool ParsePreset(const FString& Text, ERixeGraphicsPreset& Out);
	/** Applies the floors and what the hardware supports; every change is recorded in OutFallbacks. */
	static FRixeGraphicsValues Resolve(const FRixeGraphicsValues& Requested, const FRixeGraphicsCaps& Caps, TArray<FRixeGraphicsFallback>& OutFallbacks);
	/** Trimmed name, or empty if invalid (empty, too long, or with characters other than letters, digits, space, - _ ' .). */
	static FString CleanCustomName(const FString& Name);

	/** Average, 1 % low and worst frame of a list of frame times in milliseconds. */
	static FRixeBenchmarkResult MeasureFrames(ERixeGraphicsPreset Preset, const TArray<double>& FrameMs);
	/** The best-looking measured preset that meets the target (see RecommendLowRatio); Ultra performance if none does. */
	static ERixeGraphicsPreset RecommendPreset(const FRixeBenchmarkReport& Report, float TargetFps);
};

/**
 * Selection state and its local file (Saved/RixeLocal/graphics.json, removed by the local data reset).
 * Plain C++ so the automation tests can run it without a game instance.
 */
class FPS_API FRixeGraphicsState
{
public:
	ERixeGraphicsPreset Preset = ERixeGraphicsPreset::Balanced;
	FString CustomName;
	FRixeGraphicsValues Values = FRixeGraphicsRules::PresetValues(ERixeGraphicsPreset::Balanced);
	TArray<FRixeGraphicsCustomConfig> CustomConfigs;
	/** Last two benchmark runs, for the before/after comparison. */
	FRixeBenchmarkReport LastBenchmark;
	FRixeBenchmarkReport PreviousBenchmark;
	/** Independent of the preset: a preset changes how the game looks, not how well its texts are read. */
	int32 InterfaceSize = FRixeGraphicsRules::NormalInterfaceSize;
	/** One press of the sprint key instead of holding it (spec 22.3). Kept with the display options to share their save, export and reset. */
	bool bSprintToggle = false;
	/** The weapon stays still on the screen while walking and moves less when drawn or reloaded (spec 75.3). */
	bool bReducedMotion = false;
	/** Old profiles keep the engine settings until the player explicitly chooses frame pacing. */
	bool bFramePacingConfigured = false;
	int32 FrameRateLimit = 0;
	int32 MenuFrameRateLimit = 0;
	bool bVSync = false;
	bool bFrameGeneration = false;
	ERixeUpscaler Upscaler = ERixeUpscaler::Unreal;
	ERixeReflex Reflex = ERixeReflex::Off;

	/**
	 * A damaged file is set aside and the last valid copy ("<Path>.bak") is used instead. Returns false without any
	 * usable file: the state is then the first-install default (Balanced).
	 */
	bool Load(const FString& Path);
	/** Keeps the previous valid file as "<Path>.bak". False when it could not be written, or bKeepFile is set. */
	bool Save(const FString& Path) const;
	/** Set by Load when the file on disk could be neither read nor set aside: Save must not replace it. */
	bool bKeepFile = false;
	void ResetToDefault();

	void SelectPreset(ERixeGraphicsPreset InPreset);
	/** Custom values not saved under a name. */
	void SelectCustomValues(const FRixeGraphicsValues& InValues);
	bool SelectCustomConfig(const FString& Name);
	/** Adds or overwrites; OutError is a short message for the player. */
	bool SaveCustomConfig(const FString& Name, const FRixeGraphicsValues& InValues, FString& OutError);
	bool RenameCustomConfig(const FString& OldName, const FString& NewName, FString& OutError);
	bool DeleteCustomConfig(const FString& Name);
	int32 FindCustomConfig(const FString& Name) const;
	/** The new run becomes the last one; the last one becomes the previous one. */
	void AddBenchmark(const FRixeBenchmarkReport& Report);

	FString ToJson() const;
	bool FromJson(const FString& Json);
};

/**
 * Applies and persists the graphics presets on game clients. Menu API (BlueprintCallable) and console commands
 * rixe.gfx.List, rixe.gfx.Preset <n|name>, rixe.gfx.Show (and test-only rixe.gfx.Sweep). Not created on a dedicated server.
 */
UCLASS()
class FPS_API URixeGraphicsSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	UFUNCTION(BlueprintPure, Category = "RIXE|Graphics")
	static TArray<FRixeGraphicsPresetInfo> GetPresets();

	/** Opens the graphics screen (presets, Personnalise, active values). Escape or "Fermer" closes it. */
	UFUNCTION(BlueprintCallable, Category = "RIXE|Graphics")
	void OpenGraphicsPanel();

	void CloseGraphicsPanel();
	TSharedPtr<SRixeGraphicsPanel> GetPanel() const { return Panel; }

	/**
	 * Replaces the prototype 4-level quality row of WBP_RixeMenu (PageGfx/RowQuality, hidden) with a "Preset" row
	 * whose button shows the active preset and opens the graphics screen. The prototype anti-aliasing row (RowAA) is
	 * hidden too: the anti-aliasing level sets the method. So is its window mode row (RowWindow), which saved a new
	 * mode at once: the graphics screen asks to confirm it (spec 30.8). True if the row was added.
	 */
	bool AddToMenu(UUserWidget* Menu);

	UFUNCTION(BlueprintPure, Category = "RIXE|Graphics")
	static FRixeGraphicsValues GetPresetValues(ERixeGraphicsPreset Preset);

	UFUNCTION(BlueprintCallable, Category = "RIXE|Graphics")
	FRixeGraphicsActive ApplyPreset(ERixeGraphicsPreset Preset);

	/** Applies custom values without saving them under a name ("Personnalise"). */
	UFUNCTION(BlueprintCallable, Category = "RIXE|Graphics")
	FRixeGraphicsActive ApplyCustomValues(const FRixeGraphicsValues& Values);

	UFUNCTION(BlueprintCallable, Category = "RIXE|Graphics")
	bool ApplyCustomConfig(const FString& Name, FRixeGraphicsActive& OutActive);

	UFUNCTION(BlueprintPure, Category = "RIXE|Graphics")
	FRixeGraphicsActive GetActive() const;

	UFUNCTION(BlueprintPure, Category = "RIXE|Graphics")
	TArray<FRixeGraphicsCustomConfig> GetCustomConfigs() const { return State.CustomConfigs; }

	UFUNCTION(BlueprintCallable, Category = "RIXE|Graphics")
	bool SaveCustomConfig(const FString& Name, const FRixeGraphicsValues& Values, FString& OutError);

	UFUNCTION(BlueprintCallable, Category = "RIXE|Graphics")
	bool RenameCustomConfig(const FString& OldName, const FString& NewName, FString& OutError);

	/** False when the name is unknown or the change could not be written (IsSaveFailed). */
	UFUNCTION(BlueprintCallable, Category = "RIXE|Graphics")
	bool DeleteCustomConfig(const FString& Name);

	/** Size of the menus, the HUD and their texts in percent, applied at once and saved (spec 22.3, 30.5). */
	UFUNCTION(BlueprintPure, Category = "RIXE|Graphics")
	int32 GetInterfaceSize() const { return State.InterfaceSize; }

	UFUNCTION(BlueprintCallable, Category = "RIXE|Graphics")
	void SetInterfaceSize(int32 Percent);

	/** Sprint on one press instead of a held key (spec 22.3), applied by URixeSprintToggleSubsystem and saved. */
	UFUNCTION(BlueprintPure, Category = "RIXE|Input")
	bool IsSprintToggle() const { return State.bSprintToggle; }

	UFUNCTION(BlueprintCallable, Category = "RIXE|Input")
	void SetSprintToggle(bool bToggle);

	/** Less movement of the weapon on the screen (spec 75.3), read by ARixeCharacter at every frame and saved. Changes nothing in the match. */
	UFUNCTION(BlueprintPure, Category = "RIXE|Graphics")
	bool IsMotionReduced() const { return State.bReducedMotion; }

	UFUNCTION(BlueprintCallable, Category = "RIXE|Graphics")
	void SetMotionReduced(bool bReduced);

	/** Frame pacing is independent of visual presets and does not change rendering quality. */
	int32 GetFrameRateLimit() const;
	int32 GetMenuFrameRateLimit() const { return State.MenuFrameRateLimit; }
	void SetMenuFrameRateLimit(int32 Limit);
	bool IsVSyncEnabled() const;
	int32 GetActiveFrameRateLimit() const;
	bool IsVSyncActive() const;
	void SetFramePacing(int32 Limit, bool bVSync);
	static bool SupportsUpscaler(ERixeUpscaler Mode);
	static ERixeUpscaler CurrentUpscaler();
	void SetUpscaler(ERixeUpscaler Mode);
	static bool HasFrameGeneration();
	static bool FrameGenerationEnabled();
	void SetFrameGeneration(bool bEnable);
	static bool HasReflex();
	static ERixeReflex CurrentReflex();
	void SetReflex(ERixeReflex Mode);

	/** Sends a size to the engine, without saving it. */
	static void ShowInterfaceSize(int32 Percent);

	/** True when the last save could not be written: the graphics screen says so. */
	bool IsSaveFailed() const { return bSaveFailed; }

	/** After the local data reset: back to the first-install default (Balanced), no saved configurations. */
	void ResetToFirstInstall();

	/** After an import replaced graphics.json: reads it again and applies the choice it holds. */
	void ReloadFromDisk();

	static FString StatePath();

	/** What the screen shows now, not what the settings file says. */
	static FRixeDisplayMode CurrentDisplay();

	/** Tries a window mode and size; without KeepDisplay() in time the old one comes back (spec 30.8). */
	bool TryDisplay(const FRixeDisplayMode& Wanted);
	void KeepDisplay();
	void RevertDisplay();
	bool IsDisplayWaiting() const { return Display.IsWaiting(); }
	int32 DisplaySecondsLeft() const { return Display.SecondsLeft(FPlatformTime::Seconds()); }

	/**
	 * Built-in benchmark (spec 30.2): measures the six presets one after another on the current view, without
	 * moving the camera, frame limit and vertical sync off during the measure. The player's choice is applied again
	 * at the end and nothing else is changed. False if a run is already in progress.
	 */
	UFUNCTION(BlueprintCallable, Category = "RIXE|Graphics")
	bool StartBenchmark(float SecondsPerPreset = 6.f);

	/** Stops a run and applies the player's choice again; nothing is recorded. */
	UFUNCTION(BlueprintCallable, Category = "RIXE|Graphics")
	void CancelBenchmark();

	UFUNCTION(BlueprintPure, Category = "RIXE|Graphics")
	bool IsBenchmarkRunning() const { return Bench.IsValid(); }

	/** Preset being measured and the share of the whole run done (0-1); false when no run is in progress. */
	bool GetBenchmarkProgress(ERixeGraphicsPreset& OutPreset, float& OutFraction) const;

	UFUNCTION(BlueprintPure, Category = "RIXE|Graphics")
	FRixeBenchmarkReport GetLastBenchmark() const { return State.LastBenchmark; }

	UFUNCTION(BlueprintPure, Category = "RIXE|Graphics")
	FRixeBenchmarkReport GetPreviousBenchmark() const { return State.PreviousBenchmark; }

	/** Broadcast when a run ends (completed or cancelled). */
	FSimpleMulticastDelegate OnBenchmarkFinished;

	/** On the game thread after the selected graphics configuration is applied. */
	FSimpleMulticastDelegate OnSettingsApplied;

	/** Seconds ignored after each preset switch (shader and streaming warm-up). */
	static constexpr float BenchmarkWarmUp = 1.5f;

private:
	struct FBenchRun;
	void ApplyAndSave();
	bool SaveState();
	/** Sends resolved values to the engine; bPersist also writes GameUserSettings.ini. */
	void ApplyToEngine(const FRixeGraphicsValues& Values, bool bPersist);
	bool TickBenchmark(float Delta);
	void FinishBenchmark(bool bCompleted);
	void HandleWidgetAdded(UWidget* Widget, ULocalPlayer* Player);
	void HandleWidgetRemoved(UWidget* Widget);
	void ShowGraphicsPanel();
	void RefreshMenuLabel();
	void BindQuickFramePacing(UUserWidget& Menu);
	void RefreshQuickFramePacing();
	void SyncMenuLimit();
	TWeakObjectPtr<UUserWidget> FrameLimitedMenu;
	bool bMenuLimitApplied = false;
	void EndDisplayChange(const TCHAR* Result);
	void RestoreDisplay();
	void RefreshPanel();

	UFUNCTION()
	void HandleMenuButton();

	UFUNCTION() void QuickFps60();
	UFUNCTION() void QuickFps120();
	UFUNCTION() void QuickFps144();
	UFUNCTION() void QuickFpsUnlimited();
	UFUNCTION() void QuickVSyncOn();
	UFUNCTION() void QuickVSyncOff();

	FDelegateHandle WidgetAddedHandle;
	FDelegateHandle WidgetRemovedHandle;
	TSharedPtr<SRixeGraphicsPanel> Panel;
	TWeakPtr<SWidget> FocusBeforePanel;
	bool bCursorBeforePanel = false;
	TWeakObjectPtr<UTextBlock> MenuLabel;

	FRixeGraphicsState State;
	bool bSaveFailed = false;
	FRixeGraphicsValues Applied;
	TArray<FRixeGraphicsFallback> Fallbacks;
	FRixeGraphicsCaps Caps;
	TSharedPtr<FBenchRun> Bench;

	FRixeDisplayChange Display = MakeDisplayChange();
	static FRixeDisplayChange MakeDisplayChange();
	FTSTicker::FDelegateHandle DisplayTicker;
};
