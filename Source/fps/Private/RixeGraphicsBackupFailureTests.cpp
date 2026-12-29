#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "HAL/PlatformFileManager.h"
#include "HAL/FileManager.h"
#include "RixeSaveFile.h"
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeGraphicsReadSafetyTest,
	"RIXE.GraphicsPresets.BoundedReadAndFormat",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeGraphicsReadSafetyTest::RunTest(const FString& Parameters)
{
	const FString Dir = FPaths::Combine(FPaths::AutomationTransientDir(), TEXT("RixeGraphicsReadSafety"),
		FGuid::NewGuid().ToString(EGuidFormats::Digits));
	IFileManager::Get().MakeDirectory(*Dir, true);
	auto Name = [&Dir](const TCHAR* Base) { return FPaths::Combine(Dir, Base); };
	auto Backup = [](const FString& Path) { return Path + TEXT(".bak"); };
	auto Bytes = [](const FString& Path)
	{
		TArray<uint8> Result;
		FFileHelper::LoadFileToArray(Result, *Path);
		return Result;
	};
	constexpr int32 Limit = 256 * 1024;
	FRixeGraphicsState State;
	State.SelectPreset(ERixeGraphicsPreset::Ultra);
	const FString Current = State.ToJson();
	FString Future = Current;
	TestEqual(TEXT("fixture changes only version"), Future.ReplaceInline(TEXT("\"Version\": 1"), TEXT("\"Version\": 2")), 1);
	FRixeGraphicsState Reader;
	TestTrue(TEXT("current schema retained"), Reader.FromJson(Current) && Reader.Preset == ERixeGraphicsPreset::Ultra);
	FString Legacy = Current;
	TestEqual(TEXT("legacy version absent"), Legacy.ReplaceInline(TEXT("\"Version\""), TEXT("\"LegacyField\"")), 1);
	TestTrue(TEXT("legacy version reads"), Reader.FromJson(Legacy));
	TestFalse(TEXT("future schema rejected"), Reader.FromJson(Future));
	TestTrue(TEXT("rejection doesn't change the selected preset"), Reader.Preset == ERixeGraphicsPreset::Ultra);
	FString UnknownVersion = Current;
	TestEqual(TEXT("fixture changes version type"), UnknownVersion.ReplaceInline(TEXT("\"Version\": 1"), TEXT("\"Version\": null")), 1);
	TestFalse(TEXT("explicit unknown schema type rejected"), Reader.FromJson(UnknownVersion));

	const FString MainFuture = Name(TEXT("future-main.json"));
	TestTrue(TEXT("future primary fixture"), RixeSaveFile::WriteText(MainFuture, Future));
	TestTrue(TEXT("known backup fixture"), RixeSaveFile::WriteText(Backup(MainFuture), Current));
	const auto FutureMainBefore = Bytes(MainFuture);
	const auto FutureMainBackupBefore = Bytes(Backup(MainFuture));
	TestFalse(TEXT("future primary not loaded"), Reader.Load(MainFuture));
	TestTrue(TEXT("future primary write locked"), Reader.bKeepFile);
	TestFalse(TEXT("load-and-save refuses future primary"), Reader.Save(MainFuture));
	TestFalse(TEXT("direct save without loading refuses future primary"), State.Save(MainFuture));
	TestTrue(TEXT("future primary preserved byte for byte"), Bytes(MainFuture) == FutureMainBefore);
	TestTrue(TEXT("backup preserved byte for byte"), Bytes(Backup(MainFuture)) == FutureMainBackupBefore);

	const FString BackupFuture = Name(TEXT("future-backup.json"));
	TestTrue(TEXT("known primary fixture"), RixeSaveFile::WriteText(BackupFuture, Current));
	TestTrue(TEXT("future backup fixture"), RixeSaveFile::WriteText(Backup(BackupFuture), Future));
	const auto BackupFutureBefore = Bytes(Backup(BackupFuture));
	const auto KnownMainBefore = Bytes(BackupFuture);
	TestTrue(TEXT("known primary still readable"), Reader.Load(BackupFuture));
	TestFalse(TEXT("future backup cannot be rotated away"), Reader.Save(BackupFuture));
	TestTrue(TEXT("both copies unchanged"), Bytes(BackupFuture) == KnownMainBefore && Bytes(Backup(BackupFuture)) == BackupFutureBefore);
	const FString MissingMain = Name(TEXT("missing-main.json"));
	TestTrue(TEXT("future-only backup fixture"), RixeSaveFile::WriteText(Backup(MissingMain), Future));
	TestFalse(TEXT("unknown backup cannot be recovered"), Reader.Load(MissingMain));
	TestFalse(TEXT("no new primary over future-only backup"), Reader.Save(MissingMain));
	TestFalse(TEXT("primary remains absent"), IFileManager::Get().FileExists(*MissingMain));
	TestTrue(TEXT("future-only backup unchanged"), Bytes(Backup(MissingMain)) == BackupFutureBefore);

	const FTCHARToUTF8 Utf8(*Current);
	if (!TestTrue(TEXT("normal JSON comfortably below the limit"), Utf8.Length() > 0 && Utf8.Length() < Limit)) { return false; }
	TArray<uint8> Bounded(reinterpret_cast<const uint8*>(Utf8.Get()), Utf8.Length());
	Bounded.AddUninitialized(Limit - Bounded.Num());
	FMemory::Memset(Bounded.GetData() + Utf8.Length(), ' ', Limit - Utf8.Length());
	const FString Boundary = Name(TEXT("boundary.json"));
	TestTrue(TEXT("fixture exactly at limit"), FFileHelper::SaveArrayToFile(Bounded, *Boundary));
	TestTrue(TEXT("known JSON at limit reads"), Reader.Load(Boundary));
	Bounded.Add(' ');
	const FString OversizeMain = Name(TEXT("oversize-main.json"));
	TestTrue(TEXT("oversized primary fixture"), FFileHelper::SaveArrayToFile(Bounded, *OversizeMain));
	FString Probe;
	bool bTooLarge = false;
	TArray<uint8> Raw;
	Raw.Add(42);
	TestFalse(TEXT("bounded reader refuses oversized content"), RixeSaveFile::ReadText(OversizeMain, Limit, Probe, bTooLarge, &Raw));
	TestTrue(TEXT("oversized reader only returns a prefix and no raw data"), bTooLarge && Probe.Len() <= 64 && Raw.IsEmpty());
	TestFalse(TEXT("oversized primary refused"), Reader.Load(OversizeMain));
	TestFalse(TEXT("oversized primary is not replaced"), State.Save(OversizeMain));
	TestTrue(TEXT("oversized primary unchanged"), Bytes(OversizeMain) == Bounded);
	const FString OversizeBackup = Name(TEXT("oversize-backup.json"));
	TestTrue(TEXT("known primary fixture"), RixeSaveFile::WriteText(OversizeBackup, Current));
	TestTrue(TEXT("oversized backup fixture"), FFileHelper::SaveArrayToFile(Bounded, *Backup(OversizeBackup)));
	TestTrue(TEXT("primary still readable"), Reader.Load(OversizeBackup));
	TestFalse(TEXT("oversized backup not rotated away"), Reader.Save(OversizeBackup));
	TestTrue(TEXT("oversized backup unchanged"), Bytes(Backup(OversizeBackup)) == Bounded);
	TestTrue(TEXT("primary unchanged"), Bytes(OversizeBackup) == KnownMainBefore);

	const FString Encoding = Name(TEXT("utf16-main.json"));
	TestTrue(TEXT("UTF16 fixture"), FFileHelper::SaveStringToFile(Current, *Encoding, FFileHelper::EEncodingOptions::ForceUnicode));
	const auto EncodingBefore = Bytes(Encoding);
	TestTrue(TEXT("UTF16 legacy read"), Reader.Load(Encoding));
	Reader.SelectPreset(ERixeGraphicsPreset::Performance);
	TestTrue(TEXT("normal save rotates UTF16 snapshot"), Reader.Save(Encoding));
	TestTrue(TEXT("backup retains exact original bytes and BOM"), Bytes(Backup(Encoding)) == EncodingBefore);
	TestTrue(TEXT("new state readable"), State.Load(Encoding) && State.Preset == ERixeGraphicsPreset::Performance);

	IFileManager::Get().DeleteDirectory(*Dir, false, true);
	return true;
}
#endif
