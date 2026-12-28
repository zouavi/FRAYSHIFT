// Regression: do not replace a valid career when its previous version cannot be kept.
#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/FileManager.h"
#include "HAL/PlatformFileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "RixeCareerSave.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeCareerBackupFailureTest, "RIXE.Save.CareerBackupFailure",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeCareerBackupFailureTest::RunTest(const FString& Parameters)
{
    const FString Root = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("RixeSaveTest"),
        TEXT("CareerBackupFailure"), FGuid::NewGuid().ToString(EGuidFormats::Digits));
    const FString Main = FPaths::Combine(Root, TEXT("Career.txt"));
    const FString Backup = FPaths::Combine(Root, TEXT("Career.bak"));
    auto ReadBytes = [](const FString& Path)
    {
        TArray<uint8> Bytes;
        FFileHelper::LoadFileToArray(Bytes, *Path);
        return Bytes;
    };

    FRixeCareerSave Writer;
    if (!TestTrue(TEXT("first snapshot"), Writer.Add(TEXT("xp"), 70) && Writer.Save(Root)))
    {
        return false;
    }
    const TArray<uint8> Initial = ReadBytes(Main);
    if (!TestTrue(TEXT("second snapshot"), Writer.Add(TEXT("xp"), 10) && Writer.Save(Root)))
    {
        return false;
    }
    const TArray<uint8> Previous = ReadBytes(Main);
    const TArray<uint8> OldBackup = ReadBytes(Backup);
    if (!TestTrue(TEXT("backup holds first snapshot"), OldBackup == Initial && !Initial.IsEmpty() && Previous != Initial))
    {
        return false;
    }

#if PLATFORM_WINDOWS
    // A real sharing violation, on our synthetic backup only.
    TUniquePtr<IFileHandle> Lock(FPlatformFileManager::Get().GetPlatformFile().OpenRead(*Backup));
    if (!TestTrue(TEXT("backup held open"), Lock.IsValid()))
    {
        return false;
    }
    TestTrue(TEXT("new points pending in memory"), Writer.Add(TEXT("xp"), 5));
    const bool bSavedWhileLocked = Writer.Save(Root);
    TestFalse(TEXT("save must fail if previous valid main cannot be kept"), bSavedWhileLocked);
    TestTrue(TEXT("previous main was not replaced"), ReadBytes(Main) == Previous);
    TestTrue(TEXT("old backup was not replaced"), ReadBytes(Backup) == OldBackup);
    TestEqual(TEXT("pending XP stays in memory"), Writer.Get(TEXT("xp")), int64(85));
    Lock.Reset();
    TestTrue(TEXT("retry after unlocking"), Writer.Save(Root));
    TestTrue(TEXT("backup now holds former main"), ReadBytes(Backup) == Previous);
    FRixeCareerSave Reader;
    TestTrue(TEXT("retry is readable"),
        Reader.Load(Root, false) == FRixeCareerSave::ELoadResult::Loaded && Reader.Get(TEXT("xp")) == 85);
#endif
    return true;
}
#endif
