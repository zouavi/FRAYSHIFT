// Atomic, verified writes for the local save files. See RixeSaveFile.h.
#include "RixeSaveFile.h"
#include "Containers/StringConv.h"

#include "HAL/FileManager.h"
#include "HAL/PlatformFileManager.h"
#include "HAL/PlatformProcess.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/DateTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#if PLATFORM_WINDOWS
#include "Windows/WindowsHWrapper.h"
#endif

namespace
{
#if PLATFORM_WINDOWS
	FString NativePath(const FString& Path)
	{
		FString Full = FPaths::ConvertRelativePathToFull(Path);
		FPaths::MakePlatformFilename(Full);
		// Long drive paths need the \\?\ prefix.
		if (Full.Len() >= 248 && Full.Len() > 2 && Full[1] == TEXT(':'))
		{
			Full = TEXT("\\\\?\\") + Full;
		}
		return Full;
	}
#endif
}

bool RixeSaveFile::ReplaceAtomic(const FString& Dest, const FString& Src)
{
#if PLATFORM_WINDOWS
	const FString From = NativePath(Src);
	const FString To = NativePath(Dest);
	// An antivirus or indexer may hold the file for a moment: retry a few times.
	for (int32 Attempt = 0; Attempt < 5; ++Attempt)
	{
		if (::MoveFileExW(*From, *To, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
		{
			return true;
		}
		const DWORD Error = ::GetLastError();
		if (Error != ERROR_ACCESS_DENIED && Error != ERROR_SHARING_VIOLATION)
		{
			break;
		}
		FPlatformProcess::Sleep(0.05f);
	}
	return false;
#else
	// POSIX rename replaces in one step; IFileManager::Move would delete Dest first.
	return IFileManager::Get().FileExists(*Src) && FPlatformFileManager::Get().GetPlatformFile().MoveFile(*Dest, *Src);
#endif
}

bool RixeSaveFile::Write(const FString& Path, const TArray<uint8>& Bytes)
{
	const FString Temp = Path + TEXT(".tmp");
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path), true);
	bool bWritten = false;
	{
		TUniquePtr<IFileHandle> Handle(FPlatformFileManager::Get().GetPlatformFile().OpenWrite(*Temp));
		bWritten = Handle && (Bytes.Num() == 0 || Handle->Write(Bytes.GetData(), Bytes.Num())) && Handle->Flush(true);
	}
	TArray<uint8> Check;
	if (!bWritten || !FFileHelper::LoadFileToArray(Check, *Temp) || Check != Bytes || !ReplaceAtomic(Path, Temp))
	{
		IFileManager::Get().Delete(*Temp, false, true, true);
		return false;
	}
	return true;
}

bool RixeSaveFile::WriteText(const FString& Path, const FString& Text)
{
	const FTCHARToUTF8 Utf8(*Text);
	return Write(Path, TArray<uint8>(reinterpret_cast<const uint8*>(Utf8.Get()), Utf8.Length()));
}

bool RixeSaveFile::Copy(const FString& Dest, const FString& Src)
{
	TArray<uint8> Bytes;
	return IFileManager::Get().FileExists(*Src) && FFileHelper::LoadFileToArray(Bytes, *Src) && Write(Dest, Bytes);
}

namespace
{
	/** First free name of the form <name>.<reason>-<time><extension> next to Path. */
	FString FreeKeptPath(const FString& Path, const TCHAR* Reason)
	{
		const FString Stamp = FDateTime::UtcNow().ToString(TEXT("%Y%m%d-%H%M%S"));
		const FString Base = FPaths::Combine(FPaths::GetPath(Path), FPaths::GetBaseFilename(Path));
		const FString Ext = FPaths::GetExtension(Path, true);
		FString Kept = FString::Printf(TEXT("%s.%s-%s%s"), *Base, Reason, *Stamp, *Ext);
		for (int32 N = 2; IFileManager::Get().FileExists(*Kept); ++N)
		{
			Kept = FString::Printf(TEXT("%s.%s-%s-%d%s"), *Base, Reason, *Stamp, N, *Ext);
		}
		return Kept;
	}
}

FString RixeSaveFile::KeepCopy(const FString& Path, const TCHAR* Reason)
{
	if (!IFileManager::Get().FileExists(*Path))
	{
		return FString();
	}
	const FString Kept = FreeKeptPath(Path, Reason);
	return Copy(Kept, Path) ? Kept : FString();
}

bool RixeSaveFile::ReadText(const FString& Path, int32 MaxBytes, FString& Text, bool& bTooLarge, TArray<uint8>* RawBytes)
{
	Text.Empty();
	if (RawBytes) { RawBytes->Reset(); }
	bTooLarge = false;
	TUniquePtr<FArchive> Reader(IFileManager::Get().CreateFileReader(*Path, FILEREAD_Silent));
	if (!Reader)
	{
		return false;
	}
	const int64 Size = Reader->TotalSize();
	bTooLarge = Size > MaxBytes;
	TArray<uint8> Bytes;
	Bytes.SetNumUninitialized(static_cast<int32>(FMath::Clamp<int64>(Size, 0, bTooLarge ? 64 : MaxBytes)));
	Reader->Serialize(Bytes.GetData(), Bytes.Num());
	if (Reader->IsError())
	{
		return false;
	}
	FFileHelper::BufferToString(Text, Bytes.GetData(), Bytes.Num());
	if (RawBytes && !bTooLarge) { *RawBytes = MoveTemp(Bytes); }
	return !bTooLarge;
}

USaveGame* RixeSaveFile::LoadSlot(const TCHAR* Slot)
{
	// Same path as the engine's save system on Windows (FGenericSaveGameSystem).
	const FString Path = FString::Printf(TEXT("%sSaveGames/%s.sav"), *FPaths::ProjectSavedDir(), Slot);
	const int64 Size = IFileManager::Get().FileSize(*Path);
	return Size > 0 && Size <= MaxSlotBytes ? UGameplayStatics::LoadGameFromSlot(Slot, 0) : nullptr;
}

FString RixeSaveFile::MoveAside(const FString& Path, const TCHAR* Reason)
{
	if (!IFileManager::Get().FileExists(*Path))
	{
		return FString();
	}
	const FString Kept = FreeKeptPath(Path, Reason);
	return ReplaceAtomic(Kept, Path) ? Kept : FString();
}

bool RixeSaveFile::ReadSaveClassName(const TArray<uint8>& Bytes, FString& OutClass)
{
	OutClass.Reset();
	int32 Pos = 0;
	const int32 Num = Bytes.Num();
	auto ReadInt32 = [&](int32& Out)
	{
		if (Pos < 0 || Num - Pos < 4)
		{
			return false;
		}
		FMemory::Memcpy(&Out, Bytes.GetData() + Pos, 4);
		Pos += 4;
		return true;
	};
	auto Skip = [&](int64 Count)
	{
		if (Count < 0 || Count > int64(Num - Pos))
		{
			return false;
		}
		Pos += int32(Count);
		return true;
	};
	// Engine FString: length incl. terminator, negative for UTF-16.
	auto SkipString = [&](FString* Out)
	{
		int32 Len = 0;
		if (!ReadInt32(Len) || Len == MIN_int32 || FMath::Abs(Len) > 1024)
		{
			return false;
		}
		if (Len == 0)
		{
			if (Out) { Out->Reset(); }
			return true;
		}
		if (Len > 0)
		{
			if (Num - Pos < Len || Bytes[Pos + Len - 1] != 0)
			{
				return false;
			}
			for (int32 i = 0; i < Len - 1; ++i)
			{
				if (Bytes[Pos + i] == 0 || Bytes[Pos + i] > 127)
				{
					return false;
				}
			}
			if (Out) { *Out = FString(Len - 1, reinterpret_cast<const ANSICHAR*>(Bytes.GetData() + Pos)); }
			Pos += Len;
			return true;
		}
		// UTF-16: only the branch name of the engine version may use it, the class name is ASCII.
		const int32 Units = -Len;
		if (Out || Num - Pos < Units * 2)
		{
			return false;
		}
		// The data may be unaligned: read each little-endian unit byte by byte.
		auto Unit = [&](int32 Index)
		{
			return uint16(Bytes[Pos + Index * 2] | (Bytes[Pos + Index * 2 + 1] << 8));
		};
		// Same rule as ASCII: one terminator, at the end only.
		if (Unit(Units - 1) != 0)
		{
			return false;
		}
		for (int32 i = 0; i < Units - 1; ++i)
		{
			const uint16 Char = Unit(i);
			if (Char == 0 || StringConv::IsLowSurrogate(Char))
			{
				return false;
			}
			// A high surrogate needs its low half next; the terminator is at worst the next unit, so i + 1 is in range.
			if (StringConv::IsHighSurrogate(Char) && !StringConv::IsLowSurrogate(Unit(++i)))
			{
				return false;
			}
		}
		return Skip(int64(Units) * 2);
	};

	int32 Tag = 0, Version = 0, Format = 0, Count = 0;
	// "GVAS", file version, UE version (two ints since version 3), engine version (3 x uint16, uint32, branch).
	if (!ReadInt32(Tag) || Tag != 0x53415647 || !ReadInt32(Version) || Version < 2 || Version > 3)
	{
		return false;
	}
	if (!Skip(Version >= 3 ? 8 : 4) || !Skip(10) || !SkipString(nullptr))
	{
		return false;
	}
	// Custom versions, optimized format only (what the engine writes): count, then GUID + int32 each.
	constexpr int32 OptimizedFormat = 3;
	if (!ReadInt32(Format) || Format != OptimizedFormat || !ReadInt32(Count) || Count < 0 || Count > 4096 || !Skip(int64(Count) * 20))
	{
		return false;
	}
	return SkipString(&OutClass) && !OutClass.IsEmpty();
}
