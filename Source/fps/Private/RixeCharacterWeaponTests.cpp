// Automation tests: a weapon that reached the client before its pawn still tells the pawn that it is in hand, and a weapon
// taken on the map is the one that the host tells everybody about (no network).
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeWeaponTakenTest, "RIXE.Weapon.TakenOnTheMap",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeWeaponTakenTest::RunTest(const FString& Parameters)
{
	UClass* PawnClass = LoadClass<ARixeCharacter>(nullptr, TEXT("/Game/Variant_Shooter/Blueprints/BP_ShooterCharacter.BP_ShooterCharacter_C"));
	UClass* PistolClass = LoadClass<AActor>(nullptr, TEXT("/Game/Variant_Shooter/Blueprints/Pickups/Weapons/BP_ShooterWeapon_Pistol.BP_ShooterWeapon_Pistol_C"));
	UClass* RifleClass = LoadClass<AActor>(nullptr, TEXT("/Game/Variant_Shooter/Blueprints/Pickups/Weapons/BP_ShooterWeapon_Rifle.BP_ShooterWeapon_Rifle_C"));
	if (!TestNotNull(TEXT("pawn class"), PawnClass) || !TestNotNull(TEXT("pistol class"), PistolClass) || !TestNotNull(TEXT("rifle class"), RifleClass))
	{
		return false;
	}
	const FArrayProperty* Owned = FindFProperty<FArrayProperty>(PawnClass, TEXT("Owned Weapons"));
	const FObjectPropertyBase* Item = Owned ? CastField<FObjectPropertyBase>(Owned->Inner) : nullptr;
	const FObjectPropertyBase* Current = FindFProperty<FObjectPropertyBase>(PawnClass, TEXT("Current Weapon"));
	const FIntProperty* Index = FindFProperty<FIntProperty>(PawnClass, TEXT("RixeWeaponIdxRep"));
	UFunction* Take = PawnClass->FindFunctionByName(TEXT("Add Weapon Class"));	// what a pickup of the map calls
	if (!TestNotNull(TEXT("Owned Weapons"), Item) || !TestNotNull(TEXT("Current Weapon"), Current) || !TestNotNull(TEXT("RixeWeaponIdxRep"), Index)
		|| !TestNotNull(TEXT("Add Weapon Class"), Take) || !TestEqual(TEXT("one class"), static_cast<int32>(Take->ParmsSize), static_cast<int32>(sizeof(UClass*))))
	{
		return false;
	}
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	{
		FEditorScriptExecutionGuard ScriptGuard;	// the world has not begun play
		ARixeCharacter* Pawn = World->SpawnActor<ARixeCharacter>(PawnClass);
		AActor* Pistol = World->SpawnActor<AActor>(PistolClass);
		if (TestNotNull(TEXT("pawn"), Pawn) && TestNotNull(TEXT("pistol"), Pistol))
		{
			FScriptArrayHelper_InContainer List(Owned, Pawn);
			auto Shared = [&] { return Index->GetPropertyValue_InContainer(Pawn); };
			auto InHand = [&] { return Current->GetObjectPropertyValue_InContainer(Pawn); };

			// The equipment of the start: two weapons, the first one in hand. Its index is not touched.
			List.Resize(2);
			Item->SetObjectPropertyValue(List.GetRawPtr(0), Pistol);
			Item->SetObjectPropertyValue(List.GetRawPtr(1), World->SpawnActor<AActor>(PistolClass));
			Current->SetObjectPropertyValue_InContainer(Pawn, Pistol);
			Index->SetPropertyValue_InContainer(Pawn, 0);
			Pawn->RixeShareTakenWeapon();
			TestEqual(TEXT("the start keeps its index"), Shared(), 0);

			UClass* Wanted = RifleClass;
			Pawn->ProcessEvent(Take, &Wanted);
			if (TestEqual(TEXT("the rifle is added"), List.Num(), 3))
			{
				const UObject* Rifle = Item->GetObjectPropertyValue(List.GetRawPtr(2));
				TestTrue(TEXT("a rifle"), Rifle && Rifle->IsA(RifleClass));
				TestTrue(TEXT("the rifle is in hand"), InHand() == Rifle);
				TestEqual(TEXT("the Blueprint leaves the index on the old weapon (the bug)"), Shared(), 0);
				Pawn->RixeShareTakenWeapon();
				TestEqual(TEXT("everybody is told about the rifle"), Shared(), 2);

				// The player goes back to the first weapon: the index is their choice again.
				Index->SetPropertyValue_InContainer(Pawn, 0);
				Pawn->RixeShareTakenWeapon();
				TestEqual(TEXT("a later choice is kept"), Shared(), 0);

				// A weapon added without being in hand, then a list made shorter (Gun Game).
				List.Resize(4);
				Pawn->RixeShareTakenWeapon();
				TestEqual(TEXT("a weapon that is not in hand changes nothing"), Shared(), 0);
				List.Resize(1);
				Pawn->RixeShareTakenWeapon();
				TestEqual(TEXT("a shorter list changes nothing"), Shared(), 0);
			}
		}
	}
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

#endif
