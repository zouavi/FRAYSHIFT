// Automation test of the block list file (RixeSafetySubsystem.h).
#include "RixeSafetySubsystem.h"

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "HAL/FileManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeSafetyFileTest, "RIXE.Safety.BlockListFile",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeSafetyFileTest::RunTest(const FString& Parameters)
{
	const FString Dir = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("Automation"), TEXT("RixeSafetyTest")));
	const FString File = FPaths::Combine(Dir, TEXT("Blocked.txt"));
	IFileManager& Files = IFileManager::Get();
	Files.DeleteDirectory(*Dir, false, true);

	UGameInstance* GI = NewObject<UGameInstance>(GEngine);
	auto Open = [GI, &File]
	{
		URixeSafetySubsystem* Safety = NewObject<URixeSafetySubsystem>(GI);
		Safety->SetFilePathForTests(File);
		Safety->ReloadFromDisk();
		return Safety;
	};

	URixeSafetySubsystem* Safety = Open();
	TestEqual(TEXT("no file, no name"), Safety->GetBlockedNames().Num(), 0);
	TestFalse(TEXT("first block is saved"), Safety->BlockPlayer(TEXT("Alice")).Contains(TEXT("Non enregistré")));
	Safety->BlockPlayer(TEXT("Bob"));
	TestEqual(TEXT("both names are read again"), Open()->GetBlockedNames(), TArray<FString>({ TEXT("alice"), TEXT("bob") }));

	FFileHelper::SaveStringToFile(TEXT("Carl\tid-1\r\n\r\nDana\r\nCARL\r\n"), *File);
	TestEqual(TEXT("older format, Windows line ends"), Open()->GetBlockedNames(), TArray<FString>({ TEXT("carl"), TEXT("dana") }));

	// Too large: kept under another name, and a new list can be written.
	const int64 Oversize = URixeSafetySubsystem::MaxFileBytes + 1;
	FFileHelper::SaveStringToFile(FString::ChrN(static_cast<int32>(Oversize), TEXT('x')), *File, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	Safety = Open();
	TestEqual(TEXT("oversized list is not read"), Safety->GetBlockedNames().Num(), 0);
	TArray<FString> Kept;
	Files.FindFiles(Kept, *FPaths::Combine(Dir, TEXT("Blocked.illisible-*.txt")), true, false);
	TestEqual(TEXT("it is kept aside"), Kept.Num(), 1);
	TestTrue(TEXT("whole"), Kept.Num() == 1 && Files.FileSize(*FPaths::Combine(Dir, Kept[0])) == Oversize);
	TestFalse(TEXT("a new list is saved"), Safety->BlockPlayer(TEXT("Eve")).Contains(TEXT("Non enregistré")));
	TestEqual(TEXT("and read again"), Open()->GetBlockedNames(), TArray<FString>({ TEXT("eve") }));

#if PLATFORM_WINDOWS
	// Held by another program: the names in it must survive a block made meanwhile.
	{
		const TUniquePtr<FArchive> Holder(Files.CreateFileWriter(*File, FILEWRITE_Append));
		TestTrue(TEXT("file held"), Holder.IsValid());
		Safety = Open();
		TestEqual(TEXT("held list is not read"), Safety->GetBlockedNames().Num(), 0);
	}
	TestTrue(TEXT("the player is told it is not saved"), Safety->BlockPlayer(TEXT("Fay")).Contains(TEXT("Non enregistré")));
	TestEqual(TEXT("the unread list is not overwritten"), Open()->GetBlockedNames(), TArray<FString>({ TEXT("eve") }));
#endif

	Files.DeleteDirectory(*Dir, false, true);
	return true;
}

#endif
