// Automation tests of the local bug report (spec 69): what leaves the player's words and logs, consents, incomplete and
// repeated reports, deletion and the full reset. Everything is written under <ProjectSaved>/RixeBugTest.
// Run: UnrealEditor-Cmd fps.uproject -ExecCmds="Automation RunTests RIXE.BugReport; Quit" -nullrhi -unattended
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "RixeBugReport.h"
#include "RixeBugReportPanel.h"
#include "RixeFriendsPanel.h"
#include "RixeLocalProfileSubsystem.h"
#include "RixeReportTexts.h"
#include "Engine/GameInstance.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformProcess.h"
#include "Internationalization/Culture.h"
#include "Internationalization/Internationalization.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "UObject/Package.h"

namespace RixeBugTest
{
	FString Root(const TCHAR* Name)
	{
		const FString Dir = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("RixeBugTest"), Name));
		IFileManager::Get().DeleteDirectory(*Dir, false, true);
		IFileManager::Get().MakeDirectory(*Dir, true);
		return Dir;
	}

	FString Read(const FString& Path)
	{
		FString Text;
		FFileHelper::LoadFileToString(Text, *Path);
		return Text;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeBugSanitizeTest, "RIXE.BugReport.Sanitize",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeBugSanitizeTest::RunTest(const FString& Parameters)
{
	const TArray<FString> Names = { TEXT("Alice"), TEXT("Les"), TEXT("Jean-Paul"), TEXT("Jean") };
	const TCHAR* const Private[] = {
		TEXT("192.168.1.20"), TEXT("82.64.10.7:7777"), TEXT("addr=10.0.0.1"), TEXT("fe80::1ff:fe23:4567:890a"), TEXT("[2001:db8::2]:7777"),
		TEXT("https://example.com/x"), TEXT("monpc.duckdns.org"), TEXT("localhost:7777"), TEXT("jean.dupont@example.com"),
		TEXT("C:\\Users\\dupont\\fps.log"), TEXT("D:/jeux/fps"), TEXT("/home/dupont/fps"),
		TEXT("RIXE-ABCDE-FGHJK-LMNPQ-RSTUV-WXYZ2"), TEXT("0123456789abcdef0123456789abcdef"), TEXT("127.0.0.1/Game/Map?Name=Alice"),
		TEXT("Alice"), TEXT("Jean-Paul") };
	for (const TCHAR* Value : Private)
	{
		const FString Clean = RixeBugReport::Sanitize(FString::Printf(TEXT("avant %s après"), Value), Names);
		TestFalse(FString::Printf(TEXT("removed: %s"), Value), Clean.Contains(Value));
		TestTrue(FString::Printf(TEXT("context kept around %s"), Value), Clean.StartsWith(TEXT("avant ")) && Clean.EndsWith(TEXT(" après")));
	}
	const FString Plain = TEXT("La porte reste fermée après 2 manches, à 60 images/s (version 0.1.0).\nElle s'ouvre:pas. Lesquels ? RixeDoor.cpp:42");
	TestEqual(TEXT("ordinary text untouched"), RixeBugReport::Sanitize(Plain, Names), Plain);

	// Independent public-code review: host wrappers/suffixes and apostrophes in fictitious mailboxes.
	const FString Masked = FString(TEXT("avant ")) + RixeReportTexts::Get(TEXT("Bug.Removed"), RixeReportTexts::ELang::Fr) + TEXT(" apres");
	for (const TCHAR* Value : { TEXT("[monhote.duckdns.org]"), TEXT("monhote.fr!"), TEXT("monhote.duckdns.org/lobby"),
		TEXT("monhote.fr?test"), TEXT("{monhote.fr:7777}"), TEXT("jean.o'neill@example.com"), TEXT("alpha'beta'gamma@example.com"),
		TEXT("local'@example.com") })
	{
		TestEqual(Value, RixeBugReport::Sanitize(FString::Printf(TEXT("avant %s apres"), Value), {}, RixeReportTexts::ELang::Fr), Masked);
	}
	for (const TCHAR* Value : { TEXT("l'ouverture"), TEXT("images/s"), TEXT("RixeDoor.cpp:42"), TEXT("version 0.1.0") })
	{
		TestEqual(Value, RixeBugReport::Sanitize(Value, {}, RixeReportTexts::ELang::Fr), FString(Value));
	}

	const FString Log =
		TEXT("[2026.12.12-10.00.00:000][  1]LogNet: Display: Join request 10.0.0.9\n")
		TEXT("[2026.12.12-10.00.01:000][  2]LogNet: Warning: Connection TIMED OUT 10.0.0.9:7777\n")
		TEXT("[2026.12.12-10.00.02:000][  3]LogRixe: Error: chat from Bob: rendez-vous\n")
		TEXT("[2026.12.12-10.00.03:000][  4]LogRixe: Warning: token=abc123\n")
		TEXT("[2026.12.12-10.00.04:000][  5]LogRenderer: Error: shader missing\n");
	const FString Kept = RixeBugReport::ErrorLines(Log, Names);
	const FString PrivateMedia = TEXT("LogAudio: Warning: D:\\Chill Mix\\Fictional Private Song.wav\n")
		TEXT("LogAudio: Error: C:/Music/Private Album.MP3\n")
		TEXT("LogRixeLocalMusic: Error: fictional file without extension\n")
		TEXT("LogRixeAudioCheck: Warning: fictional microphone name\n")
		TEXT("LogAudio: Warning: output failed code=3\n")
		TEXT("LogAsset: Warning: file.wavetable invalid\n");
	const FString KeptMedia = RixeBugReport::ErrorLines(PrivateMedia, Names);
	TestFalse(TEXT("no private media or device names"), KeptMedia.Contains(TEXT("Private Song")) ||
		KeptMedia.Contains(TEXT("Private Album")) || KeptMedia.Contains(TEXT("fictional file")) || KeptMedia.Contains(TEXT("fictional microphone")));
	TestTrue(TEXT("safe audio diagnostics preserved"), KeptMedia.Contains(TEXT("output failed")) && KeptMedia.Contains(TEXT("wavetable invalid")));

	TestTrue(TEXT("error lines kept"), Kept.Contains(TEXT("LogRenderer: Error: shader missing")) && Kept.Contains(TEXT("TIMED OUT")));
	TestFalse(TEXT("other lines, addresses, chat, secrets and stamps left out"), Kept.Contains(TEXT("Join request")) || Kept.Contains(TEXT("10.0.0.9"))
		|| Kept.Contains(TEXT("Bob")) || Kept.Contains(TEXT("abc123")) || Kept.Contains(TEXT("2026.12.12")));

	FString Long;
	for (int32 i = 0; i < RixeBugReport::MaxLogLines + 10; ++i)
	{
		Long += FString::Printf(TEXT("LogX: Warning: line %d.\n"), i);
	}
	TArray<FString> Lines;
	RixeBugReport::ErrorLines(Long, Names).ParseIntoArrayLines(Lines);
	TestEqual(TEXT("bounded"), Lines.Num(), RixeBugReport::MaxLogLines);
	TestTrue(TEXT("the latest are kept"), Lines.Num() > 0 && Lines.Last().Contains(FString::Printf(TEXT("line %d."), RixeBugReport::MaxLogLines + 9)));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeBugNameOrderTest, "RIXE.BugReport.NameOrder",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeBugNameOrderTest::RunTest(const FString& Parameters)
{
	using RixeReportTexts::ELang;
	const FString Masked = FString(TEXT("avant ")) + RixeReportTexts::Get(TEXT("Bug.Removed"), ELang::Fr) + TEXT(" apres");
	const struct { const TCHAR* Name; const TCHAR* Value; } Cases[] = {
		{ TEXT("fr"), TEXT("monpc.fr") }, { TEXT("org"), TEXT("ami.duckdns.org.") },
		{ TEXT("localhost"), TEXT("localhost:7777") }, { TEXT("20"), TEXT("192.168.1.20") },
		{ TEXT("d4"), TEXT("a1:b2:c3:d4:e5:f6") }, { TEXT("RIXE"), TEXT("RIXE-ABCDE-FGHJK") },
		{ TEXT("alpha"), TEXT("alpha-0123456789abc") }, { TEXT("fr"), TEXT("fr@exemple.fr") },
		{ TEXT("neill"), TEXT("jean.o'neill@example.com") }, { TEXT("local"), TEXT("local'@example.com") }
	};
	for (const auto& Case : Cases)
	{
		TestEqual(Case.Value, RixeBugReport::Sanitize(FString::Printf(TEXT("avant %s apres"), Case.Value), { Case.Name }, ELang::Fr), Masked);
	}
	const TArray<FString> Names = { TEXT("Jean Du"), TEXT("Du Pont"), TEXT("Alice"), TEXT("fr"), TEXT("jean.me"), TEXT("nom") };
	const struct { const TCHAR* In; const TCHAR* Out; } Ordinary[] = {
		{ TEXT("Jean Du Pont, Alice."), TEXT("[nom], [nom].") }, { TEXT("Alice Alice"), TEXT("[nom] [nom]") },
		{ TEXT("clavier fr, jean.me"), TEXT("clavier [nom], [nom]") },
		{ TEXT("La porte reste fermee.\nFin"), TEXT("La porte reste fermee.\nFin") }
	};
	for (const auto& Case : Ordinary)
	{
		TestEqual(Case.In, RixeBugReport::Sanitize(Case.In, Names, ELang::Fr), FString(Case.Out));
	}
	const FString PathClean = RixeBugReport::Sanitize(TEXT("avant C:\\Users\\Jean Du Pont\\a.log apres"), Names, ELang::Fr);
	TestEqual(TEXT("path containing overlapping names"), PathClean, Masked);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeBugAccountTest, "RIXE.BugReport.AccountName",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeBugAccountTest::RunTest(const FString& Parameters)
{
	const TArray<FString> Names = RixeBugReport::AccountNames(TEXT("Marc-Henri Du Pont"), TEXT("C:\\Users\\Ancien Nom\\"));
	for (const TCHAR* Text : { TEXT("compte Marc-Henri Du Pont ici"), TEXT("compte marc-henri du pont ici"), TEXT("compte MarcHenriDuPont ici"),
		TEXT("compte Ancien Nom ici") })
	{
		TestEqual(Text, RixeBugReport::Sanitize(Text, Names, RixeReportTexts::ELang::Fr), FString(TEXT("compte [nom] ici")));
	}
	const FString Folder = RixeBugReport::Sanitize(TEXT("ouvrir C:\\Users\\Ancien Nom\\fps.log ici"), Names, RixeReportTexts::ELang::Fr);
	TestEqual(TEXT("no piece of a folder with spaces"), Folder, FString(TEXT("ouvrir [retiré] ici")));
	TestEqual(TEXT("nothing known, nothing removed"), RixeBugReport::AccountNames(FString(), FString()).Num(), 0);

	// The account that runs this test, without writing its name in the log.
	const FString Account = FPlatformProcess::UserName(false);
	TestTrue(TEXT("this account is known as typed"), Account.IsEmpty() || RixeBugReport::ComputerNames().Contains(Account));

	// A name or a code on the limit of a long line.
	for (const TCHAR* Secret : { TEXT("Marc-Henri Du Pont"), TEXT("RIXE-ABCDE-FGHJK-LMNPQ") })
	{
		for (int32 Pad = 270; Pad < 300; ++Pad)
		{
			const FString Line = TEXT("LogX: Warning: ") + FString::ChrN(Pad - 16, TEXT('.')) + TEXT(" ") + Secret + TEXT(" fin");
			const FString Kept = RixeBugReport::ErrorLines(Line, Names);
			if (Kept.Contains(TEXT("Marc")) || Kept.Contains(TEXT("ABC")) || Kept.Contains(TEXT("RIXE")) || Kept.Len() > 300)
			{
				AddError(FString::Printf(TEXT("line cut at %d keeps a piece of %s"), Pad, Secret));
			}
		}
	}
	return true;
}

// Invented data only.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeBugLeaksTest, "RIXE.BugReport.Leaks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeBugLeaksTest::RunTest(const FString& Parameters)
{
	using namespace RixeBugTest;
	using RixeReportTexts::ELang;
	const TArray<FString> Names = { TEXT("Zoltan Fictif") };

	// A private value on the limit of a field, then a pair of UTF-16 units on it.
	for (int32 Pad = RixeBugReport::MaxFieldChars - 30; Pad <= RixeBugReport::MaxFieldChars; ++Pad)
	{
		RixeBugReport::FDraft Draft;
		Draft.Description = FString::ChrN(Pad, TEXT('a')) + TEXT(" 192.0.2.55 fin");
		Draft.Steps = FString::ChrN(Pad, TEXT('a')) + TEXT(" Zoltan Fictif fin");
		Draft.Expected = FString::ChrN(Pad, TEXT('a')) + TEXT(" RIXE-ABCDE-FGHJK fin");
		Draft.Observed = FString::ChrN(Pad, TEXT('a'));
		Draft.Observed.AppendChar(static_cast<TCHAR>(0xD83D));
		Draft.Observed.AppendChar(static_cast<TCHAR>(0xDE00));
		const FString Text = RixeBugReport::Compose(Draft, TEXT("0a1b2c3d"), FString(), FString(), Names);
		if (Text.Contains(TEXT(" 192")) || Text.Contains(TEXT(" 19\n")) || Text.Contains(TEXT("Zol")) || Text.Contains(TEXT("RIXE-A")))
		{
			AddError(FString::Printf(TEXT("field cut at %d keeps a piece of a private value"), Pad));
		}
		for (int32 i = 0; i < Text.Len(); ++i)
		{
			if (Text[i] == static_cast<TCHAR>(0xD83D) && (i + 1 == Text.Len() || Text[i + 1] != static_cast<TCHAR>(0xDE00)))
			{
				AddError(FString::Printf(TEXT("field cut at %d keeps half a character"), Pad));
			}
		}
	}
	{
		// Longer than what is cleaned: still bounded, still the beginning of the text.
		RixeBugReport::FDraft Draft;
		Draft.Description = TEXT("debut ");
		for (int32 i = 0; i < 20000; ++i)
		{
			Draft.Description += TEXT("192.0.2.55 ");
		}
		const FString Text = RixeBugReport::Compose(Draft, TEXT("0a1b2c3d"), FString(), FString(), Names);
		TestTrue(TEXT("a huge field keeps its beginning"), Text.Contains(TEXT("debut ")) && Text.Len() < 3 * RixeBugReport::MaxFieldChars);
		TestFalse(TEXT("a huge field has no address"), Text.Contains(TEXT("192.0")));
	}

	struct FCase { const TCHAR* Text; const TCHAR* Clean; };
	const FCase Cases[] = {
		// Connection codes and keys.
		{ TEXT("avec code:RIXE-ABCDE-FGHJK ici"), TEXT("avec [retiré] ici") },
		{ TEXT("avec invite=RIXE2:abcdef ici"), TEXT("avec [retiré] ici") },
		{ TEXT("avec invite_rixe-abcde ici"), TEXT("avec [retiré] ici") },
		{ TEXT("avec zz_16C7e42F292c ici"), TEXT("avec zz_16C7e42F292c ici") },	// 15 characters: under the limit
		{ TEXT("avec zzz_16C7e42F292c ici"), TEXT("avec [retiré] ici") },
		{ TEXT("avec AB3DE_FGH4K_LM5PQ ici"), TEXT("avec [retiré] ici") },
		{ TEXT("BP_Door_C_2147482599 et T_Wall_Normal_4K"), TEXT("BP_Door_C_2147482599 et T_Wall_Normal_4K") },
		// Paths whose folders have spaces.
		{ TEXT("ouvrir D:/Jeux Perso/Dossier Secret"), TEXT("ouvrir [retiré]") },
		{ TEXT("ouvrir D:\\Jeux Perso\\Dossier Secret\nligne suivante"), TEXT("ouvrir [retiré]\nligne suivante") },
		{ TEXT("ouvrir \"D:/Jeux Perso/dossier secret\" ici"), TEXT("ouvrir \"[retiré]\" ici") },
		{ TEXT("ouvrir 'D:/L'ami Perso/dossier secret' ici"), TEXT("ouvrir '[retiré]' ici") },
		{ TEXT("ouvrir C:/Program Files (x86)/Jeu Prive/notes privees.txt ici"), TEXT("ouvrir [retiré] ici") },
		{ TEXT("ouvrir \\\\nas\\Partage Perso\\x ici"), TEXT("ouvrir [retiré] ici") },
		{ TEXT("ouvrir /home/zz/Mes Jeux/x ici"), TEXT("ouvrir [retiré] ici") },
		{ TEXT("de D:/Jeux Perso/x C:/Autre Lieu/y ici"), TEXT("de [retiré] [retiré] ici") },
		// The player's own words stay.
		{ TEXT("dans D:/jeux/fps. Ensuite tout se fige"), TEXT("dans [retiré] Ensuite tout se fige") },
		{ TEXT("dans C:\\jeux\\fps à 60 images/s"), TEXT("dans [retiré] à 60 images/s") },
		{ TEXT("dans D:/jeux/fps, puis rien"), TEXT("dans [retiré], puis rien") },
		{ TEXT("fichier D:/jeux/fps.log:42 illisible"), TEXT("fichier [retiré] illisible") },
		{ TEXT("carte /Game/Maps/Arene chargée et/ou figée"), TEXT("carte [retiré] chargée et/ou figée") } };
	for (const FCase& Case : Cases)
	{
		TestEqual(Case.Text, RixeBugReport::Sanitize(Case.Text, Names, ELang::Fr), FString(Case.Clean));
	}

	// Lines that hold a secret are dropped, diagnostics that only use the same words are not.
	for (const TCHAR* Line : { TEXT("pwd=zqx"), TEXT("Passwd: zqx"), TEXT("ApiKey=zqx"), TEXT("api_key zqx"), TEXT("session=zqx"), TEXT("\"session\": \"zqx\""),
		TEXT("mySessionId=zqx"), TEXT("session_id : zqx"), TEXT("joinCode=zqx") })
	{
		TestEqual(Line, RixeBugReport::ErrorLines(FString(TEXT("LogX: Warning: ")) + Line, Names), FString());
	}
	for (const TCHAR* Line : { TEXT("LogOnlineSession: Warning: session closed"), TEXT("LogVoice: Warning: capture failed code=3"),
		TEXT("LogX: Error: SessionId missing") })
	{
		TestEqual(Line, RixeBugReport::ErrorLines(Line, Names), FString(Line));
	}

	// A log line loses the rest of a path that nothing closes, and keeps the reason when it can be told apart.
	const FString Open = RixeBugReport::ErrorLines(TEXT("LogX: Error: cannot open D:/Jeux Perso/dossier prive"), Names);
	TestTrue(TEXT("log path without quotes"), Open.StartsWith(TEXT("LogX: Error: cannot open ")) && !Open.Contains(TEXT("Perso")) && !Open.Contains(TEXT("prive")));
	for (const TCHAR* Line : { TEXT("LogX: Error: 'D:/Jeux Perso/dossier prive' refused (5)"), TEXT("LogX: Error: D:/Jeux Perso/dossier prive: refused (5)"),
		TEXT("LogX: Error: D:/Jeux Perso/notes privees.uasset refused (5)") })
	{
		const FString Kept = RixeBugReport::ErrorLines(Line, Names);
		TestTrue(Line, Kept.Contains(TEXT("refused (5)")) && !Kept.Contains(TEXT("Perso")) && !Kept.Contains(TEXT("prive")));
	}

	// A very long line: names, open quotes and drives repeated.
	FString Long = TEXT("LogX: Error: ");
	for (int32 i = 0; i < 10000; ++i)
	{
		Long += TEXT("Zoltan Fictif 'C:/a ");
	}
	const FString Bounded = RixeBugReport::ErrorLines(Long, Names);
	TestTrue(TEXT("long line bounded"), Bounded.Len() > 0 && Bounded.Len() <= 300 && !Bounded.Contains(TEXT("Zoltan")) && !Bounded.Contains(TEXT("C:/")));

	// The part of the log that is read starts right after "password=": the rest of that line must not come out.
	const FString Saved = Root(TEXT("Leaks"));
	const FString LogFile = FPaths::Combine(Saved, TEXT("Logs"), FString(FApp::GetProjectName()) + TEXT(".log"));
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(LogFile), true);
	const int32 TailBytes = 256 * 1024;	// RixeBugLogTail
	const FString Cut = TEXT("Error: zqcoupe\n");
	const FString Whole = TEXT("LogA: Error: zqentier\n");
	const FString Filler = FString::ChrN(TailBytes - Cut.Len() - Whole.Len() - 1, TEXT('.')) + TEXT("\n");
	TestTrue(TEXT("log written"), FFileHelper::SaveStringToFile(TEXT("LogA: Warning: password=") + Cut + Filler + Whole, *LogFile, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM));
	const FString Report = RixeBugReport::TechnicalText(nullptr, Saved, Names);
	TestFalse(TEXT("cut line left out"), Report.Contains(TEXT("zqcoupe")));
	TestTrue(TEXT("whole line kept"), Report.Contains(TEXT("zqentier")));
	// One line longer than what is read.
	FFileHelper::SaveStringToFile(TEXT("password=") + FString::ChrN(TailBytes, TEXT('.')) + TEXT(" Error: zqseule"), *LogFile, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	TestFalse(TEXT("nothing of a line without a beginning"), RixeBugReport::TechnicalText(nullptr, Saved, Names).Contains(TEXT("zqseule")));

	IFileManager::Get().DeleteDirectory(*Saved, false, true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeBugFilesTest, "RIXE.BugReport.Files",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeBugFilesTest::RunTest(const FString& Parameters)
{
	// The expected words below are the French ones.
	FInternationalization& I18n = FInternationalization::Get();
	const FString Original = I18n.GetCurrentLanguage()->GetName();
	ON_SCOPE_EXIT { I18n.SetCurrentLanguage(Original); };
	if (!TestTrue(TEXT("French selected"), I18n.SetCurrentLanguage(TEXT("fr"))))
	{
		return false;
	}
	using namespace RixeBugTest;
	const FString Saved = Root(TEXT("Files"));
	const TArray<FString> Names;
	const FString Context = TEXT("CONTEXTE-TEST\n");
	const FString Technical = TEXT("TECHNIQUE-TEST\n");

	RixeBugReport::FDraft Draft;
	FString Id;
	TestTrue(TEXT("empty description refused"), RixeBugReport::Save(Saved, Draft, Context, Technical, Names, Id) == RixeBugReport::ESave::Empty);
	TestEqual(TEXT("nothing written"), RixeBugReport::List(Saved).Num(), 0);

	Draft.Category = 4;
	Draft.Description = TEXT("Déconnexion depuis 10.1.2.3");
	TestTrue(TEXT("incomplete report saved"), RixeBugReport::Save(Saved, Draft, Context, Technical, Names, Id) == RixeBugReport::ESave::Saved);
	const FString First = Id;
	TestEqual(TEXT("eight character identifier"), First.Len(), 8);
	const FString Text = Read(RixeBugReport::PathOf(Saved, First));
	TestTrue(TEXT("category, description and identifier"), Text.Contains(TEXT("Réseau")) && Text.Contains(TEXT("Déconnexion")) && Text.Contains(First));
	TestFalse(TEXT("no address"), Text.Contains(TEXT("10.1.2.3")));
	TestFalse(TEXT("nothing added without consent"), Text.Contains(TEXT("CONTEXTE-TEST")) || Text.Contains(TEXT("TECHNIQUE-TEST")));

	FString Again;
	TestTrue(TEXT("same report not written twice"), RixeBugReport::Save(Saved, Draft, Context, Technical, Names, Again) == RixeBugReport::ESave::Duplicate);
	TestEqual(TEXT("names the existing one"), Again, First);
	TestEqual(TEXT("one file"), RixeBugReport::List(Saved).Num(), 1);

	Draft.Steps = TEXT("Rejoindre puis attendre");
	Draft.bContext = true;
	Draft.bTechnical = true;
	TestTrue(TEXT("completed"), RixeBugReport::Save(Saved, Draft, Context, Technical, Names, Id) == RixeBugReport::ESave::Saved);
	TestEqual(TEXT("same identifier"), Id, First);
	const FString Completed = Read(RixeBugReport::PathOf(Saved, First));
	TestTrue(TEXT("the first text is kept, the complement added"), Completed.StartsWith(Text) && Completed.Contains(TEXT("Rejoindre puis attendre"))
		&& Completed.Contains(TEXT("CONTEXTE-TEST")) && Completed.Contains(TEXT("TECHNIQUE-TEST")));

	// A report that is too large is neither read whole nor replaced.
	const FString Large = TEXT("0badc0de");
	const int64 LargeSize = RixeBugReport::MaxFileBytes + 1;
	FFileHelper::SaveStringToFile(FString::ChrN(static_cast<int32>(LargeSize), TEXT('x')), *RixeBugReport::PathOf(Saved, Large), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	Draft.Steps = TEXT("Autre suite");
	FString LargeId = Large;
	TestTrue(TEXT("oversized report not completed"), RixeBugReport::Save(Saved, Draft, Context, Technical, Names, LargeId) == RixeBugReport::ESave::TooLarge);
	TestEqual(TEXT("oversized report unchanged"), IFileManager::Get().FileSize(*RixeBugReport::PathOf(Saved, Large)), LargeSize);
	TestTrue(TEXT("oversized report can be deleted"), RixeBugReport::Delete(Saved, Large));
	const FString Filler = FString::ChrN(RixeBugReport::MaxFileBytes, TEXT('y'));
	TestTrue(TEXT("a complement cannot pass the limit"), RixeBugReport::Save(Saved, Draft, Context, Filler, Names, Id) == RixeBugReport::ESave::TooLarge);
	TestEqual(TEXT("the report keeps its text"), Read(RixeBugReport::PathOf(Saved, First)), Completed);

	for (int32 i = 1; i < RixeBugReport::MaxReports; ++i)
	{
		RixeBugReport::FDraft Other;
		Other.Description = FString::Printf(TEXT("probleme %d."), i);
		FString OtherId;
		RixeBugReport::Save(Saved, Other, Context, Technical, Names, OtherId);
	}
	RixeBugReport::FDraft TooMany;
	TooMany.Description = TEXT("un de trop");
	FString TooManyId;
	TestTrue(TEXT("number of reports bounded"), RixeBugReport::Save(Saved, TooMany, Context, Technical, Names, TooManyId) == RixeBugReport::ESave::Full);
	TestEqual(TEXT("bounded list"), RixeBugReport::List(Saved).Num(), RixeBugReport::MaxReports);

	TestTrue(TEXT("deleted"), RixeBugReport::Delete(Saved, First));
	TestFalse(TEXT("gone"), IFileManager::Get().FileExists(*RixeBugReport::PathOf(Saved, First)));
	TestFalse(TEXT("nothing to delete twice"), RixeBugReport::Delete(Saved, FString()));

	// Error lines come from the logs of this Saved folder, the current one and the one before.
	const FString Logs = FPaths::Combine(Saved, TEXT("Logs"));
	FFileHelper::SaveStringToFile(TEXT("LogA: Error: current one\n"), *FPaths::Combine(Logs, FString(FApp::GetProjectName()) + TEXT(".log")));
	FFileHelper::SaveStringToFile(TEXT("LogA: Error: previous one\n"),
		*FPaths::Combine(Logs, FString(FApp::GetProjectName()) + TEXT("-backup-2026.12.11-09.00.00.log")));
	const FString Report = RixeBugReport::TechnicalText(nullptr, Saved, Names);
	TestTrue(TEXT("both logs"), Report.Contains(TEXT("current one")) && Report.Contains(TEXT("previous one")));
	// A currently written last line may be incomplete, including its privacy context.
	const FString CurrentLog = FPaths::Combine(Logs, FString(FApp::GetProjectName()) + TEXT(".log"));
	TestTrue(TEXT("write partial fixture"), FFileHelper::SaveStringToFile(TEXT("LogA: Error: complete diagnostic\nLogA: Error: unfinished private marker"), *CurrentLog,
		FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM));
	const FString Partial = RixeBugReport::TechnicalText(nullptr, Saved, Names);
	TestTrue(TEXT("complete diagnostic retained"), Partial.Contains(TEXT("complete diagnostic")));
	TestFalse(TEXT("unfinished final diagnostic omitted"), Partial.Contains(TEXT("unfinished private marker")));
	TestTrue(TEXT("write unterminated fixture"), FFileHelper::SaveStringToFile(TEXT("LogA: Error: only unfinished line"), *CurrentLog,
		FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM));
	TestFalse(TEXT("single unfinished line omitted"), RixeBugReport::TechnicalText(nullptr, Saved, Names).Contains(TEXT("only unfinished line")));
	TestTrue(TEXT("write empty fixture"), FFileHelper::SaveStringToFile(TEXT(""), *CurrentLog, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM));
	TestTrue(TEXT("empty current log keeps complete previous log"), RixeBugReport::TechnicalText(nullptr, Saved, Names).Contains(TEXT("previous one")));
	TestFalse(TEXT("no folder of this PC in it"), Report.Contains(Saved));

	IFileManager::Get().DeleteDirectory(*Saved, false, true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeBugIdentifiersTest, "RIXE.BugReport.Identifiers",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeBugIdentifiersTest::RunTest(const FString& Parameters)
{
	using namespace RixeBugTest;
	const FString Saved = Root(TEXT("Identifiers"));
	const FString Reports = RixeBugReport::Folder(Saved);
	const TArray<FString> Names;
	RixeBugReport::FDraft Draft;
	Draft.Description = TEXT("premier");
	FString First;
	if (!TestTrue(TEXT("report saved"), RixeBugReport::Save(Saved, Draft, FString(), FString(), Names, First) == RixeBugReport::ESave::Saved))
	{
		return false;
	}
	const FString FirstText = Read(RixeBugReport::PathOf(Saved, First));

	// Witness files that are not reports. All of them are inside the folder of this test: even without
	// the protection, no identifier below leads out of it.
	const FString Witness = TEXT("temoin");
	const FString Witnesses[] = { FPaths::Combine(Saved, TEXT("outside.txt")), FPaths::Combine(Saved, TEXT("RixeLocal"), TEXT("outside.txt")),
		FPaths::Combine(Reports, TEXT("sub"), TEXT("inside.txt")) };
	for (const FString& File : Witnesses)
	{
		IFileManager::Get().MakeDirectory(*FPaths::GetPath(File), true);
		TestTrue(TEXT("witness written"), FFileHelper::SaveStringToFile(Witness, *File));
	}

	const FString Rejected[] = { TEXT("../outside"), TEXT("..\\outside"), TEXT("../../outside"), TEXT("..\\..\\outside"), TEXT("sub/inside"), TEXT("sub\\inside"),
		TEXT("./") + First, TEXT("sub/../") + First, TEXT("absent") };
	int32 Number = 0;
	for (const FString& Bad : Rejected)
	{
		TestFalse(FString::Printf(TEXT("not deleted: %s"), *Bad), RixeBugReport::Delete(Saved, Bad));
		// Save does not follow it either: it writes a new report under an identifier of its own.
		RixeBugReport::FDraft Other;
		Other.Description = FString::Printf(TEXT("autre %d."), ++Number);
		FString Id = Bad;
		TestTrue(FString::Printf(TEXT("saved elsewhere: %s"), *Bad), RixeBugReport::Save(Saved, Other, FString(), FString(), Names, Id) == RixeBugReport::ESave::Saved);
		TestTrue(FString::Printf(TEXT("new identifier: %s"), *Bad), Id != Bad && Id.Len() == 8 && RixeBugReport::List(Saved).Contains(Id));
		for (const FString& File : Witnesses)
		{
			TestEqual(FString::Printf(TEXT("witness unchanged: %s"), *Bad), Read(File), Witness);
		}
		TestEqual(FString::Printf(TEXT("report unchanged: %s"), *Bad), Read(RixeBugReport::PathOf(Saved, First)), FirstText);
	}

	// A report of the list keeps working whatever the form of its name: no format is imposed on old files.
	const FString Old = TEXT("ancien rapport.v1");
	TestTrue(TEXT("old report written"), FFileHelper::SaveStringToFile(TEXT("ancien texte\n"), *RixeBugReport::PathOf(Saved, Old)));
	TestTrue(TEXT("old report listed"), RixeBugReport::List(Saved).Contains(Old));
	Draft.Description = TEXT("suite");
	FString OldId = Old;
	TestTrue(TEXT("old report completed"), RixeBugReport::Save(Saved, Draft, FString(), FString(), Names, OldId) == RixeBugReport::ESave::Saved);
	TestEqual(TEXT("old identifier kept"), OldId, Old);
	TestTrue(TEXT("old text kept"), Read(RixeBugReport::PathOf(Saved, Old)).StartsWith(TEXT("ancien texte")));
	TestTrue(TEXT("old report deleted"), RixeBugReport::Delete(Saved, Old));
	TestTrue(TEXT("report deleted"), RixeBugReport::Delete(Saved, First));
	TestFalse(TEXT("both gone"), RixeBugReport::List(Saved).Contains(Old) || RixeBugReport::List(Saved).Contains(First));

	IFileManager::Get().DeleteDirectory(*Saved, false, true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeBugLanguagesTest, "RIXE.BugReport.Languages",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeBugLanguagesTest::RunTest(const FString& Parameters)
{
	using namespace RixeBugTest;
	using RixeReportTexts::ELang;
	FInternationalization& I18n = FInternationalization::Get();
	const FString Original = I18n.GetCurrentLanguage()->GetName();
	ON_SCOPE_EXIT { I18n.SetCurrentLanguage(Original); };
	if (I18n.SetCurrentLanguage(TEXT("de")))
	{
		TestTrue(TEXT("a language without texts gives English"), RixeReportTexts::Current() == ELang::En);
	}

	// Invented data only.
	const FString Saved = Root(TEXT("Languages"));
	const TArray<FString> Names = { TEXT("Alice") };
	RixeBugReport::FDraft Draft;
	Draft.Category = 4;
	Draft.Description = TEXT("ZX-1 Alice 10.1.2.3");
	Draft.Steps = TEXT("ZX-2");
	Draft.Expected = TEXT("ZX-3");
	Draft.Observed = TEXT("ZX-4");
	Draft.bContext = true;
	Draft.bTechnical = true;
	struct FCase { const TCHAR* Culture; ELang Language; const TCHAR* Category; const TCHAR* Removed; };
	const FCase Cases[] = {
		{ TEXT("en"), ELang::En, TEXT("Category: Network"), TEXT("ZX-1 [name] [removed]") },
		{ TEXT("fr"), ELang::Fr, TEXT("Catégorie : Réseau"), TEXT("ZX-1 [nom] [retiré]") },
		{ TEXT("zh-Hans"), ELang::ZhHans, TEXT("类别：网络"), TEXT("ZX-1 [名称] [已移除]") },
		{ TEXT("ja"), ELang::Ja, TEXT("カテゴリ：ネットワーク"), TEXT("ZX-1 [名前] [削除済み]") } };
	FString First;
	TArray<FString> FirstLines;
	for (const FCase& Case : Cases)
	{
		if (!TestTrue(FString::Printf(TEXT("%s selected"), Case.Culture), I18n.SetCurrentLanguage(Case.Culture)))
		{
			return false;
		}
		TestTrue(FString::Printf(TEXT("%s: language of the reports"), Case.Culture), RixeReportTexts::Current() == Case.Language);
		const FString Text = RixeBugReport::Compose(Draft, TEXT("0a1b2c3d"), RixeBugReport::ContextText(nullptr), RixeBugReport::TechnicalText(nullptr, Saved, Names), Names);
		TestTrue(FString::Printf(TEXT("%s: category and placeholders"), Case.Culture), Text.Contains(Case.Category) && Text.Contains(Case.Removed));
		TestFalse(FString::Printf(TEXT("%s: nothing private, no bare key"), Case.Culture), Text.Contains(TEXT("Alice")) || Text.Contains(TEXT("10.1.2.3"))
			|| Text.Contains(TEXT("Bug.")) || Text.Contains(TEXT("{0}")));
		TArray<FString> Lines;
		Text.ParseIntoArrayLines(Lines, false);
		if (FirstLines.IsEmpty())
		{
			FirstLines = Lines;
		}
		if (TestEqual(FString::Printf(TEXT("%s: same number of lines"), Case.Culture), Lines.Num(), FirstLines.Num()))
		{
			for (int32 i = 0; i < Lines.Num(); ++i)
			{
				const bool bSame = Lines[i].IsEmpty() == FirstLines[i].IsEmpty() && Lines[i].StartsWith(TEXT("--- ")) == FirstLines[i].StartsWith(TEXT("--- "))
					&& Lines[i].StartsWith(TEXT("ZX-")) == FirstLines[i].StartsWith(TEXT("ZX-"));
				TestTrue(FString::Printf(TEXT("%s: line %d has the same role"), Case.Culture, i), bSame);
			}
		}

		// The report written in the first language is found again from the others.
		FString Id;
		const RixeBugReport::ESave Result = RixeBugReport::Save(Saved, Draft, FString(), FString(), Names, Id);
		TestTrue(FString::Printf(TEXT("%s: one report for the same words"), Case.Culture), Result == (First.IsEmpty() ? RixeBugReport::ESave::Saved : RixeBugReport::ESave::Duplicate));
		First = First.IsEmpty() ? Id : First;
		TestEqual(FString::Printf(TEXT("%s: same identifier"), Case.Culture), Id, First);
	}
	IFileManager::Get().DeleteDirectory(*Saved, false, true);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeBugScreenTest, "RIXE.BugReport.Screen",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeBugScreenTest::RunTest(const FString& Parameters)
{
	// The expected words below are the French ones.
	FInternationalization& I18n = FInternationalization::Get();
	const FString Original = I18n.GetCurrentLanguage()->GetName();
	ON_SCOPE_EXIT { I18n.SetCurrentLanguage(Original); };
	if (!TestTrue(TEXT("French selected"), I18n.SetCurrentLanguage(TEXT("fr"))))
	{
		return false;
	}
	using namespace RixeBugTest;
	const FString Saved = Root(TEXT("Screen"));
	URixeLocalProfileSubsystem* P = NewObject<URixeLocalProfileSubsystem>(NewObject<UGameInstance>(GetTransientPackage()));
	P->SetSavedRootForTests(Saved);
	P->ReloadFromDisk();
	FString Note;
	P->AddFriend(TEXT("Alice"), TEXT("0123456789abcdef0123456789abcdef"), Note);

	const TSharedRef<SRixeFriendsPanel> Friends = SNew(SRixeFriendsPanel).Profile(P).DisplayName(TEXT("Moi"));
	Friends->ShowBugPage();
	TestTrue(TEXT("bug page shown"), Friends->IsBugPageShown() && !Friends->IsDataPageShown());
	const TSharedPtr<SRixeBugReportPanel> Page = Friends->GetBugPage();
	TestTrue(TEXT("keyboard goes to the description"), Page->GetInitialFocus().IsValid() && Friends->GetInitialFocus() == Page->GetInitialFocus());
	TestFalse(TEXT("nothing without a description"), Page->Save());

	Page->SetDescription(TEXT("Alice ne voit pas la porte"));
	Page->SetConsent(true, true);
	TestFalse(TEXT("a technical report is previewed first"), Page->Save());
	TestEqual(TEXT("nothing written yet"), Page->NumReports(), 0);
	const FString Shown = Page->Preview();
	TestTrue(TEXT("second click writes"), Page->Save());
	TestEqual(TEXT("listed"), Page->NumReports(), 1);
	const FString Id = Page->GetCurrentId();
	const FString Written = Read(RixeBugReport::PathOf(Saved, Id));
	TestEqual(TEXT("the file is what was shown"), Written, Shown.Replace(TEXT("(nouveau)"), *Id));
	TestFalse(TEXT("friend name removed"), Written.Contains(TEXT("Alice")));

	// Spec 12 phase 5 item 6: the full reset takes the reports away.
	P->ResetAllGameData();
	TestEqual(TEXT("reset removes the reports"), RixeBugReport::List(Saved).Num(), 0);

	Page->NewReport();
	Page->SetDescription(TEXT("son coupé"));
	Page->SetConsent(false, false);
	TestTrue(TEXT("saved without technical report, no preview needed"), Page->Save());
	TestTrue(TEXT("removed from the page"), Page->Remove(Page->GetCurrentId()));
	TestEqual(TEXT("empty list"), Page->NumReports(), 0);
	Friends->BackFromBugPage();
	TestFalse(TEXT("back to the friends"), Friends->IsBugPageShown());
	TestTrue(TEXT("keyboard back to the friend code"), Friends->GetInitialFocus() != Page->GetInitialFocus());

	int32 Closed = 0;
	const TSharedRef<SRixeFriendsPanel> Routes = SNew(SRixeFriendsPanel).Profile(P).DisplayName(TEXT("Moi"))
		.OnClose(FSimpleDelegate::CreateLambda([&Closed]() { ++Closed; }));
	Routes->ShowBugPage(true);
	TestTrue(TEXT("direct lobby bug page shown"), Routes->IsBugPageShown());
	Routes->BackFromBugPage();
	TestEqual(TEXT("direct lobby back closes once"), Closed, 1);
	TestFalse(TEXT("direct route cleared"), Routes->IsBugPageShown());
	Routes->BackFromBugPage();
	TestEqual(TEXT("duplicate back does not close again"), Closed, 1);
	Routes->ShowBugPage();
	Routes->BackFromBugPage();
	TestEqual(TEXT("friends route does not close panel"), Closed, 1);
	TestFalse(TEXT("friends route goes back to list"), Routes->IsBugPageShown() || Routes->IsDataPageShown());
	Routes->ShowBugPage(true);
	Routes->BackFromBugPage();
	TestEqual(TEXT("direct route works again"), Closed, 2);

	IFileManager::Get().DeleteDirectory(*Saved, false, true);
	return true;
}

#endif
