// RIXE graphics screen (spec 30.1): one page with the six presets, the "Personnalise" options (each click applies
// at once), named configurations, the values really active and every option replaced because this PC does not
// support it.
#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "RixeGraphicsPresets.h"

/** Retain the text history when a preset appears on the persistent menu. */
FText RixePresetText(ERixeGraphicsPreset Preset);

class SEditableTextBox;
class SHorizontalBox;
class SVerticalBox;

class FPS_API SRixeGraphicsPanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SRixeGraphicsPanel) : _Graphics(nullptr) {}
		SLATE_ARGUMENT(URixeGraphicsSubsystem*, Graphics)
		SLATE_EVENT(FSimpleDelegate, OnClose)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	/** Rebuilds the content (view, more options, saved list). Value changes only repaint: focus is kept. */
	void Refresh();

	// Actions, also used by the automation test. A change applies at once.
	void ChoosePreset(ERixeGraphicsPreset Preset);
	/** Group 0-10: scalability level; NumGroups: 3D resolution in percent; RayTracingIndex: 0 or 1. */
	void SetValue(int32 Group, int32 Value);
	/** Puts back what was active when the screen was opened. */
	void Undo();
	bool CanUndo() const;
	/** The essential options are always shown; this adds all the others. */
	void ShowAllOptions(bool bShow);
	bool IsShowingAllOptions() const { return bShowAll; }
	void ShowSaved(bool bShow);
	/** Benchmark view (spec 30.2): run the test, results, recommendation for a frame-rate target. */
	void ShowBenchmark(bool bShow);
	bool IsShowingBenchmark() const { return bShowBenchmark; }
	void StartBenchmark();
	void SetBenchmarkTarget(float Fps);
	float GetBenchmarkTarget() const { return BenchTarget; }
	void SaveCurrent(const FString& Name);
	void LoadConfig(const FString& Name);
	void RenameConfig(const FString& OldName, const FString& NewName);
	void DeleteConfig(const FString& Name);

	/** The player's choice, and what is really shown as active (differs where this PC replaces an option). */
	const FRixeGraphicsValues& GetChoice() const { return Choice; }
	const FRixeGraphicsValues& GetShown() const { return Shown; }
	ERixeGraphicsPreset GetPreset() const { return Preset; }
	const FString& GetStatus() const { return Status; }
	TSharedPtr<SWidget> GetInitialFocus() const;

	/** Player-facing names. */
	static FText GroupName(int32 Group);
	static FText LevelName(int32 Level);
	static FText GroupHelp(int32 Group);
	/** After an attempt began or ended: shows the question, or the settings again. */
	void DisplayChanged();

	/** Sizes offered for a window mode, smallest first; empty for borderless, which always fills the screen. */
	static TArray<FIntPoint> DisplaySizes(EWindowMode::Type Window);

	static FText PresetHelp(ERixeGraphicsPreset Preset);

	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnPreviewKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;

private:
	/** Reads the active setting back from the subsystem and repaints the replacement lines. */
	void Sync();
	void UpdateWarnings();
	int32 MaxLevel() const;
	void BuildMain(const TSharedRef<SVerticalBox>& Box);
	void BuildSaved(const TSharedRef<SVerticalBox>& Box);
	void BuildBenchmark(const TSharedRef<SVerticalBox>& Box);
	void AddOptionRow(const TSharedRef<SVerticalBox>& Box, int32 Group);
	void BuildDisplay(const TSharedRef<SVerticalBox>& Box);
	void BuildDisplayQuestion();
	void BuildInterfaceSize(const TSharedRef<SVerticalBox>& Box);
	int32 InterfaceSize() const;
	void SetInterfaceSize(int32 Percent);
	void BuildFramePacing(const TSharedRef<SVerticalBox>& Box);
	void BuildMotion(const TSharedRef<SVerticalBox>& Box);
	bool IsMotionReduced() const;
	void SetMotionReduced(bool bReduced);
	/** The display picked in the row: what the screen shows until the player picks another one. */
	FRixeDisplayMode PickedDisplay() const;
	void PickWindow(EWindowMode::Type Window);
	void StepSize(int32 Step);
	bool IsNewDisplay() const;

	TWeakObjectPtr<URixeGraphicsSubsystem> Graphics;
	FSimpleDelegate OnClose;

	ERixeGraphicsPreset Preset = ERixeGraphicsPreset::Balanced;
	FString CustomName;
	FRixeGraphicsValues Choice;
	FRixeGraphicsValues Shown;

	// What was active when the screen was opened, for Undo().
	ERixeGraphicsPreset OpenedPreset = ERixeGraphicsPreset::Balanced;
	FString OpenedName;
	FRixeGraphicsValues OpenedChoice;
	int32 OpenedInterfaceSize = FRixeGraphicsRules::NormalInterfaceSize;
	bool bOpenedMotionReduced = false;
	int32 OpenedFrameRateLimit = 0;
	int32 OpenedMenuLimit = 0;
	bool bOpenedVSync = false;
	bool bOpenedFrameGeneration = false;
	ERixeUpscaler OpenedUpscaler = ERixeUpscaler::Unreal;
	ERixeReflex OpenedReflex = ERixeReflex::Off;

	TOptional<FRixeDisplayMode> DisplayPick;
	bool bShowAll = false;
	bool bShowSaved = false;
	bool bShowBenchmark = false;
	float BenchTarget = 60.f;
	FString Status;
	TSharedPtr<SVerticalBox> Body;
	TSharedPtr<SVerticalBox> Warnings;
	TSharedPtr<SEditableTextBox> NameBox;
	TSharedPtr<SWidget> CloseButton;
};
