// The player's finished matches on this PC, see RixeMatchHistory.h.
#include "RixeMatchHistory.h"

#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "RixeCareerSave.h"
#include "RixeSaveFile.h"
#include "RixeSecureExport.h"

namespace RixeMatchFile
{
	constexpr int32 MaxVersionChars = 16;
	constexpr int32 MaxMapChars = 40;
	constexpr int32 MaxCount = 9999;
	constexpr int32 MaxContribution = 999999;
	constexpr int32 MaxSeconds = 99999;
	constexpr int32 MaxPlayers = 99;
	const TCHAR* const FileHeader = TEXT("RIXE-MATCHES ");

	FString HashOf(const FString& Text)
	{
		const FTCHARToUTF8 Utf8(*Text);
		uint8 Hash[32];
		RixeSecureExport::Sha256(reinterpret_cast<const uint8*>(Utf8.Get()), Utf8.Length(), Hash);
		FString Out;
		for (const uint8 Byte : Hash)
		{
			Out += FString::Printf(TEXT("%02x"), Byte);
		}
		return Out;
	}

	bool IsNameChar(TCHAR C)
	{
		return (C >= TEXT('a') && C <= TEXT('z')) || (C >= TEXT('A') && C <= TEXT('Z')) || (C >= TEXT('0') && C <= TEXT('9')) || C == TEXT('_') || C == TEXT('.') || C == TEXT('-');
	}

	FString CleanName(const FString& Text, int32 MaxChars)
	{
		FString Out;
		for (const TCHAR C : Text)
		{
			if (Out.Len() < MaxChars)
			{
				Out.AppendChar(IsNameChar(C) ? C : TEXT('_'));
			}
		}
		return Out.IsEmpty() ? FString(TEXT("-")) : Out;
	}

	bool ReadNumber(const FString& Text, int32 Max, int32& Out)
	{
		if (Text.IsEmpty() || Text.Len() > 6)
		{
			return false;
		}
		for (const TCHAR C : Text)
		{
			if (C < TEXT('0') || C > TEXT('9'))
			{
				return false;
			}
		}
		Out = FCString::Atoi(*Text);
		return Out <= Max;
	}

	bool ReadDate(const FString& Text, FDateTime& Out)
	{
		int32 Year = 0, Month = 0, Day = 0, Hour = 0, Minute = 0, Second = 0;
		if (Text.Len() != 14 || !ReadNumber(Text.Mid(0, 4), 9999, Year) || !ReadNumber(Text.Mid(4, 2), 12, Month) || !ReadNumber(Text.Mid(6, 2), 31, Day)
			|| !ReadNumber(Text.Mid(8, 2), 23, Hour) || !ReadNumber(Text.Mid(10, 2), 59, Minute) || !ReadNumber(Text.Mid(12, 2), 59, Second)
			|| !FDateTime::Validate(Year, Month, Day, Hour, Minute, Second, 0))
		{
			return false;
		}
		Out = FDateTime(Year, Month, Day, Hour, Minute, Second);
		return true;
	}

	FString BackupOf(const FString& Dir)
	{
		return FPaths::Combine(Dir, TEXT("Matches.bak"));
	}

	bool ReadFile(const FString& Path, FRixeMatchHistory& Out, int32& Version, bool& bExists, bool& bTooLarge, FString& Text)
	{
		Version = 0;
		bExists = IFileManager::Get().FileExists(*Path);
		if (RixeSaveFile::ReadText(Path, FRixeMatchHistory::MaxFileBytes, Text, bTooLarge))
		{
			return FRixeMatchHistory::Parse(Text, Out, Version);
		}
		int32 LineEnd = INDEX_NONE;
		if (bTooLarge && Text.StartsWith(FileHeader, ESearchCase::CaseSensitive) && Text.FindChar(TEXT('\n'), LineEnd))
		{
			const int32 HeaderLength = FCString::Strlen(FileHeader);
			const FString Number = Text.Mid(HeaderLength, LineEnd - HeaderLength).TrimEnd();
			Version = Number.IsNumeric() ? FCString::Atoi(*Number) : 0;
		}
		return false;
	}

	// An oversized file is renamed, not copied: a copy would load all of it.
	bool SetAside(const FString& Path, bool bTooLarge)
	{
		return !(bTooLarge ? RixeSaveFile::MoveAside(Path, TEXT("corrupt")) : RixeLocalFiles::SetAsideDamaged(Path, true)).IsEmpty();
	}
}

void FRixeMatchRecord::Sanitize()
{
	using namespace RixeMatchFile;
	GameVersion = CleanName(GameVersion, MaxVersionChars);
	Map = CleanName(Map, MaxMapChars);
	Side = !bGunGame && (Side == 0 || Side == 1) ? Side : -1;
	Kills = FMath::Clamp(Kills, 0, MaxCount);
	Deaths = FMath::Clamp(Deaths, 0, MaxCount);
	Assists = FMath::Clamp(Assists, 0, MaxCount);
	Contribution = bGunGame || Contribution < 0 ? -1 : FMath::Min(Contribution, MaxContribution);
	Seconds = FMath::Clamp(Seconds, 0, MaxSeconds);
	Humans = FMath::Clamp(Humans, 1, MaxPlayers);
	Bots = FMath::Clamp(Bots, 0, MaxPlayers);
}

FString FRixeMatchRecord::ToLine() const
{
	return FString::Printf(TEXT("m\t%s\t%s\t%s\t%s\t%s\t%c\t%d\t%d\t%d\t%s\t%d\t%d\t%d\t%s"),
		*EndedUtc.ToString(TEXT("%Y%m%d%H%M%S")), *GameVersion, bGunGame ? TEXT("g") : TEXT("t"), *Map,
		Side == 0 ? TEXT("0") : Side == 1 ? TEXT("1") : TEXT("-"), Result, Kills, Deaths, Assists,
		Contribution < 0 ? TEXT("-") : *FString::FromInt(Contribution), Seconds, Humans, Bots, bHosted ? TEXT("h") : TEXT("j"));
}

bool FRixeMatchRecord::FromLine(const FString& Line, FRixeMatchRecord& Out)
{
	using namespace RixeMatchFile;
	TArray<FString> F;
	Line.ParseIntoArray(F, TEXT("\t"), false);
	if (F.Num() != 15 || F[0] != TEXT("m") || !ReadDate(F[1], Out.EndedUtc)
		|| F[2].Len() > MaxVersionChars || F[2] != CleanName(F[2], MaxVersionChars) || F[4].Len() > MaxMapChars || F[4] != CleanName(F[4], MaxMapChars)
		|| (F[3] != TEXT("t") && F[3] != TEXT("g")) || (F[5] != TEXT("0") && F[5] != TEXT("1") && F[5] != TEXT("-"))
		|| (F[6] != TEXT("w") && F[6] != TEXT("l") && F[6] != TEXT("d")) || (F[14] != TEXT("h") && F[14] != TEXT("j"))
		|| !ReadNumber(F[7], MaxCount, Out.Kills) || !ReadNumber(F[8], MaxCount, Out.Deaths) || !ReadNumber(F[9], MaxCount, Out.Assists)
		|| !ReadNumber(F[11], MaxSeconds, Out.Seconds) || !ReadNumber(F[12], MaxPlayers, Out.Humans) || !ReadNumber(F[13], MaxPlayers, Out.Bots))
	{
		return false;
	}
	Out.Contribution = -1;
	if (F[10] != TEXT("-") && !ReadNumber(F[10], MaxContribution, Out.Contribution))
	{
		return false;
	}
	Out.GameVersion = F[2];
	Out.bGunGame = F[3] == TEXT("g");
	Out.Map = F[4];
	Out.Side = F[5] == TEXT("-") ? -1 : FCString::Atoi(*F[5]);
	Out.Result = F[6][0];
	Out.bHosted = F[14] == TEXT("h");
	return true;
}

bool FRixeMatchFilter::Accepts(const FRixeMatchRecord& Match, const FDateTime& NowUtc) const
{
	return (Days <= 0 || Match.EndedUtc >= NowUtc - FTimespan::FromDays(Days))
		&& (Mode == EMode::All || Match.bGunGame == (Mode == EMode::GunGame))
		&& (Bots == EBots::All || (Match.Bots > 0) == (Bots == EBots::With));
}

FString FRixeMatchHistory::FilePath(const FString& Dir)
{
	return FPaths::Combine(Dir, TEXT("Matches.txt"));
}

void FRixeMatchHistory::Add(FRixeMatchRecord Match)
{
	Match.Sanitize();
	Rows.Add(MoveTemp(Match));
	if (Rows.Num() > MaxRows)
	{
		Rows.RemoveAt(0, Rows.Num() - MaxRows);
	}
}

FString FRixeMatchHistory::Serialize() const
{
	FString Body = FString::Printf(TEXT("RIXE-MATCHES %d\non\t%d\n"), CurrentVersion, bEnabled ? 1 : 0);
	for (const FRixeMatchRecord& Row : Rows)
	{
		Body += Row.ToLine() + TEXT("\n");
	}
	return Body + TEXT("SHA256 ") + RixeMatchFile::HashOf(Body) + TEXT("\n");
}

bool FRixeMatchHistory::Parse(const FString& Text, FRixeMatchHistory& Out, int32& OutVersion)
{
	OutVersion = 0;
	Out.Rows.Reset();
	Out.bEnabled = true;
	const FString Header = RixeMatchFile::FileHeader;
	const int32 HashPos = Text.Find(TEXT("\nSHA256 "), ESearchCase::CaseSensitive, ESearchDir::FromEnd);
	if (!Text.StartsWith(Header, ESearchCase::CaseSensitive) || HashPos == INDEX_NONE)
	{
		return false;
	}
	const FString Body = Text.Left(HashPos + 1);
	TArray<FString> Lines;
	Body.ParseIntoArray(Lines, TEXT("\n"), true);
	OutVersion = FCString::Atoi(*Lines[0].Mid(Header.Len()));
	if (OutVersion < 1 || OutVersion > CurrentVersion || !Text.Mid(HashPos + 8).TrimStartAndEnd().Equals(RixeMatchFile::HashOf(Body), ESearchCase::IgnoreCase)
		|| Lines.Num() < 2 || Lines.Num() > MaxRows + 2 || (Lines[1] != TEXT("on\t1") && Lines[1] != TEXT("on\t0")))
	{
		return false;
	}
	Out.bEnabled = Lines[1] == TEXT("on\t1");
	for (int32 i = 2; i < Lines.Num(); ++i)
	{
		FRixeMatchRecord Row;
		if (!FRixeMatchRecord::FromLine(Lines[i], Row))
		{
			Out.Rows.Reset();
			return false;
		}
		Out.Rows.Add(MoveTemp(Row));
	}
	return true;
}

void FRixeMatchHistory::Load(const FString& Dir, bool bMayWrite)
{
	*this = FRixeMatchHistory();
	bReadOnly = !bMayWrite;
	const FString Main = FilePath(Dir);
	FRixeMatchHistory Read;
	int32 Version = 0;
	bool bExists = false;
	bool bTooLarge = false;
	FString Text;
	if (RixeMatchFile::ReadFile(Main, Read, Version, bExists, bTooLarge, Text))
	{
		Rows = MoveTemp(Read.Rows);
		bEnabled = Read.bEnabled;
		SeenText = Text;
		return;
	}
	if (bExists && Version > CurrentVersion)
	{
		bReadOnly = true;	// written by a newer game: never touched
		return;
	}
	const bool bDamaged = bExists;
	if (bDamaged)
	{
		UE_LOG(LogTemp, Warning, TEXT("[RIXE Matches] the match history is damaged: set aside"));
		if (bMayWrite && !RixeMatchFile::SetAside(Main, bTooLarge))
		{
			bReadOnly = true;
		}
	}
	if (RixeMatchFile::ReadFile(RixeMatchFile::BackupOf(Dir), Read, Version, bExists, bTooLarge, Text))
	{
		Rows = MoveTemp(Read.Rows);
		bEnabled = Read.bEnabled;
		if (!bReadOnly)
		{
			Save(Dir);
		}
	}
	else if (bExists && Version > CurrentVersion)
	{
		bReadOnly = true;
	}
}

bool FRixeMatchHistory::ChangedOnDisk(const FString& Dir) const
{
	const FString Main = FilePath(Dir);
	FString Text;
	bool bTooLarge = false;
	if (!IFileManager::Get().FileExists(*Main))
	{
		return !SeenText.IsEmpty();
	}
	return !RixeSaveFile::ReadText(Main, MaxFileBytes, Text, bTooLarge) || !Text.Equals(SeenText, ESearchCase::CaseSensitive);
}

bool FRixeMatchHistory::Save(const FString& Dir)
{
	if (bReadOnly)
	{
		return false;
	}
	IFileManager::Get().MakeDirectory(*Dir, true);
	const FString Main = FilePath(Dir);
	FRixeMatchHistory OnDisk;
	int32 Version = 0;
	bool bExists = false;
	bool bTooLarge = false;
	FString Text;
	if (RixeMatchFile::ReadFile(Main, OnDisk, Version, bExists, bTooLarge, Text))
	{
		if (!Text.Equals(SeenText, ESearchCase::CaseSensitive) && RixeSaveFile::KeepCopy(Main, TEXT("conflict")).IsEmpty())
		{
			return false;
		}
		// Do not replace the valid history if its previous snapshot cannot be kept.
		if (!RixeSaveFile::Copy(RixeMatchFile::BackupOf(Dir), Main))
		{
			return false;
		}
	}
	else if (bExists)
	{
		if (Version > CurrentVersion)
		{
			bReadOnly = true;
			return false;
		}
		if (!RixeMatchFile::SetAside(Main, bTooLarge))
		{
			return false;
		}
	}
	const FString NewText = Serialize();
	if (!RixeSaveFile::WriteText(Main, NewText))
	{
		return false;
	}
	SeenText = NewText;
	return true;
}

bool FRixeMatchHistory::EraseRows(const FString& Dir)
{
	if (bReadOnly)
	{
		return false;
	}
	// Every copy goes: the backup, the ones set aside and the ones kept before an import.
	TArray<FString> Names;
	IFileManager::Get().FindFiles(Names, *FPaths::Combine(Dir, TEXT("Matches*")), true, false);
	bool bAll = true;
	for (const FString& Name : Names)
	{
		bAll &= IFileManager::Get().Delete(*FPaths::Combine(Dir, Name), false, true, true);
	}
	Rows.Reset();
	SeenText.Reset();
	return bAll && (bEnabled || Save(Dir));	// without a file the switch is on
}

TArray<FRixeMatchTotals> FRixeMatchHistory::Totals(const TArray<FRixeMatchRecord>& Matches, bool bPerSide)
{
	TArray<FRixeMatchTotals> Out;
	TArray<TSet<FString>> Versions;
	for (const FRixeMatchRecord& M : Matches)
	{
		if (bPerSide && M.Side < 0)
		{
			continue;	// no side to compare
		}
		const int32 Side = bPerSide ? M.Side : -1;
		int32 At = Out.IndexOfByPredicate([&](const FRixeMatchTotals& T) { return T.Map == M.Map && T.bGunGame == M.bGunGame && T.Side == Side; });
		if (At == INDEX_NONE)
		{
			At = Out.AddDefaulted();
			Versions.AddDefaulted();
			Out[At].Map = M.Map;
			Out[At].bGunGame = M.bGunGame;
			Out[At].Side = Side;
		}
		FRixeMatchTotals& T = Out[At];
		++T.Matches;
		T.Wins += M.Result == TEXT('w');
		T.Losses += M.Result == TEXT('l');
		T.Draws += M.Result == TEXT('d');
		T.Kills += M.Kills;
		T.Deaths += M.Deaths;
		T.Assists += M.Assists;
		T.Contribution += FMath::Max(0, M.Contribution);
		Versions[At].Add(M.GameVersion);
		T.Versions = Versions[At].Num();
	}
	Out.StableSort([](const FRixeMatchTotals& A, const FRixeMatchTotals& B) { return A.Matches > B.Matches; });
	return Out;
}

TArray<FRixeMatchRecord> FRixeMatchHistory::Select(const TArray<FRixeMatchRecord>& Matches, const FRixeMatchFilter& Filter, const FDateTime& NowUtc)
{
	return Matches.FilterByPredicate([&](const FRixeMatchRecord& M) { return Filter.Accepts(M, NowUtc); });
}

FString FRixeMatchHistory::MapLabel(const FString& Map)
{
	return Map == TEXT("Lvl_ArenaShooter") ? NSLOCTEXT("RixeMatchHistory", "LabelArena402", "Arène").ToString() : Map == TEXT("Lvl_RixeDepot") ? NSLOCTEXT("RixeMatchHistory", "LabelDepot403", "Dépôt").ToString() : Map;
}
