// RIXE friends screen (spec 12, phase 3 item 2): add and remove friends from voluntarily shared friend codes.
#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class URixeLocalProfileSubsystem;
class SEditableTextBox;
class SVerticalBox;
class SWidgetSwitcher;
class SRixeSavePanel;
class SRixeBugReportPanel;

/**
 * Slate panel over URixeLocalProfileSubsystem. It shows friend names only: a permanent id is never displayed,
 * the player's own friend code is only copied to this PC's clipboard.
 */
class FPS_API SRixeFriendsPanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SRixeFriendsPanel) : _Profile(nullptr) {}
		SLATE_ARGUMENT(URixeLocalProfileSubsystem*, Profile)
		SLATE_ARGUMENT(FString, DisplayName)
		SLATE_EVENT(FSimpleDelegate, OnClose)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	/** Adds a friend from a typed or pasted code, shows the result and refreshes the list. */
	bool SubmitCode(const FString& Code);
	void RemoveById(FString FriendId);
	/** Saves the pseudonym used in the friend code and shows the result. */
	bool SavePseudonym(const FString& Name);
	int32 NumRows() const { return RowCount; }
	/** Switches between the friends list and "Mes données" (backup, restore, reset). */
	void ShowDataPage(bool bData);
	bool IsDataPageShown() const;
	TSharedPtr<SRixeSavePanel> GetDataPage() const { return DataPage; }
	/** "Signaler un bug" (spec 69): direct lobby entry closes the overlay on Back; Friends entry returns to the list. */
	void ShowBugPage(bool bCloseOnBack = false);
	void BackFromBugPage();
	bool IsBugPageShown() const;
	TSharedPtr<SRixeBugReportPanel> GetBugPage() const { return BugPage; }
	const FString& GetStatus() const { return Status; }
	/** Widget to focus when the panel opens. */
	TSharedPtr<SWidget> GetInitialFocus() const;

	virtual bool SupportsKeyboardFocus() const override { return true; }
	virtual FReply OnPreviewKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;

private:
	void CopyOwnCode();
	void RebuildList();

	TWeakObjectPtr<URixeLocalProfileSubsystem> Profile;
	FString DisplayName;
	FString Status;
	int32 RowCount = 0;
	bool bBugBackClosesPanel = false;
	FSimpleDelegate OnClose;
	TSharedPtr<SEditableTextBox> CodeBox;
	TSharedPtr<SEditableTextBox> PseudonymBox;
	TSharedPtr<SVerticalBox> List;
	TSharedPtr<SWidgetSwitcher> Pages;
	TSharedPtr<SRixeSavePanel> DataPage;
	TSharedPtr<SRixeBugReportPanel> BugPage;
};
