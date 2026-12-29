// The weapons that lie on a map, the same for everybody (see the header).
#include "RixeSharedPickups.h"

#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

// Off unless the build asks for it, like in RixeTestCommands.cpp.
#ifndef RIXE_TEST_AIM
#define RIXE_TEST_AIM 0
#endif

DEFINE_LOG_CATEGORY_STATIC(LogRixeSharedPickups, Log, All);

namespace
{
	const FName EnablePickup(TEXT("Enable Pickup"));

	UPrimitiveComponent* PartOf(const AActor& Actor, const TCHAR* Name)
	{
		TInlineComponentArray<UPrimitiveComponent*> Parts(&Actor);
		for (UPrimitiveComponent* Part : Parts)
		{
			if (Part->GetName() == Name)
			{
				return Part;
			}
		}
		return nullptr;
	}
	/** What walks on it. */
	UPrimitiveComponent* Reach(const AActor& Actor) { return PartOf(Actor, TEXT("SphereCollision")); }
	/** What is drawn. */
	UPrimitiveComponent* Mesh(const AActor& Actor) { return PartOf(Actor, TEXT("StaticMesh")); }
}

bool URixeSharedPickups::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId URixeSharedPickups::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(URixeSharedPickups, STATGROUP_Tickables);
}

bool URixeSharedPickups::IsPickup(const AActor* Actor)
{
	const UFunction* Enable = Actor ? Actor->FindFunction(EnablePickup) : nullptr;
	return Enable && Enable->ParmsSize == 0 && Reach(*Actor) && Mesh(*Actor);
}

bool URixeSharedPickups::IsShown(const AActor& Pickup)
{
	const UPrimitiveComponent* Drawn = Mesh(Pickup);
	return Drawn && !Drawn->bHiddenInGame && !Pickup.IsHidden();
}

void URixeSharedPickups::Prepare(AActor& Pickup, const bool bHost)
{
	if (bHost)
	{
		Pickup.bAlwaysRelevant = true;		// five small actors per map
		// Each change is sent at once (ShareState). When that packet is lost, the change goes again at the next update: with two
		// updates per second, a player saw for more than a second a weapon that was already taken.
		Pickup.SetNetUpdateFrequency(10.f);
		Pickup.SetReplicates(true);
	}
	else if (UPrimitiveComponent* Sphere = Reach(Pickup))
	{
		Sphere->SetGenerateOverlapEvents(false);
	}
}

bool URixeSharedPickups::ShareState(AActor& Pickup)
{
	const UPrimitiveComponent* Drawn = Mesh(Pickup);
	if (!Drawn || Pickup.IsHidden() == Drawn->bHiddenInGame)
	{
		return false;
	}
	Pickup.SetActorHiddenInGame(Drawn->bHiddenInGame);
	Pickup.ForceNetUpdate();
	return true;
}

void URixeSharedPickups::ShowBack(AActor& Pickup)
{
	if (UFunction* Enable = Pickup.FindFunction(EnablePickup))
	{
		Pickup.ProcessEvent(Enable, nullptr);
	}
}

void URixeSharedPickups::OnWorldBeginPlay(UWorld& World)
{
	Super::OnWorldBeginPlay(World);
#if RIXE_TEST_AIM
	if (FParse::Param(FCommandLine::Get(), TEXT("RixeLoosePickups")))
	{
		return;	// Tools/net_convergence_test.py --loose-pickups shows what happens without this class
	}
#endif
	bIsHost = World.GetNetMode() != NM_Client;
	for (TActorIterator<AActor> It(&World); It; ++It)
	{
		if (IsPickup(*It))
		{
			Prepare(**It, bIsHost);
			Pickups.Add({ *It, It->IsHidden() });
		}
	}
	if (Pickups.Num() > 0)
	{
		UE_LOG(LogRixeSharedPickups, Log, TEXT("%d weapons on %s, %s"), Pickups.Num(), *World.GetMapName(),
			bIsHost ? TEXT("shared with the players") : TEXT("as the host has them"));
	}
}

void URixeSharedPickups::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	for (FKnown& Known : Pickups)
	{
		AActor* Pickup = Known.Actor.Get();
		if (!Pickup)
		{
			continue;
		}
		if (bIsHost)
		{
			ShareState(*Pickup);
			continue;
		}
		const bool bHidden = Pickup->IsHidden();
		if (Known.bWasHidden && !bHidden)
		{
			ShowBack(*Pickup);
		}
		Known.bWasHidden = bHidden;
	}
}
