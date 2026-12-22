// RIXE readable export of the personal statistics, see RixeStatsExport.h.
#include "RixeStatsExport.h"
#include "RixeCareerStats.h"
#include "RixeLocalProfileSubsystem.h"
#include "RixeSaveFile.h"

#include "HAL/FileManager.h"
#include "Misc/App.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"
#include "Policies/PrettyJsonPrintPolicy.h"
#include "Serialization/JsonWriter.h"

namespace RixeStatsExport
{
namespace
{
	const TCHAR* const Team = TEXT("team_deathmatch");
	const TCHAR* const Gun = TEXT("gun_game");

	const TCHAR* const CountedHere = TEXT("counted_on_this_pc");
	const TCHAR* const FromHost = TEXT("credited_by_match_host");
	const TCHAR* const Calculated = TEXT("calculated");

	/** What the files do not hold, said in the files themselves (spec 65.2). */
	const TCHAR* const Limits[] =
	{
		TEXT("Statistiques gardées sur ce PC, non vérifiées par un service central."),
		TEXT("Totaux depuis le début de l'enregistrement sur ce PC ; les parties plus anciennes ne sont pas comptées."),
		TEXT("Le détail par partie, carte, arme ou période n'est pas enregistré et ne peut donc pas être exporté."),
		TEXT("Une valeur vide (null en JSON) n'a jamais été enregistrée ou ne peut pas être calculée : ce n'est pas un zéro."),
	};

	TOptional<double> Recorded(const FSnapshot& Snapshot, const FString& Counter)
	{
		const int64* const Value = Snapshot.Counters.Find(Counter);
		return Value ? TOptional<double>(static_cast<double>(*Value)) : TOptional<double>();
	}

	/** A zero or unknown divisor gives nothing. A counter that was never written next to a known divisor stays unknown. */
	TOptional<double> Ratio(const TOptional<double>& Top, const TOptional<double>& Bottom, double Scale = 1.0)
	{
		return Top.IsSet() && Bottom.IsSet() && Bottom.GetValue() > 0.0 ? TOptional<double>(Scale * Top.GetValue() / Bottom.GetValue()) : TOptional<double>();
	}

	FString ValueText(const FRow& Row)
	{
		// Always a point, whatever the language of the PC.
		return !Row.Value.IsSet() ? FString() : Row.Decimals == 0 ? LexToString(static_cast<int64>(Row.Value.GetValue()))
			: FString::Printf(TEXT("%.*f"), Row.Decimals, Row.Value.GetValue());
	}

	const TCHAR* StatusText(const FRow& Row)
	{
		return Row.Value.IsSet() ? TEXT("available") : TEXT("unavailable");
	}

	void AddMode(const FSnapshot& Snapshot, bool bGunGame, TArray<FRow>& Out)
	{
		const TCHAR* const Mode = bGunGame ? Gun : Team;
		const auto Get = [&Snapshot, bGunGame](const TCHAR* Counter)
		{
			return Recorded(Snapshot, bGunGame ? RixeCareerCounters::ForGunGame(Counter) : FString(Counter));
		};
		const auto Add = [&Out, Mode](const TCHAR* Field, const TOptional<double>& Value, int32 Decimals, const TCHAR* Unit, const TCHAR* Origin, const TCHAR* Definition)
		{
			Out.Add({ Mode, Field, Value, Decimals, Unit, Origin, Definition });
		};
		const TOptional<double> Matches = Get(RixeCareerCounters::MatchesPlayed);
		TOptional<double> Wins = Get(RixeCareerCounters::Wins);
		TOptional<double> Losses = Get(RixeCareerCounters::Losses);
		TOptional<double> Draws = Get(RixeCareerCounters::Draws);
		if (Matches.IsSet() && Wins.Get(0.0) + Losses.Get(0.0) + Draws.Get(0.0) == Matches.GetValue())
		{
			// A counter is only written once it has counted something. Every match has a recorded result here,
			// so a missing result is a real zero.
			Wins = Wins.Get(0.0);
			Losses = Losses.Get(0.0);
			Draws = Draws.Get(0.0);
		}
		const TOptional<double> Kills = Get(RixeCareerCounters::Kills);
		const TOptional<double> Deaths = Get(RixeCareerCounters::Deaths);

		Add(RixeCareerCounters::MatchesPlayed, Matches, 0, TEXT("matches"), CountedHere, TEXT("Parties terminées pendant que le joueur y était."));
		Add(RixeCareerCounters::Wins, Wins, 0, TEXT("matches"), CountedHere, TEXT("Parties gagnées."));
		Add(RixeCareerCounters::Losses, Losses, 0, TEXT("matches"), CountedHere, TEXT("Parties perdues."));
		Add(RixeCareerCounters::Draws, Draws, 0, TEXT("matches"), CountedHere, TEXT("Parties nulles."));
		Add(RixeCareerCounters::Kills, Kills, 0, TEXT("kills"), FromHost, TEXT("Éliminations attribuées au joueur par l'hôte de la partie."));
		Add(RixeCareerCounters::Deaths, Deaths, 0, TEXT("deaths"), CountedHere, TEXT("Morts du joueur."));
		Add(TEXT("win_rate"), Ratio(Wins, Matches, 100.0), 1, TEXT("percent"), Calculated, TEXT("wins / matches_played x 100."));
		Add(TEXT("kills_per_death"), Ratio(Kills, Deaths), 2, TEXT("ratio"), Calculated, TEXT("kills / deaths."));
		if (!bGunGame)
		{
			const TOptional<double> Xp = Get(RixeCareerCounters::Xp);
			Add(RixeCareerCounters::Xp, Xp, 0, TEXT("xp"), CountedHere, TEXT("Expérience totale."));
			Add(TEXT("level"), Xp.IsSet() ? TOptional<double>(static_cast<double>(RixeCareerCounters::Level(static_cast<int64>(Xp.GetValue())))) : TOptional<double>(),
				0, TEXT("level"), Calculated, TEXT("Niveau : 1 au départ, un de plus tous les 1000 XP."));
		}
	}
}

FSnapshot Take(const URixeLocalProfileSubsystem& Profile, EModes Modes)
{
	FSnapshot Snapshot;
	for (const FString& Name : Profile.GetCounterNames())
	{
		Snapshot.Counters.Add(Name, Profile.GetCounter(Name));
	}
	GConfig->GetString(TEXT("/Script/EngineSettings.GeneralProjectSettings"), TEXT("ProjectVersion"), Snapshot.GameVersion, GGameIni);
	Snapshot.ExportedAtUtc = FDateTime::UtcNow();
	Snapshot.Modes = Modes;
	return Snapshot;
}

TArray<FRow> Rows(const FSnapshot& Snapshot)
{
	TArray<FRow> Out;
	if (Snapshot.Modes != EModes::GunGame)
	{
		AddMode(Snapshot, false, Out);
	}
	if (Snapshot.Modes != EModes::TeamDeathmatch)
	{
		AddMode(Snapshot, true, Out);
	}
	return Out;
}

FString CsvField(const FString& Text)
{
	int32 Unused;
	const bool bQuote = Text.FindChar(TEXT(','), Unused) || Text.FindChar(TEXT('"'), Unused) || Text.FindChar(TEXT('\n'), Unused) || Text.FindChar(TEXT('\r'), Unused);
	return bQuote ? TEXT("\"") + Text.Replace(TEXT("\""), TEXT("\"\"")) + TEXT("\"") : Text;
}

FString ToCsv(const FSnapshot& Snapshot)
{
	FString Out = TEXT("\uFEFFmode,field,value,unit,status,origin,definition\r\n");
	const auto Line = [&Out](const FString& Mode, const FString& Field, const FString& Value, const FString& Unit, const FString& Status, const FString& Origin, const FString& Definition)
	{
		Out += FString::Join(TArray<FString>{ CsvField(Mode), CsvField(Field), CsvField(Value), CsvField(Unit), CsvField(Status), CsvField(Origin), CsvField(Definition) }, TEXT(",")) + TEXT("\r\n");
	};
	const auto Info = [&Line](const TCHAR* Field, const FString& Value, const TCHAR* Definition)
	{
		Line(TEXT("export"), Field, Value, FString(), Value.IsEmpty() ? TEXT("unavailable") : TEXT("available"), FString(), Definition);
	};
	Info(TEXT("format_version"), LexToString(FormatVersion), TEXT("Version du format de ce fichier."));
	Info(TEXT("game_version"), Snapshot.GameVersion, TEXT("Version du jeu qui a écrit ce fichier."));
	Info(TEXT("exported_at_utc"), Snapshot.ExportedAtUtc.ToIso8601(), TEXT("Date de l'export, heure universelle (UTC)."));
	for (const FRow& Row : Rows(Snapshot))
	{
		Line(Row.Mode, Row.Field, ValueText(Row), Row.Unit, StatusText(Row), Row.Origin, Row.Definition);
	}
	for (const TCHAR* Limit : Limits)
	{
		Line(TEXT("export"), TEXT("limit"), FString(), FString(), FString(), FString(), Limit);
	}
	return Out;
}

FString ToJson(const FSnapshot& Snapshot)
{
	FString Out;
	const TSharedRef<TJsonWriter<TCHAR, TPrettyJsonPrintPolicy<TCHAR>>> Json = TJsonWriterFactory<TCHAR, TPrettyJsonPrintPolicy<TCHAR>>::Create(&Out);
	Json->WriteObjectStart();
	Json->WriteValue(TEXT("format"), TEXT("rixe-personal-statistics"));
	Json->WriteValue(TEXT("format_version"), FormatVersion);
	if (Snapshot.GameVersion.IsEmpty())
	{
		Json->WriteNull(TEXT("game_version"));
	}
	else
	{
		Json->WriteValue(TEXT("game_version"), Snapshot.GameVersion);
	}
	Json->WriteValue(TEXT("exported_at_utc"), Snapshot.ExportedAtUtc.ToIso8601());
	Json->WriteArrayStart(TEXT("limits"));
	for (const TCHAR* Limit : Limits)
	{
		Json->WriteValue(FString(Limit));
	}
	Json->WriteArrayEnd();
	Json->WriteArrayStart(TEXT("statistics"));
	for (const FRow& Row : Rows(Snapshot))
	{
		Json->WriteObjectStart();
		Json->WriteValue(TEXT("mode"), FString(Row.Mode));
		Json->WriteValue(TEXT("field"), FString(Row.Field));
		if (Row.Value.IsSet())
		{
			Json->WriteRawJSONValue(TEXT("value"), ValueText(Row));
		}
		else
		{
			Json->WriteNull(TEXT("value"));
		}
		Json->WriteValue(TEXT("unit"), FString(Row.Unit));
		Json->WriteValue(TEXT("status"), FString(StatusText(Row)));
		Json->WriteValue(TEXT("origin"), FString(Row.Origin));
		Json->WriteValue(TEXT("definition"), FString(Row.Definition));
		Json->WriteObjectEnd();
	}
	Json->WriteArrayEnd();
	Json->WriteObjectEnd();
	Json->Close();
	return Out;
}

bool Write(const FString& Folder, const FSnapshot& Snapshot, FString& OutNote)
{
	const FString Base = TEXT("RIXE-Statistiques-") + Snapshot.ExportedAtUtc.ToString(TEXT("%Y%m%d-%H%M%S"));
	FString Name = Base;
	const auto Path = [&Folder, &Name](const TCHAR* Extension) { return FPaths::Combine(Folder, Name + Extension); };
	for (int32 N = 2; IFileManager::Get().FileExists(*Path(TEXT(".csv"))) || IFileManager::Get().FileExists(*Path(TEXT(".json"))); ++N)
	{
		Name = FString::Printf(TEXT("%s-%d"), *Base, N);
	}
	if (!RixeSaveFile::WriteText(Path(TEXT(".csv")), ToCsv(Snapshot)) || !RixeSaveFile::WriteText(Path(TEXT(".json")), ToJson(Snapshot)))
	{
		// The name was free, so this is our own file: no half export is left behind.
		IFileManager::Get().Delete(*Path(TEXT(".csv")), false, true, true);
		OutNote = TEXT("Export impossible : le dossier est absent, plein ou protégé en écriture.");
		return false;
	}
	OutNote = FString::Printf(TEXT("Statistiques exportées : %s.csv et %s.json. Ces fichiers ne sont pas chiffrés."), *Name, *Name);
	return true;
}

FString ModesLabel(EModes Modes)
{
	return Modes == EModes::TeamDeathmatch ? TEXT("Match à mort par équipe") : Modes == EModes::GunGame ? TEXT("Jeu d'armes") : TEXT("Tous les modes");
}
}
