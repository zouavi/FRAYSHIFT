// RIXE zero-data profile: versioned local career save. See RixeCareerSave.h.
#include "RixeCareerSave.h"

#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "RixeSaveFile.h"
#include "RixeSecureExport.h"

namespace
{
	const TCHAR* CareerHeader = TEXT("RIXE-CAREER ");

	FString Sha256Hex(const FString& Text)
	{
		const FTCHARToUTF8 Utf8(*Text);
		uint8 H[32];
		RixeSecureExport::Sha256(reinterpret_cast<const uint8*>(Utf8.Get()), Utf8.Length(), H);
		FString Out;
		for (int32 i = 0; i < 32; ++i)
		{
			Out += FString::Printf(TEXT("%02x"), H[i]);
		}
		return Out;
	}

	// Plain decimal digits only, at most 18 (always fits an int64): no sign, no point, no exponent.
	bool IsDigits(const FString& S)
	{
		if (S.Len() < 1 || S.Len() > 18)
		{
			return false;
		}
		for (const TCHAR C : S)
		{
			if (C < TEXT('0') || C > TEXT('9'))
			{
				return false;
			}
		}
		return true;
	}

	FString MainPath(const FString& Dir) { return FPaths::Combine(Dir, TEXT("Career.txt")); }
	FString BackupPath(const FString& Dir) { return FPaths::Combine(Dir, TEXT("Career.bak")); }

	// The v1 writer emits fewer than 20 KiB; leave room for compatible formatting and encodings.
	bool ReadCareerText(const FString& Path, FString& Text, bool& bTooLarge)
	{
		Text.Empty();
		bTooLarge = false;
		TUniquePtr<FArchive> Reader(IFileManager::Get().CreateFileReader(*Path, FILEREAD_Silent));
		if (!Reader)
		{
			return false;
		}
		const int64 Size = Reader->TotalSize();
		bTooLarge = Size > FRixeCareerSave::MaxFileBytes;
		if (Size <= 0 || bTooLarge)
		{
			return false;
		}
		TArray<uint8> Bytes;
		Bytes.SetNumUninitialized(static_cast<int32>(Size));
		Reader->Serialize(Bytes.GetData(), Bytes.Num());
		if (Reader->IsError())
		{
			return false;
		}
		FFileHelper::BufferToString(Text, Bytes.GetData(), Bytes.Num());
		return true;
	}

	bool ReadParsed(const FString& Path, TMap<FString, int64>& Out, int32& Version, bool& bExists, bool& bTooLarge, FString& Text)
	{
		Version = 0;
		bExists = IFileManager::Get().FileExists(*Path);
		return ReadCareerText(Path, Text, bTooLarge) && FRixeCareerSave::Parse(Text, Out, Version);
	}
}

bool FRixeCareerSave::IsValidName(const FString& Name)
{
	if (Name.Len() < 1 || Name.Len() > MaxNameLength)
	{
		return false;
	}
	for (const TCHAR C : Name)
	{
		const bool bOk = (C >= TEXT('a') && C <= TEXT('z')) || (C >= TEXT('A') && C <= TEXT('Z')) || (C >= TEXT('0') && C <= TEXT('9'))
			|| C == TEXT('_') || C == TEXT('.') || C == TEXT('-');
		if (!bOk)
		{
			return false;
		}
	}
	return true;
}

int64 FRixeCareerSave::Get(const FString& Name) const
{
	const int64* V = Counters.Find(Name);
	return V ? *V : 0;
}

bool FRixeCareerSave::Add(const FString& Name, int64 Delta)
{
	if (bReadOnly || !IsValidName(Name) || (!Counters.Contains(Name) && Counters.Num() >= MaxCounters))
	{
		return false;
	}
	int64& V = Counters.FindOrAdd(Name);
	if (Delta > 0 && V > MaxValue - Delta)
	{
		V = MaxValue;
	}
	else
	{
		V = FMath::Clamp<int64>(V + Delta, 0, MaxValue);
	}
	return true;
}

FString FRixeCareerSave::Serialize(const TMap<FString, int64>& Counters)
{
	TArray<FString> Names;
	Counters.GetKeys(Names);
	Names.Sort();	// stable file content for the same data
	FString Body = FString::Printf(TEXT("%s%d\n"), CareerHeader, CurrentVersion);
	for (const FString& N : Names)
	{
		Body += FString::Printf(TEXT("c\t%s\t%lld\n"), *N, Counters[N]);
	}
	return Body + TEXT("SHA256 ") + Sha256Hex(Body) + TEXT("\n");
}

bool FRixeCareerSave::Parse(const FString& Text, TMap<FString, int64>& OutCounters, int32& OutVersion)
{
	OutCounters.Reset();
	OutVersion = 0;
	const FString Marker = TEXT("SHA256 ");
	const int32 HashPos = Text.Find(TEXT("\n") + Marker, ESearchCase::CaseSensitive, ESearchDir::FromEnd);
	if (HashPos == INDEX_NONE || !Text.StartsWith(CareerHeader))
	{
		return false;
	}
	const FString Body = Text.Left(HashPos + 1);
	FString Hash = Text.Mid(HashPos + 1 + Marker.Len());
	Hash.TrimStartAndEndInline();
	TArray<FString> Lines;
	Body.ParseIntoArrayLines(Lines);
	if (Lines.Num() < 1 || !Lines[0].StartsWith(CareerHeader) || !Lines[0].Mid(FCString::Strlen(CareerHeader)).IsNumeric())
	{
		return false;
	}
	OutVersion = FCString::Atoi(*Lines[0].Mid(FCString::Strlen(CareerHeader)));
	if (OutVersion > CurrentVersion || OutVersion < 1)
	{
		return false;	// newer (or nonsense) version: the caller tells the two apart with OutVersion
	}
	if (!Hash.Equals(Sha256Hex(Body), ESearchCase::IgnoreCase))
	{
		return false;
	}
	// Version 1. Older versions would be converted here (none exists yet).
	for (int32 i = 1; i < Lines.Num(); ++i)
	{
		TArray<FString> F;
		Lines[i].ParseIntoArray(F, TEXT("\t"), false);
		if (F.Num() != 3 || F[0] != TEXT("c") || !IsValidName(F[1]) || !IsDigits(F[2])
			|| OutCounters.Contains(F[1]) || OutCounters.Num() >= MaxCounters)
		{
			OutCounters.Reset();
			return false;
		}
		OutCounters.Add(F[1], FCString::Atoi64(*F[2]));
	}
	return true;
}

FRixeCareerSave::ELoadResult FRixeCareerSave::Load(const FString& Dir, bool bMayWrite)
{
	Counters.Reset();
	SeenText.Empty();
	bReadOnly = !bMayWrite;

	TMap<FString, int64> Parsed;
	int32 Version = 0;
	bool bMainExists = false;
	bool bMainTooLarge = false;
	FString Text;
	if (ReadParsed(MainPath(Dir), Parsed, Version, bMainExists, bMainTooLarge, Text))
	{
		Counters = MoveTemp(Parsed);
		SeenText = Text;
		if (IFileManager::Get().FileSize(*BackupPath(Dir)) > MaxFileBytes)
		{
			bReadOnly = true;
			return ELoadResult::OversizedReadOnly;
		}
		return ELoadResult::Loaded;
	}
	if (bMainExists && Version > CurrentVersion)
	{
		bReadOnly = true;	// keep the file exactly as it is
		return ELoadResult::NewerVersionReadOnly;
	}

	bool bBackupExists = false;
	bool bBackupTooLarge = false;
	const bool bRecovered = ReadParsed(BackupPath(Dir), Parsed, Version, bBackupExists, bBackupTooLarge, Text);
	if (bMainTooLarge || bBackupTooLarge)
	{
		bReadOnly = true;	// preserve both files without trying to classify oversized data
		if (bRecovered)
		{
			Counters = MoveTemp(Parsed);
		}
		return ELoadResult::OversizedReadOnly;
	}
	if (bMainExists && bMayWrite && RixeLocalFiles::SetAsideDamaged(MainPath(Dir), true).IsEmpty())
	{
		bReadOnly = true;	// damaged and impossible to keep: never overwrite it
	}
	if (bRecovered)
	{
		Counters = MoveTemp(Parsed);
		Save(Dir);	// put the recovered data back as the main file (refused when read-only)
		return ELoadResult::RecoveredFromBackup;
	}
	if (bBackupExists && Version > CurrentVersion)
	{
		bReadOnly = true;
		return ELoadResult::NewerVersionReadOnly;
	}
	return (bMainExists || bBackupExists) ? ELoadResult::DamagedStartedEmpty : ELoadResult::NewCareer;
}

bool FRixeCareerSave::ChangedOnDisk(const FString& Dir) const
{
	if (!IFileManager::Get().FileExists(*MainPath(Dir)))
	{
		return !SeenText.IsEmpty();
	}
	FString Text;
	bool bTooLarge = false;
	return !ReadCareerText(MainPath(Dir), Text, bTooLarge) || !Text.Equals(SeenText, ESearchCase::CaseSensitive);
}

bool FRixeCareerSave::Save(const FString& Dir)
{
	if (bReadOnly)
	{
		return false;
	}
	IFileManager::Get().MakeDirectory(*Dir, true);
	TMap<FString, int64> Old;
	int32 V = 0;
	bool bExists = false;
	bool bTooLarge = false;
	FString OldText;
	if (IFileManager::Get().FileSize(*BackupPath(Dir)) > MaxFileBytes)
	{
		bReadOnly = true;
		return false;
	}
	if (ReadParsed(MainPath(Dir), Old, V, bExists, bTooLarge, OldText))
	{
		// Written by someone else since it was read: keep that version too.
		if (!OldText.Equals(SeenText, ESearchCase::CaseSensitive) && RixeSaveFile::KeepCopy(MainPath(Dir), TEXT("conflict")).IsEmpty())
		{
			return false;
		}
		// The previous main file becomes the backup, but only while it is itself valid.
		RixeSaveFile::Copy(BackupPath(Dir), MainPath(Dir));
	}
	else if (bExists || bTooLarge)
	{
		// Became newer or damaged since it was read: never replace it silently.
		if (bTooLarge || V > CurrentVersion)
		{
			bReadOnly = true;
			return false;
		}
		if (RixeLocalFiles::SetAsideDamaged(MainPath(Dir), true).IsEmpty())
		{
			return false;
		}
	}
	const FString NewText = Serialize(Counters);
	if (!RixeSaveFile::WriteText(MainPath(Dir), NewText))
	{
		return false;
	}
	SeenText = NewText;
	return true;
}

bool FRixeCareerSave::ParseValue(const FString& Text, int64& Out)
{
	if (!IsDigits(Text))
	{
		return false;
	}
	Out = FCString::Atoi64(*Text);
	return true;
}

FString RixeLocalFiles::SetAsideDamaged(const FString& Path, bool bMove)
{
	const FString Kept = RixeSaveFile::KeepCopy(Path, TEXT("corrupt"));
	if (!Kept.IsEmpty() && bMove && !IFileManager::Get().Delete(*Path, false, true, true))
	{
		return FString();
	}
	return Kept;
}
