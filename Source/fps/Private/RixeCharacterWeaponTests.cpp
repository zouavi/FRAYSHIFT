// Automation test: a weapon that reached the client before its pawn still tells the pawn that it is in hand (no network).
// Run: UnrealEditor-Cmd fps.uproject -ExecCmds="Automation RunTests RIXE.Weapon; Quit" -nullrhi -unattended
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "RixeCharacter.h"
#include "Animation/AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "UObject/Script.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeWeaponOwnerTest, "RIXE.Weapon.ArrivesBeforePawn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeWeaponOwnerTest::RunTest(const FString& Parameters)
{
	UClass* PawnClass = LoadClass<ARixeCharacter>(nullptr, TEXT("/Game/Variant_Shooter/Blueprints/BP_ShooterCharacter.BP_ShooterCharacter_C"));
	UClass* WeaponClass = LoadClass<AActor>(nullptr, TEXT("/Game/Variant_Shooter/Blueprints/Pickups/Weapons/BP_ShooterWeapon_Rifle.BP_ShooterWeapon_Rifle_C"));
	if (!TestNotNull(TEXT("pawn class"), PawnClass) || !TestNotNull(TEXT("weapon class"), WeaponClass))
	{
		return false;
	}
	const FArrayProperty* Owned = FindFProperty<FArrayProperty>(PawnClass, TEXT("Owned Weapons"));
	const FObjectPropertyBase* Item = Owned ? CastField<FObjectPropertyBase>(Owned->Inner) : nullptr;
	const FObjectPropertyBase* View = FindFProperty<FObjectPropertyBase>(PawnClass, TEXT("FirstPersonMesh"));
	const FClassProperty* Pose = FindFProperty<FClassProperty>(WeaponClass, TEXT("First Person Anim Instance"));
	UFunction* Take = PawnClass->FindFunctionByName(TEXT("RixeApplyWeaponIdx"));
	if (!TestNotNull(TEXT("Owned Weapons"), Item) || !TestNotNull(TEXT("FirstPersonMesh"), View) || !TestNotNull(TEXT("First Person Anim Instance"), Pose)
		|| !TestNotNull(TEXT("RixeApplyWeaponIdx"), Take) || !TestEqual(TEXT("one index"), static_cast<int32>(Take->ParmsSize), static_cast<int32>(sizeof(int32))))
	{
		return false;
	}
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	{
		FEditorScriptExecutionGuard ScriptGuard;	// the world has not begun play
		// What the client holds when "Owned Weapons" is told to the Blueprint: the weapon is there, its owner is not.
		auto Receive = [&](bool bNetReceive)
		{
			ARixeCharacter* Pawn = World->SpawnActor<ARixeCharacter>(PawnClass);
			AActor* Weapon = World->SpawnActor<AActor>(WeaponClass);
			if (!TestNotNull(TEXT("pawn"), Pawn) || !TestNotNull(TEXT("weapon"), Weapon))
			{
				return false;
			}
			FScriptArrayHelper_InContainer List(Owned, Pawn);
			List.Resize(2);
			Item->SetObjectPropertyValue(List.GetRawPtr(0), Weapon);	// the second one has not arrived: no crash
			if (bNetReceive)
			{
				Pawn->PostNetReceive();
				TestTrue(TEXT("the pawn owns its weapon"), Weapon->GetOwner() == Pawn);
			}
			int32 Index = 0;
			Pawn->ProcessEvent(Take, &Index);
			const USkeletalMeshComponent* Arms = Cast<USkeletalMeshComponent>(View->GetObjectPropertyValue_InContainer(Pawn));
			const UObject* Wanted = Pose->GetObjectPropertyValue_InContainer(Weapon);
			return Wanted && Arms && Arms->GetAnimInstance() && Arms->GetAnimInstance()->GetClass() == Wanted;
		};
		TestFalse(TEXT("no owner: the arms don't take the weapon (the bug)"), Receive(false));
		TestTrue(TEXT("owner set on reception: the arms take the weapon"), Receive(true));

		// A weapon that already has an owner keeps it.
		ARixeCharacter* Holder = World->SpawnActor<ARixeCharacter>(PawnClass);
		ARixeCharacter* Other = World->SpawnActor<ARixeCharacter>(PawnClass);
		FActorSpawnParameters Params;
		Params.Owner = Holder;
		AActor* Held = World->SpawnActor<AActor>(WeaponClass, FTransform::Identity, Params);
		FScriptArrayHelper_InContainer List(Owned, Other);
		List.Resize(1);
		Item->SetObjectPropertyValue(List.GetRawPtr(0), Held);
		Other->PostNetReceive();
		TestTrue(TEXT("an owner is never replaced"), Held && Held->GetOwner() == Holder);
	}
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

#endif
