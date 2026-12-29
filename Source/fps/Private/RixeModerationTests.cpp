// Automation tests of the server moderation (command parsing and ban list; the removal itself is covered by
// Tools/net_moderation_test.py with real clients).
#include "RixeModeration.h"

#include "Engine/GameInstance.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeModerationCommandTest, "RIXE.Moderation.Commands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeModerationCommandTest::RunTest(const FString& Parameters)
{
	// No world: this instance is not a host, like a client that types a command.
	UGameInstance* GI = NewObject<UGameInstance>(GEngine);
	URixeModerationSubsystem* Moderation = NewObject<URixeModerationSubsystem>(GI);
	FString Note;

	TestFalse(TEXT("another command is not handled"), Moderation->HandleChatCommand(TEXT("/code"), Note));
	TestFalse(TEXT("a plain message is not handled"), Moderation->HandleChatCommand(TEXT("kick Bob"), Note));
	TestFalse(TEXT("a longer word is not handled"), Moderation->HandleChatCommand(TEXT("/banana"), Note));

	TestTrue(TEXT("/kick without a name is handled"), Moderation->HandleChatCommand(TEXT("/kick"), Note));
	TestTrue(TEXT("and shows the usage"), Note.StartsWith(TEXT("Usage : /kick")));

	for (const TCHAR* Command : { TEXT("/kick Bob"), TEXT("/BAN Bob 7j"), TEXT("/joueurs"), TEXT("/unban"), TEXT("/bans"),
		TEXT("/modo Bob"), TEXT("/demodo Bob") })
	{
		TestTrue(FString::Printf(TEXT("%s is handled"), Command), Moderation->HandleChatCommand(Command, Note));
		TestEqual(FString::Printf(TEXT("%s is refused off the host"), Command), Note, FString(TEXT("Réservé à l'hôte de la partie.")));
	}

	int32 Days = 99;
	TestTrue(TEXT("no duration: until the game stops"), URixeModerationSubsystem::ParseBanDuration(TEXT(""), Days) && Days == URixeModerationSubsystem::UntilStop);
	TestTrue(TEXT("7j"), URixeModerationSubsystem::ParseBanDuration(TEXT("7j"), Days) && Days == 7);
	TestTrue(TEXT("toujours"), URixeModerationSubsystem::ParseBanDuration(TEXT("Toujours"), Days) && Days == URixeModerationSubsystem::NoEnd);
	for (const TCHAR* Bad : { TEXT("7"), TEXT("0j"), TEXT("-1j"), TEXT("j"), TEXT("99999j"), TEXT("3651j"), TEXT("Martin") })
	{
		TestFalse(FString::Printf(TEXT("%s is not a duration"), Bad), URixeModerationSubsystem::ParseBanDuration(Bad, Days));
	}

	const FString Dir = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Automation"), TEXT("RixeAdminTest")));
	IFileManager::Get().DeleteDirectory(*Dir, false, true);
	Moderation->SetDataDirForTests(Dir);

	Moderation->Ban(TEXT("203.0.113.5"));
	Moderation->Ban(FString());
	TestTrue(TEXT("banned address"), Moderation->IsBanned(TEXT("203.0.113.5")));
	TestFalse(TEXT("another address"), Moderation->IsBanned(TEXT("203.0.113.6")));
	TestFalse(TEXT("the local player (no address) is never banned"), Moderation->IsBanned(FString()));
	TestFalse(TEXT("a ban for this run writes nothing"), IFileManager::Get().FileExists(*FPaths::Combine(Dir, TEXT("ServerBans.txt"))));

	Moderation->Ban(TEXT("203.0.113.7"), TEXT("Carl"), 7);
	Moderation->Ban(TEXT("203.0.113.8"), TEXT("Dana"), URixeModerationSubsystem::NoEnd);

	// A second instance is the server after a restart: it only knows what is on disk.
	URixeModerationSubsystem* Restarted = NewObject<URixeModerationSubsystem>(GI);
	Restarted->SetDataDirForTests(Dir);
	TestFalse(TEXT("the ban for one run ended with it"), Restarted->IsBanned(TEXT("203.0.113.5")));
	TestTrue(TEXT("the 7 day ban is kept"), Restarted->IsBanned(TEXT("203.0.113.7")));
	TestTrue(TEXT("the ban with no end is kept"), Restarted->IsBanned(TEXT("203.0.113.8")));
	TestTrue(TEXT("the list names them"), Restarted->DescribeBans().Contains(TEXT("Carl (jusqu'au ")) && Restarted->DescribeBans().Contains(TEXT("Dana (sans fin)")));
	TestFalse(TEXT("the list shows no address"), Restarted->DescribeBans().Contains(TEXT("203.0.113")));
	TestEqual(TEXT("one ban lifted by name"), Restarted->LiftBans(TEXT("carl")), 1);
	TestFalse(TEXT("lifted"), Restarted->IsBanned(TEXT("203.0.113.7")));
	TestTrue(TEXT("the other stays"), Restarted->IsBanned(TEXT("203.0.113.8")));

	Restarted->Ban(TEXT("203.0.113.9"), TEXT("Eve\tx\ny"), URixeModerationSubsystem::NoEnd);
	TestTrue(TEXT("a name with a tab or a line break does not lose the ban"), Restarted->IsBanned(TEXT("203.0.113.9")));

	FString Stored;
	FFileHelper::LoadFileToString(Stored, *FPaths::Combine(Dir, TEXT("ServerBans.txt")));
	TestTrue(TEXT("the file names the banned player"), Stored.Contains(TEXT("\tDana\t")));
	TestFalse(TEXT("the file holds no address"), Stored.Contains(TEXT("203.0.113")));

	// An expired entry no longer counts.
	Moderation->Ban(TEXT("203.0.113.9"), TEXT("Eve"), 1);
	FFileHelper::LoadFileToString(Stored, *FPaths::Combine(Dir, TEXT("ServerBans.txt")));
	TArray<FString> Entries;
	Stored.ParseIntoArrayLines(Entries);
	for (FString& Entry : Entries)
	{
		if (Entry.Contains(TEXT("\tEve\t")))
		{
			Entry = Entry.Left(Entry.Find(TEXT("\t"), ESearchCase::IgnoreCase, ESearchDir::FromEnd) + 1) + TEXT("1000");
		}
	}
	FFileHelper::SaveStringToFile(FString::Join(Entries, TEXT("\n")), *FPaths::Combine(Dir, TEXT("ServerBans.txt")));
	TestFalse(TEXT("expired ban"), Restarted->IsBanned(TEXT("203.0.113.9")));
	TestEqual(TEXT("the one kept ban still lifts"), Restarted->LiftBans(FString()), 1);
	TestEqual(TEXT("nothing left to lift"), Restarted->LiftBans(FString()), 0);

	// A list that cannot be read keeps its content: writing it again would lift the bans it holds.
	AddExpectedMessage(TEXT("The ban list is too large"), ELogVerbosity::Warning, EAutomationExpectedErrorFlags::Contains, 0);
	AddExpectedMessage(TEXT("Could not write the ban list"), ELogVerbosity::Warning);
	const FString BanFile = FPaths::Combine(Dir, TEXT("ServerBans.txt"));
	const int64 Oversize = URixeModerationSubsystem::MaxBanFileBytes + 1;
	FFileHelper::SaveStringToFile(FString::ChrN(static_cast<int32>(Oversize), TEXT('x')), *BanFile, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	TestFalse(TEXT("oversized list: nobody is banned by it"), Restarted->IsBanned(TEXT("203.0.113.10")));
	TestTrue(TEXT("the host is told"), Restarted->DescribeBans().Contains(TEXT("illisible")));
	Restarted->Ban(TEXT("203.0.113.10"), TEXT("Fay"), URixeModerationSubsystem::NoEnd);
	TestTrue(TEXT("a new ban holds for this run"), Restarted->IsBanned(TEXT("203.0.113.10")));
	TestEqual(TEXT("the oversized list is not overwritten"), IFileManager::Get().FileSize(*BanFile), Oversize);
	TestEqual(TEXT("only the ban of this run is lifted"), Restarted->LiftBans(FString()), 1);
	TestEqual(TEXT("nor deleted"), IFileManager::Get().FileSize(*BanFile), Oversize);
	IFileManager::Get().Delete(*BanFile);
	TestEqual(TEXT("no list at all is not an error"), Restarted->DescribeBans(), FString(TEXT("Aucun bannissement.")));

	Restarted->Trace(TEXT("console"), TEXT("kick"), TEXT("Bob\nfaux"));
	TArray<FString> Lines;
	FFileHelper::LoadFileToStringArray(Lines, *FPaths::Combine(Dir, TEXT("ServerAdmin.log")));
	TestEqual(TEXT("one action, one line"), Lines.Num(), 1);
	TestTrue(TEXT("who, what, on whom"), Lines.Num() == 1 && Lines[0].EndsWith(TEXT("\tconsole\tkick\tBob faux")));
	IFileManager::Get().DeleteDirectory(*Dir, false, true);
	return true;
}

#endif
