// RIXE bug report, see RixeBugReport.h.
#include "RixeBugReport.h"
#include "RixeReportTexts.h"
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
	using RixeReportTexts::ELang;

	const TCHAR* const RixeBugExt = TEXT(".txt");
	constexpr int64 RixeBugLogTail = 256 * 1024;
	constexpr int32 RixeBugLineChars = 300;
	// How far a path with spaces is followed. Bounds the work on very long lines.
	constexpr int32 RixeBugPathChars = 1024;
	// A pasted text is cleaned up to here, then cut to MaxFieldChars.
	constexpr int32 RixeBugFieldInput = 64 * 1024;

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
		// Wrapper punctuation and a URL path/query/fragment without a scheme must not hide a host.
		while (!W.IsEmpty() && (W[0] == TEXT('[') || W[0] == TEXT('{')))
		{
			W.RightChopInline(1);
		}
		for (const TCHAR Delimiter : { TEXT('/'), TEXT('?'), TEXT('#') })
		{
			int32 At = INDEX_NONE;
			if (W.FindChar(Delimiter, At))
			{
				W.LeftInline(At);
			}
		}
		while (!W.IsEmpty() && (W.EndsWith(TEXT(".")) || W.EndsWith(TEXT(":")) || W.EndsWith(TEXT("!"))
			|| W.EndsWith(TEXT("]")) || W.EndsWith(TEXT("}"))))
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

	bool RixeBugIsSlash(TCHAR C)
	{
		return C == TEXT('/') || C == TEXT('\\');
	}

	// Not FChar::IsAlnum: Chinese or Japanese text may touch the drive letter.
	bool RixeBugIsAsciiAlnum(TCHAR C)
	{
		return (C >= TEXT('0') && C <= TEXT('9')) || (C >= TEXT('A') && C <= TEXT('Z')) || (C >= TEXT('a') && C <= TEXT('z'));
	}

	// Where the last absolute path of a word goes on after its root ("C:/", "\\server", "//server", "/home/", "/Users/",
	// "/mnt/"), or INDEX_NONE. Engine paths such as "/Game/Maps" are not private folders and have no root here.
	int32 RixeBugAfterRoot(const FString& W)
	{
		const TCHAR* const Chars = *W;
		int32 After = INDEX_NONE;
		for (int32 i = 0; i + 2 < W.Len(); ++i)
		{
			if (i > 0 && RixeBugIsAsciiAlnum(Chars[i - 1]))
			{
				continue;
			}
			if (!RixeBugIsSlash(Chars[i]))
			{
				if (RixeBugIsAsciiAlnum(Chars[i]) && !FChar::IsDigit(Chars[i]) && Chars[i + 1] == TEXT(':') && RixeBugIsSlash(Chars[i + 2]))
				{
					After = i + 3;
				}
				continue;
			}
			if (Chars[i + 1] == Chars[i] && (i == 0 || Chars[i] == TEXT('\\')) && FChar::IsAlnum(Chars[i + 2]))
			{
				After = i + 2;
			}
			for (const TCHAR* Root : { TEXT("home"), TEXT("Users"), TEXT("mnt") })
			{
				const int32 Len = FCString::Strlen(Root);
				if (FCString::Strnicmp(Chars + i + 1, Root, Len) == 0 && RixeBugIsSlash(Chars[i + 1 + Len]))
				{
					After = i + 1;
				}
			}
		}
		return After;
	}

	// The end of a usual file extension whose dot is at Dot, or INDEX_NONE.
	int32 RixeBugExtensionEnd(const FString& Text, int32 Dot)
	{
		static const TCHAR* const Extensions[] = { TEXT("uasset"), TEXT("umap"), TEXT("uexp"), TEXT("ubulk"), TEXT("uproject"),
			TEXT("uplugin"), TEXT("ushaderbytecode"), TEXT("usf"), TEXT("ush"), TEXT("pak"), TEXT("ucas"), TEXT("utoc"), TEXT("ini"),
			TEXT("log"), TEXT("txt"), TEXT("json"), TEXT("xml"), TEXT("csv"), TEXT("cpp"), TEXT("h"), TEXT("cs"), TEXT("dll"),
			TEXT("exe"), TEXT("pdb"), TEXT("dmp"), TEXT("sav"), TEXT("zip"), TEXT("png"), TEXT("jpg"), TEXT("jpeg"), TEXT("bmp"),
			TEXT("mp4"), TEXT("pdf"), TEXT("doc"), TEXT("docx") };
		const TCHAR* const Chars = *Text + Dot + 1;
		for (const TCHAR* Extension : Extensions)
		{
			const int32 Len = FCString::Strlen(Extension);
			if (FCString::Strnicmp(Chars, Extension, Len) == 0)
			{
				const TCHAR Next = Chars[Len];
				if (!FChar::IsAlnum(Next) && Next != TEXT('_') && Next != TEXT('-') && !RixeBugIsSlash(Next))
				{
					return Dot + 1 + Len;
				}
			}
		}
		return INDEX_NONE;
	}

	// The end of the path held by the word [Start, WordEnd), whose folders may have spaces: "D:/Jeux Perso/Dossier Secret".
	// It stops at the closing quote, at a usual extension, or at a character that no path has. Without any of these a log
	// line loses the rest; the player's text only loses the words up to the last slash and the capitalised ones after it.
	int32 RixeBugPathEnd(const FString& Text, int32 Start, int32 WordEnd, bool bLog)
	{
		const int32 Limit = FMath::Min(Text.Len(), WordEnd + RixeBugPathChars);
		const TCHAR Open = Start > 0 ? Text[Start - 1] : TEXT('\0');
		// "l'D:/x": an apostrophe, not a quote.
		if (Open == TEXT('"') || Open == TEXT('<') || (Open == TEXT('\'') && (Start < 2 || !FChar::IsAlnum(Text[Start - 2]))))
		{
			const TCHAR Close = Open == TEXT('<') ? TEXT('>') : Open;
			for (int32 i = WordEnd; i < Limit && Text[i] != TEXT('\n') && Text[i] != TEXT('\r'); ++i)
			{
				if (Text[i] == Close && (Close != TEXT('\'') || i + 1 == Text.Len() || !FChar::IsAlnum(Text[i + 1])))
				{
					return i;
				}
			}
		}

		bool bBackslash = false, bSlash = false;
		int32 Last = Start;	// first character of the last folder or file name
		for (int32 i = Start; i < WordEnd; ++i)
		{
			bBackslash |= Text[i] == TEXT('\\');
			bSlash |= Text[i] == TEXT('/');
			Last = RixeBugIsSlash(Text[i]) ? i + 1 : Last;
		}
		// After "C:\jeux\fps", "60 images/s" is not a folder.
		const bool bOnlyBackslash = bBackslash && !bSlash;
		int32 Stop = Last;
		for (; Stop < Text.Len(); ++Stop)
		{
			const TCHAR C = Text[Stop];
			if (C == TEXT('\n') || C == TEXT('\r') || C == TEXT('\0') || C == TEXT('"') || C == TEXT('<') || C == TEXT('>')
				|| C == TEXT('|') || C == TEXT(':') || (Stop >= Limit && FChar::IsWhitespace(C)))
			{
				break;
			}
			if (C == TEXT('\\') || (C == TEXT('/') && !bOnlyBackslash))
			{
				Last = Stop + 1;
			}
			else if (C == TEXT('.'))
			{
				const int32 End = RixeBugExtensionEnd(Text, Stop);
				if (End != INDEX_NONE)
				{
					return FMath::Max(End, WordEnd);
				}
			}
		}
		Stop = FMath::Max(Stop, WordEnd);
		if (Stop + 1 < Text.Len() && Text[Stop] == TEXT(':') && RixeBugIsSlash(Text[Stop + 1]))
		{
			// Another path or a link starts here: its first letters stay with it.
			int32 Back = Stop;
			while (Back > WordEnd && !RixeBugIsSeparator(Text[Back - 1]))
			{
				--Back;
			}
			Stop = Back >= Last ? Back : Stop;
		}

		const auto IsTrailing = [](TCHAR C)
		{
			return C == TEXT(',') || C == TEXT(';') || C == TEXT('\'') || C == TEXT('(') || C == TEXT(')');
		};
		if (bLog)
		{
			while (Stop > WordEnd && (FChar::IsWhitespace(Text[Stop - 1]) || IsTrailing(Text[Stop - 1])))
			{
				--Stop;
			}
			return Stop;
		}
		const auto WordStop = [&Text, Stop, &IsTrailing](int32 From)
		{
			int32 i = From;
			while (i < Stop && !FChar::IsWhitespace(Text[i]))
			{
				++i;
			}
			while (i > From && IsTrailing(Text[i - 1]))
			{
				--i;
			}
			return i;
		};
		int32 End = WordStop(FMath::Max(WordEnd, Last));
		while (End < Stop && FChar::IsWhitespace(Text[End]) && Text[End - 1] != TEXT('.') && Text[End - 1] != TEXT('!') && Text[End - 1] != TEXT('?'))
		{
			int32 Next = End;
			while (Next < Stop && FChar::IsWhitespace(Text[Next]))
			{
				++Next;
			}
			if (Next >= Stop || !FChar::IsUpper(Text[Next]))
			{
				break;
			}
			End = WordStop(Next);
		}
		return End;
	}

	// "ghp_16C7e42F292c", "AB3DE_FGH4K_LM5PQ", but not "BP_Door_C_2147482599" nor "T_Wall_Normal_4K": names of the engine
	// also have underscores and digits. One long part that mixes letters and digits, or two parts with a digit before a letter.
	bool RixeBugIsUnderscoreSecret(const FString& W)
	{
		int32 Run = 0, Part = 0, Digits = 0, MixedParts = 0;
		bool bUnderscore = false, bDigitFirst = false, bLongPart = false;
		for (int32 i = 0; i <= W.Len(); ++i)
		{
			const TCHAR C = i < W.Len() ? W[i] : TEXT(' ');
			if (FChar::IsAlnum(C))
			{
				++Run;
				++Part;
				bDigitFirst |= !FChar::IsDigit(C) && Digits > 0;
				Digits += FChar::IsDigit(C) ? 1 : 0;
				continue;
			}
			MixedParts += bDigitFirst ? 1 : 0;
			bLongPart |= Part >= 8 && (bDigitFirst || (Digits >= 4 && Digits < Part));
			Part = 0;
			Digits = 0;
			bDigitFirst = false;
			if (C == TEXT('_') || C == TEXT('-') || C == TEXT('+'))
			{
				++Run;
				bUnderscore |= C == TEXT('_');
				continue;
			}
			if (Run >= 16 && bUnderscore && (bLongPart || MixedParts >= 2))
			{
				return true;
			}
			Run = 0;
			MixedParts = 0;
			bUnderscore = false;
			bLongPart = false;
		}
		return false;
	}

	// Connection codes, identifiers, keys, tokens: a long run of letters and digits (dashes and underscores included).
	bool RixeBugIsSecret(const FString& W)
	{
		// Anywhere in the word: "code:RIXE-ABCDE", "invite=RIXE2:abc".
		if (W.Contains(TEXT("RIXE-"), ESearchCase::IgnoreCase) || W.Contains(TEXT("RIXE2:"), ESearchCase::IgnoreCase)
			|| RixeBugIsUnderscoreSecret(W))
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

	FString RixeBugWord(const FString& Word, const TCHAR* Removed)
	{
		if (Word.Contains(TEXT("://")) || Word.Contains(TEXT("@")) || Word.Contains(TEXT("?")) && Word.Contains(TEXT("="))
			|| RixeBugHasIPv4(Word) || RixeBugHasIPv6(Word) || RixeBugIsPath(Word) || RixeBugIsHost(Word) || RixeBugIsSecret(Word))
		{
			return Removed;
		}
		return Word;
	}

	// At most Max characters, never half of a surrogate pair.
	FString RixeBugCut(const FString& Text, int32 Max)
	{
		int32 End = FMath::Clamp(Max, 0, Text.Len());
		if (End > 0 && End < Text.Len() && Text[End - 1] >= 0xD800 && Text[End - 1] <= 0xDBFF && Text[End] >= 0xDC00 && Text[End] <= 0xDFFF)
		{
			--End;
		}
		return Text.Left(End);
	}

	FString RixeBugClean(const FString& Text, const TArray<FString>& Names, ELang Language, bool bLog)
	{
		const TCHAR* const Removed = RixeReportTexts::Get(TEXT("Bug.Removed"), Language);
		const TCHAR* const NameText = RixeReportTexts::Get(TEXT("Bug.Name"), Language);
		// Collect original-text spans before classifying identifiers. Replacing a name first can
		// hide that a domain or a code is sensitive, and a placeholder must never be scanned as a name.
		const FString& Known = Text;
		TArray<FIntPoint> Found;
		for (const FString& Name : Names)
		{
			const FString Trimmed = Name.TrimStartAndEnd();
			if (Trimmed.Len() < 2 || Trimmed.Contains(TEXT("\n")) || Trimmed.Contains(TEXT("\r"))) continue;
			for (int32 At = Known.Find(Trimmed, ESearchCase::IgnoreCase); At != INDEX_NONE;
				At = Known.Find(Trimmed, ESearchCase::IgnoreCase, ESearchDir::FromStart, At + 1))
			{
				const int32 End = At + Trimmed.Len();
				if ((At == 0 || !FChar::IsAlnum(Known[At - 1])) && (End == Known.Len() || !FChar::IsAlnum(Known[End])))
				{
					Found.Emplace(At, End);
				}
			}
		}
		Found.Sort([](const FIntPoint& A, const FIntPoint& B) { return A.X < B.X; });
		TArray<FIntPoint> Spans;
		for (const FIntPoint& Span : Found)
		{
			if (Spans.Num() > 0 && Span.X < Spans.Last().Y) Spans.Last().Y = FMath::Max(Spans.Last().Y, Span.Y);
			else Spans.Add(Span);
		}
		int32 FirstSpan = 0;
		auto InName = [&Spans](int32 At, int32& Cursor)
		{
			while (Cursor < Spans.Num() && Spans[Cursor].Y <= At) ++Cursor;
			return Cursor < Spans.Num() && Spans[Cursor].X <= At;
		};
		FString Out;
		Out.Reserve(Known.Len());
		for (int32 i = 0; i < Known.Len();)
		{
			const TCHAR C = Known[i];
			const bool bInName = InName(i, FirstSpan);
			if (bInName && Spans[FirstSpan].X < i)
			{
				// A removed path consumed the beginning of a name: never emit its remaining suffix.
				i = Spans[FirstSpan].Y;
				continue;
			}
			if (C == TEXT('\0') || (RixeBugIsSeparator(C) && !bInName))
			{
				if (C != TEXT('\0') && C != TEXT('\r'))
				{
					Out.AppendChar(C);
				}
				++i;
				continue;
			}
			int32 End = i + 1;
			int32 ScanSpan = FirstSpan;
			while (End < Known.Len() && Known[End] != TEXT('\0') && (!RixeBugIsSeparator(Known[End]) || InName(End, ScanSpan)))
			{
				++End;
			}
			// A mailbox local part may include apostrophes. Extend only when the bounded candidate actually has '@',
			// so ordinary contractions and the apostrophe before a local path retain their original boundaries.
			if (End < Known.Len() && Known[End] == TEXT('\'') && FChar::IsAlnum(Known[End - 1]))
			{
				int32 CandidateEnd = End;
				bool bMailbox = false;
				while (CandidateEnd < Known.Len() && CandidateEnd - i < 320)
				{
					const TCHAR Next = Known[CandidateEnd];
					const bool bInner = Next == TEXT('\'') && CandidateEnd + 1 < Known.Len()
						&& FChar::IsAlnum(Known[CandidateEnd - 1])
						&& (FChar::IsAlnum(Known[CandidateEnd + 1]) || Known[CandidateEnd + 1] == TEXT('@'));
					if (Next == TEXT('\0') || (RixeBugIsSeparator(Next) && !bInner))
					{
						break;
					}
					bMailbox |= Next == TEXT('@');
					++CandidateEnd;
				}
				if (bMailbox && (CandidateEnd == Known.Len() || RixeBugIsSeparator(Known[CandidateEnd])))
				{
					End = CandidateEnd;
				}
			}
			// If mailbox extension reached part of a name, mask the complete span.
			for (int32 N = FirstSpan; N < Spans.Num() && Spans[N].X < End; ++N)
			{
				End = FMath::Max(End, Spans[N].Y);
			}
			const FString Word = Known.Mid(i, End - i);
			const int32 AfterRoot = RixeBugAfterRoot(Word);
			if (AfterRoot == INDEX_NONE)
			{
				const bool bOnlyName = FirstSpan < Spans.Num() && Spans[FirstSpan].X == i && Spans[FirstSpan].Y == End;
				if (bOnlyName) Out += NameText;
				else if (RixeBugWord(Word, Removed) != Word) Out += Removed;
				else
				{
					int32 Copied = i;
					for (int32 N = FirstSpan; N < Spans.Num() && Spans[N].X < End; ++N)
					{
						Out.AppendChars(*Known + Copied, Spans[N].X - Copied);
						Out += NameText;
						Copied = Spans[N].Y;
					}
					Out.AppendChars(*Known + Copied, End - Copied);
				}
				i = End;
				continue;
			}
			Out += Removed;
			// "C:/x/file.cpp:42" and "C:/x/file: reason" are over: no path has a colon after its root.
			const bool bOver = Word.Find(TEXT(":"), ESearchCase::CaseSensitive, ESearchDir::FromStart, AfterRoot) >= AfterRoot;
			i = bOver ? End : RixeBugPathEnd(Known, i, End, bLog);
		}
		return Out;
	}

	FString RixeBugField(const FString& Text, const TArray<FString>& Names, ELang Language)
	{
		// Cut after the cleaning: half an address or half a name would not be recognised.
		const FString Whole = Text.TrimStartAndEnd();
		const bool bLong = Whole.Len() > RixeBugFieldInput;
		FString Clean = RixeBugClean(bLong ? RixeBugCut(Whole, RixeBugFieldInput) : Whole, Names, Language, false);
		if (bLong)
		{
			// What the first cut may have left in pieces.
			Clean = RixeBugCut(Clean, Clean.Len() - RixeBugPathChars);
		}
		return RixeBugCut(Clean, RixeBugReport::MaxFieldChars).TrimStartAndEnd();
	}

	// Key="value", "key": "value", key = value. bWhole: "session" but not "LogOnlineSession:".
	bool RixeBugHasKey(const FString& Line, const TCHAR* Key, bool bWhole)
	{
		const int32 Len = FCString::Strlen(Key);
		for (int32 At = Line.Find(Key); At != INDEX_NONE; At = Line.Find(Key, ESearchCase::IgnoreCase, ESearchDir::FromStart, At + Len))
		{
			if (bWhole && At > 0 && FChar::IsAlnum(Line[At - 1]))
			{
				continue;
			}
			int32 i = At + Len;
			while (i < Line.Len() && (FChar::IsWhitespace(Line[i]) || Line[i] == TEXT('"') || Line[i] == TEXT('\'') || Line[i] == TEXT('\\')))
			{
				++i;
			}
			if (i < Line.Len() && (Line[i] == TEXT('=') || Line[i] == TEXT(':')))
			{
				return true;
			}
		}
		return false;
	}

	FString RixeBugText(ELang Language, const TCHAR* Key, const FStringFormatOrderedArguments& Values)
	{
		return FString::Format(RixeReportTexts::Get(Key, Language), Values);
	}

	FString RixeBugHeading(ELang Language, const TCHAR* Key)
	{
		return FString(TEXT("\n--- ")) + RixeReportTexts::Get(Key, Language) + TEXT(" ---\n");
	}

	// The player's words only: what decides whether a report is empty or already written.
	FString RixeBugBody(const RixeBugReport::FDraft& Draft, const TArray<FString>& Names, ELang Language)
	{
		const int32 Category = FMath::Clamp(Draft.Category, 0, RixeBugReport::Categories().Num() - 1);
		FString Out = RixeBugText(Language, TEXT("Bug.Category"), { FString(RixeReportTexts::Get(*RixeBugReport::Categories()[Category], Language)) })
			+ TEXT("\n") + RixeReportTexts::Get(TEXT("Bug.Description"), Language) + TEXT("\n") + RixeBugField(Draft.Description, Names, Language) + TEXT("\n");
		const TPair<const TCHAR*, const FString*> Optional[] = {
			{ TEXT("Bug.Steps"), &Draft.Steps },
			{ TEXT("Bug.Expected"), &Draft.Expected },
			{ TEXT("Bug.Observed"), &Draft.Observed } };
		for (const TPair<const TCHAR*, const FString*>& Field : Optional)
		{
			const FString Value = RixeBugField(*Field.Value, Names, Language);
			if (!Value.IsEmpty())
			{
				Out += FString::Printf(TEXT("%s\n%s\n"), RixeReportTexts::Get(Field.Key, Language), *Value);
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
		if (Size <= 0 || Reader->IsError())
		{
			return FString();
		}
		const int64 Start = FMath::Max<int64>(0, Size - RixeBugLogTail);
		TArray<uint8> Bytes;
		Bytes.SetNumZeroed(static_cast<int32>(Size - Start));
		Reader->Seek(Start);
		if (Reader->IsError())
		{
			return FString();
		}
		Reader->Serialize(Bytes.GetData(), Bytes.Num());
		// The log can rotate or truncate between sizing and reading. Never decode a partial read.
		if (Reader->IsError() || Reader->Tell() != Size)
		{
			return FString();
		}
		int32 First = 0;
		if (Start > 0)
		{
			// The first line is cut: the word that would drop it ("password", "chat") may be missing. In bytes, so that no
			// character is cut either.
			while (First < Bytes.Num() && Bytes[First] != '\n')
			{
				++First;
			}
			First = FMath::Min(First + 1, Bytes.Num());
		}
		// A running log may end in an unfinished record or UTF-8 character. Its privacy markers
		// might not have been written yet, so only consider complete newline-terminated records.
		int32 Last = Bytes.Num();
		while (Last > First && Bytes[Last - 1] != '\n')
		{
			--Last;
		}
		if (Last <= First)
		{
			return FString();
		}
		const FUTF8ToTCHAR Text(reinterpret_cast<const ANSICHAR*>(Bytes.GetData() + First), Last - First);
		return FString::ConstructFromPtrSize(Text.Get(), Text.Length());
	}
}

namespace RixeBugReport
{
	const TArray<FString>& Categories()
	{
		static const TArray<FString> List = { TEXT("Bug.Category.Crash"), TEXT("Bug.Category.Visual"), TEXT("Bug.Category.Audio"),
			TEXT("Bug.Category.Controls"), TEXT("Bug.Category.Network"), TEXT("Bug.Category.Interface"), TEXT("Bug.Category.Gameplay") };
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

	FString Sanitize(const FString& Text, const TArray<FString>& Names, ELang Language)
	{
		return RixeBugClean(Text, Names, Language, false);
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
				TEXT("Name="), TEXT("/profil"), TEXT("Authorization"), TEXT("passwd"), TEXT("pwd"), TEXT("apikey"), TEXT("api_key"), TEXT("api-key") })
			{
				bPrivate |= Line.Contains(Word);
			}
			// Only with a value: "LogOnlineSession: Warning: session closed" is a diagnostic.
			bPrivate |= RixeBugHasKey(Line, TEXT("session"), true);
			for (const TCHAR* Key : { TEXT("sessionid"), TEXT("session_id"), TEXT("session-id"), TEXT("sessionkey"), TEXT("session_key"),
				TEXT("joincode"), TEXT("join_code"), TEXT("invitecode"), TEXT("invite_code") })
			{
				bPrivate |= RixeBugHasKey(Line, Key, false);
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
			Kept.Add(RixeBugCut(RixeBugClean(Line.Mid(Start), Names, RixeReportTexts::Current(), true), RixeBugLineChars));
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
		const ELang Language = RixeReportTexts::Current();
		return RixeBugText(Language, TEXT("Bug.GameVersion"), { Version.IsEmpty() ? FString(RixeReportTexts::Get(TEXT("Bug.UnknownVersion"), Language)) : Version }) + TEXT("\n")
			+ RixeBugText(Language, TEXT("Bug.Build"), { FString(FApp::GetBuildVersion()), FString(LexToString(FApp::GetBuildConfiguration())) }) + TEXT("\n")
			+ RixeBugText(Language, TEXT("Bug.Platform"), { FString(ANSI_TO_TCHAR(FPlatformProperties::IniPlatformName())) }) + TEXT("\n")
			+ RixeBugText(Language, TEXT("Bug.Map"), { Map.IsEmpty() ? FString(RixeReportTexts::Get(TEXT("Bug.NoMap"), Language)) : Map }) + TEXT("\n");
	}

	FString TechnicalText(const UWorld* World, const FString& SavedRoot, const TArray<FString>& Names)
	{
		const ELang Language = RixeReportTexts::Current();
		const TCHAR* Mode = TEXT("Bug.NoMatch");
		int32 Players = 0, Ping = -1;
		if (World)
		{
			switch (World->GetNetMode())
			{
			case NM_Client: Mode = TEXT("Bug.Client"); break;
			case NM_ListenServer: Mode = TEXT("Bug.Host"); break;
			case NM_DedicatedServer: Mode = TEXT("Bug.Dedicated"); break;
			default: Mode = TEXT("Bug.Solo"); break;
			}
			Players = World->GetGameState() ? World->GetGameState()->PlayerArray.Num() : 0;
			const APlayerController* PC = World->GetFirstPlayerController();
			if (World->GetNetMode() == NM_Client && PC && PC->PlayerState)
			{
				Ping = FMath::RoundToInt(PC->PlayerState->GetPingInMilliseconds());
			}
		}
		const FString Renderer = GDynamicRHI ? GDynamicRHI->GetName() : RixeReportTexts::Get(TEXT("Bug.NoRenderer"), Language);
		const FString PingText = Ping >= 0 ? RixeBugText(Language, TEXT("Bug.Ping"), { FString::FromInt(Ping) }) : FString();
		FString Out = RixeBugText(Language, TEXT("Bug.System"), { FPlatformMisc::GetOSVersion() }) + TEXT("\n")
			+ RixeBugText(Language, TEXT("Bug.Processor"), { FPlatformMisc::GetCPUBrand().TrimStartAndEnd() }) + TEXT("\n")
			+ RixeBugText(Language, TEXT("Bug.Graphics"), { FPlatformMisc::GetPrimaryGPUBrand().TrimStartAndEnd() }) + TEXT("\n")
			+ RixeBugText(Language, TEXT("Bug.Memory"), { FString::Printf(TEXT("%u"), FPlatformMemory::GetConstants().TotalPhysicalGB) }) + TEXT("\n")
			+ RixeBugText(Language, TEXT("Bug.Renderer"), { Renderer }) + TEXT("\n")
			+ RixeBugText(Language, TEXT("Bug.Connection"), { FString(RixeReportTexts::Get(Mode, Language)), FString::FromInt(Players), PingText }) + TEXT("\n");

		const FString Logs = FPaths::Combine(SavedRoot, TEXT("Logs"));
		const FString Current = FPaths::Combine(Logs, FString(FApp::GetProjectName()) + TEXT(".log"));
		Out += FString(RixeReportTexts::Get(TEXT("Bug.CurrentLog"), Language)) + TEXT("\n") + ErrorLines(RixeBugTail(Current), Names) + TEXT("\n");
		// After a crash the useful lines are in the log of the run before this one.
		TArray<FString> Backups;
		IFileManager::Get().FindFiles(Backups, *FPaths::Combine(Logs, FString(FApp::GetProjectName()) + TEXT("-backup-*.log")), true, false);
		if (Backups.Num() > 0)
		{
			Backups.Sort();	// the file names carry the date
			Out += FString(RixeReportTexts::Get(TEXT("Bug.PreviousLog"), Language)) + TEXT("\n") + ErrorLines(RixeBugTail(FPaths::Combine(Logs, Backups.Last())), Names) + TEXT("\n");
		}
		TArray<FString> Crashes;
		IFileManager::Get().FindFiles(Crashes, *FPaths::Combine(SavedRoot, TEXT("Crashes"), TEXT("*")), false, true);
		Out += RixeBugText(Language, TEXT("Bug.Crashes"), { FString::FromInt(Crashes.Num()) }) + TEXT("\n");
		return Out;
	}

	FString Compose(const FDraft& Draft, const FString& Id, const FString& Context, const FString& Technical,
		const TArray<FString>& Names)
	{
		const ELang Language = RixeReportTexts::Current();
		FString Out = RixeBugText(Language, TEXT("Bug.Title"), { Id }) + TEXT("\n") + RixeReportTexts::Get(TEXT("Bug.Notice"), Language) + TEXT("\n\n");
		Out += RixeBugBody(Draft, Names, Language);
		if (Draft.bContext)
		{
			Out += RixeBugHeading(Language, TEXT("Bug.Context")) + Context;
		}
		if (Draft.bTechnical)
		{
			Out += RixeBugHeading(Language, TEXT("Bug.Technical")) + Technical;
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
		// The same words may already be in a report written in another language, or by a version that only wrote French.
		TArray<FString> Bodies;
		for (uint8 i = 0; i < static_cast<uint8>(ELang::Count); ++i)
		{
			Bodies.Add(RixeBugBody(Draft, Names, static_cast<ELang>(i)));
		}
		const TArray<FString> Existing = List(SavedRoot);
		for (const FString& Other : Existing)
		{
			FString Text;
			bool bTooLarge = false;
			if (RixeSaveFile::ReadText(PathOf(SavedRoot, Other), MaxFileBytes, Text, bTooLarge)
				&& Bodies.ContainsByPredicate([&Text](const FString& Body) { return Text.Contains(Body, ESearchCase::CaseSensitive); }))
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
			const ELang Language = RixeReportTexts::Current();
			Text += FString(TEXT("\n=== ")) + RixeReportTexts::Get(TEXT("Bug.Complement"), Language) + TEXT(" ===\n") + RixeBugBody(Draft, Names, Language);
			if (Draft.bContext)
			{
				Text += RixeBugHeading(Language, TEXT("Bug.Context")) + Context;
			}
			if (Draft.bTechnical)
			{
				Text += RixeBugHeading(Language, TEXT("Bug.Technical")) + Technical;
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
