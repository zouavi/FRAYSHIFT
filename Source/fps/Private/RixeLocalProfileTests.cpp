// Automation test of the local zero-data profile and its /profil chat commands (no network, no EOS).
// Run: UnrealEditor-Cmd fps.uproject -ExecCmds="Automation RunTests RIXE.LocalProfile; Quit" -nullrhi -unattended
// The test writes to and deletes <ProjectSaved>/RixeLocal, so run it on a development checkout, not on a PC whose
// profile you want to keep. The clipboard commands (/profil code, /profil exporter) are not exercised.
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "RixeLocalProfileSubsystem.h"
#include "Engine/GameInstance.h"
#include "UObject/Package.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeLocalProfileCommandsTest, "RIXE.LocalProfile.ChatCommands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeLocalProfileCommandsTest::RunTest(const FString& Parameters)
{
	URixeLocalProfileSubsystem* P = NewObject<URixeLocalProfileSubsystem>(NewObject<UGameInstance>(GetTransientPackage()));
	P->ResetAllData();	// fresh random id, empty friends list
	const FString OwnId = P->GetLocalId();
	TestEqual(TEXT("own id has 32 hex digits"), OwnId.Len(), 32);

	FString Note;
	TestFalse(TEXT("a non /profil line is not handled"), P->HandleChatCommand(TEXT("/jouer"), Note));
	TestTrue(TEXT("/profil alone shows the help"), P->HandleChatCommand(TEXT("/profil"), Note));
	TestTrue(TEXT("help lists the sub-commands"), Note.Contains(TEXT("ajouter")) && Note.Contains(TEXT("effacer confirmer")));

	const FString AliceId = TEXT("0123456789abcdef0123456789abcdef");
	const FString BobId = TEXT("fedcba9876543210fedcba9876543210");

	TestTrue(TEXT("add Alice"), P->HandleChatCommand(FString::Printf(TEXT("/profil ajouter Alice~%s"), *AliceId), Note));
	TestTrue(TEXT("Alice is a friend"), P->IsFriendId(AliceId));
	P->HandleChatCommand(FString::Printf(TEXT("/profil ajouter Alice2~%s"), *AliceId), Note);
	TestEqual(TEXT("same id added twice stays one friend"), P->GetFriendNames().Num(), 1);
	TestEqual(TEXT("the name was updated"), P->GetFriendNames()[0], FString(TEXT("Alice2")));

	P->HandleChatCommand(FString::Printf(TEXT("/profil ajouter Bob Martin~%s"), *BobId), Note);
	TestEqual(TEXT("two friends"), P->GetFriendNames().Num(), 2);
	TestTrue(TEXT("a name with a space is kept"), P->GetFriendNames().Contains(TEXT("Bob Martin")));

	P->HandleChatCommand(TEXT("/profil ajouter Mallory~not-an-id"), Note);
	TestEqual(TEXT("an invalid code adds nobody"), P->GetFriendNames().Num(), 2);
	P->HandleChatCommand(FString::Printf(TEXT("/profil ajouter Moi~%s"), *OwnId), Note);
	TestEqual(TEXT("own code is refused"), P->GetFriendNames().Num(), 2);
	P->HandleChatCommand(TEXT("/profil ajouter"), Note);
	TestTrue(TEXT("add without code shows the usage"), Note.Contains(TEXT("Usage")));

	P->HandleChatCommand(TEXT("/profil liste"), Note);
	TestTrue(TEXT("list shows both friends"), Note.Contains(TEXT("Alice2")) && Note.Contains(TEXT("Bob Martin")));

	// Export, wipe, import: id and friends come back.
	const FString Export = P->ExportCode();
	TestTrue(TEXT("export code has the RIXE1 header"), Export.StartsWith(TEXT("RIXE1;")));
	P->HandleChatCommand(TEXT("/profil effacer"), Note);
	TestEqual(TEXT("reset without confirmation keeps the friends"), P->GetFriendNames().Num(), 2);
	TestEqual(TEXT("reset without confirmation keeps the id"), P->GetLocalId(), OwnId);
	P->HandleChatCommand(TEXT("/profil effacer confirmer"), Note);
	TestEqual(TEXT("confirmed reset empties the friends"), P->GetFriendNames().Num(), 0);
	TestNotEqual(TEXT("confirmed reset creates a new id"), P->GetLocalId(), OwnId);
	P->HandleChatCommand(FString::Printf(TEXT("/profil importer %s"), *Export), Note);
	TestEqual(TEXT("import restores the id"), P->GetLocalId(), OwnId);
	TestEqual(TEXT("import restores the friends"), P->GetFriendNames().Num(), 2);
	P->HandleChatCommand(TEXT("/profil importer RIXE1;garbage"), Note);
	TestEqual(TEXT("an invalid import changes nothing"), P->GetFriendNames().Num(), 2);

	P->HandleChatCommand(TEXT("/profil retirer Bob Martin"), Note);
	TestEqual(TEXT("friend removed by name"), P->GetFriendNames().Num(), 1);
	P->HandleChatCommand(TEXT("/profil retirer Nobody"), Note);
	TestEqual(TEXT("removing an unknown friend changes nothing"), P->GetFriendNames().Num(), 1);

	P->ResetAllData();	// leave the checkout clean
	return true;
}

#endif
