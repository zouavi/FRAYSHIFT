// The loose props of a map, held still on every machine (see the header).
#include "RixeSharedProps.h"

#include "Components/PrimitiveComponent.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

// Off unless the build asks for it, like in RixeTestCommands.cpp.
#ifndef RIXE_TEST_AIM
#define RIXE_TEST_AIM 0
#endif

DEFINE_LOG_CATEGORY_STATIC(LogRixeSharedProps, Log, All);

/** cm. Some crates of the Arena are up to 7 cm above the floor in the map: physics let them down at the start of the match. */
static constexpr double MaxFall = 1000.;
/** cm left under a prop, so that the two do not overlap. */
static constexpr double Gap = 0.1;

bool URixeSharedProps::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void URixeSharedProps::OnWorldComponentsUpdated(UWorld& World)
{
	Super::OnWorldComponentsUpdated(World);
#if RIXE_TEST_AIM
	if (FParse::Param(FCommandLine::Get(), TEXT("RixeLooseProps")))
	{
		return;	// Tools/net_convergence_test.py --loose-props shows what happens without this class
	}
#endif
	if (const int32 Held = HoldLooseProps(World))
	{
		UE_LOG(LogRixeSharedProps, Log, TEXT("%d loose props of %s let down and held still"), Held, *World.GetMapName());
	}
}

bool URixeSharedProps::IsLoose(const UPrimitiveComponent* Part)
{
	const AActor* Actor = Part ? Part->GetOwner() : nullptr;
	return Actor
		&& !(Actor->GetIsReplicated() && Actor->IsReplicatingMovement())
		// The setting, not the state: the physics scene may not have taken the body yet.
		&& Part->BodyInstance.bSimulatePhysics
		&& Part->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block;
}

int32 URixeSharedProps::HoldLooseProps(UWorld& World)
{
	TArray<UPrimitiveComponent*> Loose;
	for (TActorIterator<AActor> It(&World); It; ++It)
	{
		TInlineComponentArray<UPrimitiveComponent*> Parts(*It);
		for (UPrimitiveComponent* Part : Parts)
		{
			if (IsLoose(Part))
			{
				Part->SetSimulatePhysics(false);
				Loose.Add(Part);
			}
		}
	}
	// The lowest first: a crate that stands on another one comes down after it.
	Loose.StableSort([](const UPrimitiveComponent& A, const UPrimitiveComponent& B) { return A.Bounds.GetBox().Min.Z < B.Bounds.GetBox().Min.Z; });
	for (UPrimitiveComponent* Part : Loose)
	{
		const FVector Place = Part->GetComponentLocation();
		TArray<FHitResult> Hits;
		FComponentQueryParams Params(SCENE_QUERY_STAT(RixeLetDown), Part->GetOwner());
		const FHitResult* Under = nullptr;
		do
		{
			// What touches the prop from above or from the side does not hold it up, but it ends the sweep where it starts.
			if (Under)
			{
				Params.AddIgnoredComponent(Under->GetComponent());
			}
			// Not a swept move: the engine would stop it 1 to 2 cm above the floor.
			World.ComponentSweepMulti(Hits, Part, Place, Place - FVector(0., 0., MaxFall), Part->GetComponentQuat(), Params);
			Under = FHitResult::GetFirstBlockingHit(Hits);
		} while (Under && Under->bStartPenetrating && Under->Normal.Z < 0.1 && Under->GetComponent());
		if (Under && !Under->bStartPenetrating && Under->Distance > Gap)
		{
			Part->SetWorldLocation(Place - FVector(0., 0., Under->Distance - Gap), false, nullptr, ETeleportType::TeleportPhysics);
		}
	}
	return Loose.Num();
}
