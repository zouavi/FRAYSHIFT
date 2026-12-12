// Atomic, verified writes for the local save files. See RixeSaveFile.h.
#include "RixeSaveFile.h"

#include "HAL/FileManager.h"
#include "HAL/PlatformFileManager.h"
#include "HAL/PlatformProcess.h"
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
	{
		TUniquePtr<IFileHandle> Handle(FPlatformFileManager::Get().GetPlatformFile().OpenWrite(*Temp));
		if (!Handle || (Bytes.Num() > 0 && !Handle->Write(Bytes.GetData(), Bytes.Num())) || !Handle->Flush(true))
		{
			return false;
		}
	}
	TArray<uint8> Check;
	if (!FFileHelper::LoadFileToArray(Check, *Temp) || Check != Bytes || !ReplaceAtomic(Path, Temp))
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

FString RixeSaveFile::KeepCopy(const FString& Path, const TCHAR* Reason)
{
	if (!IFileManager::Get().FileExists(*Path))
	{
		return FString();
	}
	const FString Stamp = FDateTime::UtcNow().ToString(TEXT("%Y%m%d-%H%M%S"));
	const FString Base = FPaths::Combine(FPaths::GetPath(Path), FPaths::GetBaseFilename(Path));
	const FString Ext = FPaths::GetExtension(Path, true);
	FString Kept = FString::Printf(TEXT("%s.%s-%s%s"), *Base, Reason, *Stamp, *Ext);
	for (int32 N = 2; IFileManager::Get().FileExists(*Kept); ++N)
	{
		Kept = FString::Printf(TEXT("%s.%s-%s-%d%s"), *Base, Reason, *Stamp, N, *Ext);
	}
	return Copy(Kept, Path) ? Kept : FString();
}
