// RIXE phase 3 (private path): shareable codes to join a private match.
#pragma once

#include "CoreMinimal.h"
#include "RixeConnectCode.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/TimerHandle.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "RixePrivateCodeSubsystem.generated.h"

class AGameModeBase;
class SRixeConnectPanel;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FRixeCodeResult, bool, bSuccess, const FString&, CodeOrMessage);

/**
 * Two kinds of codes:
 * - Connection code (the approved path, no service and no account): "RIXE-..." holds the host's address, an
 *   expiry time and a session secret (RixeConnectCode.h). The host's ARixeGameSession checks the secret at
 *   login. The player pastes it in the connection screen, which says the host will see their IP address.
 * - Legacy EOS code (kept until the replacement is tested between two machines, "/code eos"), below.
 *
 * Legacy EOS code: the host creates an EOS lobby whose id is derived from a short random code (a hash of the code, so the code
 * itself is never published). The lobby is not advertised and cannot be found by search; only someone who
 * knows the code can compute its id and join it with EOS_Lobby_JoinLobbyById. Members then read the lobby
 * attributes: expiry time, build version and the host's direct address, and travel to the host over the
 * existing direct connection path. One lobby seat per guest, so the lobby size limits the number of uses.
 *
 * Needs EOS (anonymous login). Codes contain no personal data: 8 characters from a 32-symbol alphabet
 * (40 random bits). Join attempts are limited to 5 per minute per player. The host revokes the code at expiry,
 * when it stops hosting and on shutdown. With rixe.net.EOSP2P=0 (default) the published address is the host's
 * local IP and port (same LAN, or a forwarded port). With rixe.net.EOSP2P=1 on both sides, a host listening
 * through EOS P2P publishes "[EOS:<its product user id>]" and players connect through EOS NAT traversal/relays.
 */
UCLASS()
class FPS_API URixePrivateCodeSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Guest seats of a code: 6v6 is the standard core size (DECISIONS_ONLINE_MODES_2026-12-03), so host + 11 guests. */
	static constexpr int32 DefaultGuestSeats = 11;

	/**
	 * Host: creates a connection code valid for ValidMinutes (1..240) and MaxUses players (1..15). It replaces the
	 * previous one. Address: "a.b.c.d[:port]" to reach this PC from outside; empty for its local network address.
	 * Needs a hosted match. GetLastMessage tells the result.
	 */
	UFUNCTION(BlueprintCallable, Category = "RIXE|ConnectCode")
	bool CreateConnectCode(int32 ValidMinutes, int32 MaxUses, const FString& Address);

	/** Host: no new player can join with the connection code. */
	UFUNCTION(BlueprintCallable, Category = "RIXE|ConnectCode")
	void RevokeConnectCode();

	/** The active connection code, empty when there is none or it expired. */
	UFUNCTION(BlueprintPure, Category = "RIXE|ConnectCode")
	FString GetConnectCode() const;

	/** Copies the active connection code to this PC's clipboard. */
	UFUNCTION(BlueprintCallable, Category = "RIXE|ConnectCode")
	bool CopyConnectCode() const;

	/** Player: checks a pasted connection code and travels to the host. */
	UFUNCTION(BlueprintCallable, Category = "RIXE|ConnectCode")
	bool JoinConnectCode(const FString& Code);

	/** Opens the private match screen (chat: /code menu), with a code already filled in if given. */
	UFUNCTION(BlueprintCallable, Category = "RIXE|ConnectCode")
	void OpenConnectPanel(const FString& InitialCode);

	UFUNCTION(BlueprintCallable, Category = "RIXE|ConnectCode")
	void CloseConnectPanel();

	/** Host: login check of ARixeGameSession. Empty to let the player in. */
	FString ApproveConnect(const FString& Options);

	/** Legacy EOS code. Host: creates a code valid for ValidMinutes (1..240) and MaxUses players (1..15). */
	UFUNCTION(BlueprintCallable, Category = "RIXE|PrivateCode")
	void CreateCode(int32 ValidMinutes = 60, int32 MaxUses = 11);

	/** Host: revokes the current code (destroys the lobby). */
	UFUNCTION(BlueprintCallable, Category = "RIXE|PrivateCode")
	void RevokeCode();

	/**
	 * Player: a connection code opens the private match screen so the player confirms. A legacy EOS code joins its
	 * lobby and, when valid, travels to the host (PlayerName is sent as ?Name=).
	 */
	UFUNCTION(BlueprintCallable, Category = "RIXE|PrivateCode")
	void JoinWithCode(const FString& Code, const FString& PlayerName);

	/** True when Text is a connection code or a legacy EOS code (8 code symbols) rather than an address. */
	UFUNCTION(BlueprintPure, Category = "RIXE|PrivateCode")
	static bool LooksLikeCode(const FString& Text);

	UFUNCTION(BlueprintPure, Category = "RIXE|PrivateCode")
	FString GetCurrentCode() const { return CurrentCode; }

	/**
	 * Chat commands: /code [minutes], /code ip ADDRESS, /code menu, /code off, /code show, /code copy,
	 * /code eos [minutes] (legacy), /join CODE. Returns true when handled.
	 */
	UFUNCTION(BlueprintCallable, Category = "RIXE|PrivateCode")
	bool HandleChatCommand(const FString& Msg, FString& OutNote);

	/** Last result, readable by the HUD (French player text). */
	UFUNCTION(BlueprintPure, Category = "RIXE|PrivateCode")
	FString GetLastMessage() const { return LastMessage; }

	UPROPERTY(BlueprintAssignable, Category = "RIXE|PrivateCode")
	FRixeCodeResult OnCodeCreated;

	UPROPERTY(BlueprintAssignable, Category = "RIXE|PrivateCode")
	FRixeCodeResult OnJoinResult;

	// Internal: EOS callbacks.
	void HandleCreated(int32 Result, const FString& LobbyId);
	void HandleUpdated(int32 Result);
	void HandleJoined(int32 Result, const FString& LobbyId);
	/** Host: a member's status changed in a lobby; members on the host's block list are removed. */
	void HandleMemberStatus(const FString& LobbyId, const FString& MemberId, int32 Status);

	static FString MakeCode();
	static FString NormalizeCode(const FString& In);
	/** EOS lobby id for a normalized code (a hash: the code is never published). */
	static FString LobbyIdForCode(const FString& Code);

	/** True when ProductUserId is on the local block list (URixeSafetySubsystem). */
	static bool IsBlockedId(const UGameInstance* GI, const FString& ProductUserId);

	/** Shows an asynchronous message in this game instance's chat box (WBP_RixeHUD.RixeLocalNote). */
	static void ShowLocalNote(const UGameInstance* GI, const FString& Note);

private:
	void* GetLobbyHandle() const;
	void* GetLocalUser() const;
	FString HostAddress() const;
	static FString BuildVersion();
	void FinishCreate(bool bSuccess, const FString& Message);
	void FinishJoin(bool bSuccess, const FString& Message);
	void DestroyLobby(const FString& LobbyId);
	void LeaveJoinedLobby();
	void Watchdog();
	/** Puts ARixeGameSession in place of the default session of this instance's game modes. */
	void HandleGameModeInitialized(AGameModeBase* GameMode);
	void ShowConnectPanel(const FString& InitialCode);
	bool AllowJoinAttempt();
	/** Player: after the host had time to remove a blocked member, checks the seat is still held, then travels. */
	void ConfirmJoin();
	void RegisterMemberNotify();
	void UnregisterMemberNotify();

	FRixeConnectGate ConnectGate;
	FString ConnectCode;	// host: the active connection code
	int64 ConnectExpiry = 0;
	/** Joiner: the same code keeps the same seat, so retrying does not use it up. */
	uint64 JoinSecret = 0;
	FString JoinSeat;
	TSharedPtr<SRixeConnectPanel> ConnectPanel;
	bool bCursorBeforePanel = false;
	TWeakPtr<SWidget> FocusBeforePanel;
	FDelegateHandle GameModeHandle;

	FString CurrentCode;
	FString CurrentLobbyId;
	FString PendingCode;
	int64 PendingExpiry = 0;
	int64 CurrentExpiry = 0;
	int32 PendingUses = 0;
	FString JoinedLobbyId;
	TArray<double> JoinAttempts;
	FString PendingName;
	FString LastMessage;
	bool bCreateBusy = false;
	bool bJoinBusy = false;
	/** RevokeCode was called while a creation was still in flight: destroy the lobby as soon as it exists. */
	bool bRevokeRequested = false;
	/**
	 * Player side: when a connection to a host fails or drops, a short French explanation (match full, host not
	 * answering, host left, different game version) is shown in the chat box once the player is back on the
	 * offline map. Nothing is shown if the player reconnects first (match restart, EOS P2P retry).
	 */
	void HandleNetworkFailure(UWorld* World, class UNetDriver* NetDriver, ENetworkFailure::Type Type, const FString& Error);
	void DeliverPendingNote();
	FDelegateHandle NetFailureHandle;
	FTimerHandle NoteHandle;
	FString PendingNote;
	double PendingNoteSince = 0.0;

	FTimerHandle WatchdogHandle;
	FTimerHandle ConfirmHandle;
	FString PendingAddress;
	/** EOS member-status notification (host side) and the weak pointer passed to it. */
	uint64 MemberNotifyId = 0;
	void* MemberNotifyCtx = nullptr;
};
