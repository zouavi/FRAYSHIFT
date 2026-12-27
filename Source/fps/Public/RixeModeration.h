// RIXE server moderation (spec 27.7): the host of a game, or the operator of a community server, can remove a
// player, ban their network address for this run or for a number of days, and let another player remove players.
// Bans with a duration and the log of these actions are files on the server's own disk; nothing leaves the machine
// (DECISIONS_ZERO_DATA_2026-12-06.md section 2.10: sanctions belong to the server's operator). Neither file holds
// an address: a kept ban stores a salted digest of it (PRIVACY_RULES.md section 5 rule 3).
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "RixeModeration.generated.h"

class APlayerController;
class UNetConnection;

/**
 * Host chat commands /joueurs, /kick NAME, /ban NAME [Nj|toujours], /bans, /unban [NAME], /modo NAME, /demodo NAME,
 * and the same as console commands rixe.players, rixe.kick, rixe.ban, rixe.bans, rixe.unban, rixe.mod, rixe.unmod
 * (the only way on a dedicated server). All of them act on the server's game mode, so a client that types them gets
 * a refusal and sends nothing; the one exception is /kick from a player the host has made a moderator.
 */
UCLASS()
class FPS_API URixeModerationSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** Ban duration in days: until the process stops (memory only), or no end (written to disk). */
	static constexpr int32 UntilStop = 0;
	static constexpr int32 NoEnd = -1;
	static constexpr int32 MaxDays = 3650;
	/** Largest ban list that is read or written: several thousand bans. The list is read at every login. */
	static constexpr int32 MaxBanFileBytes = 1024 * 1024;

	/** Returns true when Msg is a moderation command; OutNote is the text to show. Actor is written to the log. */
	bool HandleChatCommand(const FString& Msg, FString& OutNote, const FString& Actor = TEXT("hote"));

	/** Server: /kick sent by a connected player; ignored unless the host made them a moderator. */
	void HandleModeratorKick(APlayerController* Moderator, const FString& TargetName);

	/** Called by ARixeGameSession for every login: removes a banned address on the next frame. */
	void HandlePostLogin(APlayerController* Player);

	/** An empty address (local player) is never banned. */
	void Ban(const FString& Address, const FString& Name = FString(), int32 Days = UntilStop);
	bool IsBanned(const FString& Address) const;
	/** Lifts the bans of that name, or all of them when Name is empty; returns how many addresses were freed. */
	int32 LiftBans(const FString& Name);
	/** Names and ends of the active bans (never the addresses). */
	FString DescribeBans() const;

	/** Appends one line to ServerAdmin.log (UTC time, who, what, on whom; no address). */
	void Trace(const FString& Actor, const TCHAR* Action, const FString& Target) const;

	/** Tests keep their ban list and log away from the real ones. */
	void SetDataDirForTests(const FString& Dir) { DataDirOverride = Dir; }

	/** "" -> UntilStop, "toujours" -> NoEnd, "7j" -> 7; false for anything else. */
	static bool ParseBanDuration(const FString& Text, int32& OutDays);

private:
	struct FStoredBan
	{
		FString Salt;
		FString Digest;	// of the address, never the address itself
		FString Name;
		int64 Expiry = 0;	// Unix time, 0 = no end
		bool Matches(const FString& Address) const;
	};
	static FString AddressDigest(const FString& Salt, const FString& Address);

	FString Kick(const FString& PlayerName, bool bBan, int32 Days, const FString& Actor);
	/** The same for a player who lost the connection and whose place is kept. False when there is none of that name. */
	bool RemoveAbsent(const FString& PlayerName, bool bBan, int32 Days, FString& OutName);
	FString SetModerator(const FString& PlayerName, bool bModerator, const FString& Actor);
	FString ListPlayers() const;
	bool IsModerator(const APlayerController* Player) const;
	FString DataDir() const;
	/**
	 * The bans on disk that have not expired; read each time, so a data reset is never undone. False when the file
	 * exists but cannot be read or is too large: it must then not be written, that would lift the bans it holds.
	 */
	bool LoadStoredBans(TArray<FStoredBan>& Bans) const;
	bool SaveStoredBans(const TArray<FStoredBan>& Bans) const;

	/** Bans until the process stops: address -> name at the time of the ban. */
	TMap<FString, FString> SessionBans;
	/** By connection, so the role survives a match restart and ends with the connection. */
	TSet<TWeakObjectPtr<UNetConnection>> Moderators;
	FString DataDirOverride;
};
