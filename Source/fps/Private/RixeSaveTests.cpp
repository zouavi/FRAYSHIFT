// Automation tests of the local save rules (spec 12 phase 5 item 2): atomic writes, interrupted writes, corruption,
// format migration and save conflicts. Everything is written under <ProjectSaved>/RixeSaveTest.
// Run: UnrealEditor-Cmd fps.uproject -ExecCmds="Automation RunTests RIXE.Save; Quit" -nullrhi -unattended
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Internationalization/TextLocalizationManager.h"
#include "Internationalization/Internationalization.h"
#include "Misc/ScopeExit.h"
#include "RixeCareerSave.h"
#include "RixeLocalProfileSubsystem.h"
#include "RixeSaveFile.h"
#include "RixeFriendsPanel.h"
#include "RixeSavePanel.h"
#include "RixeStatsExport.h"
#include "RixeTeamColours.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformFileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/Package.h"

namespace RixeSaveTest
{
	FString Root(const TCHAR* Name)
	{
		const FString Dir = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("RixeSaveTest"), Name));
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

	const TCHAR* const AliceId = TEXT("0123456789abcdef0123456789abcdef");
	const TCHAR* const BobId = TEXT("fedcba9876543210fedcba9876543210");
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeSaveAtomicTest, "RIXE.Save.AtomicWrite",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeSaveAtomicTest::RunTest(const FString& Parameters)
{
	using namespace RixeSaveTest;
	const FString Dir = Root(TEXT("Atomic"));
	const FString File = FPaths::Combine(Dir, TEXT("Data.txt"));

	TestTrue(TEXT("first write"), RixeSaveFile::WriteText(File, TEXT("un é")));
	TestEqual(TEXT("content, accents included"), Read(File), FString(TEXT("un é")));
	TestTrue(TEXT("overwrite"), RixeSaveFile::WriteText(File, TEXT("deux")));
	TestEqual(TEXT("new content"), Read(File), FString(TEXT("deux")));
	TestEqual(TEXT("no temporary file left"), Count(Dir, TEXT("*.tmp")), 0);
	TestTrue(TEXT("empty content"), RixeSaveFile::WriteText(FPaths::Combine(Dir, TEXT("Empty.txt")), FString()));
	TestEqual(TEXT("empty file"), IFileManager::Get().FileSize(*FPaths::Combine(Dir, TEXT("Empty.txt"))), (int64)0);

	// Interruption between "temporary written" and "replace": the target is not deleted first.
	TestFalse(TEXT("replace from a missing file fails"), RixeSaveFile::ReplaceAtomic(File, File + TEXT(".absent")));
	TestEqual(TEXT("target untouched"), Read(File), FString(TEXT("deux")));

	// A write cut short leaves only a partial temporary file: the target stays whole and the next write succeeds.
	FFileHelper::SaveStringToFile(TEXT("tro"), *(File + TEXT(".tmp")));
	TestEqual(TEXT("target ignores the partial file"), Read(File), FString(TEXT("deux")));
	TestTrue(TEXT("next write over the leftover"), RixeSaveFile::WriteText(File, TEXT("trois")));
	TestEqual(TEXT("written"), Read(File), FString(TEXT("trois")));

#if PLATFORM_WINDOWS
	// The target cannot be replaced (held open by another program): the write fails and nothing is lost.
	{
		TUniquePtr<IFileHandle> Lock(FPlatformFileManager::Get().GetPlatformFile().OpenRead(*File));
		TestNotNull(TEXT("lock taken"), Lock.Get());
		TestFalse(TEXT("write refused"), RixeSaveFile::WriteText(File, TEXT("quatre")));
	}
	TestEqual(TEXT("previous content kept"), Read(File), FString(TEXT("trois")));
	TestEqual(TEXT("temporary file removed"), Count(Dir, TEXT("*.tmp")), 0);
#endif

	const FString First = RixeSaveFile::KeepCopy(File, TEXT("conflict"));
	const FString Second = RixeSaveFile::KeepCopy(File, TEXT("conflict"));
	TestTrue(TEXT("two copies, two names"), !First.IsEmpty() && !Second.IsEmpty() && First != Second);
	TestEqual(TEXT("copy content"), Read(Second), FString(TEXT("trois")));
	TestTrue(TEXT("nothing to keep"), RixeSaveFile::KeepCopy(File + TEXT(".absent"), TEXT("conflict")).IsEmpty());

	IFileManager::Get().DeleteDirectory(*Dir, false, true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeSaveSlotTest, "RIXE.Save.SlotSizeLimit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeSaveSlotTest::RunTest(const FString& Parameters)
{
	const TCHAR* const Slot = TEXT("RixeSaveTestSlot");
	const FString File = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("SaveGames"), FString(Slot) + TEXT(".sav"));
	IFileManager::Get().Delete(*File, false, true, true);
	TestNull(TEXT("missing slot"), RixeSaveFile::LoadSlot(Slot));

	TestTrue(TEXT("slot written"), UGameplayStatics::SaveGameToSlot(NewObject<URixeColourPrefs>(), Slot, 0));
	TestNotNull(TEXT("normal slot read"), Cast<URixeColourPrefs>(RixeSaveFile::LoadSlot(Slot)));

	// The same valid save with bytes added behind it: the engine reads it, only the limit refuses it.
	TArray<uint8> Bytes;
	TestTrue(TEXT("slot file found"), FFileHelper::LoadFileToArray(Bytes, *File));
	Bytes.SetNumZeroed(static_cast<int32>(RixeSaveFile::MaxSlotBytes));
	FFileHelper::SaveArrayToFile(Bytes, *File);
	TestNotNull(TEXT("slot at the limit read"), Cast<URixeColourPrefs>(RixeSaveFile::LoadSlot(Slot)));
	Bytes.Add(0);
	FFileHelper::SaveArrayToFile(Bytes, *File);
	TestNull(TEXT("slot over the limit refused"), RixeSaveFile::LoadSlot(Slot));
	TestTrue(TEXT("and left in place"), IFileManager::Get().FileExists(*File));

	IFileManager::Get().Delete(*File, false, true, true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeSaveMigrationTest, "RIXE.Save.FormatMigration",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeSaveMigrationTest::RunTest(const FString& Parameters)
{
	using namespace RixeSaveTest;
	const FString Saved = Root(TEXT("Migration"));
	const FString Dir = FPaths::Combine(Saved, TEXT("RixeLocal"));
	const FString Marker = FPaths::Combine(Dir, TEXT("Version.txt"));
	const FString ProfileFile = FPaths::Combine(Dir, TEXT("Profile.txt"));
	const FString FriendsFile = FPaths::Combine(Dir, TEXT("Friends.txt"));
	const FString CareerFile = FPaths::Combine(Dir, TEXT("Career.txt"));

	// Format 0: a folder written by an earlier build, without a marker (text files in either encoding).
	FFileHelper::SaveStringToFile(AliceId, *ProfileFile);
	FFileHelper::SaveStringToFile(FString::Printf(TEXT("%s\tZoé\n"), BobId), *FriendsFile, FFileHelper::EEncodingOptions::ForceUnicode);
	FFileHelper::SaveStringToFile(FRixeCareerSave::Serialize({{TEXT("xp"), 70}}), *CareerFile, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);

	URixeLocalProfileSubsystem* P = Profile(Saved);
	TestFalse(TEXT("an old folder is writable"), P->IsReadOnly());
	TestEqual(TEXT("identity kept"), P->GetLocalId(), FString(AliceId));
	TestTrue(TEXT("friend kept with accents"), P->GetFriendNames().Num() == 1 && P->GetFriendNames()[0] == TEXT("Zoé"));
	TestEqual(TEXT("progression kept"), P->GetCounter(TEXT("xp")), (int64)70);
	TestEqual(TEXT("marker added"), Read(Marker).TrimStartAndEnd(), FString::Printf(TEXT("RIXE-SAVE %d"), URixeLocalProfileSubsystem::ProfileFormat));

	// A newer game wrote the folder, in a form this build does not know: nothing is touched.
	const FString NewMarker = TEXT("RIXE-SAVE 99\n");
	const FString NewProfile = TEXT("{\"future\":true}");
	const FString NewFriends = TEXT("future line\n");
	const FString NewCareer = TEXT("RIXE-CAREER 99\nfuture\nSHA256 0\n");
	FFileHelper::SaveStringToFile(NewMarker, *Marker);
	FFileHelper::SaveStringToFile(NewProfile, *ProfileFile);
	FFileHelper::SaveStringToFile(NewFriends, *FriendsFile);
	FFileHelper::SaveStringToFile(NewCareer, *CareerFile);
	P->ReloadFromDisk();
	FString Note, File;
	TestTrue(TEXT("read-only"), P->IsReadOnly());
	TestFalse(TEXT("no friend added"), P->AddFriend(TEXT("Alice"), BobId, Note));
	TestTrue(TEXT("the player is told why"), Note.Contains(TEXT("lecture seule")));
	TestFalse(TEXT("no friend removed"), P->RemoveFriend(TEXT("Zoé")));
	TestFalse(TEXT("no counter"), P->AddToCounter(TEXT("xp"), 1));
	TestFalse(TEXT("no pseudonym"), P->SetPseudonym(TEXT("Lulu"), Note));
	TestFalse(TEXT("no server"), P->AddServer(TEXT("Club"), TEXT("203.0.113.5"), Note));
	TestFalse(TEXT("no import"), P->ImportCode(FString::Printf(TEXT("RIXE1;%s"), BobId), Note));
	TestFalse(TEXT("no backup folder"), P->SetBackupFolder(Saved, Note));
	TestEqual(TEXT("marker unchanged"), Read(Marker), NewMarker);
	TestEqual(TEXT("profile unchanged"), Read(ProfileFile), NewProfile);
	TestEqual(TEXT("friends unchanged"), Read(FriendsFile), NewFriends);
	TestEqual(TEXT("career unchanged"), Read(CareerFile), NewCareer);
	TestEqual(TEXT("nothing moved aside"), Count(Dir, TEXT("*.corrupt-*")), 0);

	// The player can still erase everything.
	P->ResetAllData();
	TestFalse(TEXT("writable after reset"), P->IsReadOnly());
	TestTrue(TEXT("add after reset"), P->AddFriend(TEXT("Alice"), AliceId, Note));

	// A damaged marker is kept aside and rewritten.
	FFileHelper::SaveStringToFile(TEXT("???"), *Marker);
	P->ReloadFromDisk();
	TestFalse(TEXT("damaged marker: writable"), P->IsReadOnly());
	TestEqual(TEXT("damaged marker kept"), Count(Dir, TEXT("Version.corrupt-*.txt")), 1);
	TestTrue(TEXT("marker rewritten"), Read(Marker).StartsWith(TEXT("RIXE-SAVE ")));

#if PLATFORM_WINDOWS
	// A file locked by another program is never replaced by an empty list.
	const FString Before = Read(FriendsFile);
	{
		TUniquePtr<IFileHandle> Lock(FPlatformFileManager::Get().GetPlatformFile().OpenWrite(*FriendsFile, true, false));
		TestNotNull(TEXT("lock taken"), Lock.Get());
		P->ReloadFromDisk();
		TestTrue(TEXT("locked friends: read-only"), P->IsReadOnly());
		TestFalse(TEXT("no change while locked"), P->AddFriend(TEXT("Bob"), BobId, Note));
	}
	TestEqual(TEXT("friends file intact"), Read(FriendsFile), Before);
	P->ReloadFromDisk();
	TestTrue(TEXT("back to normal once released"), !P->IsReadOnly() && P->IsFriendId(AliceId));

	// A file that gets locked while the game runs: the change is refused, never reported as saved.
	P->AddServer(TEXT("Un"), TEXT("203.0.113.1"), Note);
	const FString ServersFile = FPaths::Combine(Dir, TEXT("Servers.txt"));
	{
		TUniquePtr<IFileHandle> Lock(FPlatformFileManager::Get().GetPlatformFile().OpenWrite(*ServersFile, true, false));
		TestFalse(TEXT("add refused while locked"), P->AddServer(TEXT("Deux"), TEXT("203.0.113.2"), Note));
		TestTrue(TEXT("the player is told"), Note.Contains(TEXT("lecture seule")));
	}
	P->ReloadFromDisk();
	TestEqual(TEXT("the list is as before"), P->GetServers().Num(), 1);
#endif

	IFileManager::Get().DeleteDirectory(*Saved, false, true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeSaveConflictTest, "RIXE.Save.ConflictAndRecovery",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeSaveConflictTest::RunTest(const FString& Parameters)
{
	using namespace RixeSaveTest;
	const FString Saved = Root(TEXT("Conflict"));
	const FString Dir = FPaths::Combine(Saved, TEXT("RixeLocal"));
	FString Note;

	// Two copies of the game on the same files: no change of one is lost by the other.
	URixeLocalProfileSubsystem* A = Profile(Saved);
	URixeLocalProfileSubsystem* B = Profile(Saved);
	A->AddFriend(TEXT("Alice"), AliceId, Note);
	B->AddFriend(TEXT("Bob"), BobId, Note);
	TestEqual(TEXT("both friends"), B->GetFriendNames().Num(), 2);
	A->AddServer(TEXT("Un"), TEXT("203.0.113.1"), Note);
	B->AddServer(TEXT("Deux"), TEXT("203.0.113.2"), Note);
	TestEqual(TEXT("both servers"), B->GetServers().Num(), 2);
	A->AddToCounter(TEXT("xp"), 5);
	B->AddToCounter(TEXT("xp"), 3);
	A->AddToCounter(TEXT("xp"), 1);
	TestEqual(TEXT("totals add up"), A->GetCounter(TEXT("xp")), (int64)9);
	TestEqual(TEXT("no identity fork"), B->GetLocalId(), A->GetLocalId());

	// Same conflict at the file level: the version that is replaced is kept.
	{
		const FString CareerDir = FPaths::Combine(Saved, TEXT("Career"));
		FRixeCareerSave One, Two;
		One.Add(TEXT("xp"), 1);
		One.Save(CareerDir);
		Two.Load(CareerDir);
		One.Add(TEXT("xp"), 10);
		One.Save(CareerDir);
		TestTrue(TEXT("the change is detected"), Two.ChangedOnDisk(CareerDir));
		Two.Add(TEXT("xp"), 100);
		TestTrue(TEXT("saved"), Two.Save(CareerDir));
		TArray<FString> Kept;
		IFileManager::Get().FindFiles(Kept, *FPaths::Combine(CareerDir, TEXT("Career.conflict-*.txt")), true, false);
		TestEqual(TEXT("one conflict copy"), Kept.Num(), 1);
		TMap<FString, int64> Counters;
		int32 Version = 0;
		TestTrue(TEXT("the copy is a valid career"), Kept.Num() == 1
			&& FRixeCareerSave::Parse(Read(FPaths::Combine(CareerDir, Kept[0])), Counters, Version) && Counters.FindRef(TEXT("xp")) == 11);
		TestFalse(TEXT("no conflict with itself"), Two.ChangedOnDisk(CareerDir));
		// A file damaged while the game runs is moved aside, not overwritten.
		FFileHelper::SaveStringToFile(TEXT("garbage"), *FPaths::Combine(CareerDir, TEXT("Career.txt")));
		TestTrue(TEXT("saved again"), Two.Save(CareerDir));
		TestEqual(TEXT("damaged file kept"), Count(CareerDir, TEXT("Career.corrupt-*.txt")), 1);
	}

	// An import (restore) keeps what it replaces.
	A->ResetAllData();
	A->AddFriend(TEXT("Alice"), AliceId, Note);
	A->AddToCounter(TEXT("xp"), 10);
	const FString Old = A->ExportCode();
	A->AddFriend(TEXT("Bob"), BobId, Note);
	A->AddToCounter(TEXT("xp"), 90);
	TestTrue(TEXT("import the older profile"), A->ImportCode(Old, Note));
	TestEqual(TEXT("older progression restored"), A->GetCounter(TEXT("xp")), (int64)10);
	TArray<FString> Kept;
	IFileManager::Get().FindFiles(Kept, *FPaths::Combine(Dir, TEXT("Career.before-import-*.txt")), true, false);
	TestTrue(TEXT("newer progression kept"), Kept.Num() == 1 && Read(FPaths::Combine(Dir, Kept[0])).Contains(TEXT("xp\t100")));
	Kept.Reset();	// FindFiles appends
	IFileManager::Get().FindFiles(Kept, *FPaths::Combine(Dir, TEXT("Friends.before-import-*.txt")), true, false);
	TestTrue(TEXT("replaced friends kept"), Kept.Num() == 1 && Read(FPaths::Combine(Dir, Kept[0])).Contains(TEXT("Bob")));
	TestEqual(TEXT("same identity: no identity copy"), Count(Dir, TEXT("Profile.before-import-*.txt")), 0);

	// Damaged pseudonym and server list come back from the previous version, the damaged files are kept.
	A->ResetAllData();
	A->SetPseudonym(TEXT("Lulu"), Note);
	A->SetPseudonym(TEXT("Lulu2"), Note);
	A->AddServer(TEXT("Un"), TEXT("203.0.113.1"), Note);
	A->AddServer(TEXT("Deux"), TEXT("203.0.113.2"), Note);
	FFileHelper::SaveStringToFile(TEXT("~;"), *FPaths::Combine(Dir, TEXT("Pseudonym.txt")));
	FFileHelper::SaveStringToFile(TEXT("garbage\n"), *FPaths::Combine(Dir, TEXT("Servers.txt")));
	A->ReloadFromDisk();
	TestEqual(TEXT("pseudonym restored"), A->GetPseudonym(), FString(TEXT("Lulu")));
	TestEqual(TEXT("servers restored"), A->GetServers().Num(), 1);
	TestEqual(TEXT("damaged pseudonym kept"), Count(Dir, TEXT("Pseudonym.corrupt-*.txt")), 1);
	TestEqual(TEXT("damaged server list kept"), Count(Dir, TEXT("Servers.corrupt-*.txt")), 1);

	IFileManager::Get().DeleteDirectory(*Saved, false, true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeRecordPrivacyTest, "RIXE.Save.RecordPrivacy",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeRecordPrivacyTest::RunTest(const FString& Parameters)
{
	using namespace RixeSaveTest;
	const FString Sandbox = Root(*FGuid::NewGuid().ToString());
	const FString Saved = Sandbox / TEXT("Saved");
	URixeLocalProfileSubsystem* P = Profile(Saved);
	const FString Sample = TEXT("-Canopy-v3-open-move2.txt");
	const FString Previous = Saved / (P->GetLocalId().ToUpper() + Sample);
	auto Plant = [this](const FString& Path)
	{
		TestTrue(TEXT("synthetic file created"), RixeSaveFile::WriteText(Path, TEXT("12.34")));
	};
	Plant(Previous);
	P->ResetAllData();
	TestEqual(TEXT("profile-only reset leaves records alone"), Read(Previous), FString(TEXT("12.34")));

	const FString OldId = TEXT("11111111111111111111111111111111");
	TestTrue(TEXT("fixture id written"), RixeSaveFile::WriteText(Saved / TEXT("RixeLocal/Profile.txt"), OldId));
	P->ReloadFromDisk();
	TestEqual(TEXT("fixture loaded"), P->GetLocalId(), OldId);
	TArray<FString> Records;
	for (const FString& Prefix : { OldId, FString(TEXT("Guest")) })
	{
		for (const TCHAR* Name : { TEXT("-Canopy-v3-open-move2.txt"), TEXT("-Drift-v3-open-move2.txt"),
			TEXT("-Canopy-v2-flow-hard-move2.txt"), TEXT("-Canopy-v2-flow-easy-move2.txt"),
			TEXT("-Drift-v2-flow-hard-move2.txt"), TEXT("-Drift-v2-flow-easy-move2.txt") })
		{
			const FString File = Saved / (Prefix + Name);
			Records.Add(File);
			Records.Add(File + TEXT(".tmp"));
		}
	}
	const TArray<FString> Keep = { Previous, Saved / TEXT("personal-export.txt"), Saved / TEXT("unrelated.log"),
		Saved / TEXT("dummy-other-profile-note.txt"), Saved / TEXT("Guest-Canopy-v3-open-move2.txt.bak"),
		Sandbox / TEXT("External") / (OldId + Sample), Saved / TEXT("sub") / (OldId + Sample) };
	for (const FString& Path : Keep) Plant(Path);
	const auto Locations = P->GetManagedDataLocations();
	TestEqual(TEXT("profile and Guest records plus their temporary files"), Locations.Num(), 33 + 24);
	for (const FString& Path : Records)
	{
		TestTrue(TEXT("record inventoried"), Locations.Contains(Path));
		Plant(Path);
	}

	const TSharedRef<SRixeFriendsPanel> Friends = SNew(SRixeFriendsPanel).Profile(P).DisplayName(TEXT("Test"));
	Friends->ShowDataPage(true);
	const auto Page = Friends->GetDataPage();
	TestFalse(TEXT("first click only arms"), Page->Erase());
	Friends->ShowDataPage(false);
	Friends->ShowDataPage(true);
	TestFalse(TEXT("reopening cancels confirmation"), Page->IsEraseArmed());
	for (const FString& Path : Records) TestEqual(TEXT("cancel preserved record"), Read(Path), FString(TEXT("12.34")));

#if PLATFORM_WINDOWS
	{
		TUniquePtr<IFileHandle> Lock(FPlatformFileManager::Get().GetPlatformFile().OpenRead(*Records.Last()));
		TestNotNull(TEXT("record locked"), Lock.Get());
		Page->Erase();
		TestFalse(TEXT("refusal is not success"), Page->Erase());
		TestFalse(TEXT("error visible"), Page->GetStatus().IsEmpty());
		TestEqual(TEXT("retry id retained on disk"), Profile(Saved)->GetLocalId(), OldId);
	}
	for (const FString& Path : Records) Plant(Path);
#endif
	P->AddToCountersInBackground({ { TEXT("xp"), 123 } });
	TestFalse(TEXT("retry needs confirmation"), Page->Erase());
	TestTrue(TEXT("confirmed erase"), Page->Erase());
	URixeLocalProfileSubsystem* Reloaded = Profile(Saved);
	TestTrue(TEXT("fresh persistent identity"), Reloaded->GetLocalId() != OldId && Reloaded->GetLocalId() == P->GetLocalId());
	TestEqual(TEXT("no delayed career restore"), Reloaded->GetCounter(TEXT("xp")), int64(0));
	for (const FString& Path : Records) TestFalse(TEXT("record absent after reload"), IFileManager::Get().FileExists(*Path));
	for (const FString& Path : Keep) TestEqual(TEXT("unmanaged file unchanged"), Read(Path), FString(TEXT("12.34")));

#if PLATFORM_WINDOWS && WITH_EDITOR
	auto& Loc = FTextLocalizationManager::Get();
	const bool bPreview = Loc.IsGameLocalizationPreviewEnabled();
	struct FMessages { const TCHAR* Language; const TCHAR* Failure; const TCHAR* Success; };
	const FMessages Messages[] = {
		{ TEXT("fr"), TEXT("Effacement incomplet"), TEXT("Toutes vos données") },
		{ TEXT("en"), TEXT("Could not delete"), TEXT("All local game data erased") },
		{ TEXT("ja"), TEXT("削除できませんでした"), TEXT("削除しました") },
		{ TEXT("zh-Hans"), TEXT("无法删除"), TEXT("已清除") }
	};
	for (const auto& Expected : Messages)
	{
		Loc.EnableGameLocalizationPreview(Expected.Language);
		Loc.WaitForAsyncTasks();
		const FString Path = Saved / (P->GetLocalId().ToUpper() + Sample);
		Plant(Path);
		{
			TUniquePtr<IFileHandle> Lock(FPlatformFileManager::Get().GetPlatformFile().OpenRead(*Path));
			Page->Erase();
			TestFalse(TEXT("locked record retained"), Page->Erase());
			TestTrue(Expected.Language, Page->GetStatus().Contains(Expected.Failure));
			AddInfo(FString(Expected.Language) + TEXT(" refusal: ") + Page->GetStatus());
		}
		Page->Erase();
		TestTrue(TEXT("retry succeeded"), Page->Erase() && !IFileManager::Get().FileExists(*Path));
		TestTrue(Expected.Language, Page->GetStatus().Contains(Expected.Success));
		AddInfo(FString(Expected.Language) + TEXT(" confirmed: ") + Page->GetStatus());
	}
	if (bPreview) Loc.EnableGameLocalizationPreview();
	else Loc.DisableGameLocalizationPreview();
	Loc.WaitForAsyncTasks();
#endif
	IFileManager::Get().DeleteDirectory(*Sandbox, false, true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeSaveResetTest, "RIXE.Save.ResetCoversEverything",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeSaveResetTest::RunTest(const FString& Parameters)
{
	using namespace RixeSaveTest;
	const FString Saved = Root(TEXT("Reset"));
	const FString External = Root(TEXT("ResetExternal"));
	const FString Dir = FPaths::Combine(Saved, TEXT("RixeLocal"));
	FString Note, Backup;

	// Every file the profile itself can create, produced by the real features.
	URixeLocalProfileSubsystem* P = Profile(Saved);
	P->SetPseudonym(TEXT("Lulu"), Note);
	P->SetPseudonym(TEXT("Lulu2"), Note);
	P->AddFriend(TEXT("Alice"), AliceId, Note);
	P->AddFriend(TEXT("Bob"), BobId, Note);
	P->AddServer(TEXT("Club"), TEXT("203.0.113.5"), Note);
	P->AddServer(TEXT("Deux"), TEXT("203.0.113.6"), Note);
	P->AddToCounter(TEXT("xp"), 5);
	P->AddToCounter(TEXT("xp"), 5);
	FRixeMatchRecord Match;
	Match.EndedUtc = FDateTime(2026, 12, 20);
	Match.GameVersion = TEXT("1.0");
	Match.Map = TEXT("CarteTrace");
	P->AddMatchInBackground(Match);
	P->AddMatchInBackground(Match);
	TestTrue(TEXT("match history and its backup exist"), P->GetMatches().Num() == 2 && Count(Dir, TEXT("Matches.*")) == 2);
	TestTrue(TEXT("backup folder"), P->SetBackupFolder(External, Note));
	TestTrue(TEXT("external backup"), P->BackupToFolder(TEXT("motdepasse1"), Backup, Note));
	P->ImportCode(FString::Printf(TEXT("RIXE1;%s;Carl~%s;#v1;#xp=1"), *P->GetLocalId(), BobId), Note);
	FFileHelper::SaveStringToFile(TEXT("Alice casse"), *FPaths::Combine(Dir, TEXT("Career.txt")));
	P->ReloadFromDisk();
	TestTrue(TEXT("kept copies exist before the reset"), Count(Dir, TEXT("*.before-import-*")) > 0 && Count(Dir, TEXT("*.corrupt-*")) > 0);
	const FString OldId = P->GetLocalId();

	// Files written by the other parts of the game, each with what an interrupted write could leave.
	const FString Platform = ANSI_TO_TCHAR(FPlatformProperties::PlatformName());
	TArray<FString> Planted = {
		TEXT("RixeSafety/Blocked.txt"), TEXT("RixeSafety/Blocked.txt.tmp"), TEXT("RixeSafety/Blocked.corrupt-1.txt"),
		TEXT("RixeEpic.txt"), FString::Printf(TEXT("Config/%s/GameUserSettings.ini"), *Platform),
		TEXT("Crashes/UECC-1/CrashContext.runtime-xml"), TEXT("Logs/fps.log"), TEXT("Logs/rixe_code.txt"), TEXT("Logs/rixe_puid.txt"),
		TEXT("RixeLocal/graphics.json"), TEXT("RixeLocal/Friends.txt.tmp") };
	for (const TCHAR* Save : { TEXT("RixeReglages.sav"), TEXT("RixeCrosshair.sav"), TEXT("RixeSounds.sav"), TEXT("EnhancedInputUserSettings.sav") })
	{
		for (const TCHAR* Suffix : { TEXT(""), TEXT(".bak"), TEXT(".tmp"), TEXT(".bak.tmp") })
		{
			Planted.Add(FString::Printf(TEXT("SaveGames/%s%s"), Save, Suffix));
		}
	}
	for (const FString& Relative : Planted)
	{
		FFileHelper::SaveStringToFile(TEXT("donnee-joueur"), *FPaths::Combine(Saved, Relative));
	}

	TestTrue(TEXT("complete"), P->ResetAllGameData().Contains(TEXT("Toutes vos données")));

	// Nothing is left but the files of the new, empty profile, and none holds anything from before.
	TArray<FString> Left;
	IFileManager::Get().FindFilesRecursive(Left, *Saved, TEXT("*"), true, false);
	TArray<FString> Names;
	for (const FString& File : Left)
	{
		Names.Add(FPaths::GetCleanFilename(File));
		const FString Text = Read(File);
		for (const FString& Trace : { FString(TEXT("Alice")), FString(TEXT("Bob")), FString(TEXT("Carl")), FString(TEXT("Lulu")),
			FString(TEXT("203.0.113")), FString(TEXT("donnee-joueur")), FString(TEXT("CarteTrace")), OldId })
		{
			TestFalse(*FString::Printf(TEXT("no '%s' in %s"), *Trace, *File), Text.Contains(Trace));
		}
	}
	Names.Sort();
	TestEqual(TEXT("only the new profile remains"), FString::Join(Names, TEXT(",")), FString(TEXT("Friends.txt,Profile.txt,Version.txt")));
	TestTrue(TEXT("the player's external backup is not touched"), IFileManager::Get().FileExists(*Backup));

#if PLATFORM_WINDOWS
	// A file another program holds open cannot be deleted: the player is told, never "all erased".
	{
		TUniquePtr<IFileHandle> Lock(FPlatformFileManager::Get().GetPlatformFile().OpenRead(*FPaths::Combine(Dir, TEXT("Friends.txt"))));
		TestNotNull(TEXT("lock taken"), Lock.Get());
		TestTrue(TEXT("incomplete reset reported"), P->ResetAllGameData().Contains(TEXT("incomplet")));
	}
#endif

	IFileManager::Get().DeleteDirectory(*Saved, false, true);
	IFileManager::Get().DeleteDirectory(*External, false, true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeSaveFailureTest, "RIXE.Save.FailureIsReported",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeSaveFailureTest::RunTest(const FString& Parameters)
{
	using namespace RixeSaveTest;
	const FString Saved = Root(TEXT("Failure"));
	const FString Dir = FPaths::Combine(Saved, TEXT("RixeLocal"));
	const FString FriendsFile = FPaths::Combine(Dir, TEXT("Friends.txt"));
	const FString ServersFile = FPaths::Combine(Dir, TEXT("Servers.txt"));
	FString Note;
	URixeLocalProfileSubsystem* P = Profile(Saved);
	TestTrue(TEXT("friend saved"), P->AddFriend(TEXT("Alice"), AliceId, Note));
	TestTrue(TEXT("server saved"), P->AddServer(TEXT("Club"), TEXT("203.0.113.5"), Note));
	const FString Id = P->GetLocalId();

	// Held open by another program: the files can be read but not replaced, as with a protected disk.
	TArray<TUniquePtr<IFileHandle>> Locks;
	for (const FString& File : { FriendsFile, ServersFile })
	{
		Locks.Emplace(FPlatformFileManager::Get().GetPlatformFile().OpenRead(*File));
		TestTrue(TEXT("file locked"), Locks.Last().IsValid());
	}
	const FString Refused = TEXT("criture ");	// "écriture impossible" or "écriture refusée"
	TestFalse(TEXT("unsaved friend refused"), P->AddFriend(TEXT("Bob"), BobId, Note));
	TestTrue(TEXT("the friend note says why"), Note.Contains(Refused));
	TestFalse(TEXT("unsaved friend not listed"), P->IsFriendId(BobId));
	TestFalse(TEXT("unsaved friend removal refused"), P->TryRemoveFriend(TEXT("Alice"), Note));
	TestTrue(TEXT("the removal note says why"), Note.Contains(Refused));
	TestTrue(TEXT("the friend is still there"), P->IsFriendId(AliceId));
	TestFalse(TEXT("unsaved server refused"), P->AddServer(TEXT("Deux"), TEXT("203.0.113.6"), Note));
	TestTrue(TEXT("the server note says why"), Note.Contains(Refused));
	TestFalse(TEXT("unsaved server removal refused"), P->TryRemoveServer(TEXT("Club"), Note));
	TestTrue(TEXT("the server removal note says why"), Note.Contains(Refused));
	TestFalse(TEXT("unsaved import refused"), P->ImportCode(FString::Printf(TEXT("RIXE1;%s;Carl~%s"), BobId, BobId), Note));
	TestTrue(TEXT("the import note says why"), Note.Contains(Refused));
	TestEqual(TEXT("identity kept after the refused import"), P->GetLocalId(), Id);
	TestTrue(TEXT("friends kept after the refused import"), P->IsFriendId(AliceId) && !P->IsFriendId(BobId));

	// Writing works again: the same actions succeed.
	Locks.Empty();
	TestTrue(TEXT("friend saved again"), P->AddFriend(TEXT("Bob"), BobId, Note));
	TestTrue(TEXT("server removed again"), P->TryRemoveServer(TEXT("Club"), Note));
	P->ReloadFromDisk();
	TestTrue(TEXT("both friends on disk"), P->IsFriendId(AliceId) && P->IsFriendId(BobId));
	IFileManager::Get().DeleteDirectory(*Saved, false, true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeSaveScreenTest, "RIXE.Save.DataScreen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeSaveScreenTest::RunTest(const FString& Parameters)
{
	using namespace RixeSaveTest;
	const FString Saved = Root(TEXT("Screen"));
	const FString External = Root(TEXT("ScreenExternal"));
	URixeLocalProfileSubsystem* P = Profile(Saved);
	FString Note;
	P->AddFriend(TEXT("Alice"), AliceId, Note);
	P->AddToCounter(TEXT("kills"), 7);

	const TSharedRef<SRixeFriendsPanel> Friends = SNew(SRixeFriendsPanel).Profile(P).DisplayName(TEXT("Moi"));
	TestFalse(TEXT("opens on the friends"), Friends->IsDataPageShown());
	Friends->ShowDataPage(true);
	TestTrue(TEXT("data page shown"), Friends->IsDataPageShown());
	const TSharedPtr<SRixeSavePanel> Page = Friends->GetDataPage();

	TestTrue(TEXT("statistics are shown as unverified"), Page->StatsText().Contains(TEXT("minations 7")) && Page->StatsText().Contains(TEXT("non v")));
	TestFalse(TEXT("no backup without a folder"), Page->Backup(TEXT("motdepasse1")));
	TestTrue(TEXT("the reason points to the field, not to a chat command"), Page->GetStatus().Contains(TEXT("ci-dessus")) && !Page->GetStatus().Contains(TEXT("/profil")));
	TestTrue(TEXT("folder chosen"), Page->ChooseFolder(External));
	TestFalse(TEXT("short passphrase refused"), Page->Backup(TEXT("court")));
	TestTrue(TEXT("backup started"), Page->Backup(TEXT("motdepasse1")));
	TestFalse(TEXT("one at a time"), Page->Backup(TEXT("motdepasse1")) || Page->RestoreLatest(TEXT("motdepasse1")));
	TestTrue(TEXT("the reason is shown"), Page->GetStatus().Contains(TEXT("en cours")));
	TestTrue(TEXT("backup written"), P->FinishSecureJob() && !P->IsSecureBusy());
	TestTrue(TEXT("the result is shown"), Page->GetStatus().Contains(TEXT("RIXE-Backup-")));
	TestEqual(TEXT("one backup file"), Count(External, TEXT("RIXE-Backup-*.rixe")), 1);

	TestTrue(TEXT("export started"), Page->ExportStats());
	TestFalse(TEXT("one export at a time"), Page->ExportStats());
	TestTrue(TEXT("export written"), Page->FinishExport());
	TestTrue(TEXT("the export is shown as readable by anyone"), Page->GetStatus().Contains(TEXT("RIXE-Statistiques-")) && Page->GetStatus().Contains(TEXT("pas chiffr")));
	TestFalse(TEXT("nothing left to finish"), Page->FinishExport());
	TestTrue(TEXT("one CSV and one JSON"), Count(External, TEXT("RIXE-Statistiques-*.csv")) == 1 && Count(External, TEXT("RIXE-Statistiques-*.json")) == 1);

	TestFalse(TEXT("first click only arms"), Page->Erase());
	TestTrue(TEXT("armed, nothing erased"), Page->IsEraseArmed() && P->IsFriendId(AliceId));
	Page->Backup(TEXT("court"));
	TestFalse(TEXT("another action disarms"), Page->IsEraseArmed());
	Page->Erase();
	TestTrue(TEXT("second click erases"), Page->Erase());
	TestFalse(TEXT("friend gone"), P->IsFriendId(AliceId));
	TestEqual(TEXT("list emptied on the friends page"), Friends->NumRows(), 0);
	TestTrue(TEXT("external backup kept"), Count(External, TEXT("RIXE-Backup-*.rixe")) == 1);

	TestTrue(TEXT("folder chosen again"), Page->ChooseFolder(External));
	TestTrue(TEXT("restore started"), Page->RestoreLatest(TEXT("mauvaismdp")));
	TestFalse(TEXT("wrong passphrase"), P->FinishSecureJob());
	TestTrue(TEXT("the refusal is shown"), Page->GetStatus().Contains(TEXT("incorrect")));
	// A reset during a restore wins: the data does not come back.
	TestTrue(TEXT("restore started before a reset"), Page->RestoreLatest(TEXT("motdepasse1")));
	P->ResetAllData();
	TestFalse(TEXT("nothing left to finish after the reset"), P->IsSecureBusy() || P->FinishSecureJob());
	TestFalse(TEXT("the reset is not undone"), P->IsFriendId(AliceId));
	TestTrue(TEXT("folder chosen after the reset"), Page->ChooseFolder(External));
	TestTrue(TEXT("restore"), Page->RestoreLatest(TEXT("motdepasse1")) && P->FinishSecureJob());
	TestTrue(TEXT("friend back"), P->IsFriendId(AliceId));
	TestEqual(TEXT("statistics back"), P->GetCounter(TEXT("kills")), (int64)7);
	TestEqual(TEXT("friends page updated"), Friends->NumRows(), 1);
	Friends->ShowDataPage(false);
	TestFalse(TEXT("back to the friends"), Friends->IsDataPageShown());

	IFileManager::Get().DeleteDirectory(*Saved, false, true);
	IFileManager::Get().DeleteDirectory(*External, false, true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeStatsExportTest, "RIXE.Save.Export",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeStatsExportTest::RunTest(const FString& Parameters)
{
	using namespace RixeSaveTest;
	using namespace RixeStatsExport;
	const auto Find = [](const TArray<FRow>& All, const TCHAR* Mode, const TCHAR* Field)
	{
		return All.FindByPredicate([Mode, Field](const FRow& Row) { return FCString::Strcmp(Row.Mode, Mode) == 0 && FCString::Strcmp(Row.Field, Field) == 0; });
	};
	FSnapshot Snapshot;
	Snapshot.GameVersion = TEXT("1.0, \"essai\"");
	Snapshot.ExportedAtUtc = FDateTime(2026, 12, 22, 7, 5, 9);
	Snapshot.Counters = { { TEXT("matches_played"), 4 }, { TEXT("wins"), 3 }, { TEXT("kills"), 9007199254740000LL }, { TEXT("deaths"), 0 }, { TEXT("xp"), 2500 },
		{ TEXT("gungame_kills"), 10 }, { TEXT("gungame_deaths"), 4 }, { TEXT("secret_counter"), 77 } };
	Snapshot.Language = RixeReportTexts::ELang::Fr;

	const TArray<FRow> All = Rows(Snapshot);
	TestTrue(TEXT("a recorded zero stays a zero"), Find(All, TEXT("team_deathmatch"), TEXT("deaths"))->Value == TOptional<double>(0.0));
	TestFalse(TEXT("a value never recorded is not a zero"), Find(All, TEXT("team_deathmatch"), TEXT("losses"))->Value.IsSet());
	TestFalse(TEXT("no ratio without a death"), Find(All, TEXT("team_deathmatch"), TEXT("kills_per_death"))->Value.IsSet());
	TestEqual(TEXT("win rate"), Find(All, TEXT("team_deathmatch"), TEXT("win_rate"))->Value.Get(-1.0), 75.0);
	TestEqual(TEXT("level"), Find(All, TEXT("team_deathmatch"), TEXT("level"))->Value.Get(-1.0), 3.0);
	TestEqual(TEXT("Gun Game keeps its own values"), Find(All, TEXT("gun_game"), TEXT("kills_per_death"))->Value.Get(-1.0), 2.5);
	TestTrue(TEXT("no XP in Gun Game"), Find(All, TEXT("gun_game"), TEXT("xp")) == nullptr);

	TestFalse(TEXT("Gun Game: draws never recorded"), Find(All, TEXT("gun_game"), TEXT("draws"))->Value.IsSet());

	FSnapshot Known;
	Known.Counters = { { TEXT("matches_played"), 10 }, { TEXT("losses"), 10 }, { TEXT("gungame_matches_played"), 3 }, { TEXT("gungame_draws"), 1 }, { TEXT("gungame_wins"), 2 } };
	const TArray<FRow> KnownRows = Rows(Known);
	TestTrue(TEXT("every match has a result: no win is a real zero"), Find(KnownRows, TEXT("team_deathmatch"), TEXT("wins"))->Value == TOptional<double>(0.0)
		&& Find(KnownRows, TEXT("team_deathmatch"), TEXT("draws"))->Value == TOptional<double>(0.0)
		&& Find(KnownRows, TEXT("team_deathmatch"), TEXT("win_rate"))->Value == TOptional<double>(0.0));
	TestTrue(TEXT("Gun Game: draws and the missing zero"), Find(KnownRows, TEXT("gun_game"), TEXT("draws"))->Value == TOptional<double>(1.0)
		&& Find(KnownRows, TEXT("gun_game"), TEXT("losses"))->Value == TOptional<double>(0.0));

	const FString Csv = ToCsv(Snapshot);
	TestTrue(TEXT("CSV: byte order mark, then the header"), Csv.StartsWith(TEXT("\uFEFFmode,field,value,unit,status,origin,definition\r\n"), ESearchCase::CaseSensitive));
	TestTrue(TEXT("CSV: quotes and commas"), Csv.Contains(TEXT("export,game_version,\"1.0, \"\"essai\"\"\",")));
	TestTrue(TEXT("CSV: large number written in full"), Csv.Contains(TEXT("team_deathmatch,kills,9007199254740000,kills,available,credited_by_match_host,")));
	TestTrue(TEXT("CSV: unavailable value left empty"), Csv.Contains(TEXT("team_deathmatch,losses,,matches,unavailable,")));
	TestTrue(TEXT("CSV: accents"), Csv.Contains(TEXT("\u00C9liminations")));
	TestFalse(TEXT("CSV: a counter this version does not know stays out"), Csv.Contains(TEXT("secret_counter")));

	TSharedPtr<FJsonObject> Json;
	TestTrue(TEXT("JSON is valid"), FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(ToJson(Snapshot)), Json) && Json.IsValid());
	if (Json.IsValid())
	{
		TestEqual(TEXT("JSON: version text"), Json->GetStringField(TEXT("game_version")), Snapshot.GameVersion);
		TestEqual(TEXT("JSON: date"), Json->GetStringField(TEXT("exported_at_utc")), FString(TEXT("2026-12-22T07:05:09.000Z")));
		const TArray<TSharedPtr<FJsonValue>>& Values = Json->GetArrayField(TEXT("statistics"));
		TestEqual(TEXT("JSON: every row"), Values.Num(), All.Num());
		for (int32 i = 0; i < FMath::Min(Values.Num(), All.Num()); ++i)
		{
			const TSharedPtr<FJsonObject> Row = Values[i]->AsObject();
			TestTrue(TEXT("JSON: an unavailable value is null"), Row->HasTypedField<EJson::Null>(TEXT("value")) != All[i].Value.IsSet());
		}
	}

	Snapshot.Modes = EModes::GunGame;
	TestTrue(TEXT("only the chosen mode"), Find(Rows(Snapshot), TEXT("team_deathmatch"), TEXT("kills")) == nullptr && Find(Rows(Snapshot), TEXT("gun_game"), TEXT("kills")) != nullptr);

	const FString Folder = Root(TEXT("Export \u00E9t\u00E9 \u65E5\u672C"));
	FString Note;
	TestTrue(TEXT("written in a folder with accents"), Write(Folder, Snapshot, Note) && Write(Folder, Snapshot, Note));
	TestEqual(TEXT("a second export in the same second replaces nothing"), Count(Folder, TEXT("*.csv")) + Count(Folder, TEXT("*.json")), 4);
	TestTrue(TEXT("read back as written"), Read(FPaths::Combine(Folder, TEXT("RIXE-Statistiques-20261222-070509.json"))) == ToJson(Snapshot));
	TestFalse(TEXT("impossible folder refused"), Write(Folder / TEXT("RIXE-Statistiques-20261222-070509.csv/absent"), Snapshot, Note) && Note.Contains(TEXT("impossible")));

	// A profile that never played: nothing is available, and its local identifier is not in the files.
	URixeLocalProfileSubsystem* P = Profile(Root(TEXT("ExportProfile")));
	P->AddFriend(TEXT("Alice"), AliceId, Note);
	const FString Empty = ToCsv(Take(*P, EModes::All)) + ToJson(Take(*P, EModes::All));
	TestFalse(TEXT("nothing personal in the files"), Empty.Contains(P->GetLocalId()) || Empty.Contains(TEXT("Alice")) || Empty.Contains(AliceId));
	TestFalse(TEXT("nothing recorded"), Rows(Take(*P, EModes::All)).ContainsByPredicate([](const FRow& Row) { return Row.Value.IsSet(); }));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeStatsExportLanguagesTest, "RIXE.Save.ExportLanguages",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeStatsExportLanguagesTest::RunTest(const FString& Parameters)
{
	using namespace RixeStatsExport;
	using RixeReportTexts::ELang;
	using namespace RixeSaveTest;
	// A synthetic profile verifies the actual game-language snapshot, independent of later language changes.
	FInternationalization& I18n = FInternationalization::Get();
	const FString OriginalLanguage = I18n.GetCurrentLanguage()->GetName();
	ON_SCOPE_EXIT { I18n.SetCurrentLanguage(OriginalLanguage); };
	URixeLocalProfileSubsystem* P = Profile(Root(TEXT("ExportLanguageProfile")));
	const TCHAR* const CultureNames[] = { TEXT("en"), TEXT("fr"), TEXT("zh-Hans"), TEXT("ja") };
	for (uint8 Index = 0; Index < static_cast<uint8>(ELang::Count); ++Index)
	{
		if (!TestTrue(TEXT("game language selected"), I18n.SetCurrentLanguage(CultureNames[Index]))) return false;
		const FSnapshot Taken = Take(*P, EModes::All);
		TestTrue(TEXT("language captured in snapshot"), Taken.Language == static_cast<ELang>(Index));
		I18n.SetCurrentLanguage(TEXT("en"));
		TestTrue(TEXT("captured language remains unchanged"), Taken.Language == static_cast<ELang>(Index));
	}
	// Invented data only.
	FSnapshot Snapshot;
	Snapshot.GameVersion = TEXT("1.0");
	Snapshot.ExportedAtUtc = FDateTime(2026, 12, 22, 7, 5, 9);
	Snapshot.Counters = { { TEXT("matches_played"), 4 }, { TEXT("wins"), 3 }, { TEXT("kills"), 25 }, { TEXT("deaths"), 8 }, { TEXT("xp"), 2500 } };
	const TArray<FRow> English = Rows(Snapshot);
	const FString EnglishMatches = MatchesToCsv(Snapshot);
	TSharedPtr<FJsonObject> EnglishJson;
	const TCHAR* const Expected[] = { TEXT("Matches won."), TEXT("Parties gagnées."), TEXT("获胜的对局。"), TEXT("勝利したマッチ。") };
	for (uint8 i = 0; i < static_cast<uint8>(ELang::Count); ++i)
	{
		Snapshot.Language = static_cast<ELang>(i);
		const TArray<FRow> Found = Rows(Snapshot);
		if (!TestEqual(TEXT("same number of rows"), Found.Num(), English.Num()))
		{
			return false;
		}
		for (int32 Row = 0; Row < Found.Num(); ++Row)
		{
			const FRow& A = Found[Row];
			const FRow& B = English[Row];
			TestTrue(FString::Printf(TEXT("language %d, %s: only the definition changes"), i, B.Field), FCString::Strcmp(A.Mode, B.Mode) == 0
				&& FCString::Strcmp(A.Field, B.Field) == 0 && A.Value == B.Value && A.Decimals == B.Decimals
				&& FCString::Strcmp(A.Unit, B.Unit) == 0 && FCString::Strcmp(A.Origin, B.Origin) == 0);
			TestFalse(TEXT("no bare key"), FString(A.Definition).IsEmpty() || FString(A.Definition).StartsWith(TEXT("Stat.")));
		}
		const FString Csv = ToCsv(Snapshot);
		TestTrue(TEXT("definition in the language, in the CSV"), Csv.Contains(Expected[i]));
		TestTrue(TEXT("mark, header and date do not change"), Csv.StartsWith(ToCsv(FSnapshot()).Left(ToCsv(FSnapshot()).Find(TEXT("\r\n")) + 2))
			&& Csv.Contains(TEXT("2026-12-22T07:05:09")));
		TestEqual(TEXT("the file of the matches does not change"), MatchesToCsv(Snapshot), EnglishMatches);

		TSharedPtr<FJsonObject> Json;
		if (!TestTrue(TEXT("valid JSON"), FJsonSerializer::Deserialize(TJsonReaderFactory<TCHAR>::Create(ToJson(Snapshot)), Json) && Json.IsValid()))
		{
			return false;
		}
		TestEqual(TEXT("six limits"), Json->GetArrayField(TEXT("limits")).Num(), 6);
		Json->RemoveField(TEXT("limits"));
		for (const TSharedPtr<FJsonValue>& Value : Json->GetArrayField(TEXT("statistics")))
		{
			TestTrue(TEXT("a definition"), Value->AsObject()->HasField(TEXT("definition")));
			Value->AsObject()->RemoveField(TEXT("definition"));
		}
		if (!EnglishJson.IsValid())
		{
			EnglishJson = Json;
		}
		TestTrue(TEXT("the rest of the JSON is the same"), FJsonValue::CompareEqual(FJsonValueObject(Json), FJsonValueObject(EnglishJson)));
	}
	return true;
}

#endif
