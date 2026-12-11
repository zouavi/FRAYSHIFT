// Graphics presets (spec section 30.1, DECISIONS_SETTINGS_LICENSE_2026-11-28 section 3): six presets plus a separate
// "Personnalise" (custom) entry with named saved configurations. Presets only set rendering scalability and the
// 3D resolution scale: never gameplay, collisions, network rules or anything that carries tactical information.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "RixeGraphicsPresets.generated.h"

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
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "RIXE|Graphics") int32 Shadows = 2;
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

/** Pure rules: preset table, support checks and tactical-visibility floors. No engine state. */
struct FPS_API FRixeGraphicsRules
{
	static constexpr int32 MinViewDistance = 1;	// distant enemies, props and cues stay drawn
	static constexpr int32 MinEffects = 1;		// smoke, explosions, tracers and objective signals stay visible
	static constexpr float MinResolutionScale = 50.f;
	static constexpr float MaxResolutionScale = 100.f;
	static constexpr int32 MaxCustomConfigs = 20;
	static constexpr int32 MaxCustomNameLength = 32;

	static constexpr int32 NumGroups = 11;	// index NumGroups = resolution scale, NumGroups + 1 = hardware ray tracing
	static constexpr int32 RayTracingIndex = NumGroups + 1;

	static FRixeGraphicsValues PresetValues(ERixeGraphicsPreset Preset);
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

	/** Returns false if the file is missing or unreadable: the state is then the first-install default (Balanced). */
	bool Load(const FString& Path);
	bool Save(const FString& Path) const;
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

	/**
	 * Replaces the prototype 4-level quality row of WBP_RixeMenu (PageGfx/RowQuality, hidden) with a "Preset" row
	 * whose button shows the active preset and opens the graphics screen. True if the row was added.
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

	UFUNCTION(BlueprintCallable, Category = "RIXE|Graphics")
	bool DeleteCustomConfig(const FString& Name);

	/** After the local data reset: back to the first-install default (Balanced), no saved configurations. */
	void ResetToFirstInstall();

	static FString StatePath();

private:
	void ApplyAndSave();
	void HandleWidgetAdded(UWidget* Widget, ULocalPlayer* Player);
	void HandleWidgetRemoved(UWidget* Widget);
	void ShowGraphicsPanel();
	void RefreshMenuLabel();

	UFUNCTION()
	void HandleMenuButton();

	FDelegateHandle WidgetAddedHandle;
	FDelegateHandle WidgetRemovedHandle;
	TSharedPtr<SRixeGraphicsPanel> Panel;
	TWeakPtr<SWidget> FocusBeforePanel;
	bool bCursorBeforePanel = false;
	TWeakObjectPtr<UTextBlock> MenuLabel;

	FRixeGraphicsState State;
	FRixeGraphicsValues Applied;
	TArray<FRixeGraphicsFallback> Fallbacks;
	FRixeGraphicsCaps Caps;
};
