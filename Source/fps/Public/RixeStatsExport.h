// RIXE readable export of the personal statistics (spec 65): a CSV and a JSON file that spreadsheets and scripts can open.
// Each value says where it comes from, and a value this PC never recorded is left empty, never shown as zero. No local
// identifier, friend or other player is in the files. The player starts it and picks the folder; nothing is sent.
#pragma once

#include "CoreMinimal.h"
#include "RixeMatchHistory.h"
#include "RixeReportTexts.h"

class URixeLocalProfileSubsystem;

namespace RixeStatsExport
{
	/** Changes when the columns, the field names or their meaning change. */
	constexpr int32 FormatVersion = 2;	// 2: assists, contribution, and the matches of the history

	/** What the player can choose, with a period for the matches of the history. Nothing is recorded per weapon. */
	enum class EModes : uint8 { All, TeamDeathmatch, GunGame, Count };

	/** What the files are built from, read on the game thread. */
	struct FSnapshot
	{
		TMap<FString, int64> Counters;	// only the recorded ones
		FString GameVersion;
		FDateTime ExportedAtUtc;
		EModes Modes = EModes::All;
		/** Matches of the history that the choice covers, oldest first. */
		TArray<FRixeMatchRecord> Matches;
		/** Period of these matches in days, 0 = all. The totals always cover everything. */
		int32 Days = 0;
	/** Of definitions and limits only: names of fields, codes, numbers and dates never change. */
	RixeReportTexts::ELang Language = RixeReportTexts::ELang::En;
	};

	struct FRow
	{
		const TCHAR* Mode = TEXT("");
		const TCHAR* Field = TEXT("");
		TOptional<double> Value;		// unset = not available
		int32 Decimals = 0;
		const TCHAR* Unit = TEXT("");
		const TCHAR* Origin = TEXT("");
		const TCHAR* Definition = TEXT("");
	};

	FPS_API FSnapshot Take(const URixeLocalProfileSubsystem& Profile, EModes Modes, int32 Days = 0);
	FPS_API TArray<FRow> Rows(const FSnapshot& Snapshot);
	/** Comma-separated, one header line, UTF-8 with a byte order mark so that spreadsheets read the accents. */
	FPS_API FString ToCsv(const FSnapshot& Snapshot);
	/** One line per match of the history, same conventions. */
	FPS_API FString MatchesToCsv(const FSnapshot& Snapshot);
	FPS_API FString ToJson(const FSnapshot& Snapshot);
	/** One field between quotes when it needs them (RFC 4180). */
	FPS_API FString CsvField(const FString& Text);
	/** Writes the files in Folder under a new name, the matches in one of their own when there are any; OutNote tells the player. False when one could not be written. */
	FPS_API bool Write(const FString& Folder, const FSnapshot& Snapshot, FString& OutNote);
	FPS_API FString ModesLabel(EModes Modes);
	/** « Toutes les dates », « 30 derniers jours », « 7 derniers jours ». */
	FPS_API FString DaysLabel(int32 Days);
	/** The next choice of the period: all, 30, 7. */
	FPS_API int32 NextDays(int32 Days);
	FPS_API FRixeMatchFilter Filter(EModes Modes, int32 Days);
}
