// RIXE zero-data profile: local passphrase encryption of a backup/export text (DECISIONS_ZERO_DATA_2026-12-06.md
// sections 2.7 and 7.4). Nothing is sent anywhere: the player keeps the encrypted text wherever they choose.
#pragma once

#include "CoreMinimal.h"

/**
 * Envelope "RIXE2:<base64>": magic "RXE", format version 1, PBKDF2 iteration count, 16-byte salt, 16-byte CTR
 * start block, ciphertext, then a 32-byte HMAC-SHA256 tag over everything before it (encrypt-then-MAC).
 * Keys: PBKDF2-HMAC-SHA256(passphrase, salt, iterations) gives 64 bytes: 32 for AES-256-CTR, 32 for the HMAC.
 * The primitives are built from the engine's AES block cipher; SHA-256, HMAC and PBKDF2 are checked against the
 * published test vectors by the automation test RIXE.LocalProfile.SecureExport.
 * What it protects: the content of the text when the file or the clipboard text sits in a folder the player does not
 * control (for example a synced folder). It does not hide that a backup exists, its size, or a weak passphrase.
 */
namespace RixeSecureExport
{
	constexpr int32 DefaultIterations = 200000;
	constexpr int32 MinIterations = 1000;
	constexpr int32 MaxIterations = 2000000;	// a code from outside cannot make the game hash for minutes
	constexpr int32 MinPassphraseLength = 8;

	FPS_API void Sha256(const uint8* Data, int64 Num, uint8 Out[32]);
	FPS_API void HmacSha256(const TArray<uint8>& Key, const TArray<uint8>& Message, uint8 Out[32]);
	FPS_API TArray<uint8> Pbkdf2HmacSha256(const TArray<uint8>& Password, const TArray<uint8>& Salt, int32 Iterations, int32 OutBytes);
	/** AES-256 in counter mode: the same call encrypts and decrypts. Counter is a big-endian 128-bit value. */
	FPS_API void AesCtr(TArray<uint8>& Data, const uint8 Key[32], const uint8 StartBlock[16]);

	/** Returns the "RIXE2:..." text. Empty when the passphrase is shorter than MinPassphraseLength. */
	FPS_API FString Encrypt(const FString& Plain, const FString& Passphrase, int32 Iterations = DefaultIterations);
	/** False (and OutPlain left empty) for a wrong passphrase, a modified or truncated text, or an unknown format. */
	FPS_API bool Decrypt(const FString& Code, const FString& Passphrase, FString& OutPlain, FString& OutNote);
}
