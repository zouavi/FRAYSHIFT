// RIXE "Signaler un bug" page of the friends screen (spec 69). See RixeBugReport.h: nothing is sent by the game.
#pragma once

#include "CoreMinimal.h"
#include "RixeBugReport.h"
#include "Widgets/SCompoundWidget.h"

class URixeLocalProfileSubsystem;
class SEditableTextBox;
class SMultiLineEditableTextBox;
class SVerticalBox;
class SWidgetSwitcher;

class FPS_API SRixeBugReportPanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SRixeBugReportPanel) : _Profile(nullptr) {}
		SLATE_ARGUMENT(URixeLocalProfileSubsystem*, Profile)
		SLATE_EVENT(FSimpleDelegate, OnBack)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	void SetCategory(int32 Index);
	void SetDescription(const FString& Text);
	/** The two consents of spec 69: nothing is added without them. */
	void SetConsent(bool bContext, bool bTechnical);
	/** Shows the exact content of the file that Save would write. */
	FString Preview();
	/** A technical report is only written after its preview: the first call shows it, the second saves. */
	bool Save();
	/** Empties the form: the next save is another report. */
	void NewReport();
	/** The next save completes this report. */
	void Complete(const FString& Id);
	bool Remove(FString Id);
	/** Rebuilds the list. Call each time the page is shown. */
	void Refresh();

	const FString& GetStatus() const { return Status; }
	const FString& GetCurrentId() const { return CurrentId; }
	int32 NumReports() const { return ReportCount; }
	/** The description: the only field that must be filled. */
	TSharedPtr<SWidget> GetInitialFocus() const;

private:
	/** Reads the fields, and the context and technical texts once so that the preview and the file are the same. */
	RixeBugReport::FDraft MakeDraft();
	TArray<FString> KnownNames() const;
	FString SavedRoot() const;
	void Changed();

	TWeakObjectPtr<URixeLocalProfileSubsystem> Profile;
	FString Status;
	FString CurrentId;
	FString ContextCache;
	FString TechnicalCache;
	FString PreviewText;
	int32 Category = 0;
	int32 ReportCount = 0;
	bool bContextAllowed = false;
	bool bTechnicalAllowed = false;
	bool bPreviewShown = false;
	FSimpleDelegate OnBack;
	TSharedPtr<SMultiLineEditableTextBox> DescriptionBox;
	TSharedPtr<SEditableTextBox> StepsBox;
	TSharedPtr<SEditableTextBox> ExpectedBox;
	TSharedPtr<SEditableTextBox> ObservedBox;
	TSharedPtr<SVerticalBox> List;
	TSharedPtr<SWidgetSwitcher> Lower;
};
