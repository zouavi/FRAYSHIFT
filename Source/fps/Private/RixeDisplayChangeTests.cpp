// Automation tests of the display attempts (no window is changed).
// Run: UnrealEditor-Cmd fps.uproject -ExecCmds="Automation RunTests RIXE.Display; Quit" -nullrhi -unattended
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "RixeDisplayChange.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Guid.h"
#include "Misc/Paths.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeDisplayChangeTest, "RIXE.Display.Attempt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeDisplayChangeTest::RunTest(const FString& Parameters)
{
	const FString Folder = FPaths::ProjectSavedDir() / TEXT("Tests") / FGuid::NewGuid().ToString();
	const FString Path = Folder / TEXT("display-before.txt");
	FString Seen;
	auto Show = [&Seen](const FRixeDisplayMode& Mode) { Seen += TEXT("show ") + Mode.ToString() + TEXT(";"); };
	auto Save = [&Seen](const FRixeDisplayMode& Mode) { Seen += TEXT("save ") + Mode.ToString() + TEXT(";"); };
	auto Expect = [this, &Seen](const TCHAR* What, const TCHAR* Actions)
	{
		TestEqual(What, Seen, FString(Actions));
		Seen.Reset();
	};
	FRixeDisplayMode Old;
	Old.Size = FIntPoint(1280, 720);
	FRixeDisplayMode New;
	New.Window = EWindowMode::Fullscreen;
	New.Size = FIntPoint(1920, 1080);

	FRixeDisplayMode Read;
	TestTrue(TEXT("a mode is read back"), FRixeDisplayMode::FromString(New.ToString(), Read) && Read == New);
	for (const TCHAR* Bad : { TEXT(""), TEXT("windowed 1280"), TEXT("window 1280 720"), TEXT("windowed x 720"), TEXT("windowed 0 0"),
		TEXT("fullscreen 99999 720"), TEXT("windowed 1280 720 1") })
	{
		TestFalse(FString::Printf(TEXT("not a mode: '%s'"), Bad), FRixeDisplayMode::FromString(Bad, Read));
	}

	{
		FRixeDisplayChange Change(Path, Show, Save);
		TestFalse(TEXT("nothing to put back on a normal start"), Change.RestoreAfterStop());
		TestFalse(TEXT("nothing to keep"), Change.Keep());
		TestFalse(TEXT("nothing to refuse"), Change.Revert());
		TestFalse(TEXT("a mode without a size is not tried"), Change.Try(Old, FRixeDisplayMode(), 100.0));
		Expect(TEXT("nothing happened"), TEXT(""));

		TestTrue(TEXT("attempt"), Change.Try(Old, New, 100.0));
		Expect(TEXT("shown, not saved"), TEXT("show fullscreen 1920 1080;"));
		TestTrue(TEXT("the old mode is on disk"), IFileManager::Get().FileExists(*Path));
		TestFalse(TEXT("one attempt at a time"), Change.Try(New, Old, 101.0));
		TestEqual(TEXT("time left"), Change.SecondsLeft(100.5), 15);
		TestFalse(TEXT("still waiting"), Change.Tick(114.9));
		TestTrue(TEXT("no answer in time"), Change.Tick(115.0));
		Expect(TEXT("the old one is back"), TEXT("save windowed 1280 720;"));
		TestFalse(TEXT("over"), Change.IsWaiting() || Change.Tick(200.0) || IFileManager::Get().FileExists(*Path));

		Change.Try(Old, New, 200.0);
		TestTrue(TEXT("refused"), Change.Revert());
		Expect(TEXT("back at once"), TEXT("show fullscreen 1920 1080;save windowed 1280 720;"));

		Change.Try(Old, New, 300.0);
		TestTrue(TEXT("kept"), Change.Keep());
		Expect(TEXT("the new one is saved"), TEXT("show fullscreen 1920 1080;save fullscreen 1920 1080;"));
		TestFalse(TEXT("a kept display stays"), Change.Tick(400.0) || IFileManager::Get().FileExists(*Path));

		Change.Try(Old, New, 500.0);	// and the game stops here
		Seen.Reset();
	}
	{
		FRixeDisplayChange Next(Path, Show, Save);
		TestTrue(TEXT("the next start puts the old display back"), Next.RestoreAfterStop());
		Expect(TEXT("saved again"), TEXT("save windowed 1280 720;"));
		TestFalse(TEXT("only once"), Next.RestoreAfterStop());

		FFileHelper::SaveStringToFile(TEXT("broken"), *Path);
		TestFalse(TEXT("an unreadable file changes nothing"), Next.RestoreAfterStop());
		TestFalse(TEXT("and is removed"), IFileManager::Get().FileExists(*Path));
		// A valid line followed by blanks: only its size makes it refused.
		FFileHelper::SaveStringToFile(Old.ToString() + FString::ChrN(2048, TEXT(' ')), *Path);
		TestFalse(TEXT("a file too large changes nothing"), Next.RestoreAfterStop());
		TestFalse(TEXT("and is removed too"), IFileManager::Get().FileExists(*Path));
		Expect(TEXT("no action"), TEXT(""));
	}
	{
		// A folder in the place of the file: it cannot be written, so the display must not change.
		IFileManager::Get().MakeDirectory(*Path, true);
		FRixeDisplayChange Blocked(Path, Show, Save);
		TestFalse(TEXT("no attempt without the file"), Blocked.Try(Old, New, 0.0));
		Expect(TEXT("nothing shown"), TEXT(""));
	}
	IFileManager::Get().DeleteDirectory(*Folder, false, true);
	return true;
}

#endif
