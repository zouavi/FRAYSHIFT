// RIXE "Mes données" page of the friends screen (spec 12, phase 5 items 1, 3, 5, 6 and 7): local statistics, encrypted
// backup to a folder the player chooses, restore and full reset, without typing chat commands.
#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"

class URixeLocalProfileSubsystem;
class SEditableTextBox;

class FPS_API SRixeSavePanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SRixeSavePanel) : _Profile(nullptr) {}
		SLATE_ARGUMENT(URixeLocalProfileSubsystem*, Profile)
		SLATE_EVENT(FSimpleDelegate, OnBack)
		/** A restore or a reset changed the profile. */
		SLATE_EVENT(FSimpleDelegate, OnDataChanged)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	/** Remembers the backup folder; empty forgets it. */
	bool ChooseFolder(const FString& Folder);
	/** Starts an encrypted backup in the folder; the result is shown when it ends. False when nothing started. */
	bool Backup(const FString& Passphrase);
	/** Starts the restore of the newest backup of the folder; same rules. */
	bool RestoreLatest(const FString& Passphrase);
	/** The first call only arms the button, the second erases. True when the data was erased. */
	bool Erase();
	bool IsEraseArmed() const { return bEraseArmed; }
	/** Disarms the erase button and shows the current folder. Call each time the page is shown. */
	void Refresh();

	/** Personal statistics saved on this PC. They prove nothing about a competitive result (spec 18). */
	FString StatsText() const;
	const FString& GetStatus() const { return Status; }

private:
	/** A backup or a restore ended. */
	void ShowResult(bool bOk, const FString& Note);

	TWeakObjectPtr<URixeLocalProfileSubsystem> Profile;
	FString Status;
	bool bEraseArmed = false;
	FSimpleDelegate OnBack;
	FSimpleDelegate OnDataChanged;
	TSharedPtr<SEditableTextBox> FolderBox;
	TSharedPtr<SEditableTextBox> PassphraseBox;
};
