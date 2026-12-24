// Per-frame engine work switched off without any effect on the game, and the bullets' collision rules (see the header).
#include "RixeFrameCost.h"

#include "RixeAudio.h"

#include "Components/PrimitiveComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"
#include "TimerManager.h"
#include "UObject/UObjectIterator.h"

static TAutoConsoleVariable<float> CVarRixeWeaponMeshInterval(TEXT("rixe.perf.WeaponMeshInterval"), 0.2f,
	TEXT("Seconds between two ticks of a shown weapon mesh that has no animation. 0: every frame. For measurements."),
	FConsoleVariableDelegate::CreateLambda([](IConsoleVariable*)
	{
		for (TObjectIterator<URixeFrameCostSubsystem> It; It; ++It)
		{
			if (UWorld* World = It->GetWorld())
			{
				for (TActorIterator<AActor> Actor(World); Actor; ++Actor)
				{
					if (URixeFrameCostSubsystem::IsWeaponClass(Actor->GetClass()))
					{
						URixeFrameCostSubsystem::TrimWeapon(*Actor);
					}
				}
			}
		}
	}));

bool URixeFrameCostSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void URixeFrameCostSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	SpawnHandle = InWorld.AddOnActorSpawnedHandler(FOnActorSpawned::FDelegate::CreateUObject(this, &URixeFrameCostSubsystem::Watch));
	for (TActorIterator<AActor> It(&InWorld); It; ++It)
	{
		Watch(*It);
	}
}

void URixeFrameCostSubsystem::Deinitialize()
{
	if (const UWorld* World = GetWorld())
	{
		World->RemoveOnActorSpawnedHandler(SpawnHandle);
	}
	Super::Deinitialize();
}

void URixeFrameCostSubsystem::Watch(AActor* Actor)
{
	if (!Actor)
	{
		return;
	}
	if (URixeAudioSubsystem::IsBulletClass(Actor->GetClass()))
	{
		TrimBullet(Actor);
		// This event comes before the bullet's first move: no pellet has touched another one yet.
		LetBulletsCross(Actor);
		LetShooterThrough(Actor);
		// Sent after the Blueprint's own hit event, so after its change of collision profile.
		Actor->OnActorHit.AddUniqueDynamic(this, &URixeFrameCostSubsystem::HandleBulletHit);
	}
	else if (IsWeaponClass(Actor->GetClass()))
	{
		// On a client the weapon's BeginPlay, which hides the meshes, runs after this event.
		GetWorld()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(Actor, [Actor]()
		{
			TrimWeapon(Actor);
		}));
	}
}

void URixeFrameCostSubsystem::HandleBulletHit(AActor* SelfActor, AActor* /*OtherActor*/, FVector /*NormalImpulse*/, const FHitResult& /*Hit*/)
{
	LetBulletsCross(SelfActor);
}

bool URixeFrameCostSubsystem::IsWeaponClass(const UClass* Class)
{
	for (const UClass* C = Class; C; C = C->GetSuperClass())
	{
		if (C->GetName() == TEXT("BP_ShooterWeaponBase_C"))
		{
			return true;
		}
	}
	return false;
}

void URixeFrameCostSubsystem::TrimBullet(AActor* Bullet)
{
	if (!Bullet)
	{
		return;
	}
	TInlineComponentArray<UActorComponent*> Components(Bullet);
	for (UActorComponent* Component : Components)
	{
		Component->SetCanEverAffectNavigation(false);
	}
}

void URixeFrameCostSubsystem::LetBulletsCross(AActor* Bullet)
{
	if (!Bullet)
	{
		return;
	}
	TInlineComponentArray<UPrimitiveComponent*> Parts(Bullet);
	for (UPrimitiveComponent* Part : Parts)
	{
		// The bullets' object channel, "Projectile" in Config/DefaultEngine.ini.
		Part->SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Ignore);
	}
}

void URixeFrameCostSubsystem::LetShooterThrough(AActor* Bullet)
{
	const APawn* Shooter = Bullet ? Bullet->GetInstigator() : nullptr;
	if (UPrimitiveComponent* Body = Shooter ? Cast<UPrimitiveComponent>(Shooter->GetRootComponent()) : nullptr)
	{
		// The copy is not needed, but making it drops the bullets already destroyed: the list is read at every move.
		Body->CopyArrayOfMoveIgnoreActors();
		Body->IgnoreActorWhenMoving(Bullet, true);
	}
}

bool URixeFrameCostSubsystem::IsStillMesh(const USkeletalMeshComponent* Mesh)
{
	const USkeletalMesh* Asset = Mesh ? Mesh->GetSkeletalMeshAsset() : nullptr;
	return Asset
		&& !Mesh->HasValidAnimationInstance()
		&& !Mesh->LeaderPoseComponent.IsValid()
		&& !Asset->HasActiveClothingAssets()
		&& !Mesh->IsAnySimulatingPhysics();
}

bool URixeFrameCostSubsystem::IsIdleMesh(const USkeletalMeshComponent* Mesh)
{
	return IsStillMesh(Mesh) && (!Mesh->GetVisibleFlag() || Mesh->bHiddenInGame);
}

void URixeFrameCostSubsystem::TrimWeapon(AActor* Weapon)
{
	if (!Weapon)
	{
		return;
	}
	const float Interval = FMath::Max(0.f, CVarRixeWeaponMeshInterval.GetValueOnGameThread());
	TInlineComponentArray<USkeletalMeshComponent*> Meshes(Weapon);
	for (USkeletalMeshComponent* Mesh : Meshes)
	{
		if (IsIdleMesh(Mesh))
		{
			Mesh->SetComponentTickEnabled(false);
			// Registering again (a level change, a new owner) would otherwise switch it back on.
			Mesh->PrimaryComponentTick.bStartWithTickEnabled = false;
		}
		else if (IsStillMesh(Mesh))
		{
			Mesh->SetComponentTickIntervalAndCooldown(Interval);
		}
	}
}
