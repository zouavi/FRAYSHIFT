// Automation tests of the answers of the typed commands in the four languages, with invented data (no network, no window).
// Run: UnrealEditor-Cmd fps.uproject -ExecCmds="Automation RunTests RIXE.CommandTexts; Quit" -nullrhi -unattended
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "RixeCommandTexts.h"
#include "RixeLocalProfileSubsystem.h"
#include "RixePrivateCodeSubsystem.h"
#include "Engine/GameInstance.h"
#include "Internationalization/Culture.h"
#include "Internationalization/Internationalization.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "UObject/Package.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeCommandTextsLanguagesTest, "RIXE.CommandTexts.Languages",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeCommandTextsLanguagesTest::RunTest(const FString& Parameters)
{
	using RixeReportTexts::ELang;
	// Written here and not read from the table, so a missing, wrong or untranslated text fails.
	// Tools/test_command_texts.py compares these lines with the table.
	struct FCase { const TCHAR* Culture; ELang Language; const TCHAR* Join; const TCHAR* ProfileAdd; const TCHAR* Name; };
	const FCase Cases[] =
	{
		{ TEXT("en"), ELang::En, TEXT("Usage: /join CODE"), TEXT("Usage: /profil ajouter NAME~CODE"), TEXT("Your display name: Essai-1") },
		{ TEXT("fr"), ELang::Fr, TEXT("Usage : /join CODE"), TEXT("Usage : /profil ajouter NOM~CODE"), TEXT("Votre pseudonyme : Essai-1") },
		{ TEXT("zh-Hans"), ELang::ZhHans, TEXT("用法：/join CODE"), TEXT("用法：/profil ajouter 名称~CODE"), TEXT("您的昵称：Essai-1") },
		{ TEXT("ja"), ELang::Ja, TEXT("使用方法：/join CODE"), TEXT("使用方法：/profil ajouter NAME~CODE"), TEXT("あなたの表示名：Essai-1") },
	};

	FInternationalization& I18n = FInternationalization::Get();
	const FString Original = I18n.GetCurrentLanguage()->GetName();
	ON_SCOPE_EXIT { I18n.SetCurrentLanguage(Original); };

	// No world and no player: only the lines without a code are typed, they answer before anything is opened or sent.
	UGameInstance* GI = NewObject<UGameInstance>(GetTransientPackage());
	URixeLocalProfileSubsystem* Profile = NewObject<URixeLocalProfileSubsystem>(GI);
	Profile->SetSavedRootForTests(FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("RixeResetTest"))));
	URixePrivateCodeSubsystem* PrivateCode = NewObject<URixePrivateCodeSubsystem>(GI);
	const FString InventedName = TEXT("Essai-1");

	for (const FCase& Case : Cases)
	{
		TestEqualSensitive(FString::Printf(TEXT("%s: table, /join"), Case.Culture), RixeCommandTexts::Get(TEXT("Join.Usage"), Case.Language), Case.Join);
		TestEqualSensitive(FString::Printf(TEXT("%s: table, /profil ajouter"), Case.Culture), RixeCommandTexts::Get(TEXT("Profile.AddUsage"), Case.Language), Case.ProfileAdd);
		const FString Filled = FString::Format(RixeCommandTexts::Get(TEXT("Profile.Pseudonym"), Case.Language), {InventedName});
		TestEqualSensitive(FString::Printf(TEXT("%s: table, filled text"), Case.Culture), *Filled, Case.Name);

		// A language that cannot be selected is a failure, never a skipped case.
		if (!TestTrue(FString::Printf(TEXT("%s selected"), Case.Culture), I18n.SetCurrentLanguage(Case.Culture)))
		{
			continue;
		}
		for (const TCHAR* Line : { TEXT("/join"), TEXT("  /JOIN  ") })
		{
			FString Note;
			TestTrue(FString::Printf(TEXT("%s: '%s' is handled"), Case.Culture, Line), PrivateCode->HandleChatCommand(Line, Note));
			TestEqualSensitive(FString::Printf(TEXT("%s: '%s' shows the usage"), Case.Culture, Line), *Note, Case.Join);
		}
		FString Note;
		TestTrue(FString::Printf(TEXT("%s: /profil ajouter is handled"), Case.Culture), Profile->HandleChatCommand(TEXT("/profil ajouter"), Note));
		TestEqualSensitive(FString::Printf(TEXT("%s: /profil ajouter shows the usage"), Case.Culture), *Note, Case.ProfileAdd);
	}

	TestEqualSensitive(TEXT("a language without a column gives English"), RixeCommandTexts::Get(TEXT("Join.Usage"), ELang::Count), Cases[0].Join);
	TestEqualSensitive(TEXT("an unknown key gives itself back"), RixeCommandTexts::Get(TEXT("Essai.Inconnu"), ELang::Fr), TEXT("Essai.Inconnu"));
	return true;
}

#endif
