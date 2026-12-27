// RIXE phase 3 item 6 (minimal community safety): local block list.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GameFramework/OnlineReplStructs.h"
#include "RixeSafetySubsystem.generated.h"

class APlayerState;

/**
 * Client-side safety tools (spec 17.2 as limited by the zero-data decision of 6 December 2026):
 * - Block: hides a player's chat lines on this PC only (and mutes their voice if voice chat is ever switched on,
 *   RixeVoice.h). The list is saved on this PC (Saved/RixeSafety/Blocked.txt, display names) and nothing is sent.
 *   A blocked player who changes name stays blocked until they leave.
 * - There is no central report service. Community server operators moderate their own servers.
 * Chat commands: /block name, /unblock name, /blocks.
 */
UCLASS()
class FPS_API URixeSafetySubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Handles the safety chat commands. Returns true when Msg was one of them (it must not be sent). */
	UFUNCTION(BlueprintCallable, Category = "RIXE|Safety")
	bool HandleChatCommand(const FString& Msg, FString& OutNote);

	UFUNCTION(BlueprintCallable, Category = "RIXE|Safety")
	FString BlockPlayer(const FString& Name);

	UFUNCTION(BlueprintCallable, Category = "RIXE|Safety")
	FString UnblockPlayer(const FString& Name);

	UFUNCTION(BlueprintPure, Category = "RIXE|Safety")
	bool IsBlocked(const FString& Name) const;

	UFUNCTION(BlueprintPure, Category = "RIXE|Safety")
	TArray<FString> GetBlockedNames() const;

	/** True when PS is a blocked player: by display name, or seen under a blocked name earlier in this session. */
	UFUNCTION(BlueprintPure, Category = "RIXE|Safety")
	bool IsPlayerStateBlocked(const APlayerState* PS) const;

	/** Reads the block list file again (empty when it is missing). Used after a full local data reset. */
	void ReloadFromDisk() { Load(); }

	/** Largest block list that is read or written: several thousand names. */
	static constexpr int32 MaxFileBytes = 256 * 1024;

	/** Tests keep their block list away from the real one. */
	void SetFilePathForTests(const FString& Path) { FilePathOverride = Path; }

private:
	void Load();
	/** False when the list could not be written: the change then only holds until the game closes. */
	bool Save() const;
	void Tick();
	void SyncMutedNames();
	void ApplyVoiceMutes();
	/** Another (non-local, non-bot) player with this display name; null and bOutAmbiguous when several match. */
	APlayerState* FindPlayer(const FString& Name, bool* bOutAmbiguous = nullptr) const;
	APlayerState* LocalPlayerState() const;
	static FString CleanName(const FString& Name);
	FString FilePath() const;

	TArray<FString> Blocked;	// lower case
	/** The file exists but could not be read: writing the names known here would erase the others. */
	bool bUnread = false;
	FString FilePathOverride;
	FTimerHandle TickHandle;
	/** Unique net ids muted locally by this subsystem (string key -> id), so unblocking unmutes exactly them. */
	TMap<FString, FUniqueNetIdRepl> VoiceMuted;
	/** Players seen under a blocked name, so a rename does not lift the block. */
	TMap<TWeakObjectPtr<const APlayerState>, FString> SeenBlocked;
	/** New display names of those players, added to RixeMutedNames. */
	TArray<FString> RenamedNames;
};
