// Automation tests of the server moderation (command parsing and ban list; the removal itself is covered by
// Tools/net_moderation_test.py with real clients).
#include "RixeModeration.h"

#include "Engine/GameInstance.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeModerationCommandTest, "RIXE.Moderation.Commands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeModerationCommandTest::RunTest(const FString& Parameters)
{
	// No world: this instance is not a host, like a client that types a command.
	UGameInstance* GI = NewObject<UGameInstance>(GEngine);
	URixeModerationSubsystem* Moderation = NewObject<URixeModerationSubsystem>(GI);
	FString Note;

	TestFalse(TEXT("another command is not handled"), Moderation->HandleChatCommand(TEXT("/code"), Note));
	TestFalse(TEXT("a plain message is not handled"), Moderation->HandleChatCommand(TEXT("kick Bob"), Note));
	TestFalse(TEXT("a longer word is not handled"), Moderation->HandleChatCommand(TEXT("/banana"), Note));

	TestTrue(TEXT("/kick without a name is handled"), Moderation->HandleChatCommand(TEXT("/kick"), Note));
	TestTrue(TEXT("and shows the usage"), Note.StartsWith(TEXT("Usage : /kick")));

	for (const TCHAR* Command : { TEXT("/kick Bob"), TEXT("/BAN Bob Martin"), TEXT("/joueurs"), TEXT("/unban") })
	{
		TestTrue(FString::Printf(TEXT("%s is handled"), Command), Moderation->HandleChatCommand(Command, Note));
		TestEqual(FString::Printf(TEXT("%s is refused off the host"), Command), Note, FString(TEXT("Réservé à l'hôte de la partie.")));
	}

	Moderation->Ban(TEXT("203.0.113.5"));
	Moderation->Ban(FString());
	TestTrue(TEXT("banned address"), Moderation->IsBanned(TEXT("203.0.113.5")));
	TestFalse(TEXT("another address"), Moderation->IsBanned(TEXT("203.0.113.6")));
	TestFalse(TEXT("the local player (no address) is never banned"), Moderation->IsBanned(FString()));
	return true;
}

#endif
