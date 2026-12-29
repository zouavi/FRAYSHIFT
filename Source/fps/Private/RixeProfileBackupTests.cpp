// Regression coverage of backup write failures on disposable local profiles.
#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/GameInstance.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformFileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "RixeLocalProfileSubsystem.h"
#include "RixeMatchHistory.h"
#include "UObject/Package.h"

namespace
{
    FString BackupTestRoot(const TCHAR* Case)
    {
        return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("RixeSaveTest"), Case,
            FGuid::NewGuid().ToString(EGuidFormats::Digits));
    }

    TArray<uint8> BackupTestRead(const FString& Path)
    {
        TArray<uint8> Bytes;
        FFileHelper::LoadFileToArray(Bytes, *Path);
        return Bytes;
    }

    URixeLocalProfileSubsystem* BackupTestProfile(const FString& Root)
    {
        URixeLocalProfileSubsystem* Profile = NewObject<URixeLocalProfileSubsystem>(NewObject<UGameInstance>(GetTransientPackage()));
        Profile->SetSavedRootForTests(Root);
        Profile->ReloadFromDisk();
        return Profile;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeProfileBackupFailureTest, "RIXE.Save.ProfileBackupFailure",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeProfileBackupFailureTest::RunTest(const FString& Parameters)
{
#if PLATFORM_WINDOWS
    const FString Root = BackupTestRoot(TEXT("ProfileBackupFailure"));
    const FString Dir = FPaths::Combine(Root, TEXT("RixeLocal"));
    URixeLocalProfileSubsystem* P = BackupTestProfile(Root);
    FString Note;
    const FString IdA = TEXT("0123456789abcdef0123456789abcdef");
    const FString IdB = TEXT("fedcba9876543210fedcba9876543210");
    const FString IdC = TEXT("1234567890abcdef1234567890abcdef");
    const FString IdD = TEXT("aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa");
    if (!TestTrue(TEXT("seed friend list"), P->AddFriend(TEXT("Alpha"), IdA, Note) && P->AddFriend(TEXT("Beta"), IdB, Note))
        || !TestTrue(TEXT("seed pseudonym"), P->SetPseudonym(TEXT("Alpha"), Note) && P->SetPseudonym(TEXT("Beta"), Note))
        || !TestTrue(TEXT("seed servers"), P->AddServer(TEXT("Alpha"), TEXT("203.0.113.1"), Note)
            && P->AddServer(TEXT("Beta"), TEXT("203.0.113.2"), Note)))
    {
        return false;
    }

    auto CheckBlocked = [this, &Dir](const FString& FileStem, auto Operation, auto InMemoryUnchanged, auto RetryUpdated)
    {
        const FString Main = FPaths::Combine(Dir, FileStem + TEXT(".txt"));
        const FString Backup = FPaths::Combine(Dir, FileStem + TEXT(".bak"));
        const TArray<uint8> MainBefore = BackupTestRead(Main);
        const TArray<uint8> BackupBefore = BackupTestRead(Backup);
        TUniquePtr<IFileHandle> Lock(FPlatformFileManager::Get().GetPlatformFile().OpenRead(*Backup));
        if (!TestTrue(FileStem + TEXT(": backup locked"), Lock.IsValid()))
        {
            return false;
        }
        TestFalse(FileStem + TEXT(": refused while previous backup is blocked"), Operation());
        TestTrue(FileStem + TEXT(": main bytes unchanged"), BackupTestRead(Main) == MainBefore);
        TestTrue(FileStem + TEXT(": backup bytes unchanged"), BackupTestRead(Backup) == BackupBefore);
        TestTrue(FileStem + TEXT(": memory unchanged"), InMemoryUnchanged());
        Lock.Reset();
        TestTrue(FileStem + TEXT(": retry works"), Operation());
        TestTrue(FileStem + TEXT(": backup now contains former main"), BackupTestRead(Backup) == MainBefore);
        TestTrue(FileStem + TEXT(": new state recorded"), RetryUpdated());
        return true;
    };

    bool bOK = CheckBlocked(TEXT("Pseudonym"), [&](){ return P->SetPseudonym(TEXT("Gamma"), Note); },
        [&](){ return P->GetPseudonym() == TEXT("Beta"); }, [&](){ return P->GetPseudonym() == TEXT("Gamma"); });
    bOK &= CheckBlocked(TEXT("Servers"), [&](){ return P->AddServer(TEXT("Gamma"), TEXT("203.0.113.3"), Note); },
        [&](){ return P->GetServers().Num() == 2; }, [&](){ return P->GetServers().Num() == 3; });
    bOK &= CheckBlocked(TEXT("Friends"), [&](){ return P->AddFriend(TEXT("Gamma"), IdC, Note); },
        [&](){ return !P->IsFriendId(IdC); }, [&](){ return P->IsFriendId(IdC); });

    // A blocked identity backup must prevent changes to the friend list as well.
    const FString Friends = FPaths::Combine(Dir, TEXT("Friends.txt"));
    const TArray<uint8> FriendsBefore = BackupTestRead(Friends);
    bOK &= CheckBlocked(TEXT("Profile"), [&](){ return P->AddFriend(TEXT("Delta"), IdD, Note); },
        [&](){ return !P->IsFriendId(IdD) && BackupTestRead(Friends) == FriendsBefore; },
        [&](){ return P->IsFriendId(IdD) && BackupTestRead(Friends) != FriendsBefore; });
    return bOK;
#else
    return true;
#endif
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeMatchBackupFailureTest, "RIXE.Matches.BackupFailure",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeMatchBackupFailureTest::RunTest(const FString& Parameters)
{
#if PLATFORM_WINDOWS
    const FString Dir = BackupTestRoot(TEXT("MatchBackupFailure"));
    const FString Main = FRixeMatchHistory::FilePath(Dir);
    const FString Backup = FPaths::Combine(Dir, TEXT("Matches.bak"));
    FRixeMatchHistory History;
    FRixeMatchRecord M;
    M.EndedUtc = FDateTime(2026, 12, 20, 18, 30, 5);
    M.GameVersion = TEXT("1.0");
    M.Map = TEXT("Lvl_ArenaShooter");
    M.Seconds = 100;
    M.Kills = 1;
    History.Add(M);
    if (!TestTrue(TEXT("first snapshot"), History.Save(Dir))) return false;
    const TArray<uint8> First = BackupTestRead(Main);
    M.Kills = 2;
    History.Add(M);
    if (!TestTrue(TEXT("second snapshot"), History.Save(Dir))) return false;
    const TArray<uint8> Second = BackupTestRead(Main);
    if (!TestTrue(TEXT("backup holds first snapshot"), BackupTestRead(Backup) == First && Second != First)) return false;
    TUniquePtr<IFileHandle> Lock(FPlatformFileManager::Get().GetPlatformFile().OpenRead(*Backup));
    if (!TestTrue(TEXT("match backup locked"), Lock.IsValid())) return false;
    M.Kills = 3;
    History.Add(M);
    TestFalse(TEXT("match save refused if backup cannot be kept"), History.Save(Dir));
    TestTrue(TEXT("match main unchanged"), BackupTestRead(Main) == Second);
    TestTrue(TEXT("match backup unchanged"), BackupTestRead(Backup) == First);
    TestEqual(TEXT("pending row stays in memory"), History.Rows.Num(), 3);
    Lock.Reset();
    TestTrue(TEXT("match retry"), History.Save(Dir));
    TestTrue(TEXT("match backup holds previous snapshot"), BackupTestRead(Backup) == Second);
    FRixeMatchHistory Read;
    Read.Load(Dir, false);
    TestEqual(TEXT("three rows on disk"), Read.Rows.Num(), 3);
#endif
    return true;
}
#endif
