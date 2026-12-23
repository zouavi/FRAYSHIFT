// Automation tests of the props held still on every machine (no network).
// Run: UnrealEditor-Cmd fps.uproject -ExecCmds="Automation RunTests RIXE.SharedProps; Quit" -nullrhi -unattended
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "RixeSharedProps.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeSharedPropsHoldTest, "RIXE.SharedProps.Hold",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeSharedPropsHoldTest::RunTest(const FString& Parameters)
{
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (!TestNotNull(TEXT("cube"), Cube))
	{
		return false;
	}
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	auto Place = [&](const FVector& At, const TCHAR* Profile, bool bSimulate, double Scale = 1.)
	{
		AStaticMeshActor* Prop = World->SpawnActor<AStaticMeshActor>(At, FRotator::ZeroRotator);
		UStaticMeshComponent* Mesh = Prop->GetStaticMeshComponent();
		Mesh->SetMobility(EComponentMobility::Movable);
		Prop->SetActorScale3D(FVector(Scale, Scale, 1.));
		Mesh->SetStaticMesh(Cube);
		Mesh->SetCollisionProfileName(Profile);
		Mesh->SetSimulatePhysics(bSimulate);
		return Prop;
	};
	AStaticMeshActor* Crate = Place(FVector(0, 0, 1000), TEXT("PhysicsActor"), true);
	AStaticMeshActor* Still = Place(FVector(1000, 0, 1000), TEXT("BlockAllDynamic"), false);
	AStaticMeshActor* Debris = Place(FVector(2000, 0, 1000), TEXT("PhysicsActor"), true);
	Debris->GetStaticMeshComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	AStaticMeshActor* Shared = Place(FVector(3000, 0, 1000), TEXT("PhysicsActor"), true);
	Shared->SetReplicates(true);
	Shared->SetReplicateMovement(true);
	// As in the Arena: two crates a little above the floor, one on them, and one that already stands on the floor.
	Place(FVector(-5000, 0, 1950), TEXT("BlockAllDynamic"), false, 10.);	// its top is at 2000
	AStaticMeshActor* Top = Place(FVector(-5000, 0, 2156.6), TEXT("PhysicsActor"), true);
	AStaticMeshActor* Left = Place(FVector(-5060, 0, 2056.6), TEXT("PhysicsActor"), true);
	AStaticMeshActor* Right = Place(FVector(-4945, 0, 2056.6), TEXT("PhysicsActor"), true);
	AStaticMeshActor* Down = Place(FVector(-4700, 0, 2050.01), TEXT("PhysicsActor"), true);

	TestTrue(TEXT("a crate moved by physics is loose"), URixeSharedProps::IsLoose(Crate->GetStaticMeshComponent()));
	TestFalse(TEXT("a part that physics does not move is not"), URixeSharedProps::IsLoose(Still->GetStaticMeshComponent()));
	TestFalse(TEXT("debris that stops nobody is not"), URixeSharedProps::IsLoose(Debris->GetStaticMeshComponent()));
	TestFalse(TEXT("a prop whose place the host sends is not"), URixeSharedProps::IsLoose(Shared->GetStaticMeshComponent()));
	TestFalse(TEXT("nothing is not"), URixeSharedProps::IsLoose(nullptr));

	TestEqual(TEXT("five props held"), URixeSharedProps::HoldLooseProps(*World), 5);
	TestFalse(TEXT("the crate is still"), Crate->GetStaticMeshComponent()->IsSimulatingPhysics());
	TestTrue(TEXT("the crate still stops characters"), Crate->GetStaticMeshComponent()->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block);
	TestTrue(TEXT("with nothing under it, the crate has not moved"), Crate->GetActorLocation().Equals(FVector(0, 0, 1000)));
	TestEqual(TEXT("the crate above the floor on the left is on it"), Left->GetActorLocation(), FVector(-5060, 0, 2050), 0.3f);
	TestEqual(TEXT("the one on the right too"), Right->GetActorLocation(), FVector(-4945, 0, 2050), 0.3f);
	TestEqual(TEXT("the one they carry came down with them"), Top->GetActorLocation(), FVector(-5000, 0, 2150), 0.5f);
	TestEqual(TEXT("the one on the floor stays there"), Down->GetActorLocation(), FVector(-4700, 0, 2050), 0.3f);
	TestTrue(TEXT("the debris is left to physics"), Debris->GetStaticMeshComponent()->BodyInstance.bSimulatePhysics);
	TestTrue(TEXT("the shared prop too"), Shared->GetStaticMeshComponent()->BodyInstance.bSimulatePhysics);
	TestEqual(TEXT("nothing left to hold"), URixeSharedProps::HoldLooseProps(*World), 0);

	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

#endif
