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
	// Recognize a future header before requiring any v1 checksum or payload syntax.
	// A downgrade cannot assume the new format still uses those details. Cap the
	// reported version rather than narrowing an arbitrarily large numeric header.
	int32 RecognizedFutureVersion(const FString& Text)
	{
		if (!Text.StartsWith(CareerHeader))
		{
			return 0;
		}
		int32 LineEnd;
		if (!Text.FindChar(TEXT('\n'), LineEnd))
		{
			LineEnd = Text.Len();
		}
		const int32 HeaderLength = FCString::Strlen(CareerHeader);
		const FString Number = Text.Mid(HeaderLength, LineEnd - HeaderLength).TrimStartAndEnd();
		if (!Number.IsNumeric())
		{
			return 0;
		}
		// Match the historical reader's integer part for ordinary numeric versions.
		const double Value = FCString::Atod(*Number);
		if (!FMath::IsFinite(Value) || Value >= double(MAX_int32))
		{
			return MAX_int32;
		}
		return Value >= double(FRixeCareerSave::CurrentVersion) + 1.0 ? int32(Value) : 0;
	}

	// The backup is another snapshot, possibly written by a newer build. The current
	// main may still be readable after a downgrade, so check the backup at rotation
	// time, not just at Load. Unknown-size or unreadable files cannot safely be replaced.
	bool CanRotateCareerBackup(const FString& Path)
	{
		if (!IFileManager::Get().FileExists(*Path))
		{
			return true;
		}
		FString Text;
		bool bTooLarge = false;
		if (!RixeSaveFile::ReadText(Path, FRixeCareerSave::MaxFileBytes, Text, bTooLarge))
		{
			return false;
		}
		// An ordinary damaged, bounded backup can still be replaced by a valid main,
		// preserving the existing recovery behavior.
		return RecognizedFutureVersion(Text) == 0;
	}

	// Never more than MaxFileBytes are read. The writer emits fewer than 20 KiB, so a larger file is not a career of
	// version 1: only its first line is read, to tell a newer version (left alone) from damage (set aside).
	bool ReadParsed(const FString& Path, TMap<FString, int64>& Out, int32& Version, bool& bExists, bool& bTooLarge, FString& Text)
	{
		Version = 0;
		bExists = IFileManager::Get().FileExists(*Path);
		if (RixeSaveFile::ReadText(Path, FRixeCareerSave::MaxFileBytes, Text, bTooLarge))
		{
			return FRixeCareerSave::Parse(Text, Out, Version);
		}
		if (bTooLarge)
		{
			Version = RecognizedFutureVersion(Text);
		}
		return false;
	}

	// An oversized file is renamed, not copied: a copy would load all of it.
	bool SetAside(const FString& Path, bool bTooLarge)
	{
		return !(bTooLarge ? RixeSaveFile::MoveAside(Path, TEXT("corrupt")) : RixeLocalFiles::SetAsideDamaged(Path, true)).IsEmpty();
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
	// Keep recognizable newer snapshots read-only even if they omit the v1 marker.
	OutVersion = RecognizedFutureVersion(Text);
	if (OutVersion > CurrentVersion)
	{
		return false;
	}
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
		return ELoadResult::Loaded;
	}
	if (bMainExists && Version > CurrentVersion)
	{
		bReadOnly = true;	// keep the file exactly as it is
		return ELoadResult::NewerVersionReadOnly;
	}

	bool bBackupExists = false;
	bool bBackupTooLarge = false;
	if (bMainExists && bMayWrite && !SetAside(MainPath(Dir), bMainTooLarge))
	{
		bReadOnly = true;	// damaged and impossible to keep: never overwrite it
	}
	if (ReadParsed(BackupPath(Dir), Parsed, Version, bBackupExists, bBackupTooLarge, Text))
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
	return !RixeSaveFile::ReadText(MainPath(Dir), MaxFileBytes, Text, bTooLarge) || !Text.Equals(SeenText, ESearchCase::CaseSensitive);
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
	if (ReadParsed(MainPath(Dir), Old, V, bExists, bTooLarge, OldText))
	{
		if (!CanRotateCareerBackup(BackupPath(Dir)))
		{
			// Leave both snapshots unchanged, and let the caller retain pending XP.
			// Like a locked backup, this may be retried after the obstruction is resolved.
			return false;
		}
		// Written by someone else since it was read: keep that version too.
		if (!OldText.Equals(SeenText, ESearchCase::CaseSensitive) && RixeSaveFile::KeepCopy(MainPath(Dir), TEXT("conflict")).IsEmpty())
		{
			return false;
		}
		// Keep the previous valid main before replacing it. If the backup cannot be written (for example
		// while another program holds it), fail without overwriting the main; callers retain pending XP.
		if (!RixeSaveFile::Copy(BackupPath(Dir), MainPath(Dir)))
		{
			return false;
		}
	}
	else if (bExists)
	{
		// Became newer or damaged since it was read: never replace it silently.
		if (V > CurrentVersion)
		{
			bReadOnly = true;
			return false;
		}
		if (!SetAside(MainPath(Dir), bTooLarge))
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
