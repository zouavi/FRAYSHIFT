// Regression: do not replace a valid career when its previous version cannot be kept.
#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/FileManager.h"
#include "HAL/PlatformFileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "RixeCareerSave.h"
#include "RixeSaveFile.h"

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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeCareerFutureBackupTest, "RIXE.Save.CareerFutureBackup",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeCareerFutureBackupTest::RunTest(const FString& Parameters)
{
    const FString Root = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("RixeSaveTest"),
        TEXT("CareerFutureBackup"), FGuid::NewGuid().ToString(EGuidFormats::Digits));
    auto ReadBytes = [](const FString& Path)
    {
        TArray<uint8> Bytes;
        FFileHelper::LoadFileToArray(Bytes, *Path);
        return Bytes;
    };

    // The future fixture has a correct hash for its own decoded body; the present
    // reader does not interpret it. The others cover unknown future formats and bounds.
    const FString Future = TEXT("RIXE-CAREER 2\nc\txp\t999\nSHA256 3b95eae64500ba57966b6c21bc538af4d8857fab9121b4d6013c6ee4214ab1e0\n");
    TMap<FString, int64> ProbeCounters;
    int32 ProbeVersion = 0;
    TestFalse(TEXT("future fixture not interpreted as v1"), FRixeCareerSave::Parse(Future, ProbeCounters, ProbeVersion));
    TestEqual(TEXT("fixture recognized as version 2"), ProbeVersion, 2);

    struct FCase
    {
        FString Name;
        FString Text;
        bool bUtf16 = false;
        bool bBeforeLoad = false;
    };
    const TArray<FCase> Cases = {
        { TEXT("FutureBeforeLoad"), Future, false, true },
        { TEXT("FutureAfterLoad"), Future },
        { TEXT("FutureWithoutV1Marker"), TEXT("RIXE-CAREER 2\nunknown future payload") },
        { TEXT("FutureHeaderOnly"), TEXT("RIXE-CAREER 2") },
        { TEXT("FutureVersionBeyondInt32"), TEXT("RIXE-CAREER 4294967296\nunknown payload") },
        { TEXT("FutureUtf16"), Future, true },
        { TEXT("FutureOversized"), TEXT("RIXE-CAREER 2\n") + FString::ChrN(FRixeCareerSave::MaxFileBytes, TEXT('x')) },
        { TEXT("UnknownOversized"), FString::ChrN(FRixeCareerSave::MaxFileBytes + 1, TEXT('x')) },
    };
    bool bOK = true;
    for (const FCase& C : Cases)
    {
        const FString Dir = FPaths::Combine(Root, C.Name);
        const FString Main = FPaths::Combine(Dir, TEXT("Career.txt"));
        const FString Backup = FPaths::Combine(Dir, TEXT("Career.bak"));
        FRixeCareerSave Writer;
        if (!TestTrue(C.Name + TEXT(": seed primary and normal backup"),
            Writer.Add(TEXT("xp"), 70) && Writer.Save(Dir) && Writer.Add(TEXT("xp"), 10) && Writer.Save(Dir)))
        {
            return false;
        }
        auto WriteFixture = [&]()
        {
            return C.bUtf16
                ? FFileHelper::SaveStringToFile(C.Text, *Backup, FFileHelper::EEncodingOptions::ForceUnicode)
                : RixeSaveFile::WriteText(Backup, C.Text);
        };
        if (C.bBeforeLoad && !TestTrue(C.Name + TEXT(": install synthetic protected backup"), WriteFixture()))
        {
            return false;
        }
        FRixeCareerSave Reader;
        bOK &= TestTrue(C.Name + TEXT(": readable primary retains XP"),
            Reader.Load(Dir) == FRixeCareerSave::ELoadResult::Loaded && Reader.Get(TEXT("xp")) == 80);
        if (!C.bBeforeLoad && !TestTrue(C.Name + TEXT(": synthetic backup arrives after load"), WriteFixture()))
        {
            return false;
        }
        const TArray<uint8> PrimaryBefore = ReadBytes(Main);
        const TArray<uint8> FutureBefore = ReadBytes(Backup);
        if (!TestTrue(C.Name + TEXT(": nonempty fixture snapshots"), !PrimaryBefore.IsEmpty() && !FutureBefore.IsEmpty()))
        {
            return false;
        }

        bOK &= TestTrue(C.Name + TEXT(": pending XP"), Reader.Add(TEXT("xp"), 5));
        const bool bSaved = Reader.Save(Dir);
        // All three assertions fail on the old unguarded rotation when it returns success.
        bOK &= TestFalse(C.Name + TEXT(": protected backup refuses rotation"), bSaved);
        bOK &= TestTrue(C.Name + TEXT(": previous primary unchanged"), ReadBytes(Main) == PrimaryBefore);
        bOK &= TestTrue(C.Name + TEXT(": protected backup unchanged byte for byte"), ReadBytes(Backup) == FutureBefore);
        bOK &= TestEqual(C.Name + TEXT(": pending XP retained"), Reader.Get(TEXT("xp")), int64(85));
        if (bSaved || ReadBytes(Backup) != FutureBefore || ReadBytes(Main) != PrimaryBefore)
        {
            continue; // preserve the failed test's evidence instead of mutating the fixture further
        }

        // Simulate resolving the obstruction by renaming the synthetic snapshot, never
        // destroying it. The writer must then retry normally with pending XP intact.
        const FString Kept = RixeSaveFile::MoveAside(Backup, TEXT("protected-test"));
        if (!TestTrue(C.Name + TEXT(": protected file explicitly preserved elsewhere"),
            !Kept.IsEmpty() && ReadBytes(Kept) == FutureBefore)) return false;
        bOK &= TestTrue(C.Name + TEXT(": retry after preserving backup works"), Reader.Save(Dir));
        bOK &= TestTrue(C.Name + TEXT(": new backup holds former primary"), ReadBytes(Backup) == PrimaryBefore);
        bOK &= TestTrue(C.Name + TEXT(": kept protected bytes still intact"), ReadBytes(Kept) == FutureBefore);
        FRixeCareerSave Check;
        bOK &= TestTrue(C.Name + TEXT(": pending XP stored on retry"),
            Check.Load(Dir, false) == FRixeCareerSave::ELoadResult::Loaded && Check.Get(TEXT("xp")) == 85);
    }

    // Ordinary bounded damage is not a newer format: preserve existing rotation
    // behavior, replacing a bad backup with the previous good main.
    const FString DamagedDir = FPaths::Combine(Root, TEXT("OrdinaryDamage"));
    const FString DamagedMain = FPaths::Combine(DamagedDir, TEXT("Career.txt"));
    const FString DamagedBackup = FPaths::Combine(DamagedDir, TEXT("Career.bak"));
    FRixeCareerSave Writer;
    if (!TestTrue(TEXT("seed normal career for damaged backup"),
        Writer.Add(TEXT("xp"), 70) && Writer.Save(DamagedDir))) return false;
    const auto BeforeDamage = ReadBytes(DamagedMain);
    if (!TestTrue(TEXT("synthetic bounded malformed backup"),
        RixeSaveFile::WriteText(DamagedBackup, TEXT("corrupt snapshot")))) return false;
    bOK &= TestTrue(TEXT("bounded damaged backup can be replaced normally"),
        Writer.Add(TEXT("xp"), 5) && Writer.Save(DamagedDir));
    bOK &= TestTrue(TEXT("bounded damaged backup replaced by valid former primary"),
        ReadBytes(DamagedBackup) == BeforeDamage);
    FRixeCareerSave Check;
    bOK &= TestTrue(TEXT("ordinary recovery path unaffected"),
        Check.Load(DamagedDir, false) == FRixeCareerSave::ELoadResult::Loaded && Check.Get(TEXT("xp")) == 75);
    UE_LOG(LogTemp, Display, TEXT("DOT_CAREER_FUTURE_BACKUP_DIR=%s"), *Root);
    return bOK;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeCareerFuturePrimaryTest, "RIXE.Save.CareerFuturePrimary",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeCareerFuturePrimaryTest::RunTest(const FString& Parameters)
{
    const FString Root = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("RixeSaveTest"),
        TEXT("CareerFuturePrimary"), FGuid::NewGuid().ToString(EGuidFormats::Digits));
    auto ReadBytes = [](const FString& Path)
    {
        TArray<uint8> Bytes;
        FFileHelper::LoadFileToArray(Bytes, *Path);
        return Bytes;
    };
    struct FCase
    {
        FString Name;
        FString Text;
        bool bUtf16 = false;
    };
    const TArray<FCase> Cases = {
        { TEXT("NoV1Marker"), TEXT("RIXE-CAREER 2\nfuture payload") },
        { TEXT("HeaderOnly"), TEXT("RIXE-CAREER 2") },
        { TEXT("BeyondInt32"), TEXT("RIXE-CAREER 4294967296\nfuture payload") },
        { TEXT("Utf16"), TEXT("RIXE-CAREER 2\nfuture payload"), true },
        { TEXT("Oversized"), TEXT("RIXE-CAREER 2\n") + FString::ChrN(FRixeCareerSave::MaxFileBytes, TEXT('x')) },
    };
    bool bOK = true;
    for (const FCase& C : Cases)
    {
        auto WriteFixture = [&](const FString& Path)
        {
            IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path), true);
            return C.bUtf16
                ? FFileHelper::SaveStringToFile(C.Text, *Path, FFileHelper::EEncodingOptions::ForceUnicode)
                : RixeSaveFile::WriteText(Path, C.Text);
        };
        TMap<FString, int64> ProbeCounters;
        int32 ProbeVersion = 0;
        bOK &= TestFalse(C.Name + TEXT(": future syntax not interpreted"),
            FRixeCareerSave::Parse(C.Text, ProbeCounters, ProbeVersion));
        bOK &= TestTrue(C.Name + TEXT(": version recognized before the v1 marker"),
            ProbeVersion > FRixeCareerSave::CurrentVersion && ProbeCounters.IsEmpty());

        // Independently exercise both a normal startup and a snapshot arriving after Load.
        // A valid older backup must never silently become the active main in either case.
        for (int32 Pass = 0; Pass < 2; ++Pass)
        {
            const bool bAfterLoad = Pass != 0;
            const FString Dir = FPaths::Combine(Root, C.Name + (bAfterLoad ? TEXT("-save") : TEXT("-load")));
            const FString Main = FPaths::Combine(Dir, TEXT("Career.txt"));
            const FString Backup = FPaths::Combine(Dir, TEXT("Career.bak"));
            FRixeCareerSave Seed;
            if (!TestTrue(C.Name + TEXT(": seed valid older main and backup"),
                Seed.Add(TEXT("xp"), 70) && Seed.Save(Dir) && Seed.Add(TEXT("xp"), 10) && Seed.Save(Dir))) return false;
            const TArray<uint8> BeforeBackup = ReadBytes(Backup);
            FRixeCareerSave Reader;
            if (bAfterLoad && !TestTrue(C.Name + TEXT(": read existing main before future snapshot"),
                Reader.Load(Dir) == FRixeCareerSave::ELoadResult::Loaded && Reader.Add(TEXT("xp"), 5))) return false;
            if (!TestTrue(C.Name + TEXT(": synthetic newer primary written"), WriteFixture(Main))) return false;
            const TArray<uint8> FutureBefore = ReadBytes(Main);
            if (bAfterLoad)
            {
                bOK &= TestFalse(C.Name + TEXT(": save refuses newer primary"), Reader.Save(Dir));
                bOK &= TestEqual(C.Name + TEXT(": pending XP not lost in memory"), Reader.Get(TEXT("xp")), int64(85));
            }
            else
            {
                bOK &= TestTrue(C.Name + TEXT(": startup becomes read-only"),
                    Reader.Load(Dir) == FRixeCareerSave::ELoadResult::NewerVersionReadOnly);
                bOK &= TestEqual(C.Name + TEXT(": old backup not loaded as current progression"), Reader.Get(TEXT("xp")), int64(0));
            }
            bOK &= TestTrue(C.Name + TEXT(": career remains read-only"), Reader.bReadOnly);
            bOK &= TestTrue(C.Name + TEXT(": future main byte-for-byte unchanged"),
                !FutureBefore.IsEmpty() && ReadBytes(Main) == FutureBefore);
            bOK &= TestTrue(C.Name + TEXT(": existing older backup also unchanged"),
                !BeforeBackup.IsEmpty() && ReadBytes(Backup) == BeforeBackup);
            TArray<FString> Corrupt;
            IFileManager::Get().FindFiles(Corrupt, *FPaths::Combine(Dir, TEXT("Career.corrupt-*")), true, false);
            bOK &= TestTrue(C.Name + TEXT(": future main not moved aside as corruption"), Corrupt.IsEmpty());
        }

        // A missing primary must not turn a future backup into writable empty progression.
        const FString BackupDir = FPaths::Combine(Root, C.Name + TEXT("-backup-only"));
        const FString OnlyBackup = FPaths::Combine(BackupDir, TEXT("Career.bak"));
        if (!TestTrue(C.Name + TEXT(": synthetic future backup without primary"), WriteFixture(OnlyBackup))) return false;
        const TArray<uint8> BackupBefore = ReadBytes(OnlyBackup);
        FRixeCareerSave BackupReader;
        bOK &= TestTrue(C.Name + TEXT(": missing primary plus future backup is read-only"),
            BackupReader.Load(BackupDir) == FRixeCareerSave::ELoadResult::NewerVersionReadOnly && BackupReader.bReadOnly);
        bOK &= TestFalse(C.Name + TEXT(": no replacement primary written"),
            IFileManager::Get().FileExists(*FPaths::Combine(BackupDir, TEXT("Career.txt"))));
        bOK &= TestTrue(C.Name + TEXT(": future backup remains intact"), ReadBytes(OnlyBackup) == BackupBefore);
    }

    // Unknown bounded damage still uses the normal recovery route; no broader
    // change to recovery of valid v1 data is intended.
    const FString DamagedDir = FPaths::Combine(Root, TEXT("OrdinaryDamage"));
    FRixeCareerSave Seed;
    if (!TestTrue(TEXT("seed ordinary recovery"),
        Seed.Add(TEXT("xp"), 70) && Seed.Save(DamagedDir) && Seed.Add(TEXT("xp"), 10) && Seed.Save(DamagedDir)
        && RixeSaveFile::WriteText(FPaths::Combine(DamagedDir, TEXT("Career.txt")), TEXT("damaged")))) return false;
    FRixeCareerSave Recovered;
    bOK &= TestTrue(TEXT("ordinary damage still recovers valid backup"),
        Recovered.Load(DamagedDir) == FRixeCareerSave::ELoadResult::RecoveredFromBackup && Recovered.Get(TEXT("xp")) == 70);
    UE_LOG(LogTemp, Display, TEXT("DOT_CAREER_FUTURE_PRIMARY_DIR=%s"), *Root);
    return bOK;
}
#endif
