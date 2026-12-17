// Automation tests of the per-frame work switched off for the game thread budget (no network).
// Run: UnrealEditor-Cmd fps.uproject -ExecCmds="Automation RunTests RIXE.FrameCost; Quit" -nullrhi -unattended
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "RixeFrameCost.h"

#include "Components/PrimitiveComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

namespace RixeFrameCostTests
{
	UClass* Load(const TCHAR* Path)
	{
		return LoadClass<AActor>(nullptr, Path);
	}

	constexpr const TCHAR* Bullet = TEXT("/Game/Variant_Shooter/Blueprints/Pickups/Projectiles/BP_ShooterProjectile_Bullet.BP_ShooterProjectile_Bullet_C");
	constexpr const TCHAR* Pawn = TEXT("/Game/Variant_Shooter/Blueprints/BP_ShooterCharacter.BP_ShooterCharacter_C");
	constexpr const TCHAR* Rifle = TEXT("/Game/Rixe/Weapons/Blueprints/BP_Rixe_AR.BP_Rixe_AR_C");
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeFrameCostBulletTest, "RIXE.FrameCost.Bullet",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeFrameCostBulletTest::RunTest(const FString& Parameters)
{
	UClass* BulletClass = RixeFrameCostTests::Load(RixeFrameCostTests::Bullet);
	if (!TestNotNull(TEXT("bullet class"), BulletClass))
	{
		return false;
	}
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	if (AActor* Bullet = World->SpawnActor<AActor>(BulletClass); TestNotNull(TEXT("bullet"), Bullet))
	{
		TInlineComponentArray<UPrimitiveComponent*> Parts(Bullet);
		TArray<ECollisionEnabled::Type> Enabled;
		TArray<FCollisionResponseContainer> Responses;
		for (const UPrimitiveComponent* Part : Parts)
		{
			Enabled.Add(Part->GetCollisionEnabled());
			Responses.Add(Part->GetCollisionResponseToChannels());
		}

		URixeFrameCostSubsystem::TrimBullet(Bullet);

		TestTrue(TEXT("the bullet has a collision part"), Enabled.ContainsByPredicate([](ECollisionEnabled::Type E) { return E != ECollisionEnabled::NoCollision; }));
		for (int32 i = 0; i < Parts.Num(); ++i)
		{
			const FString Name = Parts[i]->GetName();
			TestFalse(Name + TEXT(" is no navigation obstacle"), Parts[i]->CanEverAffectNavigation());
			TestEqual(Name + TEXT(" keeps its collision mode"), static_cast<int32>(Parts[i]->GetCollisionEnabled()), static_cast<int32>(Enabled[i]));
			TestTrue(Name + TEXT(" keeps its collision responses"), Parts[i]->GetCollisionResponseToChannels() == Responses[i]);
		}
	}
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeFrameCostWeaponTest, "RIXE.FrameCost.Weapon",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeFrameCostWeaponTest::RunTest(const FString& Parameters)
{
	UClass* WeaponClass = RixeFrameCostTests::Load(RixeFrameCostTests::Rifle);
	if (!TestNotNull(TEXT("weapon class"), WeaponClass))
	{
		return false;
	}
	TestTrue(TEXT("a RIXE weapon is a weapon"), URixeFrameCostSubsystem::IsWeaponClass(WeaponClass));
	TestFalse(TEXT("a bullet is not a weapon"), URixeFrameCostSubsystem::IsWeaponClass(RixeFrameCostTests::Load(RixeFrameCostTests::Bullet)));
	TestFalse(TEXT("no class"), URixeFrameCostSubsystem::IsWeaponClass(nullptr));
	TestFalse(TEXT("no mesh"), URixeFrameCostSubsystem::IsIdleMesh(nullptr));

	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	if (AActor* Weapon = World->SpawnActor<AActor>(WeaponClass); TestNotNull(TEXT("weapon"), Weapon))
	{
		const FName Muzzle(TEXT("Muzzle"));
		TInlineComponentArray<USkeletalMeshComponent*> Meshes(Weapon);
		TestTrue(TEXT("the weapon has skeletal meshes"), Meshes.Num() > 0);

		// Shown meshes keep their tick: it also picks their level of detail.
		for (USkeletalMeshComponent* Mesh : Meshes)
		{
			Mesh->SetVisibility(true);
			Mesh->SetHiddenInGame(false);
			Mesh->SetComponentTickEnabled(true);
		}
		URixeFrameCostSubsystem::TrimWeapon(Weapon);
		for (const USkeletalMeshComponent* Mesh : Meshes)
		{
			TestTrue(Mesh->GetName() + TEXT(" shown: still ticks"), Mesh->IsComponentTickEnabled());
		}

		int32 Stopped = 0;
		for (USkeletalMeshComponent* Mesh : Meshes)
		{
			Mesh->SetVisibility(false);
			const FTransform Before = Mesh->GetSocketTransform(Muzzle, RTS_Component);
			URixeFrameCostSubsystem::TrimWeapon(Weapon);
			const FString Name = Mesh->GetName();
			TestEqual(Name + TEXT(" hidden: ticks only if something can move it"), Mesh->IsComponentTickEnabled(), !URixeFrameCostSubsystem::IsIdleMesh(Mesh));
			Stopped += Mesh->IsComponentTickEnabled() ? 0 : 1;

			// Shots start at this socket: same place in the mesh, and it still follows the weapon.
			TestTrue(Name + TEXT(" muzzle unchanged in the mesh"), Mesh->GetSocketTransform(Muzzle, RTS_Component).Equals(Before));
			const FVector Held = Mesh->GetSocketLocation(Muzzle);
			Weapon->AddActorWorldOffset(FVector(100.0, 0.0, 0.0));
			TestTrue(Name + TEXT(" muzzle follows the weapon"), Mesh->GetSocketLocation(Muzzle).Equals(Held + FVector(100.0, 0.0, 0.0), 0.01));
		}
		TestTrue(TEXT("hidden weapon meshes stop ticking"), Stopped > 0);
	}
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeFrameCostPawnDeferralTest, "RIXE.FrameCost.PawnDeferral",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeFrameCostPawnDeferralTest::RunTest(const FString& Parameters)
{
	UClass* PawnClass = RixeFrameCostTests::Load(RixeFrameCostTests::Pawn);
	IConsoleVariable* Switch = IConsoleManager::Get().FindConsoleVariable(TEXT("rixe.PawnKinematicDeferral"));
	if (!TestNotNull(TEXT("pawn class"), PawnClass) || !TestNotNull(TEXT("switch"), Switch))
	{
		return false;
	}
	const int32 Saved = Switch->GetInt();
	TestEqual(TEXT("on by default"), Saved, 1);

	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (AActor* Pawn = World->SpawnActor<AActor>(PawnClass, FTransform::Identity, Params); TestNotNull(TEXT("pawn"), Pawn))
	{
		TInlineComponentArray<USkeletalMeshComponent*> Meshes(Pawn);
		TestTrue(TEXT("the pawn has skeletal meshes"), Meshes.Num() > 0);

		Switch->Set(0, ECVF_SetByConsole);
		URixeFrameCostSubsystem::DeferKinematicBodies(Pawn);
		for (const USkeletalMeshComponent* Mesh : Meshes)
		{
			TestFalse(Mesh->GetName() + TEXT(" switch off: engine default"), static_cast<bool>(Mesh->bDeferKinematicBoneUpdate));
		}

		Switch->Set(1, ECVF_SetByConsole);
		URixeFrameCostSubsystem::DeferKinematicBodies(Pawn);
		for (const USkeletalMeshComponent* Mesh : Meshes)
		{
			TestTrue(Mesh->GetName() + TEXT(" bodies moved once per frame"), static_cast<bool>(Mesh->bDeferKinematicBoneUpdate));
			TestTrue(Mesh->GetName() + TEXT(" keeps its hit bodies"), Mesh->GetBodyInstance() != nullptr);
		}
	}
	Switch->Set(Saved, ECVF_SetByConsole);
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeFrameCostPhysicsSyncTest, "RIXE.FrameCost.PhysicsSync",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeFrameCostPhysicsSyncTest::RunTest(const FString& Parameters)
{
	// Config/DefaultEngine.ini: animated bodies are not copied back from the physics step.
	const IConsoleVariable* Sync = IConsoleManager::Get().FindConsoleVariable(TEXT("P.Chaos.SyncKinematicOnGameThread"));
	if (TestNotNull(TEXT("the engine still has the setting"), Sync))
	{
		TestEqual(TEXT("kinematic bodies are not synced back"), Sync->GetInt(), 0);
	}
	return true;
}

#endif
