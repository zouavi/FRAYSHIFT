// Automation test for the storage of the custom loading-screen image (spec 72).
#include "RixeLoadingScreenSubsystem.h"
#include "RixeLoadingScreenPanel.h"

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "HAL/FileManager.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"
#include "Misc/SecureHash.h"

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
	const FString Digest=FSHA1::HashBuffer(Png.GetData(),Png.Num()).ToString();
	TestTrue(TEXT("Official payload exact digest"), URixeLoadingScreenSubsystem::ReadImage(PngPath, Read, Error, Png.Num(), *Digest));
	TestFalse(TEXT("Official payload wrong size"), URixeLoadingScreenSubsystem::ReadImage(PngPath, Read, Error, Png.Num()+1, *Digest));
	TestFalse(TEXT("Official payload wrong digest"), URixeLoadingScreenSubsystem::ReadImage(PngPath, Read, Error, Png.Num(), TEXT("0000000000000000000000000000000000000000")));

	URixeLoadingScreenSubsystem* Screen = NewObject<URixeLoadingScreenSubsystem>(NewObject<UGameInstance>(GEngine));
	Screen->SetRootForTests(Root);
	TestTrue(TEXT("Read again"), URixeLoadingScreenSubsystem::ReadImage(PngPath, Read, Error));
	Screen->SetCandidate(Read);
	TestFalse(TEXT("Preview saves nothing"), FPaths::FileExists(Screen->ImagePath()));
	TestNotNull(TEXT("Candidate displayed in preview"), Screen->GetPreviewTexture());
	TestTrue(TEXT("Preview uses candidate"), Screen->GetPreviewTexture() == Screen->GetShownTexture());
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
	TestEqual(TEXT("Custom preview zoom kept"), Screen->GetPreviewFraming().Zoom, 2.f, 0.001f);

	const FString FramingFile = FPaths::ChangeExtension(Screen->ImagePath(), TEXT("txt"));
	FFileHelper::SaveStringToFile(TEXT("0.9;2.0;0;0") + FString::ChrN(2048, TEXT(' ')), *FramingFile);
	Screen->Refresh();
	TestEqual(TEXT("A framing file too large gives the default"), Screen->GetFraming().Zoom, 1.f, 0.001f);

	TestTrue(TEXT("Removed"), Screen->RemoveImage());
	TestFalse(TEXT("Stored copy gone"), FPaths::FileExists(Screen->ImagePath()));
	TestNull(TEXT("No custom background"), Screen->GetShownTexture());
	TestEqual(TEXT("Default zoom"), Screen->GetFraming().Zoom, 1.f, 0.001f);
	FRixeLoadingFraming CustomFraming;
	CustomFraming.Zoom = 2.f;
	Screen->SetFraming(CustomFraming);
	TestEqual(TEXT("Default preview uses default zoom"), Screen->GetPreviewFraming().Zoom, 1.f, 0.001f);

	Files.DeleteDirectory(*Root, false, true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeLoadingDestinationTest, "RIXE.LoadingScreen.Destination",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeLoadingDestinationTest::RunTest(const FString&)
{
	TestTrue(TEXT("Known arena package"), RixeLoadingMapFor(TEXT("/Game/Variant_Shooter/Lvl_ArenaShooter"))==ERixeLoadingMap::Arena);
	TestTrue(TEXT("Known depot with URL options"), RixeLoadingMapFor(TEXT("/Game/Rixe/Maps/Lvl_RixeDepot?Name=private"))==ERixeLoadingMap::Depot);
	TestTrue(TEXT("Known estuary"), RixeLoadingMapFor(TEXT("/Game/Rixe/Maps/Lvl_RixeEstuaire"))==ERixeLoadingMap::Estuaire);
	TestTrue(TEXT("Known range"), RixeLoadingMapFor(TEXT("Lvl_RixeRange"))==ERixeLoadingMap::Range);
	TestTrue(TEXT("Unknown map"), RixeLoadingMapFor(TEXT("Unrecognized?Domination"))==ERixeLoadingMap::Unknown);
	TestTrue(TEXT("Wrong package path refused"), RixeLoadingMapFor(TEXT("/Game/Other/Lvl_RixeDepot"))==ERixeLoadingMap::Unknown);
	TestTrue(TEXT("Partial match refused"), RixeLoadingMapFor(TEXT("NotLvl_RixeDepot"))==ERixeLoadingMap::Unknown);
	TestTrue(TEXT("Empty"), RixeLoadingMapFor(FString())==ERixeLoadingMap::Unknown);
	TestTrue(TEXT("Ordinary Arena load is ambiguous"), RixeLoadingMapForTravel(TEXT("Lvl_ArenaShooter"),false,false)==ERixeLoadingMap::Unknown);
	TestTrue(TEXT("Ordinary Depot load is ambiguous"), RixeLoadingMapForTravel(TEXT("Lvl_RixeDepot"),false,false)==ERixeLoadingMap::Unknown);
	TestTrue(TEXT("Unambiguous training load"), RixeLoadingMapForTravel(TEXT("Lvl_RixeRange"),false,false)==ERixeLoadingMap::Range);
	TestTrue(TEXT("Seamless Arena start"), RixeLoadingMapForTravel(TEXT("Lvl_ArenaShooter"),true,false)==ERixeLoadingMap::Arena);
	TestTrue(TEXT("Seamless Depot start"), RixeLoadingMapForTravel(TEXT("Lvl_RixeDepot"),true,false)==ERixeLoadingMap::Depot);
	TestTrue(TEXT("Seamless return is generic"), RixeLoadingMapForTravel(TEXT("Lvl_RixeDepot"),true,true)==ERixeLoadingMap::Unknown);
	TestTrue(TEXT("Estuary illustration destination"), RixeLoadingMapForTravel(TEXT("Lvl_RixeEstuaire"),false,false)==ERixeLoadingMap::Estuaire);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeLoadingArtSelectionTest, "RIXE.LoadingScreen.ArtSelection",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeLoadingArtSelectionTest::RunTest(const FString&)
{
	URixeLoadingScreenSubsystem* Screen=NewObject<URixeLoadingScreenSubsystem>(NewObject<UGameInstance>(GEngine));
	UTexture2D* Default=NewObject<UTexture2D>();
	UTexture2D* Personal=NewObject<UTexture2D>();
	UTexture2D* Arena=NewObject<UTexture2D>();
	UTexture2D* Depot=NewObject<UTexture2D>();
	UTexture2D* Estuaire=NewObject<UTexture2D>();
	Screen->OfficialArt=Default;
	Screen->MapArt.SetNum(3);
	Screen->MapArt[0]=Arena;
	Screen->MapArt[1]=Depot;
	Screen->MapArt[2]=Estuaire;
	const FString ArenaPath=TEXT("/Game/Variant_Shooter/Lvl_ArenaShooter");
	const FString DepotPath=TEXT("Lvl_RixeDepot");
	const FString EstuairePath=TEXT("/Game/Rixe/Maps/Lvl_RixeEstuaire");
	TestTrue(TEXT("Ultra Arena"),Screen->SelectTravelTexture(ArenaPath,true)==Arena);
	TestTrue(TEXT("Ultra Depot"),Screen->SelectTravelTexture(DepotPath,true)==Depot);
	TestTrue(TEXT("Ultra Estuaire"),Screen->SelectTravelTexture(EstuairePath,true)==Estuaire);
	TestTrue(TEXT("Lower preset fallback"),Screen->SelectTravelTexture(ArenaPath,false)==Default);
	TestTrue(TEXT("Unknown destination fallback"),Screen->SelectTravelTexture(TEXT("/Game/Other/Lvl_RixeDepot"),true)==Default);
	TestTrue(TEXT("Range fallback"),Screen->SelectTravelTexture(TEXT("Lvl_RixeRange"),true)==Default);
	Screen->MapArt[1]=nullptr;
	TestTrue(TEXT("Missing or pending art fallback"),Screen->SelectTravelTexture(DepotPath,true)==Default);
	Screen->Current=Personal;
	TestTrue(TEXT("Personal wins on Ultra"),Screen->SelectTravelTexture(ArenaPath,true)==Personal);
	TestTrue(TEXT("Personal wins on lower preset"),Screen->SelectTravelTexture(EstuairePath,false)==Personal);
	Screen->Current=nullptr;
	Screen->CancelMapArt();
	TestTrue(TEXT("Cancelled cache fallback"),Screen->SelectTravelTexture(EstuairePath,true)==Default);
	return true;
}

#endif
