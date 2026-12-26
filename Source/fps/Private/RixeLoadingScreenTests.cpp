// Automation test for the storage of the custom loading-screen image (spec 72).
#include "RixeLoadingScreenSubsystem.h"

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "HAL/FileManager.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeLoadingStorageTest, "RIXE.LoadingScreen.Storage",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeLoadingStorageTest::RunTest(const FString&)
{
	const FString Root = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectIntermediateDir(),
		TEXT("RixeTests"), FGuid::NewGuid().ToString()));
	IFileManager& Files = IFileManager::Get();
	Files.MakeDirectory(*Root, true);

	// A 4000 x 1000 PNG: wider than what is kept in memory.
	FImage Source;
	Source.Init(4000, 1000, ERawImageFormat::BGRA8, EGammaSpace::sRGB);
	FMemory::Memset(Source.RawData.GetData(), 0x80, Source.RawData.Num());
	TArray64<uint8> Png;
	TestTrue(TEXT("Test PNG built"), FImageUtils::CompressImage(Png, TEXT("png"), Source));
	const FString PngPath = FPaths::Combine(Root, TEXT("photo.png"));
	FFileHelper::SaveArrayToFile(Png, *PngPath);

	FImage Read;
	FText Error;
	TestTrue(TEXT("Image read"), URixeLoadingScreenSubsystem::ReadImage(PngPath, Read, Error));
	TestEqual(TEXT("Downscaled width"), Read.SizeX, 2560);
	TestEqual(TEXT("Proportions kept"), Read.SizeY, 640);

	const FString FakePath = FPaths::Combine(Root, TEXT("fake.jpg"));
	FFileHelper::SaveStringToFile(TEXT("not an image"), *FakePath);
	TestFalse(TEXT("Fake image refused"), URixeLoadingScreenSubsystem::ReadImage(FakePath, Read, Error));
	TestFalse(TEXT("A reason is given"), Error.IsEmpty());
	TestFalse(TEXT("Missing file refused"), URixeLoadingScreenSubsystem::ReadImage(Root / TEXT("none.png"), Read, Error));

	URixeLoadingScreenSubsystem* Screen = NewObject<URixeLoadingScreenSubsystem>(NewObject<UGameInstance>(GEngine));
	Screen->SetRootForTests(Root);
	TestTrue(TEXT("Read again"), URixeLoadingScreenSubsystem::ReadImage(PngPath, Read, Error));
	Screen->SetCandidate(Read);
	TestFalse(TEXT("Preview saves nothing"), FPaths::FileExists(Screen->ImagePath()));
	TestTrue(TEXT("Confirmed"), Screen->Confirm());
	TestTrue(TEXT("Stored"), FPaths::FileExists(Screen->ImagePath()));
	TestTrue(TEXT("Player's file untouched"), Files.FileSize(*PngPath) == Png.Num());

	FRixeLoadingFraming Framing;
	Framing.Veil = 5.f;
	Framing.Zoom = 2.f;
	Screen->SetFraming(Framing);
	Screen->SaveFraming();
	Screen->SetFraming(FRixeLoadingFraming());
	Screen->Refresh();
	TestEqual(TEXT("Veil clamped and kept"), Screen->GetFraming().Veil, 0.9f, 0.001f);
	TestEqual(TEXT("Zoom kept"), Screen->GetFraming().Zoom, 2.f, 0.001f);

	const FString FramingFile = FPaths::ChangeExtension(Screen->ImagePath(), TEXT("txt"));
	FFileHelper::SaveStringToFile(TEXT("0.9;2.0;0;0") + FString::ChrN(2048, TEXT(' ')), *FramingFile);
	Screen->Refresh();
	TestEqual(TEXT("A framing file too large gives the default"), Screen->GetFraming().Zoom, 1.f, 0.001f);

	TestTrue(TEXT("Removed"), Screen->RemoveImage());
	TestFalse(TEXT("Stored copy gone"), FPaths::FileExists(Screen->ImagePath()));
	TestNull(TEXT("Default background"), Screen->GetShownTexture());
	TestEqual(TEXT("Default zoom"), Screen->GetFraming().Zoom, 1.f, 0.001f);

	Files.DeleteDirectory(*Root, false, true);
	return true;
}

#endif
