// RIXE temporary connection code, see RixeConnectCode.h.
#include "RixeConnectCode.h"

#include "Engine/NetConnection.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/Crc.h"
#include "Misc/Guid.h"

namespace RixeConnect
{
	static const TCHAR* const Alphabet = TEXT("ABCDEFGHJKLMNPQRSTUVWXYZ23456789");	// 32 symbols, no I/O/0/1
	static const TCHAR* const Prefix = TEXT("RIXE");
	static const TCHAR* const KeyOption = TEXT("RixeKey");
	static const TCHAR* const SeatOption = TEXT("RixeSeat");
	constexpr uint8 FormatVersion = 1;
	// format 1, address 4, port 2, expiry 4, secret 8, version 2, CRC 4
	constexpr int32 ByteCount = 25;
	constexpr int32 SymbolCount = ByteCount * 8 / 5;

	static FString Strip(const FString& Text)
	{
		FString Out;
		for (const TCHAR C : Text.ToUpper())
		{
			if (!FChar::IsWhitespace(C) && C != TEXT('-'))
			{
				Out.AppendChar(C);
			}
		}
		return Out;
	}

	static void Put(uint8* At, uint64 Value, int32 Bytes)
	{
		for (int32 i = Bytes - 1; i >= 0; --i, Value >>= 8)
		{
			At[i] = static_cast<uint8>(Value);
		}
	}

	static uint64 Get(const uint8* At, int32 Bytes)
	{
		uint64 Value = 0;
		for (int32 i = 0; i < Bytes; ++i)
		{
			Value = (Value << 8) | At[i];
		}
		return Value;
	}

	static bool IsUnicast(uint32 Address)
	{
		const uint32 First = Address >> 24;
		return First >= 1 && First <= 223;
	}

	bool LooksLikeConnectCode(const FString& Text)
	{
		if (Text.Contains(TEXT(".")) || Text.Contains(TEXT(":")))
		{
			return false;
		}
		const FString S = Strip(Text);
		// A full code has 44 characters; 30 still catches a truncated one without catching short host names.
		return S.StartsWith(Prefix) && S.Len() >= 30;
	}

	FString Encode(const FInvite& Invite)
	{
		uint8 B[ByteCount];
		B[0] = FormatVersion;
		Put(B + 1, Invite.Address, 4);
		Put(B + 5, Invite.Port, 2);
		Put(B + 7, static_cast<uint32>(Invite.Expiry), 4);
		Put(B + 11, Invite.Secret, 8);
		Put(B + 19, Invite.Version, 2);
		Put(B + 21, FCrc::MemCrc32(B, 21), 4);

		FString Out = Prefix;
		for (int32 i = 0; i < SymbolCount; ++i)
		{
			uint32 Value = 0;
			for (int32 Bit = i * 5; Bit < i * 5 + 5; ++Bit)
			{
				Value = (Value << 1) | ((B[Bit / 8] >> (7 - Bit % 8)) & 1);
			}
			if (i % 5 == 0)
			{
				Out.AppendChar(TEXT('-'));
			}
			Out.AppendChar(Alphabet[Value]);
		}
		return Out;
	}

	EDecode Decode(const FString& Text, FInvite& Out)
	{
		FString S = Strip(Text);
		if (!S.RemoveFromStart(Prefix))
		{
			return EDecode::NotACode;
		}
		if (S.Len() != SymbolCount)
		{
			return EDecode::Damaged;
		}
		uint8 B[ByteCount] = {};
		for (int32 i = 0; i < SymbolCount; ++i)
		{
			const TCHAR* Found = FCString::Strchr(Alphabet, S[i]);
			if (!Found || !S[i])
			{
				return EDecode::Damaged;
			}
			const uint32 Value = static_cast<uint32>(Found - Alphabet);
			for (int32 k = 0; k < 5; ++k)
			{
				const int32 Bit = i * 5 + k;
				B[Bit / 8] |= ((Value >> (4 - k)) & 1) << (7 - Bit % 8);
			}
		}
		if (static_cast<uint32>(Get(B + 21, 4)) != FCrc::MemCrc32(B, 21))
		{
			return EDecode::Damaged;
		}
		if (B[0] != FormatVersion)
		{
			return EDecode::NewerFormat;
		}
		FInvite I;
		I.Address = static_cast<uint32>(Get(B + 1, 4));
		I.Port = static_cast<uint16>(Get(B + 5, 2));
		I.Expiry = static_cast<int64>(Get(B + 7, 4));
		I.Secret = Get(B + 11, 8);
		I.Version = static_cast<uint16>(Get(B + 19, 2));
		if (!IsUnicast(I.Address) || I.Port == 0)
		{
			return EDecode::Damaged;
		}
		Out = I;
		return EDecode::Ok;
	}

	/** Digits only, at most Max. */
	static bool ParseNumber(const FString& Text, int32 Max, int32& Out)
	{
		if (Text.IsEmpty() || Text.Len() > 5)
		{
			return false;
		}
		for (const TCHAR C : Text)
		{
			if (!FChar::IsDigit(C))
			{
				return false;
			}
		}
		Out = FCString::Atoi(*Text);
		return Out <= Max;
	}

	bool ParseEndpoint(const FString& Text, int32 DefaultPort, uint32& OutAddress, uint16& OutPort)
	{
		FString Ip = Text.TrimStartAndEnd();
		int32 Port = DefaultPort;
		FString Left, Right;
		if (Ip.Split(TEXT(":"), &Left, &Right))
		{
			if (!ParseNumber(Right, 65535, Port))
			{
				return false;
			}
			Ip = Left;
		}
		TArray<FString> Parts;
		Ip.ParseIntoArray(Parts, TEXT("."), false);
		if (Parts.Num() != 4 || Port < 1 || Port > 65535)
		{
			return false;
		}
		uint32 Address = 0;
		for (const FString& Part : Parts)
		{
			int32 Octet = 0;
			if (!ParseNumber(Part, 255, Octet))
			{
				return false;
			}
			Address = (Address << 8) | static_cast<uint32>(Octet);
		}
		if (!IsUnicast(Address))
		{
			return false;
		}
		OutAddress = Address;
		OutPort = static_cast<uint16>(Port);
		return true;
	}

	bool IsLocalOnly(uint32 Address)
	{
		const uint32 A = Address >> 24;
		const uint32 B = (Address >> 16) & 255;
		return A == 10 || A == 127 || (A == 172 && B >= 16 && B <= 31) || (A == 192 && B == 168)
			|| (A == 169 && B == 254) || (A == 100 && B >= 64 && B <= 127);
	}

	uint16 VersionTag(const FString& Version)
	{
		const FTCHARToUTF8 Utf8(*Version);
		return static_cast<uint16>(FCrc::MemCrc32(Utf8.Get(), Utf8.Length()));
	}

	uint64 RandomBits()
	{
		// Version-4 GUID: A and D are fully random bits.
		const FGuid G = FGuid::NewGuid();
		return (static_cast<uint64>(G.A) << 32) | G.D;
	}

	FString Hex(uint64 Value)
	{
		return FString::Printf(TEXT("%016llx"), Value);
	}

	FString CheckForJoin(const FString& Text, const FString& MyVersion, int64 Now, FInvite& Out)
	{
		switch (Decode(Text, Out))
		{
		case EDecode::NotACode:
			return NSLOCTEXT("RixeConnectCode", "LabelMatchCodesStartWithRixe136", "Ce n'est pas un code de partie : il commence par RIXE-.").ToString();
		case EDecode::Damaged:
			return NSLOCTEXT("RixeConnectCode", "LabelIncompleteOrIncorrectCodeCopyThe137", "Code incomplet ou mal copié : recopiez-le en entier.").ToString();
		case EDecode::NewerFormat:
			return NSLOCTEXT("RixeConnectCode", "LabelCodeFromANewerVersionUpdateYourG138", "Ce code vient d'une version plus récente du jeu : mettez le jeu à jour.").ToString();
		default:
			break;
		}
		if (Out.Version != VersionTag(MyVersion))
		{
			return NSLOCTEXT("RixeConnectCode", "LabelYourGameVersionDiffersFromTheHos139", "Version du jeu différente de celle de l'hôte.").ToString();
		}
		if (Now > Out.Expiry + ClockSkewSeconds)
		{
			return NSLOCTEXT("RixeConnectCode", "LabelCodeExpiredAskTheHostForANewOne140", "Code expiré : demandez un nouveau code à l'hôte.").ToString();
		}
		return FString();
	}

	FString TravelURL(const FInvite& Invite, const FString& Alias, const FString& Seat)
	{
		return FString::Printf(TEXT("%u.%u.%u.%u:%u?Name=%s?%s=%s?%s=%s"),
			Invite.Address >> 24, (Invite.Address >> 16) & 255, (Invite.Address >> 8) & 255, Invite.Address & 255,
			static_cast<uint32>(Invite.Port), *Alias, KeyOption, *Hex(Invite.Secret), SeatOption, *Seat);
	}

	bool HasSeat(const FString& URL)
	{
		int32 Start = INDEX_NONE;
		if (!URL.FindChar(TEXT('?'), Start))
		{
			return false;
		}
		const FString Options = URL.RightChop(Start);
		return !UGameplayStatics::ParseOption(Options, KeyOption).IsEmpty() && !UGameplayStatics::ParseOption(Options, SeatOption).IsEmpty();
	}
}

void FRixeConnectGate::Open(uint64 Secret, int64 InExpiry, int32 InMaxUses)
{
	bOpen = true;
	bPrivate = true;
	Key = RixeConnect::Hex(Secret);
	Expiry = InExpiry;
	MaxUses = InMaxUses;
}

FString FRixeConnectGate::Admit(const FString& Options, int64 Now)
{
	if (!UGameplayStatics::HasOption(Options, RixeConnect::KeyOption))
	{
		return bPrivate ? FString(RixeConnect::RefusedPrivate) : FString();	// join by address
	}
	const FString InKey = UGameplayStatics::ParseOption(Options, RixeConnect::KeyOption);
	const FString Seat = UGameplayStatics::ParseOption(Options, RixeConnect::SeatOption);
	if (InKey.IsEmpty() || Seat.Len() != 16)
	{
		return RixeConnect::RefusedRevoked;
	}
	if (Refused.Contains(Seat))
	{
		return RixeConnect::RefusedKicked;
	}
	if (const FString* Used = Seats.Find(Seat); Used && *Used == InKey)
	{
		// Reconnection, unless this seat's player is still connected: one seat is one player.
		if (const TWeakObjectPtr<const UObject>* Connection = Live.Find(Seat))
		{
			const UNetConnection* Net = Cast<UNetConnection>(Connection->Get());
			if (Connection->IsValid() && (!Net || Net->GetConnectionState() != USOCK_Closed))
			{
				return RixeConnect::RefusedInUse;
			}
		}
		return FString();
	}
	if (!bOpen || InKey != Key)
	{
		return RixeConnect::RefusedRevoked;
	}
	if (Now >= Expiry)
	{
		return RixeConnect::RefusedExpired;
	}
	int32 Uses = 0;
	for (const TPair<FString, FString>& Pair : Seats)
	{
		Uses += Pair.Value == Key ? 1 : 0;
	}
	if (Uses >= MaxUses)
	{
		return RixeConnect::RefusedFull;
	}
	Seats.Add(Seat, Key);
	return FString();
}

void FRixeConnectGate::Bind(const FString& Options, const UObject* Connection)
{
	if (!Connection || !UGameplayStatics::HasOption(Options, RixeConnect::KeyOption))
	{
		return;
	}
	const FString Seat = UGameplayStatics::ParseOption(Options, RixeConnect::SeatOption);
	if (Seats.Contains(Seat))
	{
		Live.Add(Seat, Connection);
	}
}

void FRixeConnectGate::Refuse(const UObject* Connection)
{
	for (auto It = Live.CreateIterator(); Connection && It; ++It)
	{
		if (It.Value().Get() == Connection)
		{
			Refused.Add(It.Key());
			It.RemoveCurrent();
		}
	}
}

void FRixeConnectGate::RefuseSeat(const FString& Seat)
{
	if (!Seat.IsEmpty())
	{
		Refused.Add(Seat);
		Live.Remove(Seat);
	}
}

const UObject* FRixeConnectGate::ConnectionOf(const FString& Seat) const
{
	const TWeakObjectPtr<const UObject>* Connection = Live.Find(Seat);
	return Connection ? Connection->Get(true) : nullptr;
}

FString FRixeConnectGate::SeatOf(const FString& Options) const
{
	const FString Seat = UGameplayStatics::ParseOption(Options, RixeConnect::SeatOption);
	const FString* Used = Seats.Find(Seat);
	return Used && *Used == UGameplayStatics::ParseOption(Options, RixeConnect::KeyOption) ? Seat : FString();
}
