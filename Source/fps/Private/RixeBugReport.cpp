// RIXE bug report, see RixeBugReport.h.
#include "RixeBugReport.h"
#include "RixeSaveFile.h"

#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformMemory.h"
#include "HAL/PlatformProcess.h"
#include "Misc/App.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "RHI.h"

namespace
{
	const TCHAR* const RixeBugRemoved = TEXT("[retiré]");
	const TCHAR* const RixeBugName = TEXT("[nom]");
	const TCHAR* const RixeBugExt = TEXT(".txt");
	constexpr int64 RixeBugLogTail = 256 * 1024;
	constexpr int32 RixeBugLineChars = 300;

	bool RixeBugIsSeparator(TCHAR C)
	{
		return FChar::IsWhitespace(C) || C == TEXT(',') || C == TEXT(';') || C == TEXT('"') || C == TEXT('\'')
			|| C == TEXT('(') || C == TEXT(')') || C == TEXT('<') || C == TEXT('>');
	}

	bool RixeBugHasIPv4(const FString& W)
	{
		int32 Groups = 0, Digits = 0;
		for (int32 i = 0; i <= W.Len(); ++i)
		{
			const TCHAR C = i < W.Len() ? W[i] : TEXT(' ');
			if (FChar::IsDigit(C))
			{
				++Digits;
				continue;
			}
			if (Digits >= 1 && Digits <= 3)
			{
				++Groups;
				if (Groups == 4)
				{
					return true;
				}
				if (C != TEXT('.'))
				{
					Groups = 0;
				}
			}
			else
			{
				Groups = 0;
			}
			Digits = 0;
		}
		return false;
	}

	// "fe80::1%4", "[2001:db8::2]:7777": two colons or more and nothing but address characters around them.
	bool RixeBugHasIPv6(const FString& W)
	{
		int32 Colons = 0, Run = 0;
		for (const TCHAR C : W)
		{
			if (C == TEXT(':'))
			{
				++Colons;
				++Run;
				if (Colons >= 2 && (Run >= 2 || Colons >= 4))
				{
					return true;
				}
			}
			else
			{
				Run = 0;
				if (!FChar::IsHexDigit(C) && C != TEXT('.') && C != TEXT('%') && C != TEXT('[') && C != TEXT(']'))
				{
					Colons = 0;
				}
			}
		}
		return false;
	}

	// "example.duckdns.org", "monpc.fr:7777", "localhost:7777".
	bool RixeBugIsHost(const FString& Word)
	{
		FString W = Word.ToLower();
		while (W.EndsWith(TEXT(".")) || W.EndsWith(TEXT(":")))
		{
			W.LeftChopInline(1);
		}
		FString Host, Port;
		if (W.Split(TEXT(":"), &Host, &Port, ESearchCase::CaseSensitive, ESearchDir::FromEnd)
			&& Port.Len() >= 2 && Port.Len() <= 5 && Port.IsNumeric() && !Host.IsEmpty()
			&& (Host.Contains(TEXT(".")) || Host == TEXT("localhost")) && !Host.EndsWith(TEXT(".cpp")) && !Host.EndsWith(TEXT(".h")))
		{
			return true;
		}
		static const TCHAR* const Domains[] = { TEXT("com"), TEXT("net"), TEXT("org"), TEXT("fr"), TEXT("io"), TEXT("gg"),
			TEXT("de"), TEXT("uk"), TEXT("eu"), TEXT("info"), TEXT("xyz"), TEXT("me"), TEXT("tv"), TEXT("be"), TEXT("ch"),
			TEXT("ca"), TEXT("us"), TEXT("dev"), TEXT("app"), TEXT("online"), TEXT("site"), TEXT("lan"), TEXT("local") };
		int32 Dot = INDEX_NONE;
		if (!W.FindLastChar(TEXT('.'), Dot) || Dot == 0)
		{
			return false;
		}
		const FString Last = W.Mid(Dot + 1);
		for (const TCHAR* Domain : Domains)
		{
			if (Last == Domain)
			{
				return true;
			}
		}
		return false;
	}

	bool RixeBugIsPath(const FString& W)
	{
		int32 Slashes = 0;
		for (int32 i = 0; i < W.Len(); ++i)
		{
			if (W[i] == TEXT('\\'))
			{
				return true;
			}
			Slashes += W[i] == TEXT('/') ? 1 : 0;
			// "C:/..." or "C:file"
			if (W[i] == TEXT(':') && i > 0 && FChar::IsAlpha(W[i - 1]) && (i == 1 || !FChar::IsAlpha(W[i - 2])) && i + 1 < W.Len())
			{
				return true;
			}
		}
		return Slashes >= 2;
	}

	// Connection codes, identifiers, keys, tokens: a long run of letters and digits (dashes and underscores included).
	bool RixeBugIsSecret(const FString& W)
	{
		if (W.StartsWith(TEXT("RIXE-"), ESearchCase::IgnoreCase))
		{
			return true;
		}
		int32 Run = 0;
		bool bDigit = false;
		for (int32 i = 0; i <= W.Len(); ++i)
		{
			const TCHAR C = i < W.Len() ? W[i] : TEXT(' ');
			if (FChar::IsAlnum(C) || C == TEXT('-') || C == TEXT('+'))
			{
				++Run;
				bDigit |= FChar::IsDigit(C);
				continue;
			}
			if (Run >= 16 && bDigit)
			{
				return true;
			}
			Run = 0;
			bDigit = false;
		}
		return false;
	}

	FString RixeBugWord(const FString& Word)
	{
		if (Word.Contains(TEXT("://")) || Word.Contains(TEXT("@")) || Word.Contains(TEXT("?")) && Word.Contains(TEXT("="))
			|| RixeBugHasIPv4(Word) || RixeBugHasIPv6(Word) || RixeBugIsPath(Word) || RixeBugIsHost(Word) || RixeBugIsSecret(Word))
		{
			return RixeBugRemoved;
		}
		return Word;
	}

	FString RixeBugField(const FString& Text, const TArray<FString>& Names)
	{
		return RixeBugReport::Sanitize(Text.Left(RixeBugReport::MaxFieldChars).TrimStartAndEnd(), Names);
	}

	// The player's words only: what decides whether a report is empty or already written.
	FString RixeBugBody(const RixeBugReport::FDraft& Draft, const TArray<FString>& Names)
	{
		const int32 Category = FMath::Clamp(Draft.Category, 0, RixeBugReport::Categories().Num() - 1);
		FString Out = FString::Printf(TEXT("Catégorie : %s\nDescription :\n%s\n"), *RixeBugReport::Categories()[Category],
			*RixeBugField(Draft.Description, Names));
		const TPair<const TCHAR*, const FString*> Optional[] = {
			{ TEXT("Étapes pour reproduire"), &Draft.Steps },
			{ TEXT("Résultat attendu"), &Draft.Expected },
			{ TEXT("Résultat observé"), &Draft.Observed } };
		for (const TPair<const TCHAR*, const FString*>& Field : Optional)
		{
			const FString Value = RixeBugField(*Field.Value, Names);
			if (!Value.IsEmpty())
			{
				Out += FString::Printf(TEXT("%s :\n%s\n"), Field.Key, *Value);
			}
		}
		return Out;
	}

	FString RixeBugTail(const FString& File)
	{
		// The running log stays open for writing.
		TUniquePtr<FArchive> Reader(IFileManager::Get().CreateFileReader(*File, FILEREAD_AllowWrite | FILEREAD_Silent));
		if (!Reader)
		{
			return FString();
		}
		const int64 Size = Reader->TotalSize();
		const int64 Start = FMath::Max<int64>(0, Size - RixeBugLogTail);
		TArray<uint8> Bytes;
		Bytes.SetNumUninitialized(static_cast<int32>(Size - Start));
		Reader->Seek(Start);
		Reader->Serialize(Bytes.GetData(), Bytes.Num());
		const FUTF8ToTCHAR Text(reinterpret_cast<const ANSICHAR*>(Bytes.GetData()), Bytes.Num());
		return FString::ConstructFromPtrSize(Text.Get(), Text.Length());
	}
}

namespace RixeBugReport
{
	const TArray<FString>& Categories()
	{
		static const TArray<FString> List = { TEXT("Crash"), TEXT("Visuel"), TEXT("Audio"), TEXT("Commandes"),
			TEXT("Réseau"), TEXT("Interface"), TEXT("Gameplay") };
		return List;
	}

	TArray<FString> AccountNames(const FString& Account, const FString& HomeFolder)
	{
		TArray<FString> Names;
		if (!Account.IsEmpty())
		{
			Names.Add(Account);
			// The engine also writes the account without its spaces, dots and dashes.
			FString Short;
			for (const TCHAR C : Account)
			{
				if (FChar::IsAlnum(C))
				{
					Short.AppendChar(C);
				}
			}
			Names.AddUnique(Short);
		}
		// The folder keeps its first name when the account is renamed.
		FString Home = HomeFolder;
		FPaths::NormalizeDirectoryName(Home);
		const FString Leaf = FPaths::GetCleanFilename(Home);
		if (!Leaf.IsEmpty())
		{
			Names.AddUnique(Leaf);
		}
		return Names;
	}

	TArray<FString> ComputerNames()
	{
		// UserName() without "false" drops spaces, dots and dashes: "Jean Dupont" would never be found in a text.
		TArray<FString> Names = AccountNames(FPlatformProcess::UserName(false), FPlatformMisc::GetEnvironmentVariable(TEXT("USERPROFILE")));
		Names.AddUnique(FPlatformProcess::UserName());
		Names.AddUnique(FPlatformProcess::ComputerName());
		return Names;
	}

	FString Sanitize(const FString& Text, const TArray<FString>& Names)
	{
		FString Known = Text;
		TArray<FString> Sorted = Names;
		Sorted.Sort([](const FString& A, const FString& B) { return A.Len() > B.Len(); });	// "Jean-Paul" before "Jean"
		for (const FString& Name : Sorted)
		{
			// Whole words only: a friend called "Les" must not eat the middle of other words.
			const FString Trimmed = Name.TrimStartAndEnd();
			if (Trimmed.Len() < 2)
			{
				continue;
			}
			for (int32 At = Known.Find(Trimmed, ESearchCase::IgnoreCase); At != INDEX_NONE;)
			{
				const int32 End = At + Trimmed.Len();
				const bool bWord = (At == 0 || !FChar::IsAlnum(Known[At - 1])) && (End == Known.Len() || !FChar::IsAlnum(Known[End]));
				if (bWord)
				{
					Known = Known.Left(At) + RixeBugName + Known.Mid(End);
				}
				At = Known.Find(Trimmed, ESearchCase::IgnoreCase, ESearchDir::FromStart, At + (bWord ? FCString::Strlen(RixeBugName) : 1));
			}
		}
		FString Out, Word;
		Out.Reserve(Known.Len());
		for (int32 i = 0; i <= Known.Len(); ++i)
		{
			const TCHAR C = i < Known.Len() ? Known[i] : TEXT('\0');
			if (C != TEXT('\0') && !RixeBugIsSeparator(C))
			{
				Word.AppendChar(C);
				continue;
			}
			if (!Word.IsEmpty())
			{
				Out += RixeBugWord(Word);
				Word.Reset();
			}
			if (C != TEXT('\0') && C != TEXT('\r'))
			{
				Out.AppendChar(C);
			}
		}
		return Out;
	}

	FString ErrorLines(const FString& Log, const TArray<FString>& Names)
	{
		TArray<FString> Lines;
		Log.ParseIntoArrayLines(Lines);
		TArray<FString> Kept;
		for (const FString& Line : Lines)
		{
			if (!Line.Contains(TEXT("Warning:")) && !Line.Contains(TEXT("Error:")) && !Line.Contains(TEXT("Fatal")))
			{
				continue;
			}
			// Personal media filenames and audio-device checks never enter a report.
			// The media/audio feature should report safe error codes rather than names/paths.
			const FString Lower = Line.ToLower();
			bool bPrivate = Lower.Contains(TEXT("logrixelocalmusic:")) || Lower.Contains(TEXT("logrixeaudiocheck:"));
			for (const TCHAR* Extension : { TEXT(".wav"), TEXT(".mp3"), TEXT(".flac"), TEXT(".ogg"), TEXT(".opus"),
				TEXT(".m4a"), TEXT(".aac"), TEXT(".wma"), TEXT(".aiff"), TEXT(".aif") })
			{
				for (int32 At = Lower.Find(Extension); At != INDEX_NONE;)
				{
					const int32 End = At + FCString::Strlen(Extension);
					bPrivate |= End == Lower.Len() || (!FChar::IsAlnum(Lower[End]) && Lower[End] != TEXT('_'));
					if (bPrivate || End >= Lower.Len()) break;
					At = Lower.Find(Extension, ESearchCase::CaseSensitive, ESearchDir::FromStart, End);
				}
			}
			// Nothing of a line that speaks of a secret or of what players wrote.
			for (const TCHAR* Word : { TEXT("password"), TEXT("passphrase"), TEXT("token"), TEXT("secret"), TEXT("chat"),
				TEXT("Name="), TEXT("/profil"), TEXT("Authorization") })
			{
				bPrivate |= Line.Contains(Word);
			}
			if (bPrivate)
			{
				continue;
			}
			// Drop the "[date][frame]" stamp.
			int32 Start = 0;
			while (Start < Line.Len() && Line[Start] == TEXT('['))
			{
				const int32 End = Line.Find(TEXT("]"), ESearchCase::CaseSensitive, ESearchDir::FromStart, Start);
				if (End == INDEX_NONE)
				{
					break;
				}
				Start = End + 1;
			}
			// Cut after the cleaning: half a name or half a code would not be recognised.
			Kept.Add(Sanitize(Line.Mid(Start), Names).Left(RixeBugLineChars));
		}
		if (Kept.Num() > MaxLogLines)
		{
			Kept.RemoveAt(0, Kept.Num() - MaxLogLines);
		}
		return FString::Join(Kept, TEXT("\n"));
	}

	FString ContextText(const UWorld* World)
	{
		FString Version;
		GConfig->GetString(TEXT("/Script/EngineSettings.GeneralProjectSettings"), TEXT("ProjectVersion"), Version, GGameIni);
		FString Map = World ? World->GetMapName() : FString();
		if (World)
		{
			Map.RemoveFromStart(World->StreamingLevelsPrefix);
		}
		return FString::Printf(TEXT("Version du jeu : %s\nBuild : %s (%s)\nPlateforme : %s\nCarte : %s\n"),
			Version.IsEmpty() ? TEXT("inconnue") : *Version, FApp::GetBuildVersion(),
			LexToString(FApp::GetBuildConfiguration()), ANSI_TO_TCHAR(FPlatformProperties::IniPlatformName()),
			Map.IsEmpty() ? TEXT("aucune") : *Map);
	}

	FString TechnicalText(const UWorld* World, const FString& SavedRoot, const TArray<FString>& Names)
	{
		FString Mode = TEXT("aucune partie");
		int32 Players = 0, Ping = -1;
		if (World)
		{
			switch (World->GetNetMode())
			{
			case NM_Client: Mode = TEXT("client d'un autre joueur"); break;
			case NM_ListenServer: Mode = TEXT("hôte"); break;
			case NM_DedicatedServer: Mode = TEXT("serveur dédié"); break;
			default: Mode = TEXT("solo"); break;
			}
			Players = World->GetGameState() ? World->GetGameState()->PlayerArray.Num() : 0;
			const APlayerController* PC = World->GetFirstPlayerController();
			if (World->GetNetMode() == NM_Client && PC && PC->PlayerState)
			{
				Ping = FMath::RoundToInt(PC->PlayerState->GetPingInMilliseconds());
			}
		}
		FString Out = FString::Printf(TEXT("Système : %s\nProcesseur : %s\nCarte graphique : %s\nMémoire : %u Go\nRendu : %s\n")
			TEXT("Connexion : %s, %d joueur(s)%s\n"),
			*FPlatformMisc::GetOSVersion(), *FPlatformMisc::GetCPUBrand().TrimStartAndEnd(),
			*FPlatformMisc::GetPrimaryGPUBrand().TrimStartAndEnd(), FPlatformMemory::GetConstants().TotalPhysicalGB,
			GDynamicRHI ? GDynamicRHI->GetName() : TEXT("aucun"), *Mode, Players,
			Ping >= 0 ? *FString::Printf(TEXT(", ping %d ms"), Ping) : TEXT(""));

		const FString Logs = FPaths::Combine(SavedRoot, TEXT("Logs"));
		const FString Current = FPaths::Combine(Logs, FString(FApp::GetProjectName()) + TEXT(".log"));
		Out += TEXT("Erreurs du journal en cours :\n") + ErrorLines(RixeBugTail(Current), Names) + TEXT("\n");
		// After a crash the useful lines are in the log of the run before this one.
		TArray<FString> Backups;
		IFileManager::Get().FindFiles(Backups, *FPaths::Combine(Logs, FString(FApp::GetProjectName()) + TEXT("-backup-*.log")), true, false);
		if (Backups.Num() > 0)
		{
			Backups.Sort();	// the file names carry the date
			Out += TEXT("Erreurs du journal précédent :\n") + ErrorLines(RixeBugTail(FPaths::Combine(Logs, Backups.Last())), Names) + TEXT("\n");
		}
		TArray<FString> Crashes;
		IFileManager::Get().FindFiles(Crashes, *FPaths::Combine(SavedRoot, TEXT("Crashes"), TEXT("*")), false, true);
		Out += FString::Printf(TEXT("Rapports de crash sur ce PC : %d\n"), Crashes.Num());
		return Out;
	}

	FString Compose(const FDraft& Draft, const FString& Id, const FString& Context, const FString& Technical,
		const TArray<FString>& Names)
	{
		FString Out = FString::Printf(TEXT("FRAYSHIFT - signalement de bug %s\nÉcrit sur ce PC. Le jeu n'envoie rien.\n\n"), *Id);
		Out += RixeBugBody(Draft, Names);
		if (Draft.bContext)
		{
			Out += TEXT("\n--- Contexte (autorisé) ---\n") + Context;
		}
		if (Draft.bTechnical)
		{
			Out += TEXT("\n--- Rapport technique (autorisé) ---\n") + Technical;
		}
		return Out;
	}

	FString Folder(const FString& SavedRoot)
	{
		return FPaths::Combine(SavedRoot, TEXT("RixeLocal"), TEXT("Signalements"));
	}

	FString PathOf(const FString& SavedRoot, const FString& Id)
	{
		return FPaths::Combine(Folder(SavedRoot), Id + RixeBugExt);
	}

	TArray<FString> List(const FString& SavedRoot)
	{
		TArray<FString> Files;
		IFileManager::Get().FindFiles(Files, *FPaths::Combine(Folder(SavedRoot), FString(TEXT("*")) + RixeBugExt), true, false);
		Files.Sort([&SavedRoot](const FString& A, const FString& B)
		{
			const FDateTime TA = IFileManager::Get().GetTimeStamp(*FPaths::Combine(Folder(SavedRoot), A));
			const FDateTime TB = IFileManager::Get().GetTimeStamp(*FPaths::Combine(Folder(SavedRoot), B));
			return TA != TB ? TA > TB : A < B;
		});
		for (FString& File : Files)
		{
			File = FPaths::GetBaseFilename(File);
		}
		return Files;
	}

	FString NewId()
	{
		return FGuid::NewGuid().ToString(EGuidFormats::Digits).Left(8);
	}

	ESave Save(const FString& SavedRoot, const FDraft& Draft, const FString& Context, const FString& Technical,
		const TArray<FString>& Names, FString& Id)
	{
		if (Draft.Description.TrimStartAndEnd().IsEmpty())
		{
			return ESave::Empty;
		}
		const FString Body = RixeBugBody(Draft, Names);
		const TArray<FString> Existing = List(SavedRoot);
		for (const FString& Other : Existing)
		{
			FString Text;
			bool bTooLarge = false;
			if (RixeSaveFile::ReadText(PathOf(SavedRoot, Other), MaxFileBytes, Text, bTooLarge) && Text.Contains(Body, ESearchCase::CaseSensitive))
			{
				Id = Other;
				return ESave::Duplicate;
			}
		}
		const bool bComplete = !Id.IsEmpty() && Existing.Contains(Id);
		FString Text;
		if (bComplete)
		{
			// A report that cannot be read is not replaced.
			bool bTooLarge = false;
			if (!RixeSaveFile::ReadText(PathOf(SavedRoot, Id), MaxFileBytes, Text, bTooLarge))
			{
				return bTooLarge ? ESave::TooLarge : ESave::Failed;
			}
			Text += TEXT("\n=== Complément ===\n") + Body;
			if (Draft.bContext)
			{
				Text += TEXT("\n--- Contexte (autorisé) ---\n") + Context;
			}
			if (Draft.bTechnical)
			{
				Text += TEXT("\n--- Rapport technique (autorisé) ---\n") + Technical;
			}
			if (FTCHARToUTF8(*Text).Length() > MaxFileBytes)
			{
				return ESave::TooLarge;
			}
		}
		else
		{
			if (Existing.Num() >= MaxReports)
			{
				return ESave::Full;
			}
			Id = NewId();
			Text = Compose(Draft, Id, Context, Technical, Names);
		}
		return RixeSaveFile::WriteText(PathOf(SavedRoot, Id), Text) ? ESave::Saved : ESave::Failed;
	}

	bool Delete(const FString& SavedRoot, const FString& Id)
	{
		return !Id.IsEmpty() && List(SavedRoot).Contains(Id) && IFileManager::Get().Delete(*PathOf(SavedRoot, Id), true, true, true);
	}
}
