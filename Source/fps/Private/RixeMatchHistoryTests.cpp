// Automation tests of the match history (spec 36.4, 46.3, 65), of the assist counters and of the audio output check (spec 67.2).
// Everything is written under <ProjectSaved>/RixeMatchTest.
// Run: UnrealEditor-Cmd fps.uproject -ExecCmds="Automation RunTests RIXE.Matches; Quit" -nullrhi -unattended
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "RixeAudioOutput.h"
#include "RixeCareerStats.h"
#include "RixeLocalProfileSubsystem.h"
#include "RixeMatchHistory.h"
#include "RixeMatchHistoryPanel.h"
#include "RixeSaveFile.h"
#include "RixeSavePanel.h"
#include "RixeStatsExport.h"
#include "Engine/GameInstance.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/Package.h"

namespace RixeMatchTest
{
	FString Root(const TCHAR* Name)
	{
		const FString Dir = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("RixeMatchTest"), Name));
		IFileManager::Get().DeleteDirectory(*Dir, false, true);
		IFileManager::Get().MakeDirectory(*Dir, true);
		return Dir;
	}

	FString Read(const FString& Path)
	{
		FString Text;
		FFileHelper::LoadFileToString(Text, *Path);
		return Text;
	}

	int32 Count(const FString& Dir, const TCHAR* Pattern)
	{
		TArray<FString> Found;
		IFileManager::Get().FindFiles(Found, *FPaths::Combine(Dir, Pattern), true, false);
		return Found.Num();
	}

	URixeLocalProfileSubsystem* Profile(const FString& SavedRoot)
	{
		URixeLocalProfileSubsystem* P = NewObject<URixeLocalProfileSubsystem>(NewObject<UGameInstance>(GetTransientPackage()));
		P->SetSavedRootForTests(SavedRoot);
		P->ReloadFromDisk();
		return P;
	}

	FRixeMatchRecord Match(const TCHAR* Map, TCHAR Result, int32 Side, int32 Kills, bool bGunGame = false)
	{
		FRixeMatchRecord M;
		M.EndedUtc = FDateTime(2026, 12, 20, 18, 30, 5);
		M.GameVersion = TEXT("1.0");
		M.Map = Map;
		M.bGunGame = bGunGame;
		M.Side = Side;
		M.Result = Result;
		M.Kills = Kills;
		M.Deaths = 3;
		M.Assists = bGunGame ? 0 : 2;
		M.Contribution = bGunGame ? -1 : 100 * Kills + 120;
		M.Seconds = 600;
		M.Humans = 1;
		M.Bots = 9;
		M.bHosted = true;
		return M;
	}

	const TCHAR* const Arena = TEXT("Lvl_ArenaShooter");
	const TCHAR* const Depot = TEXT("Lvl_RixeDepot");
	const TCHAR* const Pass = TEXT("motdepasse1");
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeMatchFileTest, "RIXE.Matches.File",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeMatchFileTest::RunTest(const FString& Parameters)
{
	using namespace RixeMatchTest;
	const FString Dir = Root(TEXT("File"));
	const FString File = FRixeMatchHistory::FilePath(Dir);

	// Round trip of both modes.
	const FRixeMatchRecord Team = Match(Arena, TEXT('w'), 1, 12);
	const FRixeMatchRecord Gun = Match(Depot, TEXT('l'), -1, 4, true);
	for (const FRixeMatchRecord& M : { Team, Gun })
	{
		FRixeMatchRecord Back;
		TestTrue(TEXT("a line is read back"), FRixeMatchRecord::FromLine(M.ToLine(), Back));
		TestEqual(TEXT("same line"), Back.ToLine(), M.ToLine());
		TestEqual(TEXT("same date"), Back.EndedUtc, M.EndedUtc);
	}
	for (const TCHAR* Bad : { TEXT(""), TEXT("m"), TEXT("m\t20261340000000\t1.0\tt\tA\t0\tw\t1\t1\t1\t1\t1\t1\t1\th"),
		TEXT("m\t20261220183005\t1.0\tt\tA\t0\tw\t-1\t1\t1\t1\t1\t1\t1\th"), TEXT("m\t20261220183005\t1.0\tt\tA b\t0\tw\t1\t1\t1\t1\t1\t1\t1\th"),
		TEXT("m\t20261220183005\t1.0\tt\tA\t0\tx\t1\t1\t1\t1\t1\t1\t1\th"), TEXT("m\t20261220183005\t1.0\tt\tA\t0\tw\t1\t1\t1\t1\t1\t1\t1\th\tmore") })
	{
		FRixeMatchRecord Back;
		TestFalse(*FString::Printf(TEXT("refused: %s"), Bad), FRixeMatchRecord::FromLine(Bad, Back));
	}

	// A hostile map name or absurd numbers cannot break the file.
	FRixeMatchRecord Wild = Match(TEXT("Carte\tpi\u00E9g\u00E9e\nSHA256 0"), TEXT('d'), 7, 2000000);
	Wild.Deaths = -4;
	Wild.Humans = 0;
	FRixeMatchHistory History;
	History.Load(Dir, true);
	TestTrue(TEXT("no file: on and empty"), History.bEnabled && !History.bReadOnly && History.Rows.IsEmpty() && !IFileManager::Get().FileExists(*File));
	History.Add(Wild);
	FRixeMatchHistory Again;
	int32 Version = 0;
	TestTrue(TEXT("still readable"), FRixeMatchHistory::Parse(History.Serialize(), Again, Version) && Version == 1 && Again.Rows.Num() == 1);
	TestTrue(TEXT("cleaned"), Again.Rows[0].Side == -1 && Again.Rows[0].Deaths == 0 && Again.Rows[0].Kills == 9999 && Again.Rows[0].Humans == 1);

	// The oldest match leaves first, and the largest possible file fits in a section of the encrypted backup.
	Wild.Map = FString::ChrN(60, TEXT('M'));
	Wild.GameVersion = FString::ChrN(40, TEXT('9'));
	Wild.Side = 1;
	Wild.Deaths = Wild.Assists = Wild.Contribution = Wild.Seconds = Wild.Humans = Wild.Bots = MAX_int32;
	for (int32 i = 0; i < FRixeMatchHistory::MaxRows + 5; ++i)
	{
		Wild.Kills = i;
		History.Add(Wild);
	}
	TestEqual(TEXT("bounded"), History.Rows.Num(), FRixeMatchHistory::MaxRows);
	TestEqual(TEXT("the oldest left"), History.Rows[0].Kills, 5);
	TestTrue(*FString::Printf(TEXT("largest file below 64 KB: %d"), History.Serialize().Len()), History.Serialize().Len() < FRixeMatchHistory::MaxFileBytes);

	// Written, read again, the switch included.
	History.Rows = { Team };
	TestTrue(TEXT("first save"), History.Save(Dir));
	History.Add(Gun);
	History.bEnabled = false;
	TestTrue(TEXT("second save"), History.Save(Dir) && !History.ChangedOnDisk(Dir));
	FRixeMatchHistory Loaded;
	Loaded.Load(Dir, true);
	TestTrue(TEXT("read again"), Loaded.Rows.Num() == 2 && !Loaded.bEnabled && Loaded.Rows[1].bGunGame);

	// Another copy of the game wrote meanwhile: its file is kept.
	Loaded.Add(Team);
	TestTrue(TEXT("other copy saves"), Loaded.Save(Dir));
	TestTrue(TEXT("seen as changed"), History.ChangedOnDisk(Dir));
	TestTrue(TEXT("saved over it"), History.Save(Dir));
	TestEqual(TEXT("the other version is kept beside"), Count(Dir, TEXT("Matches*conflict*")), 1);

	// A damaged file gives the previous version back.
	FFileHelper::SaveStringToFile(Read(File).Replace(TEXT("\t12\t"), TEXT("\t99\t")), *File);
	AddExpectedMessage(TEXT("match history is damaged"), ELogVerbosity::Warning);
	FRixeMatchHistory Recovered;
	Recovered.Load(Dir, true);
	TestTrue(TEXT("backup used"), Recovered.Rows.Num() == 3 && Recovered.Rows[0].Kills == 12);
	TestEqual(TEXT("damaged file set aside"), Count(Dir, TEXT("Matches*corrupt*")), 1);

	// A file of a newer game is neither read nor changed.
	const FString Newer = TEXT("RIXE-MATCHES 2\nautre\nSHA256 00\n");
	FFileHelper::SaveStringToFile(Newer, *File);
	FRixeMatchHistory Old;
	Old.Load(Dir, true);
	Old.Add(Team);
	TestTrue(TEXT("read only"), Old.bReadOnly && !Old.Save(Dir) && !Old.EraseRows(Dir));
	TestEqual(TEXT("newer file untouched"), Read(File), Newer);

	// A file above the limit is never read whole. It counts as damaged: kept under another name, the backup is used.
	IFileManager::Get().DeleteDirectory(*Dir, false, true);
	History = FRixeMatchHistory();
	History.Rows = { Team };
	const FString Backup = FPaths::Combine(Dir, TEXT("Matches.bak"));
	const FString Huge = FString::ChrN(FRixeMatchHistory::MaxFileBytes + 1, TEXT('x'));
	TestTrue(TEXT("oversized file and valid backup written"), RixeSaveFile::WriteText(File, Huge) && RixeSaveFile::WriteText(Backup, History.Serialize()));
	FRixeMatchHistory Large;
	TestTrue(TEXT("oversized file counts as changed"), Large.ChangedOnDisk(Dir));
	AddExpectedMessage(TEXT("match history is damaged"), ELogVerbosity::Warning);
	Large.Load(Dir, true);
	TestTrue(TEXT("oversized file: backup used"), !Large.bReadOnly && Large.Rows.Num() == 1 && Large.Rows[0].Kills == 12);
	TestEqual(TEXT("oversized file kept aside"), Count(Dir, TEXT("Matches*corrupt*")), 1);
	TestTrue(TEXT("oversized file written again"), RixeSaveFile::WriteText(File, Huge));
	TestTrue(TEXT("saved over an oversized file"), Large.Save(Dir) && !Large.ChangedOnDisk(Dir));
	TestEqual(TEXT("the second one is kept too"), Count(Dir, TEXT("Matches*corrupt*")), 2);

	// The same file from a newer game is left alone.
	const FString LargeNewer = TEXT("RIXE-MATCHES 2\n") + Huge;
	TestTrue(TEXT("oversized newer file written"), RixeSaveFile::WriteText(File, LargeNewer));
	Large.Load(Dir, true);
	TestTrue(TEXT("oversized newer file: read only"), Large.bReadOnly && !Large.Save(Dir));
	TestTrue(TEXT("oversized newer file untouched"), Read(File) == LargeNewer);

	IFileManager::Get().DeleteDirectory(*Dir, false, true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeMatchTotalsTest, "RIXE.Matches.TotalsAndFilters",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeMatchTotalsTest::RunTest(const FString& Parameters)
{
	using namespace RixeMatchTest;
	const FDateTime Now(2026, 12, 25, 12, 0, 0);
	TArray<FRixeMatchRecord> All = { Match(Arena, TEXT('w'), 0, 10), Match(Arena, TEXT('l'), 1, 5), Match(Arena, TEXT('d'), 1, 6), Match(Arena, TEXT('w'), -1, 8, true), Match(Depot, TEXT('w'), 0, 3) };
	All[0].EndedUtc = FDateTime(2026, 10, 1);
	All[4].Bots = 0;
	All[1].GameVersion = TEXT("1.1");

	const TArray<FRixeMatchTotals> Maps = FRixeMatchHistory::Totals(All, false);
	TestEqual(TEXT("one line per map and mode"), Maps.Num(), 3);
	TestTrue(TEXT("arena, teams"), Maps[0].Map == Arena && !Maps[0].bGunGame && Maps[0].Matches == 3 && Maps[0].Wins == 1 && Maps[0].Losses == 1 && Maps[0].Draws == 1
		&& Maps[0].Kills == 21 && Maps[0].Deaths == 9 && Maps[0].Assists == 6 && Maps[0].Contribution == 2460 && Maps[0].Versions == 2);
	TestTrue(TEXT("Gun Game apart, without contribution"), Maps[1].bGunGame && Maps[1].Matches == 1 && Maps[1].Contribution == 0);
	const TArray<FRixeMatchTotals> Sides = FRixeMatchHistory::Totals(All, true);
	TestEqual(TEXT("sides of team matches only"), Sides.Num(), 3);
	TestFalse(TEXT("no Gun Game side"), Sides.ContainsByPredicate([](const FRixeMatchTotals& T) { return T.bGunGame || T.Side < 0; }));

	FRixeMatchFilter Filter;
	const auto Num = [&All, &Now](const FRixeMatchFilter& F) { return FRixeMatchHistory::Select(All, F, Now).Num(); };
	TestEqual(TEXT("everything"), Num(Filter), 5);
	Filter.Days = 30;
	TestEqual(TEXT("30 days"), Num(Filter), 4);
	Filter.Mode = FRixeMatchFilter::EMode::Team;
	TestEqual(TEXT("30 days, teams"), Num(Filter), 3);
	Filter.Bots = FRixeMatchFilter::EBots::Without;
	TestEqual(TEXT("30 days, teams, no bot"), Num(Filter), 1);
	Filter.Mode = FRixeMatchFilter::EMode::GunGame;
	TestEqual(TEXT("no Gun Game without bots"), Num(Filter), 0);

	// Few matches: numbers, no rate. Ten or more: a rate.
	FString Text = SRixeMatchHistoryPanel::DescribeTotals(All);
	TestTrue(TEXT("no rate on a few matches"), !Text.Contains(TEXT("% de victoires")) && Text.Contains(TEXT("Moins de 10 parties")));
	TestTrue(TEXT("several versions are told"), Text.Contains(TEXT("plusieurs versions")));
	TArray<FRixeMatchRecord> Ten;
	for (int32 i = 0; i < 10; ++i)
	{
		Ten.Add(Match(Depot, i < 4 ? TEXT('w') : TEXT('l'), 0, i));
	}
	Text = SRixeMatchHistoryPanel::DescribeTotals(Ten);
	TestTrue(TEXT("rate from ten matches"), Text.Contains(TEXT("40 % de victoires")) && Text.Contains(TEXT("D\u00E9p\u00F4t")) && !Text.Contains(TEXT("plusieurs versions")));
	Text = SRixeMatchHistoryPanel::DescribeMatches(Ten);
	TestTrue(TEXT("newest match first"), Text.Find(TEXT("9 \u00E9liminations")) != INDEX_NONE && Text.Find(TEXT("9 \u00E9liminations")) < Text.Find(TEXT("2 \u00E9liminations")));
	TestTrue(TEXT("bots shown"), Text.Contains(TEXT("9 bots")));
	TestEqual(TEXT("French date"), SRixeMatchHistoryPanel::DateLabel(FDateTime(2026, 12, 5, 14, 7, 0), FText::GetInvariantTimeZone()), FString(TEXT("05/12/2026 14:07")));
	TestEqual(TEXT("French date, small numbers"), SRixeMatchHistoryPanel::DateLabel(FDateTime(2027, 1, 2, 3, 4, 0), FText::GetInvariantTimeZone()), FString(TEXT("02/01/2027 03:04")));
	TestEqual(TEXT("French date, local time"), SRixeMatchHistoryPanel::DateLabel(FDateTime(2026, 7, 31, 22, 5, 0), TEXT("Europe/Paris")), FString(TEXT("01/08/2026 00:05")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeMatchProfileTest, "RIXE.Matches.Profile",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeMatchProfileTest::RunTest(const FString& Parameters)
{
	using namespace RixeMatchTest;
	const FString Saved = Root(TEXT("Profile"));
	const FString Dir = FPaths::Combine(Saved, TEXT("RixeLocal"));
	FString Note;
	URixeLocalProfileSubsystem* P = Profile(Saved);
	P->AddToCounter(TEXT("kills"), 1);
	const FString BackupWithoutHistory = P->ExportEncryptedCode(Pass);

	P->AddMatchInBackground(Match(Arena, TEXT('w'), 0, 12));
	P->AddMatchInBackground(Match(Depot, TEXT('l'), -1, 4, true));
	TestEqual(TEXT("two matches"), P->GetMatches().Num(), 2);
	P = Profile(Saved);
	TestTrue(TEXT("kept after a restart"), P->GetMatches().Num() == 2 && P->GetMatches()[0].Kills == 12 && P->IsMatchHistoryOn());

	// Page: filters, switch, two presses to erase.
	{
		const TSharedRef<SRixeMatchHistoryPanel> Page = SNew(SRixeMatchHistoryPanel).Profile(P);
		Page->Refresh();
		TestTrue(TEXT("both matches shown"), Page->GetMatchesText().Contains(TEXT("12 \u00E9liminations")) && Page->GetMatchesText().Contains(TEXT("jeu d'armes")));
		Page->NextModes();
		TestFalse(TEXT("team matches only"), Page->GetMatchesText().Contains(TEXT("jeu d'armes")));
		Page->NextBots();
		TestTrue(TEXT("nothing without bots"), Page->GetTotalsText().Contains(TEXT("Aucune partie avec ces filtres")));
		TestTrue(TEXT("switched off"), Page->SwitchHistory() && !P->IsMatchHistoryOn());
	}
	P->AddMatchInBackground(Match(Arena, TEXT('w'), 0, 30));
	TestEqual(TEXT("off: nothing is added"), P->GetMatches().Num(), 2);
	TestFalse(TEXT("off after a restart"), Profile(Saved)->IsMatchHistoryOn());
	TestTrue(TEXT("on again"), P->SetMatchHistoryOn(true, Note));

	// The plain code never carries it, the encrypted one does.
	TestFalse(TEXT("not in the plain code"), P->ExportCode().Contains(TEXT("parties")) || P->ExportCode().Contains(Arena));
	const FString Backup = P->ExportEncryptedCode(Pass);
	const FString Target = Root(TEXT("Target"));
	URixeLocalProfileSubsystem* Other = Profile(Target);
	TestTrue(TEXT("restored"), Other->ImportEncryptedCode(Backup, Pass, Note) && Other->GetMatches().Num() == 2);
	TestEqual(TEXT("on disk too"), Profile(Target)->GetMatches().Num(), 2);
	TestTrue(TEXT("an older backup is accepted"), Other->ImportEncryptedCode(BackupWithoutHistory, Pass, Note));
	TestEqual(TEXT("and leaves the history alone"), Other->GetMatches().Num(), 2);

	// Erase: two presses, every copy, totals kept.
	{
		const TSharedRef<SRixeMatchHistoryPanel> Page = SNew(SRixeMatchHistoryPanel).Profile(P);
		Page->Refresh();
		TestFalse(TEXT("first press only asks"), Page->Erase());
		TestEqual(TEXT("still there"), P->GetMatches().Num(), 2);
		TestTrue(TEXT("second press erases"), Page->Erase());
		TestTrue(TEXT("page empty"), Page->GetTotalsText().Contains(TEXT("Aucune partie enregistr")));
	}
	TestEqual(TEXT("no file left"), Count(Dir, TEXT("Matches*")), 0);
	TestEqual(TEXT("career untouched"), P->GetCounter(TEXT("kills")), (int64)1);

	// Full erase.
	P->AddMatchInBackground(Match(Arena, TEXT('w'), 0, 12));
	P->AddMatchInBackground(Match(Arena, TEXT('w'), 0, 13));
	TestEqual(TEXT("written again"), P->GetMatches().Num(), 2);
	TestTrue(TEXT("complete reset"), P->ResetAllGameData().Contains(TEXT("Toutes vos donn")));
	TestTrue(TEXT("history gone"), P->GetMatches().IsEmpty() && Count(Dir, TEXT("Matches*")) == 0);

	IFileManager::Get().DeleteDirectory(*Saved, false, true);
	IFileManager::Get().DeleteDirectory(*Target, false, true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeMatchExportTest, "RIXE.Matches.Export",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeMatchExportTest::RunTest(const FString& Parameters)
{
	using namespace RixeMatchTest;
	using namespace RixeStatsExport;
	FSnapshot Snapshot;
	Snapshot.GameVersion = TEXT("1.0");
	Snapshot.ExportedAtUtc = FDateTime(2026, 12, 25, 7, 5, 9);
	Snapshot.Counters = { { TEXT("kills"), 12 }, { TEXT("assists"), 2 }, { TEXT("contribution"), 1320 } };
	Snapshot.Matches = { Match(Arena, TEXT('w'), 0, 12), Match(Depot, TEXT('l'), -1, 4, true) };

	const FString Csv = MatchesToCsv(Snapshot);
	TestTrue(TEXT("team match"), Csv.Contains(TEXT(",1.0,team_deathmatch,Lvl_ArenaShooter,red,win,12,3,2,1320,600,1,9,yes\r\n")));
	TestTrue(TEXT("Gun Game: no assist and no contribution, not zero"), Csv.Contains(TEXT(",gun_game,Lvl_RixeDepot,")) && Csv.Contains(TEXT(",loss,4,3,,,600,1,9,yes\r\n")));
	TestTrue(TEXT("career rows"), ToCsv(Snapshot).Contains(TEXT("team_deathmatch,assists,2,")) && ToCsv(Snapshot).Contains(TEXT("team_deathmatch,contribution,1320,")));
	TestFalse(TEXT("none in Gun Game"), ToCsv(Snapshot).Contains(TEXT("gun_game,assists")) || ToCsv(Snapshot).Contains(TEXT("gun_game,contribution")));

	TSharedPtr<FJsonObject> Json;
	if (TestTrue(TEXT("JSON is valid"), FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(ToJson(Snapshot)), Json) && Json.IsValid()))
	{
		TestEqual(TEXT("matches"), Json->GetArrayField(TEXT("matches")).Num(), 2);
		TestEqual(TEXT("maps"), Json->GetArrayField(TEXT("map_totals")).Num(), 2);
		TestEqual(TEXT("sides"), Json->GetArrayField(TEXT("map_side_totals")).Num(), 1);
	}

	const FString Folder = Root(TEXT("Export"));
	FString Note;
	TestTrue(TEXT("written twice"), Write(Folder, Snapshot, Note) && Write(Folder, Snapshot, Note));
	TestEqual(TEXT("three files each time"), Count(Folder, TEXT("*")), 6);
	TestTrue(TEXT("the note names the third"), Note.Contains(TEXT("-parties.csv (2)")));

	// Choice of period and mode on a real profile, and a full history written fast enough for a click.
	const FString Saved = Root(TEXT("ExportProfile"));
	URixeLocalProfileSubsystem* P = Profile(Saved);
	FRixeMatchRecord Old = Match(Arena, TEXT('w'), 0, 1);
	Old.EndedUtc = FDateTime::UtcNow() - FTimespan::FromDays(20);
	P->AddMatchInBackground(Old);
	FRixeMatchRecord Recent = Match(Depot, TEXT('w'), -1, 2, true);
	Recent.EndedUtc = FDateTime::UtcNow();
	P->AddMatchInBackground(Recent);
	TestEqual(TEXT("everything"), Take(*P, EModes::All).Matches.Num(), 2);
	TestEqual(TEXT("30 days"), Take(*P, EModes::All, 30).Matches.Num(), 2);
	TestEqual(TEXT("7 days"), Take(*P, EModes::All, 7).Matches.Num(), 1);
	TestEqual(TEXT("7 days, teams"), Take(*P, EModes::TeamDeathmatch, 7).Matches.Num(), 0);
	TestTrue(TEXT("periods turn round"), NextDays(0) == 30 && NextDays(30) == 7 && NextDays(7) == 0);

	Snapshot.Matches.Init(Match(Arena, TEXT('w'), 0, 12), FRixeMatchHistory::MaxRows);
	const double Start = FPlatformTime::Seconds();
	TestTrue(TEXT("full history written"), Write(Folder, Snapshot, Note));
	const double Took = FPlatformTime::Seconds() - Start;
	AddInfo(FString::Printf(TEXT("export of %d matches: %.0f ms"), FRixeMatchHistory::MaxRows, 1000.0 * Took));
	TestTrue(TEXT("in less than 2 s"), Took < 2.0);

	IFileManager::Get().DeleteDirectory(*Folder, false, true);
	IFileManager::Get().DeleteDirectory(*Saved, false, true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeMatchAssistsTest, "RIXE.Matches.Assists",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeMatchAssistsTest::RunTest(const FString& Parameters)
{
	FRixeCareerStatsTracker T;
	TArray<FString> Out;
	T.ObserveAssists(0, 5, Out);
	T.ObserveAssists(21, 3, Out);
	TestEqual(TEXT("the first value seen is never credited"), Out.Num(), 0);
	T.ObserveAssists(21, 5, Out);
	T.ObserveAssists(21, 5, Out);
	TestEqual(TEXT("two assists"), Out, TArray<FString>({ FString(RixeCareerCounters::Assists), FString(RixeCareerCounters::Assists) }));
	Out.Reset();
	T.ObserveAssists(21, 0, Out);	// scores back to zero at a restart
	TestEqual(TEXT("a reset is not an assist"), Out.Num(), 0);
	T.ObserveAssists(21, 1, Out);
	TestEqual(TEXT("next match"), Out.Num(), 1);
	Out.Reset();
	T.ObserveAssists(22, 4, Out);	// another player state after a map change
	TestEqual(TEXT("new player state: baseline"), Out.Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeAudioOutputTest, "RIXE.Audio.OutputCheck",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeAudioOutputTest::RunTest(const FString& Parameters)
{
	const auto Peak = [](ERixeOutputSide Side, int32 Channel)
	{
		const TArray<int16> Samples = URixeAudioOutput::TestSamples(Side);
		int32 Max = 0;
		for (int32 i = Channel; i < Samples.Num(); i += 2)
		{
			Max = FMath::Max(Max, FMath::Abs(static_cast<int32>(Samples[i])));
		}
		return Max;
	};
	TestTrue(TEXT("left only"), Peak(ERixeOutputSide::Left, 0) > 4000 && Peak(ERixeOutputSide::Left, 1) == 0);
	TestTrue(TEXT("right only"), Peak(ERixeOutputSide::Right, 0) == 0 && Peak(ERixeOutputSide::Right, 1) > 4000);
	TestTrue(TEXT("both"), Peak(ERixeOutputSide::Both, 0) > 4000 && Peak(ERixeOutputSide::Both, 1) > 4000);
	TestTrue(TEXT("never loud"), Peak(ERixeOutputSide::Both, 0) <= 8000);
	TestTrue(TEXT("the three signals have different lengths"), URixeAudioOutput::TestSamples(ERixeOutputSide::Left).Num() < URixeAudioOutput::TestSamples(ERixeOutputSide::Right).Num()
		&& URixeAudioOutput::TestSamples(ERixeOutputSide::Right).Num() < URixeAudioOutput::TestSamples(ERixeOutputSide::Both).Num());

	TArray<FAudioOutputDeviceInfo> Devices;
	Devices.AddDefaulted(2);
	Devices[0].DeviceId = TEXT("a");
	Devices[1].DeviceId = TEXT("b");
	TestEqual(TEXT("default, then the first"), URixeAudioOutput::NextId(Devices, FString()), FString(TEXT("a")));
	TestEqual(TEXT("then the second"), URixeAudioOutput::NextId(Devices, TEXT("a")), FString(TEXT("b")));
	TestTrue(TEXT("then the default"), URixeAudioOutput::NextId(Devices, TEXT("b")).IsEmpty());
	TestTrue(TEXT("unplugged: the default"), URixeAudioOutput::NextId(Devices, TEXT("c")).IsEmpty());
	TestTrue(TEXT("no device"), URixeAudioOutput::NextId({}, FString()).IsEmpty());

	TestTrue(TEXT("muted in Windows"), URixeAudioOutput::Describe(ERixeOutputSide::Left, 2, 0.5f, true).Contains(TEXT("coup\u00E9e")));
	TestTrue(TEXT("volume at zero"), URixeAudioOutput::Describe(ERixeOutputSide::Left, 2, 0.f, false).Contains(TEXT("z\u00E9ro")));
	TestTrue(TEXT("one channel"), URixeAudioOutput::Describe(ERixeOutputSide::Left, 1, 0.5f, false).Contains(TEXT("un canal")));
	const FString Unknown = URixeAudioOutput::Describe(ERixeOutputSide::Right, 2, -1.f, false);
	TestTrue(TEXT("unknown level: nothing invented"), Unknown.Contains(TEXT("droite")) && !Unknown.Contains(TEXT("Volume Windows")));
	return true;
}

#endif
