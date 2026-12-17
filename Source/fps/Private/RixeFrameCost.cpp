// Per-frame engine work switched off without any effect on the game (see the header).
#include "RixeFrameCost.h"

#include "RixeAudio.h"

#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"
#include "HAL/IConsoleManager.h"
#include "TimerManager.h"

static TAutoConsoleVariable<int32> CVarRixePawnKinematicDeferral(TEXT("rixe.PawnKinematicDeferral"), 1,
	TEXT("1: the hit bodies of a pawn's skeletal meshes are moved once per frame, just before the physics step (default). 0: engine default, moved at every transform and animation update."),
	ECVF_Default);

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
	}
	else if (IsWeaponClass(Actor->GetClass()))
	{
		// On a client the weapon's BeginPlay, which hides the meshes, runs after this event.
		GetWorld()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(Actor, [Actor]()
		{
			TrimWeapon(Actor);
		}));
		DeferKinematicBodies(Actor);
	}
	else if (Actor->IsA<ACharacter>())
	{
		DeferKinematicBodies(Actor);
	}
}

void URixeFrameCostSubsystem::DeferKinematicBodies(AActor* Owner)
{
	if (!Owner || CVarRixePawnKinematicDeferral.GetValueOnGameThread() == 0)
	{
		return;
	}
	TInlineComponentArray<USkeletalMeshComponent*> Meshes(Owner);
	for (USkeletalMeshComponent* Mesh : Meshes)
	{
		Mesh->bDeferKinematicBoneUpdate = true;
	}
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
