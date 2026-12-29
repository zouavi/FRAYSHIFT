// RIXE zero-data profile: passphrase encryption of an export text. See RixeSecureExport.h.
#include "RixeSecureExport.h"

#include "Misc/AES.h"
#include "Misc/Base64.h"
#include "Misc/Guid.h"

namespace RixeSecureExport
{
	namespace
	{
		constexpr uint8 Magic[3] = {'R', 'X', 'E'};
		constexpr uint8 FormatVersion = 1;
		constexpr int32 HeaderSize = 3 + 1 + 4 + 16 + 16;	// magic, version, iterations, salt, CTR start block
		constexpr int32 TagSize = 32;

		const uint32 K[64] = {
			0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
			0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
			0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
			0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
			0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
			0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
			0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
			0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};

		FORCEINLINE uint32 Rotr(uint32 X, uint32 N) { return (X >> N) | (X << (32 - N)); }

		void Compress(uint32 State[8], const uint8 Block[64])
		{
			uint32 W[64];
			for (int32 i = 0; i < 16; ++i)
			{
				W[i] = (uint32(Block[i * 4]) << 24) | (uint32(Block[i * 4 + 1]) << 16) | (uint32(Block[i * 4 + 2]) << 8) | uint32(Block[i * 4 + 3]);
			}
			for (int32 i = 16; i < 64; ++i)
			{
				const uint32 S0 = Rotr(W[i - 15], 7) ^ Rotr(W[i - 15], 18) ^ (W[i - 15] >> 3);
				const uint32 S1 = Rotr(W[i - 2], 17) ^ Rotr(W[i - 2], 19) ^ (W[i - 2] >> 10);
				W[i] = W[i - 16] + S0 + W[i - 7] + S1;
			}
			uint32 A = State[0], B = State[1], C = State[2], D = State[3], E = State[4], F = State[5], G = State[6], H = State[7];
			for (int32 i = 0; i < 64; ++i)
			{
				const uint32 S1 = Rotr(E, 6) ^ Rotr(E, 11) ^ Rotr(E, 25);
				const uint32 Ch = (E & F) ^ (~E & G);
				const uint32 T1 = H + S1 + Ch + K[i] + W[i];
				const uint32 S0 = Rotr(A, 2) ^ Rotr(A, 13) ^ Rotr(A, 22);
				const uint32 Maj = (A & B) ^ (A & C) ^ (B & C);
				const uint32 T2 = S0 + Maj;
				H = G; G = F; F = E; E = D + T1; D = C; C = B; B = A; A = T1 + T2;
			}
			State[0] += A; State[1] += B; State[2] += C; State[3] += D; State[4] += E; State[5] += F; State[6] += G; State[7] += H;
		}

		TArray<uint8> Utf8(const FString& S)
		{
			const FTCHARToUTF8 Conv(*S);
			TArray<uint8> Out;
			Out.Append(reinterpret_cast<const uint8*>(Conv.Get()), Conv.Length());
			return Out;
		}

		// Comparison whose time does not depend on where the first difference is.
		bool ConstantTimeEqual(const uint8* A, const uint8* B, int32 Num)
		{
			uint8 Diff = 0;
			for (int32 i = 0; i < Num; ++i)
			{
				Diff |= A[i] ^ B[i];
			}
			return Diff == 0;
		}

		void RandomBytes(uint8* Out, int32 Num)
		{
			// Each v4 GUID carries 122 random bits from the operating system's generator.
			int32 Done = 0;
			while (Done < Num)
			{
				const FGuid G = FGuid::NewGuid();
				const uint32 Parts[4] = {G.A, G.B, G.C, G.D};
				for (int32 p = 0; p < 4 && Done < Num; ++p)
				{
					for (int32 b = 0; b < 4 && Done < Num; ++b)
					{
						Out[Done++] = uint8(Parts[p] >> (b * 8));
					}
				}
			}
		}

		struct FKeys
		{
			uint8 Enc[32];
			uint8 Mac[32];
		};

		FKeys DeriveKeys(const FString& Passphrase, const uint8* Salt, int32 Iterations)
		{
			TArray<uint8> SaltArr;
			SaltArr.Append(Salt, 16);
			const TArray<uint8> Derived = Pbkdf2HmacSha256(Utf8(Passphrase), SaltArr, Iterations, 64);
			FKeys Keys;
			FMemory::Memcpy(Keys.Enc, Derived.GetData(), 32);
			FMemory::Memcpy(Keys.Mac, Derived.GetData() + 32, 32);
			return Keys;
		}

		void Tag(const FKeys& Keys, const uint8* Data, int32 Num, uint8 Out[32])
		{
			TArray<uint8> Key;
			Key.Append(Keys.Mac, 32);
			TArray<uint8> Msg;
			Msg.Append(Data, Num);
			HmacSha256(Key, Msg, Out);
		}
	}

	void Sha256(const uint8* Data, int64 Num, uint8 Out[32])
	{
		uint32 State[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
		int64 Pos = 0;
		for (; Pos + 64 <= Num; Pos += 64)
		{
			Compress(State, Data + Pos);
		}
		uint8 Tail[128] = {};
		const int32 Rest = int32(Num - Pos);
		if (Rest > 0)
		{
			FMemory::Memcpy(Tail, Data + Pos, Rest);
		}
		Tail[Rest] = 0x80;
		const int32 TailLen = (Rest + 1 + 8 <= 64) ? 64 : 128;
		const uint64 BitLen = uint64(Num) * 8;
		for (int32 i = 0; i < 8; ++i)
		{
			Tail[TailLen - 1 - i] = uint8(BitLen >> (i * 8));
		}
		Compress(State, Tail);
		if (TailLen == 128)
		{
			Compress(State, Tail + 64);
		}
		for (int32 i = 0; i < 8; ++i)
		{
			Out[i * 4] = uint8(State[i] >> 24);
			Out[i * 4 + 1] = uint8(State[i] >> 16);
			Out[i * 4 + 2] = uint8(State[i] >> 8);
			Out[i * 4 + 3] = uint8(State[i]);
		}
	}

	void HmacSha256(const TArray<uint8>& Key, const TArray<uint8>& Message, uint8 Out[32])
	{
		uint8 Block[64] = {};
		if (Key.Num() > 64)
		{
			Sha256(Key.GetData(), Key.Num(), Block);	// a long key is hashed first (32 bytes, rest stays zero)
		}
		else if (Key.Num() > 0)
		{
			FMemory::Memcpy(Block, Key.GetData(), Key.Num());
		}
		TArray<uint8> Inner;
		Inner.SetNumUninitialized(64 + Message.Num());
		for (int32 i = 0; i < 64; ++i)
		{
			Inner[i] = Block[i] ^ 0x36;
		}
		if (Message.Num() > 0)
		{
			FMemory::Memcpy(Inner.GetData() + 64, Message.GetData(), Message.Num());
		}
		uint8 InnerHash[32];
		Sha256(Inner.GetData(), Inner.Num(), InnerHash);
		uint8 Outer[64 + 32];
		for (int32 i = 0; i < 64; ++i)
		{
			Outer[i] = Block[i] ^ 0x5c;
		}
		FMemory::Memcpy(Outer + 64, InnerHash, 32);
		Sha256(Outer, sizeof(Outer), Out);
	}

	TArray<uint8> Pbkdf2HmacSha256(const TArray<uint8>& Password, const TArray<uint8>& Salt, int32 Iterations, int32 OutBytes)
	{
		TArray<uint8> Result;
		for (uint32 BlockIndex = 1; Result.Num() < OutBytes; ++BlockIndex)
		{
			TArray<uint8> Msg = Salt;
			Msg.Add(uint8(BlockIndex >> 24));
			Msg.Add(uint8(BlockIndex >> 16));
			Msg.Add(uint8(BlockIndex >> 8));
			Msg.Add(uint8(BlockIndex));
			uint8 U[32];
			HmacSha256(Password, Msg, U);
			uint8 T[32];
			FMemory::Memcpy(T, U, 32);
			TArray<uint8> Prev;
			Prev.SetNumUninitialized(32);
			for (int32 It = 1; It < Iterations; ++It)
			{
				FMemory::Memcpy(Prev.GetData(), U, 32);
				HmacSha256(Password, Prev, U);
				for (int32 i = 0; i < 32; ++i)
				{
					T[i] ^= U[i];
				}
			}
			Result.Append(T, FMath::Min(32, OutBytes - Result.Num()));
		}
		return Result;
	}

	void AesCtr(TArray<uint8>& Data, const uint8 Key[32], const uint8 StartBlock[16])
	{
		uint8 Counter[16];
		FMemory::Memcpy(Counter, StartBlock, 16);
		for (int32 Pos = 0; Pos < Data.Num(); Pos += 16)
		{
			uint8 Stream[16];
			FMemory::Memcpy(Stream, Counter, 16);
			FAES::EncryptData(Stream, 16, Key, 32);
			const int32 N = FMath::Min(16, Data.Num() - Pos);
			for (int32 i = 0; i < N; ++i)
			{
				Data[Pos + i] ^= Stream[i];
			}
			for (int32 i = 15; i >= 0; --i)	// big-endian increment
			{
				if (++Counter[i] != 0)
				{
					break;
				}
			}
		}
	}

	FString Encrypt(const FString& Plain, const FString& Passphrase, int32 Iterations)
	{
		if (Passphrase.Len() < MinPassphraseLength)
		{
			return FString();
		}
		Iterations = FMath::Clamp(Iterations, MinIterations, MaxIterations);
		TArray<uint8> Out;
		Out.Append(Magic, 3);
		Out.Add(FormatVersion);
		Out.Add(uint8(Iterations >> 24));
		Out.Add(uint8(Iterations >> 16));
		Out.Add(uint8(Iterations >> 8));
		Out.Add(uint8(Iterations));
		uint8 Salt[16], Start[16];
		RandomBytes(Salt, 16);
		RandomBytes(Start, 16);
		Out.Append(Salt, 16);
		Out.Append(Start, 16);

		const FKeys Keys = DeriveKeys(Passphrase, Salt, Iterations);
		TArray<uint8> Cipher = Utf8(Plain);
		AesCtr(Cipher, Keys.Enc, Start);
		Out.Append(Cipher);
		uint8 Mac[32];
		Tag(Keys, Out.GetData(), Out.Num(), Mac);
		Out.Append(Mac, 32);
		return TEXT("RIXE2:") + FBase64::Encode(Out);
	}

	bool Decrypt(const FString& Code, const FString& Passphrase, FString& OutPlain, FString& OutNote)
	{
		OutPlain.Reset();
		// A real code is under 1.5 MB of text (eight 64 KB sections plus lists); refuse more before decoding it.
		if (Code.Len() > 3 * 1024 * 1024)
		{
			OutNote = NSLOCTEXT("RixeSecureExport", "LabelEncryptedExportCodeTooLong634", "Code d'export chiffré trop long.").ToString();
			return false;
		}
		FString Body = Code.TrimStartAndEnd();
		if (!Body.StartsWith(TEXT("RIXE2:")))
		{
			OutNote = NSLOCTEXT("RixeSecureExport", "LabelExpectedAnEncryptedExportCodeRix635", "Ce n'est pas un code d'export chiffré (RIXE2:).").ToString();
			return false;
		}
		Body.RightChopInline(6);
		Body.ReplaceInline(TEXT(" "), TEXT(""));
		TArray<uint8> In;
		if (!FBase64::Decode(Body, In) || In.Num() < HeaderSize + TagSize)
		{
			OutNote = NSLOCTEXT("RixeSecureExport", "LabelEncryptedExportCodeUnreadableOrI636", "Code d'export chiffré illisible ou tronqué.").ToString();
			return false;
		}
		if (FMemory::Memcmp(In.GetData(), Magic, 3) != 0 || In[3] != FormatVersion)
		{
			OutNote = NSLOCTEXT("RixeSecureExport", "LabelUnknownEncryptedExportFormatChec637", "Format d'export chiffré inconnu (version différente du jeu ?).").ToString();
			return false;
		}
		const int32 Iterations = (int32(In[4]) << 24) | (int32(In[5]) << 16) | (int32(In[6]) << 8) | int32(In[7]);
		if (Iterations < MinIterations || Iterations > MaxIterations)
		{
			OutNote = NSLOCTEXT("RixeSecureExport", "LabelInvalidEncryptedExportCode638", "Code d'export chiffré invalide.").ToString();
			return false;
		}
		const FKeys Keys = DeriveKeys(Passphrase, In.GetData() + 8, Iterations);
		const int32 BodyLen = In.Num() - TagSize;
		uint8 Expected[32];
		Tag(Keys, In.GetData(), BodyLen, Expected);
		if (!ConstantTimeEqual(Expected, In.GetData() + BodyLen, TagSize))
		{
			OutNote = NSLOCTEXT("RixeSecureExport", "LabelWrongPasswordOrModifiedCode639", "Mot de passe incorrect ou code modifié.").ToString();
			return false;
		}
		TArray<uint8> Cipher;
		Cipher.Append(In.GetData() + HeaderSize, BodyLen - HeaderSize);
		AesCtr(Cipher, Keys.Enc, In.GetData() + 24);
		Cipher.Add(0);	// terminator for the UTF-8 conversion
		OutPlain = FString(UTF8_TO_TCHAR(reinterpret_cast<const char*>(Cipher.GetData())));
		return true;
	}
}
