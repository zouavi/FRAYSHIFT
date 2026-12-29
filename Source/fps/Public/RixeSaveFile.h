// Atomic, verified writes for the local save files (spec 12 phase 5 item 2).
// IFileManager::Move deletes the destination before it renames, so an interruption there leaves no file at all.
#pragma once

#include "CoreMinimal.h"

class USaveGame;

namespace RixeSaveFile
{
	/**
	 * Replaces Dest by Src in one step: at every instant Dest is either the old file or the new one. Src is consumed.
	 * False (Dest untouched) when Src is missing or Dest cannot be replaced.
	 */
	FPS_API bool ReplaceAtomic(const FString& Dest, const FString& Src);

	/** Writes "<Path>.tmp", flushes it to the disk, reads it back, then ReplaceAtomic. On failure Path is unchanged. */
	FPS_API bool Write(const FString& Path, const TArray<uint8>& Bytes);

	/** Write of Text as UTF-8 (no byte order mark). */
	FPS_API bool WriteText(const FString& Path, const FString& Text);

	/**
	 * Reads a text file of at most MaxBytes. False when it is missing, unreadable or larger. A larger file sets bTooLarge and gives
	 * only its first 64 bytes, enough to read the version in its header: the whole of it is never put in memory.
	 * RawBytes, when supplied, receives the exact original bytes only on a successful bounded read.
	 */
	FPS_API bool ReadText(const FString& Path, int32 MaxBytes, FString& Text, bool& bTooLarge, TArray<uint8>* RawBytes = nullptr);

	/** Preference slots hold a few hundred bytes to a few kilobytes. */
	inline constexpr int64 MaxSlotBytes = 256 * 1024;

	/** Loads a save slot of user 0. Null when its file is missing, larger than MaxSlotBytes (then it is not read) or damaged. */
	FPS_API USaveGame* LoadSlot(const TCHAR* Slot);

	/** Copy that never leaves a half-written Dest. */
	FPS_API bool Copy(const FString& Dest, const FString& Src);

	/**
	 * Copies Path to "<name>.<Reason>-<UTC time>[-n]<ext>" next to it and returns that path. Empty when Path is missing
	 * or could not be copied: the caller must then not overwrite Path.
	 */
	FPS_API FString KeepCopy(const FString& Path, const TCHAR* Reason);

	/** Same name as KeepCopy, but renames Path without reading it: for files too large to be copied. Empty when it failed. */
	FPS_API FString MoveAside(const FString& Path, const TCHAR* Reason);

	/**
	 * Reads the class path stored in the header of a save game file ("GVAS", UGameplayStatics format) without creating any object.
	 * False when the bytes are not a well-formed save header. Imported files must be checked with this before they are written:
	 * the engine creates an object of the named class when it loads the file.
	 */
	FPS_API bool ReadSaveClassName(const TArray<uint8>& Bytes, FString& OutClass);
}
