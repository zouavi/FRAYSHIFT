// RIXE temporary connection code (spec 12, phase 3 item 3; DECISIONS_ZERO_DATA_2026-12-06 section 2.9).
// Pure format and admission rules: no network, no service, no account.
#pragma once

#include "CoreMinimal.h"
#include "UObject/WeakObjectPtr.h"
#include "UObject/Object.h"
#include "UObject/WeakObjectPtrTemplates.h"

/**
 * The host creates a code, copies it and sends it with any outside channel; a friend pastes it into the game.
 * The code holds the host's IPv4 address and port, an expiry time, a random session secret and a tag of the
 * game version. It is encoded and check-summed, NOT encrypted: whoever has the code can read the address.
 * Format: "RIXE-" and 40 symbols in 8 groups of 5, alphabet without I, O, 0, 1.
 */
namespace RixeConnect
{
	struct FInvite
	{
		uint32 Address = 0;	// IPv4, first octet in the high byte
		uint16 Port = 0;
		int64 Expiry = 0;	// Unix time, UTC
		uint64 Secret = 0;
		uint16 Version = 0;	// VersionTag of the host's game version
	};

	enum class EDecode : uint8 { Ok, NotACode, Damaged, NewerFormat };

	/** A joiner whose clock runs ahead is not refused locally by less than this; the host decides. */
	constexpr int64 ClockSkewSeconds = 300;

	/** True when Text is meant to be a connection code, even a damaged one (so it is not read as an address). */
	FPS_API bool LooksLikeConnectCode(const FString& Text);

	FPS_API FString Encode(const FInvite& Invite);
	/** Spaces, line breaks, dashes and lower case are accepted. */
	FPS_API EDecode Decode(const FString& Text, FInvite& Out);

	/** "a.b.c.d" or "a.b.c.d:port", a usable unicast IPv4 address. */
	FPS_API bool ParseEndpoint(const FString& Text, int32 DefaultPort, uint32& OutAddress, uint16& OutPort);

	/** True for an address that only works on the same network or VPN (private, loopback, link-local, shared). */
	FPS_API bool IsLocalOnly(uint32 Address);

	FPS_API uint16 VersionTag(const FString& Version);
	/** 64 random bits from the operating system's GUID generator. */
	FPS_API uint64 RandomBits();
	/** 16 lower-case hex digits. */
	FPS_API FString Hex(uint64 Value);

	/** Joiner side: decodes and checks a pasted code. Returns an empty string when usable, else the reason. */
	FPS_API FString CheckForJoin(const FString& Text, const FString& MyVersion, int64 Now, FInvite& Out);

	/** Travel URL of a usable code. Alias is the match name asked for; Seat identifies this join to the host. */
	FPS_API FString TravelURL(const FInvite& Invite, const FString& Alias, const FString& Seat);

	/** True when a travel URL holds both the key and the seat of a connection code. */
	FPS_API bool HasSeat(const FString& URL);

	/** Refusals sent by the host as the login error, translated by the joiner. */
	inline const TCHAR* const RefusedRevoked = TEXT("RIXE_CODE_REVOKED");
	inline const TCHAR* const RefusedExpired = TEXT("RIXE_CODE_EXPIRED");
	inline const TCHAR* const RefusedFull = TEXT("RIXE_CODE_FULL");
	inline const TCHAR* const RefusedPrivate = TEXT("RIXE_CODE_REQUIRED");
	inline const TCHAR* const RefusedKicked = TEXT("RIXE_CODE_KICKED");
	inline const TCHAR* const RefusedInUse = TEXT("RIXE_CODE_INUSE");
}

/**
 * Host side: decides which logins are let in. Until the host creates a code, anyone can join by address. From the
 * first code on the game is private until hosting stops, even once the code expired or was revoked: a login without
 * a code is refused. A player already let in with a code can reconnect (match restart, lost connection) even after
 * it expired or was revoked; that does not count as another use. A seat is never shared: while its player is
 * connected the same seat is refused (RefusedInUse), and a seat removed by the host (kick or ban) is refused
 * until hosting stops (RefusedKicked).
 */
class FPS_API FRixeConnectGate
{
public:
	void Open(uint64 Secret, int64 InExpiry, int32 InMaxUses);
	void BeginPrivateLobby() { Reset(); bPrivate = true; }
	/** No new player gets in with the code. */
	void Revoke() { bOpen = false; }
	/** Hosting stopped: forgets the code and the players let in. */
	void Reset() { bOpen = false; bPrivate = false; Seats.Reset(); Live.Reset(); Refused.Reset(); }
	/** Options is the login URL. Returns an empty string to let the player in, else a RixeConnect::Refused* tag. */
	FString Admit(const FString& Options, int64 Now);
	/** Once the player is in: ties the seat of Options to its connection (a UNetConnection). No effect without a seat. */
	void Bind(const FString& Options, const UObject* Connection);
	/** The host removed this connection (kick or ban): its seat can no longer join. */
	void Refuse(const UObject* Connection);
	/** The same for a player who is away. */
	void RefuseSeat(const FString& Seat);
	/** Connection last tied to this seat, even while it is being closed. */
	const UObject* ConnectionOf(const FString& Seat) const;
	/** Seat of a login URL when it was already let in with this same key, else empty. */
	FString SeatOf(const FString& Options) const;
	bool IsRefused(const FString& Seat) const { return Refused.Contains(Seat); }
	/** Server-owned private state persists even when a code is revoked or expires. */
	bool IsPrivate() const { return bPrivate; }

private:
	bool bOpen = false;
	bool bPrivate = false;	// a code was created since hosting started
	FString Key;
	int64 Expiry = 0;
	int32 MaxUses = 0;
	TMap<FString, FString> Seats;	// seat of a player let in -> key used
	TMap<FString, TWeakObjectPtr<const UObject>> Live;	// seat -> connection of the player in the game
	TSet<FString> Refused;	// seats removed by the host
};
