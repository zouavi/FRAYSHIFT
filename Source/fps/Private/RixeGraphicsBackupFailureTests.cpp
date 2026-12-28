#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformFileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "RixeGraphicsPresets.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeGraphicsBackupFailureTest,
	"RIXE.GraphicsPresets.BackupFailure",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeGraphicsBackupFailureTest::RunTest(const FString& Parameters)
{
#if PLATFORM_WINDOWS
	const FString Dir = FPaths::Combine(FPaths::AutomationTransientDir(), TEXT("RixeGraphicsBackupFailure"),
		FGuid::NewGuid().ToString(EGuidFormats::Digits));
	const FString Main = FPaths::Combine(Dir, TEXT("graphics.json"));
	const FString Backup = Main + TEXT(".bak");
	FRixeGraphicsState S;
	S.SelectPreset(ERixeGraphicsPreset::Balanced);
	if (!TestTrue(TEXT("first snapshot"), S.Save(Main))) return false;
	S.SelectPreset(ERixeGraphicsPreset::Performance);
	if (!TestTrue(TEXT("second snapshot"), S.Save(Main))) return false;
	TArray<uint8> MainBefore, BackupBefore;
	if (!TestTrue(TEXT("read valid snapshots"), FFileHelper::LoadFileToArray(MainBefore, *Main) &&
		FFileHelper::LoadFileToArray(BackupBefore, *Backup))) return false;
	TestTrue(TEXT("distinct snapshots"), MainBefore != BackupBefore);
	TUniquePtr<IFileHandle> Lock(FPlatformFileManager::Get().GetPlatformFile().OpenRead(*Backup));
	if (!TestTrue(TEXT("lock the backup against replacement"), Lock.IsValid())) return false;
	S.SelectPreset(ERixeGraphicsPreset::Ultra);
	TestFalse(TEXT("save must report backup failure"), S.Save(Main));
	TArray<uint8> MainAfter, BackupAfter;
	TestTrue(TEXT("valid main not overwritten"), FFileHelper::LoadFileToArray(MainAfter, *Main) && MainAfter == MainBefore);
	TestTrue(TEXT("old valid backup kept"), FFileHelper::LoadFileToArray(BackupAfter, *Backup) && BackupAfter == BackupBefore);
	Lock.Reset();
	TestTrue(TEXT("retry works"), S.Save(Main));
	TestTrue(TEXT("backup now equals previous main"), FFileHelper::LoadFileToArray(BackupAfter, *Backup) && BackupAfter == MainBefore);
	FRixeGraphicsState L;
	TestTrue(TEXT("Ultra choice persisted after retry"), L.Load(Main) && L.Preset == ERixeGraphicsPreset::Ultra);
#endif
	return true;
}
#endif
