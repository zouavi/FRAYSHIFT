// Automation tests of the weapons that lie on a map, decided by the host (no network).
// Run: UnrealEditor-Cmd fps.uproject -ExecCmds="Automation RunTests RIXE.SharedPickups; Quit" -nullrhi -unattended
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "RixeSharedPickups.h"

#include "Components/PrimitiveComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeSharedPickupsTest, "RIXE.SharedPickups.HostDecides",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeSharedPickupsTest::RunTest(const FString& Parameters)
{
	UClass* PickupClass = LoadClass<AActor>(nullptr, TEXT("/Game/Variant_Shooter/Blueprints/Pickups/BP_ShooterPickup.BP_ShooterPickup_C"));
	if (!TestNotNull(TEXT("pickup class"), PickupClass))
	{
		return false;
	}
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	auto Part = [](const AActor* Actor, const TCHAR* Name) -> UPrimitiveComponent*
	{
		TInlineComponentArray<UPrimitiveComponent*> Parts(Actor);
		UPrimitiveComponent** Found = Parts.FindByPredicate([Name](const UPrimitiveComponent* P) { return P->GetName() == Name; });
		return Found ? *Found : nullptr;
	};
	AActor* Host = World->SpawnActor<AActor>(PickupClass);
	AActor* Player = World->SpawnActor<AActor>(PickupClass);
	UPrimitiveComponent* HostMesh = Host ? Part(Host, TEXT("StaticMesh")) : nullptr;
	UPrimitiveComponent* HostSphere = Host ? Part(Host, TEXT("SphereCollision")) : nullptr;
	UPrimitiveComponent* PlayerSphere = Player ? Part(Player, TEXT("SphereCollision")) : nullptr;
	if (TestNotNull(TEXT("mesh"), HostMesh) && TestNotNull(TEXT("sphere"), HostSphere) && TestNotNull(TEXT("sphere of the player"), PlayerSphere))
	{
		TestTrue(TEXT("the template's pickup is known"), URixeSharedPickups::IsPickup(Host));
		TestFalse(TEXT("another actor is not one"), URixeSharedPickups::IsPickup(World->SpawnActor<AStaticMeshActor>()));
		TestFalse(TEXT("nothing is not one"), URixeSharedPickups::IsPickup(nullptr));
		TestFalse(TEXT("the template sends nothing (the bug)"), Host->GetIsReplicated());

		URixeSharedPickups::Prepare(*Host, true);
		TestTrue(TEXT("the host sends it"), Host->GetIsReplicated() && Host->bAlwaysRelevant);
		TestTrue(TEXT("the host sees who walks on it"), HostSphere->GetGenerateOverlapEvents());
		URixeSharedPickups::Prepare(*Player, false);
		TestFalse(TEXT("a player does not decide"), PlayerSphere->GetGenerateOverlapEvents());
		TestFalse(TEXT("and sends nothing"), Player->GetIsReplicated());

		TestFalse(TEXT("nothing to say at first"), URixeSharedPickups::ShareState(*Host));
		TestTrue(TEXT("shown"), URixeSharedPickups::IsShown(*Host));
		HostMesh->SetHiddenInGame(true);	// what the Blueprint does when it is taken
		TestTrue(TEXT("taken: said once"), URixeSharedPickups::ShareState(*Host));
		TestTrue(TEXT("the flag that the players receive"), Host->IsHidden());
		TestFalse(TEXT("not shown"), URixeSharedPickups::IsShown(*Host));
		TestFalse(TEXT("not said again"), URixeSharedPickups::ShareState(*Host));
		HostMesh->SetHiddenInGame(false);
		TestTrue(TEXT("back: said once"), URixeSharedPickups::ShareState(*Host));
		TestTrue(TEXT("shown again"), !Host->IsHidden() && URixeSharedPickups::IsShown(*Host));

		Player->SetActorHiddenInGame(true);	// received from the host
		TestFalse(TEXT("the player sees that it is taken"), URixeSharedPickups::IsShown(*Player));
		Player->SetActorHiddenInGame(false);
		TestTrue(TEXT("and that it is back"), URixeSharedPickups::IsShown(*Player));
	}
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

#endif
