// RIXE readable export of the personal statistics (spec 65): a CSV and a JSON file that spreadsheets and scripts can open.
// Each value says where it comes from, and a value this PC never recorded is left empty, never shown as zero. No local
// identifier, friend or other player is in the files. The player starts it and picks the folder; nothing is sent.
#pragma once

#include "CoreMinimal.h"

class URixeLocalProfileSubsystem;

namespace RixeStatsExport
{
	/** Changes when the columns, the field names or their meaning change. */
	constexpr int32 FormatVersion = 1;

	/** What the player can choose. The save holds totals only: no match, map, weapon or period can be picked. */
	enum class EModes : uint8 { All, TeamDeathmatch, GunGame, Count };

	/** What the files are built from, read on the game thread. */
	struct FSnapshot
	{
		TMap<FString, int64> Counters;	// only the recorded ones
		FString GameVersion;
		FDateTime ExportedAtUtc;
		EModes Modes = EModes::All;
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

	FPS_API FSnapshot Take(const URixeLocalProfileSubsystem& Profile, EModes Modes);
	FPS_API TArray<FRow> Rows(const FSnapshot& Snapshot);
	/** Comma-separated, one header line, UTF-8 with a byte order mark so that spreadsheets read the accents. */
	FPS_API FString ToCsv(const FSnapshot& Snapshot);
	FPS_API FString ToJson(const FSnapshot& Snapshot);
	/** One field between quotes when it needs them (RFC 4180). */
	FPS_API FString CsvField(const FString& Text);
	/** Writes both files in Folder under a new name; OutNote tells the player. False when one could not be written. */
	FPS_API bool Write(const FString& Folder, const FSnapshot& Snapshot, FString& OutNote);
	FPS_API FString ModesLabel(EModes Modes);
}
