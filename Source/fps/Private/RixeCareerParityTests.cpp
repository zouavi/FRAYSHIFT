// Exports disposable, synthetic saves through the real writer for the standalone Rust pilot.
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "RixeCareerSave.h"
#include "RixeSaveFile.h"
#include "RixeSecureExport.h"

namespace RixeCareerParity
{
	TArray<uint8> Utf8Bytes(const FString& Text)
	{
		const FTCHARToUTF8 Utf8(*Text);
		return TArray<uint8>(reinterpret_cast<const uint8*>(Utf8.Get()), Utf8.Length());
	}

	/** Body followed by a valid checksum line, whatever the format of the body. */
	FString Frame(const FString& Body)
	{
		const TArray<uint8> Bytes = Utf8Bytes(Body);
		uint8 Hash[32];
		RixeSecureExport::Sha256(Bytes.GetData(), Bytes.Num(), Hash);
		return Body + TEXT("SHA256 ") + BytesToHex(Hash, 32).ToLower() + TEXT("\n");
	}

	struct FCase
	{
		const TCHAR* Name;
		TOptional<TArray<uint8>> Main;
		TOptional<TArray<uint8>> Backup;
		FRixeCareerSave::ELoadResult Expected;
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeCareerRustParityTest, "RIXE.Save.RustParity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeCareerRustParityTest::RunTest(const FString& Parameters)
{
	const FString Root = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(),
		TEXT("RixeCareerParity"), FGuid::NewGuid().ToString(EGuidFormats::Digits)));
	const FString Populated = FPaths::Combine(Root, TEXT("populated"));
	const FString Empty = FPaths::Combine(Root, TEXT("empty"));
	const FString Truncated = FPaths::Combine(Root, TEXT("truncated"), TEXT("Career.txt"));
	const FString Future = FPaths::Combine(Root, TEXT("future"), TEXT("Career.txt"));
	const FString Main = FPaths::Combine(Populated, TEXT("Career.txt"));
	const FString Backup = FPaths::Combine(Populated, TEXT("Career.bak"));

	FRixeCareerSave Writer;
	bool bGood = TestTrue(TEXT("Add initial XP"), Writer.Add(TEXT("xp"), 70));
	bGood &= TestTrue(TEXT("Write first career snapshot"), Writer.Save(Populated));
	bGood &= TestTrue(TEXT("Add progression"), Writer.Add(TEXT("xp"), 10));
	for (int32 Index = 0; Index < 31; ++Index)
	{
		bGood &= TestTrue(TEXT("Add test counter"), Writer.Add(FString::Printf(TEXT("stat.%02d"), Index), Index));
	}
	bGood &= TestTrue(TEXT("Write progressed snapshot with backup"), Writer.Save(Populated));
	FRixeCareerSave EmptyWriter;
	bGood &= TestTrue(TEXT("Write empty career"), EmptyWriter.Save(Empty));
	FString PopulatedText;
	if (!TestTrue(TEXT("Read generated career"), FFileHelper::LoadFileToString(PopulatedText, *Main)) || !bGood)
	{
		return false;
	}
	bGood &= TestTrue(TEXT("Write truncated copy"), RixeSaveFile::WriteText(Truncated, PopulatedText.LeftChop(12)));
	bGood &= TestTrue(TEXT("Write future copy"), RixeSaveFile::WriteText(Future, TEXT("RIXE-CAREER 99\nfuture\nSHA256 0\n")));

	auto Check = [this, &bGood](const FString& Path, bool bValid, int32 Version, const TMap<FString, int64>& Expected)
	{
		FString Text;
		TMap<FString, int64> Counters;
		int32 ActualVersion = 0;
		const FString Label = FPaths::GetCleanFilename(FPaths::GetPath(Path)) + TEXT("/") + FPaths::GetCleanFilename(Path);
		if (!TestTrue(Label + TEXT(": readable"), FFileHelper::LoadFileToString(Text, *Path)))
		{
			bGood = false;
			return;
		}
		bGood &= TestEqual(Label + TEXT(": valid"), FRixeCareerSave::Parse(Text, Counters, ActualVersion), bValid);
		bGood &= TestEqual(Label + TEXT(": version"), ActualVersion, Version);
		bGood &= TestEqual(Label + TEXT(": counter count"), Counters.Num(), Expected.Num());
		for (const TPair<FString, int64>& Counter : Expected)
		{
			const int64* Value = Counters.Find(Counter.Key);
			bGood &= TestTrue(Label + TEXT(": ") + Counter.Key, Value && *Value == Counter.Value);
		}
	};
	Check(Main, true, 1, Writer.Counters);
	Check(Backup, true, 1, {{TEXT("xp"), 70}});
	Check(FPaths::Combine(Empty, TEXT("Career.txt")), true, 1, {});
	Check(Truncated, false, 1, {});
	Check(Future, false, 99, {});
	FRixeCareerSave Reader;
	bGood &= TestTrue(TEXT("C++ loads a future copy read-only"),
		Reader.Load(FPaths::GetPath(Future), false) == FRixeCareerSave::ELoadResult::NewerVersionReadOnly && Reader.bReadOnly);

	// Older or hand-edited forms the game still reads, damaged files, and the choice between main file and backup.
	using namespace RixeCareerParity;
	using EResult = FRixeCareerSave::ELoadResult;
	const FString ValidBody = TEXT("RIXE-CAREER 1\nc\txp\t123\nc\tstat.MAX-0\t999999999999999999\nc\tleading\t00042\n");
	const TArray<uint8> Valid = Utf8Bytes(Frame(ValidBody));
	const TArray<uint8> Previous = Utf8Bytes(Frame(TEXT("RIXE-CAREER 1\nc\txp\t70\nc\tstat\t5\n")));
	const TArray<uint8> Newer = Utf8Bytes(Frame(TEXT("RIXE-CAREER 2\nfuture\n")));
	const TArray<uint8> Damaged = Utf8Bytes(TEXT("RIXE-CAREER 1\nc\txp\t9\nSHA256 0\n"));
	auto Oversized = [](const FString& Header)
	{
		return Utf8Bytes(Header + FString::ChrN(FRixeCareerSave::MaxFileBytes, TEXT('x')));
	};
	TArray<uint8> Utf8Bom = {0xEF, 0xBB, 0xBF};
	Utf8Bom.Append(Valid);
	TArray<uint8> Utf16Le = {0xFF, 0xFE};
	for (const uint8 Byte : Valid)	// ASCII only
	{
		Utf16Le.Add(Byte);
		Utf16Le.Add(0);
	}
	TArray<uint8> NoFinalNewline = Valid;
	NoFinalNewline.Pop();
	const FCase Cases[] = {
		{TEXT("canonical"), Valid, {}, EResult::Loaded},
		{TEXT("bom_utf8"), Utf8Bom, {}, EResult::Loaded},
		{TEXT("utf16le"), Utf16Le, {}, EResult::Loaded},
		{TEXT("crlf"), Utf8Bytes(Frame(ValidBody.Replace(TEXT("\n"), TEXT("\r\n")))), {}, EResult::Loaded},
		{TEXT("blank_lines"), Utf8Bytes(Frame(ValidBody + TEXT("\n\n"))), {}, EResult::Loaded},
		{TEXT("no_final_newline"), NoFinalNewline, {}, EResult::Loaded},
		{TEXT("version_01"), Utf8Bytes(Frame(ValidBody.Replace(TEXT("CAREER 1"), TEXT("CAREER 01")))), {}, EResult::Loaded},
		{TEXT("header_case"), Utf8Bytes(Frame(ValidBody.Replace(TEXT("RIXE-CAREER"), TEXT("rixe-career")))), {}, EResult::Loaded},
		{TEXT("negative"), Utf8Bytes(Frame(TEXT("RIXE-CAREER 1\nc\txp\t-1\n"))), {}, EResult::DamagedStartedEmpty},
		{TEXT("too_many_digits"), Utf8Bytes(Frame(TEXT("RIXE-CAREER 1\nc\txp\t1000000000000000000\n"))), {}, EResult::DamagedStartedEmpty},
		{TEXT("case_duplicate"), Utf8Bytes(Frame(TEXT("RIXE-CAREER 1\nc\txp\t1\nc\tXP\t2\n"))), {}, EResult::DamagedStartedEmpty},
		{TEXT("pair_neither"), {}, {}, EResult::NewCareer},
		{TEXT("pair_missing_main"), {}, Previous, EResult::RecoveredFromBackup},
		{TEXT("pair_damaged_main"), Damaged, Previous, EResult::RecoveredFromBackup},
		{TEXT("pair_old_format_backup"), Damaged, Utf16Le, EResult::RecoveredFromBackup},
		{TEXT("pair_oversize_old_main"), Oversized(TEXT("RIXE-CAREER 1\n")), Previous, EResult::RecoveredFromBackup},
		{TEXT("pair_both_damaged"), Damaged, Damaged, EResult::DamagedStartedEmpty},
		{TEXT("pair_only_damaged"), Damaged, {}, EResult::DamagedStartedEmpty},
		{TEXT("pair_future_main"), Newer, Previous, EResult::NewerVersionReadOnly},
		{TEXT("pair_oversize_future_main"), Oversized(TEXT("RIXE-CAREER 2\n")), Previous, EResult::NewerVersionReadOnly},
		{TEXT("pair_future_backup"), Valid, Newer, EResult::Loaded},
		{TEXT("pair_damaged_future_backup"), Damaged, Newer, EResult::NewerVersionReadOnly},
		{TEXT("pair_only_future_backup"), {}, Newer, EResult::NewerVersionReadOnly},
	};
	FString CaseReport = TEXT("schema=1\n");
	for (const FCase& Case : Cases)
	{
		const FString Dir = FPaths::Combine(Root, TEXT("compat"), Case.Name);
		const TPair<const TCHAR*, const TOptional<TArray<uint8>>*> Files[] = {
			{TEXT("Career.txt"), &Case.Main}, {TEXT("Career.bak"), &Case.Backup}};
		IFileManager::Get().MakeDirectory(*Dir, true);
		int32 Written = 0;
		for (const auto& File : Files)
		{
			if (File.Value->IsSet())
			{
				++Written;
				bGood &= TestTrue(FString(Case.Name) + TEXT(": write"), FFileHelper::SaveArrayToFile(File.Value->GetValue(), *FPaths::Combine(Dir, File.Key)));
			}
		}
		FRixeCareerSave Loaded;
		const EResult Result = Loaded.Load(Dir, false);
		bGood &= TestEqual(FString(Case.Name) + TEXT(": load result"), static_cast<int32>(Result), static_cast<int32>(Case.Expected));
		bGood &= TestTrue(FString(Case.Name) + TEXT(": read-only"), Loaded.bReadOnly);
		// A read-only load must leave the folder exactly as it was.
		TArray<FString> Found;
		IFileManager::Get().FindFiles(Found, *FPaths::Combine(Dir, TEXT("*")), true, true);
		bGood &= TestEqual(FString(Case.Name) + TEXT(": file count"), Found.Num(), Written);
		for (const auto& File : Files)
		{
			TArray<uint8> After;
			if (File.Value->IsSet())
			{
				bGood &= TestTrue(FString(Case.Name) + TEXT(": unchanged"),
					FFileHelper::LoadFileToArray(After, *FPaths::Combine(Dir, File.Key)) && After == File.Value->GetValue());
			}
		}
		CaseReport += FString::Printf(TEXT("case\t%s\t%d\t%d\n"), Case.Name, static_cast<int32>(Result), Loaded.Counters.Num());
		for (const TPair<FString, int64>& Counter : Loaded.Counters)
		{
			CaseReport += FString::Printf(TEXT("value\t%s\t%s\t%lld\n"), Case.Name, *Counter.Key, Counter.Value);
		}
	}
	CaseReport += TEXT("end\n");
	bGood &= TestTrue(TEXT("Write C++ load results"), RixeSaveFile::WriteText(FPaths::Combine(Root, TEXT("cpp-loads.tsv")), CaseReport));
	if (!bGood)
	{
		return false;
	}

	// Diagnostic timing only. Fresh outputs each call; warmed file cache, no writes, no bridge.
	constexpr int32 Iterations = 2000;
	auto MedianMicros = [&](bool bReadFile)
	{
		TArray<double> Batches;
		for (int32 Batch = 0; Batch < 5; ++Batch)
		{
			const double Start = FPlatformTime::Seconds();
			for (int32 Index = 0; Index < Iterations; ++Index)
			{
				FString FromDisk;
				TMap<FString, int64> Counters;
				int32 Version = 0;
				if ((bReadFile && !FFileHelper::LoadFileToString(FromDisk, *Main)) ||
					!FRixeCareerSave::Parse(bReadFile ? FromDisk : PopulatedText, Counters, Version) ||
					Version != 1 || Counters.Num() != Writer.Counters.Num())
				{
					return -1.0;
				}
			}
			Batches.Add((FPlatformTime::Seconds() - Start) * 1.0e6 / Iterations);
		}
		Batches.Sort();
		return Batches[2];
	};

	const double ParseMicros = MedianMicros(false);
	const double ReadParseMicros = MedianMicros(true);
	if (!TestTrue(TEXT("C++ timing samples completed"), ParseMicros >= 0.0 && ReadParseMicros >= 0.0))
	{
		return false;
	}
	const FString Report = FString::Printf(TEXT("schema=1\ncases=5\nparse_us=%.3f\nread_parse_us=%.3f\n"), ParseMicros, ReadParseMicros);
	if (!TestTrue(TEXT("Write final C++ result"), RixeSaveFile::WriteText(FPaths::Combine(Root, TEXT("cpp-result.txt")), Report)))
	{
		return false;
	}
	UE_LOG(LogTemp, Display, TEXT("RIXE_CAREER_PARITY_DIR=%s"), *Root);
	return true;
}

#endif
