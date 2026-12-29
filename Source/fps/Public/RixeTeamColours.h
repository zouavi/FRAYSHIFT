// RIXE ally and enemy colours (spec 88): a personal choice saved on this PC only. It changes what this player sees,
// never the rules, the server or what others see.
#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Engine/EngineBaseTypes.h"
#include "GameFramework/SaveGame.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "RixeTeamColours.generated.h"

class ACharacter;
class UMaterialInstanceDynamic;
class UProgressBar;
class UTextBlock;
class SRixeTeamColourPanel;

/** Official red/blue, one palette per main type of colour blindness, or the player's own two hues. */
enum class ERixeColourPreset : uint8 { Official, Deuteranopia, Protanopia, Tritanopia, Custom, Count };

UCLASS()
class FPS_API URixeColourPrefs : public USaveGame
{
	GENERATED_BODY()

public:
	static const TCHAR* const SlotName;

	UPROPERTY()
	uint8 Preset = 0;

	/** Custom choice: hues in degrees. Saturation and brightness are fixed, so a colour is never dimmed or glowing. */
	UPROPERTY()
	float AllyHue = 220.f;

	UPROPERTY()
	float EnemyHue = 30.f;

	/** Brings every value back into range (a save file can be edited by hand). */
	void Sanitize();

	ERixeColourPreset GetPreset() const { return static_cast<ERixeColourPreset>(Preset); }
};

namespace RixeColours
{
	struct FPair
	{
		FLinearColor Ally;
		FLinearColor Enemy;
	};

	enum class EVerdict : uint8 { Ok, Warning, Refused };

	/** The official team colours ("Paint Tint"): 0 red, 1 blue. */
	FPS_API FLinearColor Official(int32 Team);

	FPS_API FPair PresetPair(ERixeColourPreset Preset);
	FPS_API FLinearColor HueColour(float Hue);
	FPS_API FPair PairOf(const URixeColourPrefs& Prefs);

	/**
	 * Contrast check (spec 88.2): refused when the two colours are too close, or when the enemy would stand out from
	 * the backgrounds less than the official red does; warned when they get close under a colour blindness.
	 */
	FPS_API EVerdict Check(const FPair& Pair);

	/** Colour of a team as seen by a player of ViewerTeam: ally or enemy. */
	FPS_API FLinearColor ForTeam(const FPair& Pair, int32 Team, int32 ViewerTeam);

	/** Colour of a team label of WBP_RixeHUD for this viewer; false for the texts that are not one. */
	FPS_API bool HudLabelColour(FName Widget, const FPair& Pair, int32 ViewerTeam, FLinearColor& Out);

	/** For C++ interface elements: the player's colour for a team, or Default while the official colours are on. */
	FPS_API FLinearColor InterfaceColour(const UObject* WorldContext, int32 Team, const FLinearColor& Default);

	/** Green for an ally and red for an enemy, on the health bars and the radar, while the official colours are on. */
	FPS_API FPair MarkerPair();

	/** The colour of a team on the radar: the player's own palette first, then the marker pair. */
	FPS_API FLinearColor MarkerColour(const UObject* WorldContext, int32 Team, int32 ViewerTeam);
}

/** Loads the choice and applies it, on this PC only, to the characters, health bars and HUD team labels this player sees. */
UCLASS()
class FPS_API URixeTeamColoursSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	URixeColourPrefs* GetPrefs();
	void SavePrefs();
	/** True when the last save could not be written: the settings screen says so. */
	bool IsSaveFailed() const { return bSaveFailed; }
	void ResetPrefs();
	/** Reads the save again (after an import). */
	void ReloadPrefs();

	/** False while the official colours are on, including when a saved custom choice is refused. */
	bool GetActivePair(RixeColours::FPair& Out);

	void OpenPanel();
	void ClosePanel();

private:
	void HandlePostActorTick(UWorld* World, ELevelTick TickType, float DeltaSeconds);
	void Apply(UWorld* World, const RixeColours::FPair& Pair);
	void Restore(UWorld* World);
	void TintBars(UWorld* World, const RixeColours::FPair& Pair);
	void TintHud(UWorld* World, const RixeColours::FPair& Pair, int32 Viewer);

	UPROPERTY()
	TObjectPtr<URixeColourPrefs> Prefs;
	bool bSaveFailed = false;

	struct FTint
	{
		FLinearColor Original;
		FLinearColor Set;
	};
	TMap<TWeakObjectPtr<UMaterialInstanceDynamic>, FTint> Tints;
	TMap<TWeakObjectPtr<UTextBlock>, FTint> Labels;
	struct FBars
	{
		TArray<TWeakObjectPtr<UProgressBar>> Found;
		double NextSearch = 0.0;
	};
	/** Overhead health bars, found once for each character. */
	TMap<TWeakObjectPtr<ACharacter>, FBars> Bars;
	double NextBarPrune = 0.0;
	/** Team labels of the open HUD, so that the search does not run every frame. */
	TArray<TWeakObjectPtr<UTextBlock>> HudLabels;
	TWeakObjectPtr<UWorld> HudWorld;
	double NextHudSearch = 0.0;
	bool bApplied = false;
	double NextPrune = 0.0;

	TSharedPtr<SRixeTeamColourPanel> Panel;
	FDelegateHandle TickHandle;
};
