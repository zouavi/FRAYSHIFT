// Automation tests for the loading-screen image checks (spec 72).
#include "RixeLoadingImage.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	TArray<uint8> RixeTestPng(uint32 Width, uint32 Height)
	{
		TArray<uint8> B = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n', 0, 0, 0, 13, 'I', 'H', 'D', 'R' };
		for (const uint32 V : { Width, Height })
		{
			B.Append({ uint8(V >> 24), uint8(V >> 16), uint8(V >> 8), uint8(V) });
		}
		return B;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeLoadingImageCheckTest, "RIXE.LoadingScreen.FileChecks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeLoadingImageCheckTest::RunTest(const FString&)
{
	using namespace RixeLoadingImage;
	FIntPoint Size;
	TestTrue(TEXT("PNG accepted"), Check(RixeTestPng(1920, 1080), Size) == EProblem::None);
	TestTrue(TEXT("PNG size read"), Size == FIntPoint(1920, 1080));

	// APP0 segment of 4 bytes, then a baseline frame of 800 x 600.
	const TArray<uint8> Jpeg = { 0xFF, 0xD8, 0xFF, 0xE0, 0, 4, 0, 0, 0xFF, 0xC0, 0, 17, 8, 0x02, 0x58, 0x03, 0x20, 3, 1, 0x22 };
	TestTrue(TEXT("JPEG accepted"), Check(Jpeg, Size) == EProblem::None);
	TestTrue(TEXT("JPEG size read"), Size == FIntPoint(800, 600));

	TestTrue(TEXT("Empty refused"), Check(TArray<uint8>(), Size) == EProblem::Format);
	TestTrue(TEXT("Text refused"), Check(TArray<uint8>{ 'h', 'e', 'l', 'l', 'o' }, Size) == EProblem::Format);
	TestTrue(TEXT("Cut JPEG refused"), Check(TArray<uint8>{ 0xFF, 0xD8, 0xFF, 0xE0, 0, 4 }, Size) == EProblem::Format);
	TestTrue(TEXT("Too small refused"), Check(RixeTestPng(32, 1080), Size) == EProblem::Dimensions);
	TestTrue(TEXT("Too wide refused"), Check(RixeTestPng(20000, 1080), Size) == EProblem::Dimensions);
	TestTrue(TEXT("Huge value refused"), Check(RixeTestPng(0xFFFFFFFFu, 1080), Size) == EProblem::Dimensions);
	TArray<uint8> Heavy = RixeTestPng(1920, 1080);
	Heavy.SetNumZeroed(MaxBytes + 1);
	TestTrue(TEXT("Too big refused"), Check(Heavy, Size) == EProblem::TooBig);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeLoadingImageCoverTest, "RIXE.LoadingScreen.Framing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeLoadingImageCoverTest::RunTest(const FString&)
{
	using namespace RixeLoadingImage;
	const FVector2f Screen(1920.f, 1080.f);
	const FBox2f Wide = CoverUV(FVector2f(3840.f, 1080.f), Screen, 1.f, FVector2f::ZeroVector);
	TestEqual(TEXT("Wide image keeps half its width"), Wide.GetSize().X, 0.5f, 0.001f);
	TestEqual(TEXT("Wide image is centred"), Wide.Min.X, 0.25f, 0.001f);
	const FBox2f Tall = CoverUV(FVector2f(1080.f, 1920.f), Screen, 1.f, FVector2f(0.f, -1.f));
	TestEqual(TEXT("Tall image keeps its width"), Tall.GetSize().X, 1.f, 0.001f);
	TestEqual(TEXT("Pan up shows the top"), Tall.Min.Y, 0.f, 0.001f);
	const FBox2f Zoomed = CoverUV(Screen, Screen, 100.f, FVector2f(5.f, 5.f));
	TestEqual(TEXT("Zoom is clamped"), Zoomed.GetSize().X, 1.f / MaxZoom, 0.001f);
	TestEqual(TEXT("Pan is clamped inside the image"), Zoomed.Max.X, 1.f, 0.001f);
	return true;
}

#endif
