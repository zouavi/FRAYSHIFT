// Per-frame engine work switched off without any effect on the game, and the bullets' collision rule (see the header).
#include "RixeFrameCost.h"

#include "RixeAudio.h"

#include "Components/PrimitiveComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "TimerManager.h"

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

bool URixeFrameCostSubsystem::IsIdleMesh(const USkeletalMeshComponent* Mesh)
{
	const USkeletalMesh* Asset = Mesh ? Mesh->GetSkeletalMeshAsset() : nullptr;
	return Asset
		&& (!Mesh->GetVisibleFlag() || Mesh->bHiddenInGame)
		&& !Mesh->HasValidAnimationInstance()
		&& !Mesh->LeaderPoseComponent.IsValid()
		&& !Asset->HasActiveClothingAssets()
		&& !Mesh->IsAnySimulatingPhysics();
}

void URixeFrameCostSubsystem::TrimWeapon(AActor* Weapon)
{
	if (!Weapon)
	{
		return;
	}
	TInlineComponentArray<USkeletalMeshComponent*> Meshes(Weapon);
	for (USkeletalMeshComponent* Mesh : Meshes)
	{
		if (IsIdleMesh(Mesh))
		{
			Mesh->SetComponentTickEnabled(false);
			// Registering again (a level change, a new owner) would otherwise switch it back on.
			Mesh->PrimaryComponentTick.bStartWithTickEnabled = false;
		}
	}
}
