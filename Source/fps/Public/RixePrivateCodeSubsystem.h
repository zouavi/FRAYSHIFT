// RIXE phase 3 (private path): connection codes to join a private match.
#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "RixeConnectCode.h"
#include "RixePlaylist.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/TimerHandle.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "RixePrivateCodeSubsystem.generated.h"

class AGameModeBase;
class SRixeConnectPanel;
class SWidget;
class UNetConnection;

namespace RixeCode
{
	/** Shows an asynchronous result in this game instance's chat box (WBP_RixeHUD.RixeLocalNote, shown as "> note").
	 *  Returns false when no chat box exists yet in the current world. */
	bool ShowNote(const UGameInstance* GI, const FString& Note);
}

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FRixeCodeResult, bool, bSuccess, const FString&, CodeOrMessage);

/**
 * Connection codes, without any service or account: "RIXE-..." holds the host's address, an expiry time and a
 * session secret (RixeConnectCode.h). The host's ARixeGameSession checks the secret at login. The player pastes
 * it in the connection screen, which says the host will see their IP address. Join attempts are limited to 5 per
 * minute. The host's code stops working at expiry, when it is revoked and when it stops hosting.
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
	/** Discard previous seats and reject direct joins even if endpoint lookup fails. */
	void BeginPrivateLobby();
	/** Host-side state only, not a client URL flag or a connection secret. */
	bool IsPrivateHosting() const { return ConnectGate.IsPrivate(); }

	/** Host-only local playlist choices. Cleared on a new private lobby. */
	bool RotationEnabled() const { return bRotationEnabled; }
	void SetRotationEnabled(bool bEnabled) { bRotationEnabled = bEnabled; }
	const TArray<FRixePlaylistChoice>& RecentPlaylist() const { return PlaylistHistory; }
	void RecordPlaylist(const FRixePlaylistChoice& Played);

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
	/** Host: a guest is in the game (ARixeGameSession::PostLogin); its seat now belongs to this connection. */
	void BindSeat(const APlayerController* Player);
	/** Host: seat already let in, from a login URL or from a player's connection; empty without one. A secret: RIXE never logs it (the engine's own network log lines hold the whole login URL). */
	FString SeatOf(const FString& Options) const { return ConnectGate.SeatOf(Options); }
	FString SeatOf(const APlayerController* Player) const;
	bool IsSeatRefused(const FString& Seat) const { return ConnectGate.IsRefused(Seat); }
	/** Host: the player was kicked or banned; its seat can no longer join with the code. */
	void RefuseSeat(const APlayerController* Player);
	/** Host: the same for a player who is away. */
	void RefuseAbsentSeat(const FString& Seat) { ConnectGate.RefuseSeat(Seat); }
	/** Host: connection last tied to a seat, even while it is being closed. */
	const UNetConnection* ConnectionOf(const FString& Seat) const;

	/** A connection code opens the private match screen so the player confirms; anything else is refused. */
	UFUNCTION(BlueprintCallable, Category = "RIXE|PrivateCode")
	void JoinWithCode(const FString& Code, const FString& PlayerName);

	/** True when Text is a connection code rather than an address. */
	UFUNCTION(BlueprintPure, Category = "RIXE|PrivateCode")
	static bool LooksLikeCode(const FString& Text);

	/** Chat commands: /code [minutes], /code ip ADDRESS, /code menu, /code off, /code show, /code copy, /join CODE, /join stop. */
	UFUNCTION(BlueprintCallable, Category = "RIXE|PrivateCode")
	bool HandleChatCommand(const FString& Msg, FString& OutNote);

	/** Last result, readable by the HUD (French player text). */
	UFUNCTION(BlueprintPure, Category = "RIXE|PrivateCode")
	FString GetLastMessage() const { return LastMessage; }

	/** Player side: joins, hosts or gives up. Drops the explanation of the last connection problem, shown or still to show. */
	void ForgetNote();

	UPROPERTY(BlueprintAssignable, Category = "RIXE|PrivateCode")
	FRixeCodeResult OnJoinResult;

private:
	FString HostAddress() const;
	static FString BuildVersion();
	void Watchdog();
	/** Puts ARixeGameSession in place of the default session of this instance's game modes. */
	void HandleGameModeInitialized(AGameModeBase* GameMode);
	void ShowConnectPanel(const FString& InitialCode);
	bool AllowJoinAttempt();

	bool bRotationEnabled = false;
	TArray<FRixePlaylistChoice> PlaylistHistory;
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
	TArray<double> JoinAttempts;
	FString LastMessage;
	/**
	 * Player side: when a connection to a host fails or drops, a short French explanation (match full, host not
	 * answering, host left, different game version) is shown on the start page, or in the chat box when that page
	 * is closed, once the player is back on the offline map. Nothing is shown if the player reconnects first
	 * (match restart).
	 */
	void HandleNetworkFailure(UWorld* World, class UNetDriver* NetDriver, ENetworkFailure::Type Type, const FString& Error);
	void DeliverPendingNote();
	FDelegateHandle NetFailureHandle;
	FTSTicker::FDelegateHandle NoteHandle;
	FString PendingNote;
	double PendingNoteSince = 0.0;
	FTimerHandle WatchdogHandle;
};
