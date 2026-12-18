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
