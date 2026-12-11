// Automation tests of the RIXE local player: what a login sends must not come from this PC.
#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "RixeLocalPlayer.h"
#include "Engine/Engine.h"
#include "Net/OnlineEngineInterface.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeLoginIdentityTest, "RIXE.LoginIdentity",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeLoginIdentityTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("the engine creates the RIXE local player"),
		GEngine->LocalPlayerClass && GEngine->LocalPlayerClass->IsChildOf(URixeLocalPlayer::StaticClass()));

	const FString FromPc(TEXT("DESKTOP-EXAMPLE-user"));
	const FUniqueNetIdRepl PlatformId(UOnlineEngineInterface::Get()->CreateUniquePlayerIdWrapper(FromPc, FName(TEXT("NULL"))));
	if (!TestTrue(TEXT("a Null platform id can be made"), PlatformId.IsValid()))
	{
		return false;
	}
	URixeLocalPlayer* First = NewObject<URixeLocalPlayer>(GEngine);
	URixeLocalPlayer* Second = NewObject<URixeLocalPlayer>(GEngine);
	First->SetCachedUniqueNetId(PlatformId);
	Second->SetCachedUniqueNetId(PlatformId);

	const FUniqueNetIdRepl Sent = First->GetPreferredUniqueNetId();
	TestTrue(TEXT("an id is still sent"), Sent.IsValid());
	TestFalse(TEXT("it holds nothing of the platform id"), Sent.ToString().Contains(TEXT("DESKTOP")));
	TestEqual(TEXT("same id for the whole launch"), First->GetPreferredUniqueNetId().ToString(), Sent.ToString());
	TestNotEqual(TEXT("another player or launch gets another id"), Second->GetPreferredUniqueNetId().ToString(), Sent.ToString());
	TestEqual(TEXT("no nickname"), First->GetNickname(), FString());
	return true;
}

#endif
