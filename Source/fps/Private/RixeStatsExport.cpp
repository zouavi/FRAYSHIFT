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
		TEXT("Le détail par partie et par carte vient de l'historique : 500 dernières parties terminées au plus, rien avant sa création ni pendant qu'il est désactivé."),
		TEXT("La période choisie ne concerne que les parties de l'historique ; les autres statistiques sont des totaux."),
		TEXT("Aucun détail par arme n'est enregistré ; il ne peut donc pas être exporté."),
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
			Add(RixeCareerCounters::Assists, Get(RixeCareerCounters::Assists), 0, TEXT("assists"), FromHost, TEXT("Assistances attribuées au joueur par l'hôte de la partie."));
			Add(RixeCareerCounters::Contribution, Get(RixeCareerCounters::Contribution), 0, TEXT("points"), Calculated, TEXT("Contribution des parties terminées : 100 par élimination, 60 par assistance, 150 par victoire."));
			const TOptional<double> Xp = Get(RixeCareerCounters::Xp);
			Add(RixeCareerCounters::Xp, Xp, 0, TEXT("xp"), CountedHere, TEXT("Expérience totale."));
			Add(TEXT("level"), Xp.IsSet() ? TOptional<double>(static_cast<double>(RixeCareerCounters::Level(static_cast<int64>(Xp.GetValue())))) : TOptional<double>(),
				0, TEXT("level"), Calculated, TEXT("Niveau : 1 au départ, un de plus tous les 1000 XP."));
		}
	}
}

FRixeMatchFilter Filter(EModes Modes, int32 Days)
{
	FRixeMatchFilter Out;
	Out.Days = Days;
	Out.Mode = Modes == EModes::TeamDeathmatch ? FRixeMatchFilter::EMode::Team : Modes == EModes::GunGame ? FRixeMatchFilter::EMode::GunGame : FRixeMatchFilter::EMode::All;
	return Out;
}

FSnapshot Take(const URixeLocalProfileSubsystem& Profile, EModes Modes, int32 Days)
{
	FSnapshot Snapshot;
	for (const FString& Name : Profile.GetCounterNames())
	{
		Snapshot.Counters.Add(Name, Profile.GetCounter(Name));
	}
	GConfig->GetString(TEXT("/Script/EngineSettings.GeneralProjectSettings"), TEXT("ProjectVersion"), Snapshot.GameVersion, GGameIni);
	Snapshot.ExportedAtUtc = FDateTime::UtcNow();
	Snapshot.Modes = Modes;
	Snapshot.Days = Days;
	Snapshot.Matches = FRixeMatchHistory::Select(Profile.GetMatches(), Filter(Modes, Days), Snapshot.ExportedAtUtc);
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
	Info(TEXT("history_period_days"), LexToString(Snapshot.Days), TEXT("Période des parties de l'historique, en jours ; 0 = toutes."));
	Info(TEXT("history_matches"), LexToString(Snapshot.Matches.Num()), TEXT("Parties de l'historique dans cet export."));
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

namespace
{
	const TCHAR* SideText(int32 Side) { return Side == 0 ? TEXT("red") : Side == 1 ? TEXT("blue") : TEXT(""); }
	const TCHAR* ResultText(TCHAR Result) { return Result == TEXT('w') ? TEXT("win") : Result == TEXT('l') ? TEXT("loss") : TEXT("draw"); }

	template <typename JsonType>
	void WriteTotals(JsonType& Json, const TArray<FRixeMatchTotals>& Totals)
	{
		for (const FRixeMatchTotals& Total : Totals)
		{
			Json.WriteObjectStart();
			Json.WriteValue(TEXT("map"), Total.Map);
			Json.WriteValue(TEXT("mode"), FString(Total.bGunGame ? Gun : Team));
			if (Total.Side < 0)
			{
				Json.WriteNull(TEXT("side"));	// both sides, or no side in this mode
			}
			else
			{
				Json.WriteValue(TEXT("side"), FString(SideText(Total.Side)));
			}
			Json.WriteValue(TEXT("matches"), Total.Matches);
			Json.WriteValue(TEXT("wins"), Total.Wins);
			Json.WriteValue(TEXT("losses"), Total.Losses);
			Json.WriteValue(TEXT("draws"), Total.Draws);
			Json.WriteValue(TEXT("kills"), Total.Kills);
			Json.WriteValue(TEXT("deaths"), Total.Deaths);
			if (Total.bGunGame)
			{
				Json.WriteNull(TEXT("assists"));
				Json.WriteNull(TEXT("contribution"));
			}
			else
			{
				Json.WriteValue(TEXT("assists"), Total.Assists);
				Json.WriteValue(TEXT("contribution"), Total.Contribution);
			}
			Json.WriteValue(TEXT("game_versions"), Total.Versions);
			Json.WriteObjectEnd();
		}
	}
}

FString MatchesToCsv(const FSnapshot& Snapshot)
{
	FString Out = TEXT("\uFEFFended_at_utc,game_version,mode,map,side,result,kills,deaths,assists,contribution,seconds,humans,bots,hosted_here\r\n");
	for (const FRixeMatchRecord& Match : Snapshot.Matches)
	{
		Out += FString::Join(TArray<FString>{ Match.EndedUtc.ToIso8601(), CsvField(Match.GameVersion), Match.bGunGame ? Gun : Team, CsvField(Match.Map), SideText(Match.Side),
			ResultText(Match.Result), LexToString(Match.Kills), LexToString(Match.Deaths), Match.bGunGame ? FString() : LexToString(Match.Assists),
			Match.Contribution < 0 ? FString() : LexToString(Match.Contribution), LexToString(Match.Seconds), LexToString(Match.Humans), LexToString(Match.Bots),
			Match.bHosted ? TEXT("yes") : TEXT("no") }, TEXT(",")) + TEXT("\r\n");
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
	Json->WriteValue(TEXT("history_period_days"), Snapshot.Days);
	Json->WriteArrayStart(TEXT("map_totals"));
	WriteTotals(*Json, FRixeMatchHistory::Totals(Snapshot.Matches, false));
	Json->WriteArrayEnd();
	Json->WriteArrayStart(TEXT("map_side_totals"));
	WriteTotals(*Json, FRixeMatchHistory::Totals(Snapshot.Matches, true));
	Json->WriteArrayEnd();
	Json->WriteArrayStart(TEXT("matches"));
	for (const FRixeMatchRecord& Match : Snapshot.Matches)
	{
		Json->WriteObjectStart();
		Json->WriteValue(TEXT("ended_at_utc"), Match.EndedUtc.ToIso8601());
		Json->WriteValue(TEXT("game_version"), Match.GameVersion);
		Json->WriteValue(TEXT("mode"), FString(Match.bGunGame ? Gun : Team));
		Json->WriteValue(TEXT("map"), Match.Map);
		if (Match.Side < 0)
		{
			Json->WriteNull(TEXT("side"));
		}
		else
		{
			Json->WriteValue(TEXT("side"), FString(SideText(Match.Side)));
		}
		Json->WriteValue(TEXT("result"), FString(ResultText(Match.Result)));
		Json->WriteValue(TEXT("kills"), Match.Kills);
		Json->WriteValue(TEXT("deaths"), Match.Deaths);
		if (Match.bGunGame)
		{
			Json->WriteNull(TEXT("assists"));
		}
		else
		{
			Json->WriteValue(TEXT("assists"), Match.Assists);
		}
		if (Match.Contribution < 0)
		{
			Json->WriteNull(TEXT("contribution"));
		}
		else
		{
			Json->WriteValue(TEXT("contribution"), Match.Contribution);
		}
		Json->WriteValue(TEXT("seconds"), Match.Seconds);
		Json->WriteValue(TEXT("humans"), Match.Humans);
		Json->WriteValue(TEXT("bots"), Match.Bots);
		Json->WriteValue(TEXT("hosted_here"), Match.bHosted);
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
	for (int32 N = 2; IFileManager::Get().FileExists(*Path(TEXT(".csv"))) || IFileManager::Get().FileExists(*Path(TEXT(".json")))
		|| IFileManager::Get().FileExists(*Path(TEXT("-parties.csv"))); ++N)
	{
		Name = FString::Printf(TEXT("%s-%d"), *Base, N);
	}
	const bool bMatches = Snapshot.Matches.Num() > 0;
	if (!RixeSaveFile::WriteText(Path(TEXT(".csv")), ToCsv(Snapshot)) || (bMatches && !RixeSaveFile::WriteText(Path(TEXT("-parties.csv")), MatchesToCsv(Snapshot)))
		|| !RixeSaveFile::WriteText(Path(TEXT(".json")), ToJson(Snapshot)))
	{
		// The name was free, so these are our own files: no half export is left behind.
		IFileManager::Get().Delete(*Path(TEXT(".csv")), false, true, true);
		IFileManager::Get().Delete(*Path(TEXT("-parties.csv")), false, true, true);
		OutNote = NSLOCTEXT("RixeStatsExport", "LabelCannotExportFolderMissingFullOrR728", "Export impossible : le dossier est absent, plein ou protégé en écriture.").ToString();
		return false;
	}
	OutNote = FString::Format(*NSLOCTEXT("RixeStatsExport", "LabelStatsExportedTo0CsvAnd1JsonFiles729", "Statistiques exportées : {0}.csv et {1}.json. Ces fichiers ne sont pas chiffrés.").ToString(), {Name, Name});
	if (bMatches)
	{
		OutNote += FString::Format(*NSLOCTEXT("RixeStatsExport", "LabelMatchHistory0PartiesCsv1730", " Parties de l'historique : {0}-parties.csv ({1}).").ToString(), {Name, FString::FromInt(Snapshot.Matches.Num())});
	}
	return true;
}

FString ModesLabel(EModes Modes)
{
	return Modes == EModes::TeamDeathmatch ? NSLOCTEXT("RixeStatsExport", "LabelTeamDeathmatch731", "Match à mort par équipe").ToString() : Modes == EModes::GunGame ? NSLOCTEXT("RixeStatsExport", "LabelGunGame732", "Jeu d'armes").ToString() : NSLOCTEXT("RixeStatsExport", "LabelAllModes733", "Tous les modes").ToString();
}

FString DaysLabel(int32 Days)
{
	return Days <= 0 ? NSLOCTEXT("RixeStatsExport", "LabelAllDates734", "Toutes les dates").ToString() : FString::Format(*NSLOCTEXT("RixeStatsExport", "LabelLast0Days735", "{0} derniers jours").ToString(), {FString::FromInt(Days)});
}

int32 NextDays(int32 Days)
{
	return Days <= 0 ? 30 : Days == 30 ? 7 : 0;
}
}
