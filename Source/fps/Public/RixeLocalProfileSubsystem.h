// RIXE zero-data profile (decision of 6 December 2026, DECISIONS_ZERO_DATA_2026-12-06.md).
// Local random identity, local friends list, export/import and "reset my data". Nothing is sent anywhere.
#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "RixeCareerSave.h"
#include "RixeMatchHistory.h"
#include <atomic>
#include "Tasks/Pipe.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "RixeLocalProfileSubsystem.generated.h"

class SRixeFriendsPanel;
class SWidget;
class UEnhancedInputUserSettings;

/**
 * Local-only profile (no account, no server, no third-party service):
 * - Random identity: a GUID created at first launch and saved on this PC. It is not derived from the
 *   hardware, the IP or a name.
 * - Friends list: display name plus the friend's random id, saved on this PC (Saved/RixeLocal/Friends.txt).
 *   A friend is added in a match or from a friend code exchanged outside the game.
 * - Export/import: one text code to move the profile and friends to another PC.
 * - Reset: deletes every file of this subsystem. The publisher holds nothing to delete.
 * Friend code format: "<name>~<32 hex digits>". Export code: "RIXE1;<own id>;<friend code>;<friend code>...".
 */
UCLASS()
class FPS_API URixeLocalProfileSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void BeginDestroy() override;

	/** This installation's random id (32 hex digits). Never show it in the UI; share it only through a friend code. */
	UFUNCTION(BlueprintPure, Category = "RIXE|LocalProfile")
	FString GetLocalId() const;

	/** The code to give to a friend: "<name>~<LocalId>", the name being the chosen pseudonym, else DisplayName. */
	UFUNCTION(BlueprintPure, Category = "RIXE|LocalProfile")
	FString MakeFriendCode(const FString& DisplayName) const;

	/** The name the player chose for friend codes (spec 12 phase 3). Never sent to a match. Empty: none chosen. */
	UFUNCTION(BlueprintPure, Category = "RIXE|LocalProfile")
	FString GetPseudonym() const { return Pseudonym; }

	/** Saves the chosen pseudonym (Saved/RixeLocal/Pseudonym.txt). False and unchanged when nothing usable is left. */
	UFUNCTION(BlueprintCallable, Category = "RIXE|LocalProfile")
	bool SetPseudonym(const FString& Name, FString& OutNote);

	/**
	 * Servers the player added by hand (spec 12 phase 4 item 3), saved in Saved/RixeLocal/Servers.txt. No list is
	 * fetched from anywhere. Address: "a.b.c.d" or "a.b.c.d:port". The same name replaces the address.
	 */
	UFUNCTION(BlueprintCallable, Category = "RIXE|LocalProfile")
	bool AddServer(const FString& Name, const FString& Address, FString& OutNote);

	UFUNCTION(BlueprintCallable, Category = "RIXE|LocalProfile")
	bool RemoveServer(const FString& Name);

	/** Same, with the reason when nothing was removed for another cause than an unknown name (empty in that case). */
	bool TryRemoveServer(const FString& Name, FString& OutNote);

	/** Favourite servers as (name, "a.b.c.d:port"), in the order they were added. */
	TArray<TPair<FString, FString>> GetServers() const { return Servers; }

	/** Joins a favourite server with a temporary match alias. */
	UFUNCTION(BlueprintCallable, Category = "RIXE|LocalProfile")
	bool JoinServer(const FString& Name, FString& OutNote);

	/** Adds a friend from a friend code. OutNote is a short message for the player. Returns true when added or updated. */
	UFUNCTION(BlueprintCallable, Category = "RIXE|LocalProfile")
	bool AddFriendFromCode(const FString& Code, FString& OutNote);

	/** Adds a friend met in a match (display name and random id of that player). */
	UFUNCTION(BlueprintCallable, Category = "RIXE|LocalProfile")
	bool AddFriend(const FString& DisplayName, const FString& FriendId, FString& OutNote);

	/** Removes a friend by display name (case-insensitive) or by id. */
	UFUNCTION(BlueprintCallable, Category = "RIXE|LocalProfile")
	bool RemoveFriend(const FString& NameOrId);

	/** Same, with the reason when nothing was removed for another cause than an unknown name (empty in that case). */
	bool TryRemoveFriend(const FString& NameOrId, FString& OutNote);

	UFUNCTION(BlueprintPure, Category = "RIXE|LocalProfile")
	bool IsFriendId(const FString& FriendId) const;

	/** Friend display names, in the order they were added. */
	UFUNCTION(BlueprintPure, Category = "RIXE|LocalProfile")
	TArray<FString> GetFriendNames() const;

	/** Friends as (display name, id), in the order they were added. For the friends screen, which never shows the id. */
	TArray<TPair<FString, FString>> GetFriendEntries() const;

	/** Opens the friends screen on the local player's view and gives it mouse and keyboard (chat: /profil menu). */
	UFUNCTION(BlueprintCallable, Category = "RIXE|LocalProfile")
	void OpenFriendsPanel();

	UFUNCTION(BlueprintCallable, Category = "RIXE|LocalProfile")
	void CloseFriendsPanel();

	/** The open friends screen, or null (test commands). */
	TSharedPtr<SRixeFriendsPanel> GetFriendsPanel() const { return FriendsPanel; }

	/** One text code with the own id, friends, career, pseudonym, favourite servers and blocks (no settings). */
	UFUNCTION(BlueprintPure, Category = "RIXE|LocalProfile")
	FString ExportCode() const;

	/**
	 * The complete export, encrypted with a passphrase ("RIXE2:..."), see RixeSecureExport.h: ExportCode plus the graphics,
	 * crosshair and game settings files. Empty if the passphrase is too short.
	 */
	UFUNCTION(BlueprintPure, Category = "RIXE|LocalProfile")
	FString ExportEncryptedCode(const FString& Passphrase) const;

	/** Decrypts an encrypted export code and imports it like ImportCode. Changes nothing on a wrong passphrase or a modified code. */
	UFUNCTION(BlueprintCallable, Category = "RIXE|LocalProfile")
	bool ImportEncryptedCode(const FString& Code, const FString& Passphrase, FString& OutNote);

	/**
	 * Replaces the own id and the friends with the content of an export code. A file the code does not carry is left as
	 * it is. Settings files are only read from an encrypted code. Returns false (and changes nothing) if invalid.
	 */
	UFUNCTION(BlueprintCallable, Category = "RIXE|LocalProfile")
	bool ImportCode(const FString& Code, FString& OutNote);

	/** "Reset my data": deletes all local profile files and creates a fresh random id. */
	UFUNCTION(BlueprintCallable, Category = "RIXE|LocalProfile")
	void ResetAllData();

	/**
	 * Full local "reset my data" (spec 18, DECISIONS_ZERO_DATA section 5, PRIVACY_RULES): ResetAllData plus every other
	 * location of player data managed by the game on this PC (GetManagedDataLocations). Live settings go back to their
	 * defaults; a restart applies them everywhere. External copies (backup folder, exported codes) are not touched.
	 * Returns a short message for the player.
	 */
	UFUNCTION(BlueprintCallable, Category = "RIXE|LocalProfile")
	FString ResetAllGameData();
	FString TryResetAllGameData(bool& bComplete);

	/** Absolute paths (files and folders) that ResetAllGameData deletes besides Saved/RixeLocal. */
	UFUNCTION(BlueprintPure, Category = "RIXE|LocalProfile")
	TArray<FString> GetManagedDataLocations() const;

	/** Tests only: every location is taken under Root (a stand-in for the Saved folder) and live settings are left alone. */
	void SetSavedRootForTests(const FString& Root) { SavedRootOverride = Root; }
	/** Tests only: the keys an export reads and an import changes, in place of the player's. They are never saved. */
	void SetKeySettingsForTests(UEnhancedInputUserSettings* Settings);
	/** The Saved folder this profile works in (another one in tests). */
	FString SavedRoot() const;

	/** Chat commands: /profil pseudo, code, ajouter, retirer, liste, exporter, importer, exporter-chiffre, importer-chiffre, effacer confirmer. Returns true when the line was a /profil command. */
	bool HandleChatCommand(const FString& Msg, FString& OutNote);

	/** Career counters (XP, statistics...), saved in Saved/RixeLocal/Career.txt, see RixeCareerSave.h. Names: letters, digits, _ . - */
	UFUNCTION(BlueprintPure, Category = "RIXE|LocalProfile")
	int64 GetCounter(const FString& Name) const;

	/** Adds Delta to a counter and saves. False for an invalid name, a full table, a career written by a newer game or a failed write. */
	UFUNCTION(BlueprintCallable, Category = "RIXE|LocalProfile")
	bool AddToCounter(const FString& Name, int64 Delta);

	/**
	 * Adds each delta and saves once, on a worker thread: a save takes tens of milliseconds on a hard disk, too long for
	 * the frame of an elimination. Every other use of the career waits for it first.
	 */
	void AddToCountersInBackground(TMap<FString, int64> Deltas);

	/** Finished matches of this player, saved in Saved/RixeLocal/Matches.txt, see RixeMatchHistory.h. Nothing is added while the history is off. */
	void AddMatchInBackground(FRixeMatchRecord Match);
	/** Oldest first. */
	TArray<FRixeMatchRecord> GetMatches() const;
	bool IsMatchHistoryOn() const;
	bool SetMatchHistoryOn(bool bOn, FString& OutNote);
	/** Deletes every row and every copy of the file; the career totals stay. */
	bool EraseMatchHistory(FString& OutNote);
	/** Changes each time the history does, so that a screen knows when to read it again. */
	uint32 GetMatchesRevision() const { return MatchesRevision; }
	/** The counters and the match history are being written: reading them now waits for the disk. */
	bool IsCareerWriteRunning() const { return CareerPipe.HasWork(); }

	/** Counter names, sorted. */
	UFUNCTION(BlueprintPure, Category = "RIXE|LocalProfile")
	TArray<FString> GetCounterNames() const;

	/**
	 * Player-chosen backup folder (spec 18, DECISIONS_ZERO_DATA 2.7 / 7.4). Must be an existing absolute folder outside
	 * Saved/RixeLocal. Remembered in Saved/RixeLocal/BackupFolder.txt. The game never talks to a cloud provider: if the
	 * folder is synced by one, that is the player's own choice. Empty Folder forgets the setting.
	 */
	UFUNCTION(BlueprintCallable, Category = "RIXE|LocalProfile")
	bool SetBackupFolder(const FString& Folder, FString& OutNote);

	UFUNCTION(BlueprintPure, Category = "RIXE|LocalProfile")
	FString GetBackupFolder() const { return BackupFolder; }

	/** Writes the encrypted export code to "<backup folder>/RIXE-Backup-<UTC time>.rixe". Backups are always encrypted. */
	UFUNCTION(BlueprintCallable, Category = "RIXE|LocalProfile")
	bool BackupToFolder(const FString& Passphrase, FString& OutFile, FString& OutNote);

	/** Restores from a backup file, or from the newest RIXE-Backup-*.rixe of the backup folder when File is empty. */
	UFUNCTION(BlueprintCallable, Category = "RIXE|LocalProfile")
	bool RestoreFromBackup(const FString& Passphrase, const FString& File, FString& OutNote);

	/**
	 * The same two operations for the screen and the chat: the passphrase work (slow on purpose, RixeSecureExport.h) and the
	 * backup file are handled on a worker thread, so the game keeps running; Done is called later on the game thread.
	 * False (with a note, and Done never called) when nothing could start: no folder, short passphrase, or one already running.
	 */
	using FSecureDone = TFunction<void(bool bOk, const FString& Note)>;
	bool BackupInBackground(const FString& Passphrase, FString& OutNote, FSecureDone Done);
	bool RestoreInBackground(const FString& Passphrase, const FString& File, FString& OutNote, FSecureDone Done);
	bool IsSecureBusy() const { return SecureJob.IsSet(); }
	/** Waits for the running operation, completes it now and returns its success. False when none runs. For tests. */
	bool FinishSecureJob(FString* OutNote = nullptr);

	/** Reads the profile files again (the damaged-file rules of Load apply). For tests and a future "restore" screen. */
	void ReloadFromDisk();

	/** Format of the Saved/RixeLocal folder, written in Version.txt. Folders without it (older builds) are format 0. */
	static constexpr int32 ProfileFormat = 1;

	/**
	 * True when the profile folder was written by a newer game, or a damaged file could not be kept aside: it is read,
	 * never changed (the full reset excepted).
	 */
	UFUNCTION(BlueprintPure, Category = "RIXE|LocalProfile")
	bool IsReadOnly() const { return bReadOnly; }

	/** A random per-match alias such as "Joueur-4821". Not linked to the permanent id or the display name. */
	UFUNCTION(BlueprintPure, Category = "RIXE|LocalProfile")
	static FString MakeMatchAlias();

private:
	struct FFriend
	{
		FString Name;
		FString Id;	// 32 hex digits, lower case
	};

	void Load();
	/** Pseudonym and favourite servers. */
	void LoadExtras();
	/** False when nothing could be written (read-only profile, full or protected disk). */
	bool SaveServers() const;
	/** Before changing a list or the identity: starts from what is on disk (a second copy of the game may have written). */
	void RefreshFromDisk();
	/** False (with a note for the player) when the profile is read-only. */
	bool CanChange(FString& OutNote) const;
	/** Sets the format marker of this build. */
	void WriteFormatMarker() const;
	FString BuildExport(bool bWithSettings) const;
	bool ApplyImport(const FString& Code, bool bAllowSettings, FString& OutNote);
	/** Where an exported file section lives on this PC; empty for an unknown key. */
	FString ExportFilePath(const FString& Key) const;
	/** Makes the running game read the imported files again (graphics, crosshair, block list). */
	void ReloadImportedState();
	/** The keys of the player (the ones of the test, or none, in a test). */
	UEnhancedInputUserSettings* KeySettings() const;
	/** Puts the keys of an import in place, and keeps the file they replace. False if the section is not a list of keys. */
	bool RestoreKeys(const TArray<uint8>& Section, int32& OutIgnored);
	/** True when the file exists and holds a valid id. */
	static bool ReadProfileId(const FString& Path, FString& OutId);
	/** True when the file could be read. bOutBad is set when a non-empty line is not "<id><TAB><name>". */
	static bool ReadFriendsFile(const FString& Path, TArray<FFriend>& Out, bool& bOutBad);
	/** False when the profile or the friend list could not be written. */
	bool Save() const;
	void CreateNewId();
	/** Deletes Saved/RixeLocal and starts a new profile. False when something could not be deleted. */
	bool ResetProfile();
	static FString CleanName(const FString& Name);
	static bool NormalizeId(const FString& Raw, FString& OutId);
	FString ProfileDir() const;

	/** Deletes the logs of earlier runs left behind by a reset (the running log is locked while the game runs). */
	void FinishPendingLogCleanup();

	/** What the worker thread hands back: the encrypted code or the decrypted export in Text, the backup file in File. */
	struct FSecureResult
	{
		bool bOk = false;
		FString Note;
		FString File;
		FString Text;
	};
	struct FSecureJob
	{
		UE::Tasks::TTask<FSecureResult> Task;
		/** Game thread part; may change bOk and Note. */
		TFunction<void(FSecureResult&)> Apply;
		FSecureDone Done;
	};
	TOptional<FSecureJob> SecureJob;
	FTSTicker::FDelegateHandle SecureTicker;
	/** Work runs on a worker thread and must not touch this object. */
	bool StartSecureJob(FString& OutNote, TFunction<FSecureResult()> Work, TFunction<void(FSecureResult&)> Apply, FSecureDone Done);
	/** Waits for the worker and forgets its result: after a reset, a restore must not bring the data back. */
	void DropSecureJob();
	/** Shows the result of a chat command that ended later. */
	FSecureDone ChatNote() const;
	/** False (with a note) without a valid folder or with a short passphrase. */
	bool CanBackup(const FString& Passphrase, FString& OutNote) const;
	static FSecureResult WriteBackup(const FString& Folder, const FString& Plain, const FString& Passphrase);
	static FSecureResult ReadBackup(const FString& Folder, const FString& File, const FString& Passphrase);
	void ApplyBackup(FSecureResult& Result);

	TSharedPtr<SRixeFriendsPanel> FriendsPanel;
	/** What the friends screen covered (a menu or the game), restored when it closes. */
	bool bCursorBeforeFriendsPanel = false;
	TWeakPtr<SWidget> FocusBeforeFriendsPanel;
	FRixeCareerSave Career;
	/** Written by the same pipe as the career. */
	FRixeMatchHistory Matches;
	std::atomic<uint32> MatchesRevision{ 0 };
	/** Background career saves, in order. */
	mutable UE::Tasks::FPipe CareerPipe{ TEXT("RixeCareer") };
	/** Waits for them. Call before touching Career, Matches or their files. */
	void FinishCareerWrite() const { CareerPipe.WaitUntilEmpty(); }
	FString SavedRootOverride;
	TWeakObjectPtr<UEnhancedInputUserSettings> TestKeySettings;
	bool bReadOnly = false;
	FString BackupFolder;	// empty: none chosen
	FString LocalId;
	TArray<FFriend> Friends;
	FString Pseudonym;
	TArray<TPair<FString, FString>> Servers;
};
