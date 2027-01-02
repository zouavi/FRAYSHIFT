// RIXE bug report (spec 69), service-free (DECISIONS_ZERO_DATA_2026-12-06): a text file on this PC that the player
// reads and sends by hand. The game sends nothing. Addresses, codes, paths and known names are removed.
#pragma once

#include "CoreMinimal.h"
#include "RixeReportTexts.h"

class UWorld;

namespace RixeBugReport
{
	/** Keys of the categories in RixeReportTexts, in the order of spec 69.1. A report holds the text, never the key. */
	FPS_API const TArray<FString>& Categories();

	struct FDraft
	{
		int32 Category = 0;
		FString Description;
		FString Steps;
		FString Expected;
		FString Observed;
		/** Adds game version, platform and match context. Off unless the player allows it. */
		bool bContext = false;
		/** Adds hardware, connection summary and error lines of the logs. Off unless the player allows it. */
		bool bTechnical = false;
	};

	constexpr int32 MaxFieldChars = 2000;
	constexpr int32 MaxReports = 20;
	constexpr int32 MaxLogLines = 40;
	/** Largest report file that is read or written: several complements of the longest report. */
	constexpr int32 MaxFileBytes = 512 * 1024;

	/**
	 * Replaces every word that looks like an address, a link, a file path, an e-mail or a secret, and every known
	 * name (player, friends, PC, Windows account), with a placeholder in Language. Line breaks are kept.
	 */
	FPS_API FString Sanitize(const FString& Text, const TArray<FString>& Names,
		RixeReportTexts::ELang Language = RixeReportTexts::Current());

	/** Every form of a Windows account name that a text can hold: as typed, letters and digits only, profile folder. */
	FPS_API TArray<FString> AccountNames(const FString& Account, const FString& HomeFolder);

	/** The names of this PC and of its Windows account. */
	FPS_API TArray<FString> ComputerNames();

	/** The Warning, Error and Fatal lines of a log, sanitized, the last MaxLogLines of them. Secret lines are dropped. */
	FPS_API FString ErrorLines(const FString& Log, const TArray<FString>& Names);

	/** Version, platform and context of this game (no names, no addresses). */
	FPS_API FString ContextText(const UWorld* World);

	/** Hardware, connection summary, error lines of the current and previous log under SavedRoot. */
	FPS_API FString TechnicalText(const UWorld* World, const FString& SavedRoot, const TArray<FString>& Names);

	/** The exact content of the file, in the language of the game. Context and Technical are only used when the draft allows them. */
	FPS_API FString Compose(const FDraft& Draft, const FString& Id, const FString& Context, const FString& Technical,
		const TArray<FString>& Names);

	/** Reports kept on this PC, under the local profile folder (covered by the full reset). */
	FPS_API FString Folder(const FString& SavedRoot);
	FPS_API FString PathOf(const FString& SavedRoot, const FString& Id);
	/** Identifiers of the reports on this PC, newest first. */
	FPS_API TArray<FString> List(const FString& SavedRoot);
	/** Eight hexadecimal digits, drawn at random: it says nothing about the player. */
	FPS_API FString NewId();

	enum class ESave : uint8 { Saved, Empty, Duplicate, Full, TooLarge, Failed };

	/**
	 * Writes a new report, or completes report Id when it exists (the new text is appended, nothing is lost).
	 * Empty Id on entry: a new one is returned. Duplicate: the same text is already in a report, Id names it.
	 * TooLarge: the completed report would pass MaxFileBytes, or already does; it is left as it is.
	 */
	FPS_API ESave Save(const FString& SavedRoot, const FDraft& Draft, const FString& Context, const FString& Technical,
		const TArray<FString>& Names, FString& Id);

	FPS_API bool Delete(const FString& SavedRoot, const FString& Id);
}
