// Automation tests of the per-frame work switched off for the game thread budget (no network).
// Run: UnrealEditor-Cmd fps.uproject -ExecCmds="Automation RunTests RIXE.FrameCost; Quit" -nullrhi -unattended
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "RixeFrameCost.h"

#include "Components/BoxComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"

namespace RixeFrameCostTests
{
	UClass* Load(const TCHAR* Path)
	{
		return LoadClass<AActor>(nullptr, Path);
	}

	constexpr const TCHAR* Bullet = TEXT("/Game/Variant_Shooter/Blueprints/Pickups/Projectiles/BP_ShooterProjectile_Bullet.BP_ShooterProjectile_Bullet_C");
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeFrameCostPelletsTest, "RIXE.FrameCost.Pellets",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeFrameCostPelletsTest::RunTest(const FString& Parameters)
{
	UClass* BulletClass = RixeFrameCostTests::Load(RixeFrameCostTests::Bullet);
	if (!TestNotNull(TEXT("bullet class"), BulletClass))
	{
		return false;
	}
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	// Without this no Blueprint event runs: the bullets' own reaction to a hit would be left out.
	World->InitializeActorsForPlay(FURL());

	// A Shotgun shot: every pellet starts at the same point and flies its own way in a cone of 6.5 degrees.
	const auto Shoot = [World, BulletClass](const FVector& Muzzle)
	{
		TArray<AActor*> Pellets;
		for (int32 i = 0; i < 9; ++i)
		{
			const float Turn = UE_TWO_PI * i / 9;
			const FTransform Start(FRotator(6.5f * FMath::Sin(Turn), 6.5f * FMath::Cos(Turn), 0.f), Muzzle);
			FActorSpawnParameters Spawn;
			Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			Pellets.Add(World->SpawnActor<AActor>(BulletClass, Start, Spawn));
		}
		return Pellets;
	};
	// Flies each pellet in turn, as its movement component does, and counts those stopped by Target (by anything if null).
	const auto CountStopped = [](const TArray<AActor*>& Pellets, float Distance, const AActor* Target = nullptr)
	{
		int32 Stopped = 0;
		for (AActor* Pellet : Pellets)
		{
			FHitResult Hit;
			Pellet->GetRootComponent()->MoveComponent(Pellet->GetActorForwardVector() * Distance, Pellet->GetActorRotation(), true, &Hit);
			Stopped += Hit.bBlockingHit && (!Target || Hit.GetActor() == Target) ? 1 : 0;
		}
		return Stopped;
	};
	// A wide body with a character's collision, 1.5 m in front of the muzzle.
	const auto StandInFront = [World](const FVector& Muzzle)
	{
		AActor* Target = World->SpawnActor<AActor>();
		UBoxComponent* Body = NewObject<UBoxComponent>(Target);
		Target->SetRootComponent(Body);
		Body->InitBoxExtent(FVector(10.f, 1000.f, 1000.f));
		Body->SetCollisionProfileName(UCollisionProfile::Pawn_ProfileName);
		Body->RegisterComponent();
		Body->SetWorldLocation(Muzzle + FVector(150.f, 0.f, 0.f));
		return Target;
	};

	// Without the watcher: this is the defect, and the proof that the check below can fail.
	const TArray<AActor*> Before = Shoot(FVector::ZeroVector);
	if (TestFalse(TEXT("a pellet is missing"), Before.Contains(nullptr)))
	{
		TestTrue(TEXT("pellets left alone stop each other"), CountStopped(Before, 1000.f) > 0);
	}

	// The rule applied when the pellets appear, but not after a hit: the spent pellets stop the next ones.
	const FVector HalfDone(0.f, 200000.f, 0.f);
	const TArray<AActor*> Close = Shoot(HalfDone);
	if (TestFalse(TEXT("a pellet of the close shot is missing"), Close.Contains(nullptr)))
	{
		for (AActor* Pellet : Close)
		{
			URixeFrameCostSubsystem::LetBulletsCross(Pellet);
		}
		TestTrue(TEXT("spent pellets left alone stop the next ones"), CountStopped(Close, 300.f, StandInFront(HalfDone)) < 9);
	}

	URixeFrameCostSubsystem* Watcher = World->GetSubsystem<URixeFrameCostSubsystem>();
	if (TestNotNull(TEXT("the watcher runs in a game world"), Watcher))
	{
		Watcher->OnWorldBeginPlay(*World);
		const FVector Muzzle(0.f, 100000.f, 0.f);
		const TArray<AActor*> After = Shoot(Muzzle);
		if (TestFalse(TEXT("a pellet of the second shot is missing"), After.Contains(nullptr)))
		{
			TestEqual(TEXT("pellets stopped by another pellet"), CountStopped(After, 1000.f), 0);
		}
		// Only the other bullets are let through: a character in the way takes all nine, even at close range.
		const FVector NearMuzzle(0.f, 300000.f, 0.f);
		const TArray<AActor*> Near = Shoot(NearMuzzle);
		if (TestFalse(TEXT("a pellet of the last shot is missing"), Near.Contains(nullptr)))
		{
			TestEqual(TEXT("pellets that reach a character at close range"), CountStopped(Near, 300.f, StandInFront(NearMuzzle)), 9);
		}
	}
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeFrameCostShooterTest, "RIXE.FrameCost.Shooter",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeFrameCostShooterTest::RunTest(const FString& Parameters)
{
	UClass* BulletClass = RixeFrameCostTests::Load(RixeFrameCostTests::Bullet);
	if (!TestNotNull(TEXT("bullet class"), BulletClass))
	{
		return false;
	}
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	// Without this no Blueprint event runs: a bullet that is touched would not be spent.
	World->InitializeActorsForPlay(FURL());

	// A body with a character's size and collision.
	const auto Stand = [World](const FVector& Place)
	{
		APawn* Pawn = World->SpawnActor<APawn>();
		UBoxComponent* Body = NewObject<UBoxComponent>(Pawn);
		Pawn->SetRootComponent(Body);
		Body->InitBoxExtent(FVector(40.f, 40.f, 90.f));
		Body->SetCollisionProfileName(UCollisionProfile::Pawn_ProfileName);
		Body->RegisterComponent();
		Body->SetWorldLocation(Place);
		return Pawn;
	};
	// Fires as BP_ShooterWeaponBase does: the shooter is the bullet's owner and instigator.
	const auto Fire = [World, BulletClass](APawn* Shooter)
	{
		FActorSpawnParameters Spawn;
		Spawn.Owner = Shooter;
		Spawn.Instigator = Shooter;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return World->SpawnActor<AActor>(BulletClass, FTransform(Shooter->GetActorLocation() + FVector(80.f, 0.f, 0.f)), Spawn);
	};
	// One step forward, longer than the way to the bullet. Returns what stopped it.
	const auto Step = [](APawn* Walker, float Distance = 60.f)
	{
		FHitResult Hit;
		Walker->GetRootComponent()->MoveComponent(FVector(Distance, 0.f, 0.f), Walker->GetActorRotation(), true, &Hit);
		return Hit.bBlockingHit ? Hit.GetActor() : nullptr;
	};
	// A spent bullet goes on without collision: it hurts nobody any more.
	const auto IsSpent = [](const AActor* Bullet)
	{
		return Cast<UPrimitiveComponent>(Bullet->GetRootComponent())->GetCollisionEnabled() == ECollisionEnabled::NoCollision;
	};

	// Without the watcher: this is the defect, and the proof that the checks below can fail.
	APawn* Blocked = Stand(FVector::ZeroVector);
	if (AActor* Own = Fire(Blocked); TestNotNull(TEXT("first bullet"), Own))
	{
		TestFalse(TEXT("a bullet that has just appeared is ready to hit"), IsSpent(Own));
		TestTrue(TEXT("without the rule a shooter is stopped by his own bullet"), Step(Blocked) == Own);
		TestTrue(TEXT("and that bullet is lost"), IsSpent(Own));
	}

	URixeFrameCostSubsystem* Watcher = World->GetSubsystem<URixeFrameCostSubsystem>();
	if (TestNotNull(TEXT("the watcher runs in a game world"), Watcher))
	{
		Watcher->OnWorldBeginPlay(*World);
		APawn* Shooter = Stand(FVector(0.f, 100000.f, 0.f));
		APawn* Other = Stand(FVector(-100.f, 100000.f, 0.f));
		if (AActor* Own = Fire(Shooter); TestNotNull(TEXT("second bullet"), Own))
		{
			TestNull(TEXT("what stops the shooter"), Step(Shooter));
			TestFalse(TEXT("his bullet is still ready to hit"), IsSpent(Own));
			// Only the shooter is let through: out of the way, the other character meets the bullet.
			Shooter->SetActorLocation(FVector(0.f, 150000.f, 0.f));
			TestTrue(TEXT("another character is stopped by the bullet"), Step(Other, 300.f) == Own);
			TestTrue(TEXT("and the bullet is spent on him"), IsSpent(Own));
		}

		// A long burst: the bullets already gone must not stay in the list the shooter's body reads at every move.
		for (int32 i = 0; i < 50; ++i)
		{
			if (AActor* Own = Fire(Shooter))
			{
				Own->Destroy();
			}
		}
		const int32 Kept = Cast<UPrimitiveComponent>(Shooter->GetRootComponent())->GetMoveIgnoreActors().Num();
		TestTrue(FString::Printf(TEXT("bullets kept in the list after the burst: %d"), Kept), Kept <= 2);
	}
	// A bullet nobody fired (fired by an actor that is not a character) changes nothing.
	URixeFrameCostSubsystem::LetShooterThrough(nullptr);
	URixeFrameCostSubsystem::LetShooterThrough(World->SpawnActor<AActor>(BulletClass, FTransform(FVector(0.f, 200000.f, 0.f))));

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

		// Shown meshes keep their tick, a few times a second: it also picks their level of detail.
		int32 Slowed = 0;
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
			TestEqual(Mesh->GetName() + TEXT(" shown: ticks less often only if nothing animates it"),
				Mesh->GetComponentTickInterval() > 0.f, URixeFrameCostSubsystem::IsStillMesh(Mesh));
			Slowed += Mesh->GetComponentTickInterval() > 0.f ? 1 : 0;
		}
		TestTrue(TEXT("shown weapon meshes tick less often"), Slowed > 0);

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
