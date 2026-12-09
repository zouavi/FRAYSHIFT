// RIXE phase 3 item 6 (minimal community safety): local block list and player reports.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GameFramework/OnlineReplStructs.h"
#include "RixeSafetySubsystem.generated.h"

class APlayerState;

/**
 * Client-side safety tools (spec sections 12 phase 3 item 6 and 17.2):
 * - Block: hides a player's chat lines and mutes their voice locally. The list is saved on this PC
 *   (Saved/RixeSafety/Blocked.txt, display name and EOS product user id when known) and nothing is sent.
 * - Report: one of five categories plus up to 200 characters of context, sent to EOS Player Reports
 *   when both players have an EOS identity. Rate-limited on the client. No sanction is applied by the game.
 * Chat commands: /block name, /unblock name, /blocks, /report name category [context].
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

	/** True when PS matches a block entry: by verified EOS id when both sides have one, otherwise by display name. */
	UFUNCTION(BlueprintPure, Category = "RIXE|Safety")
	bool IsPlayerStateBlocked(const APlayerState* PS) const;

	/** True when an entry of the local block list holds this EOS product user id (used by private codes). */
	bool IsProductUserIdBlocked(const FString& ProductUserId) const;

	/** Category: harcelement, triche, spam, inapproprie, sabotage (English names accepted too). */
	UFUNCTION(BlueprintCallable, Category = "RIXE|Safety")
	FString ReportPlayer(const FString& Name, const FString& Category, const FString& Context);

	/** Internal: EOS report callback. */
	void HandleReportResult(int32 ResultCode);

	/** Reads the block list file again (empty when it is missing). Used after a full local data reset. */
	void ReloadFromDisk() { Load(); }

private:
	struct FBlockEntry
	{
		FString Name;	// lower case
		FString ProductUserId;
	};

	void Load();
	void Save() const;
	void Tick();
	void SyncMutedNames();
	void ApplyVoiceMutes();
	/** Another (non-local, non-bot) player with this display name; null and bOutAmbiguous when several match. */
	APlayerState* FindPlayer(const FString& Name, bool* bOutAmbiguous = nullptr) const;
	APlayerState* LocalPlayerState() const;
	bool IsLocalIdentity(const FString& Id) const;
	static bool EntryMatches(const FBlockEntry& E, const APlayerState* PS);
	static FString CleanName(const FString& Name);
	FString FilePath() const;

	TArray<FBlockEntry> Blocked;
	TMap<FString, double> LastReportByTarget;
	TArray<double> ReportTimes;
	FTimerHandle TickHandle;
	/** Unique net ids muted locally by this subsystem (string key -> id), so unblocking unmutes exactly them. */
	TMap<FString, FUniqueNetIdRepl> VoiceMuted;
	/** Current display names added to RixeMutedNames because their EOS id is blocked. */
	TArray<FString> NamesAddedById;
};
