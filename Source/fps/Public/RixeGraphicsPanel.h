// RIXE graphics screen (spec 30.1): the six presets, the separate "Personnalise" entry with named configurations,
// the values really active and every option replaced because this PC does not support it.
#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "RixeGraphicsPresets.h"

class SEditableTextBox;
class SVerticalBox;

class FPS_API SRixeGraphicsPanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SRixeGraphicsPanel) : _Graphics(nullptr) {}
		SLATE_ARGUMENT(URixeGraphicsSubsystem*, Graphics)
		SLATE_EVENT(FSimpleDelegate, OnClose)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	/** Rebuilds the content from the subsystem (after any change). */
	void Refresh();

	// Actions, also used by the automation test.
	void ChoosePreset(ERixeGraphicsPreset Preset);
	void Step(int32 Group, int32 Delta);	// Group 0-10: scalability groups, 11: resolution scale
	void ApplyDraft();
	void CancelDraft();
	/** Default view: the six presets and "Personnaliser"; custom view: every option. */
	void ShowCustom(bool bShow);
	bool IsShowingCustom() const { return bShowCustom; }
	/** Benchmark view (spec 30.2): run the test, results, recommendation for a frame-rate target. */
	void ShowBenchmark(bool bShow);
	bool IsShowingBenchmark() const { return bShowBenchmark; }
	void StartBenchmark();
	void SetBenchmarkTarget(float Fps);
	float GetBenchmarkTarget() const { return BenchTarget; }
	void SaveDraft(const FString& Name);
	void LoadConfig(const FString& Name);
	void RenameConfig(const FString& OldName, const FString& NewName);
	void DeleteConfig(const FString& Name);

	const FRixeGraphicsValues& GetDraft() const { return Draft; }
	const FString& GetStatus() const { return Status; }
	TSharedPtr<SWidget> GetInitialFocus() const;

	/** Player-facing names. */
	static FText GroupName(int32 Group);
	static FText LevelName(int32 Level);
	/** Text of a group (level name), the resolution (percent) or ray tracing (on/off). */
	static FText ValueText(const FRixeGraphicsValues& Values, int32 Group);
	static FText GroupHelp(int32 Group);
	static FText PresetHelp(ERixeGraphicsPreset Preset);

	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnPreviewKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;

private:
	TSharedRef<SWidget> BuildContent();
	void BuildBenchmark(const TSharedRef<SVerticalBox>& Box);

	TWeakObjectPtr<URixeGraphicsSubsystem> Graphics;
	FSimpleDelegate OnClose;
	FRixeGraphicsValues Draft;
	bool bDraftDirty = false;
	bool bShowCustom = false;
	bool bShowBenchmark = false;
	float BenchTarget = 60.f;
	FString Status;
	TSharedPtr<SVerticalBox> Body;
	TSharedPtr<SEditableTextBox> NameBox;
	TSharedPtr<SWidget> CloseButton;
};
