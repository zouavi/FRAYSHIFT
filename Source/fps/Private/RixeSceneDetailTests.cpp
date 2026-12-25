// Automation tests of the presentation detail of the Arena and the Range (no network).
// Run: UnrealEditor-Cmd fps.uproject -ExecCmds="Automation RunTests RIXE.SceneDetail; Quit" -nullrhi -unattended
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "RixeSceneDetail.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "UObject/Package.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeSceneDetailPassiveTest, "RIXE.SceneDetail.Passive",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeSceneDetailPassiveTest::RunTest(const FString& Parameters)
{
	// The space where players walk and shoot, a little inside the walls: nothing may stand in it.
	struct FCase { const TCHAR* Map; FBox Play; bool bBuilt; };
	const FCase Cases[] = {
		{ TEXT("Lvl_ArenaShooter"), FBox(FVector(-1370, -1670, 5), FVector(1370, 1670, 450)), true },
		{ TEXT("Lvl_RixeRange"), FBox(FVector(-3700, -1940, 5), FVector(3900, 1940, 400)), true },
		{ TEXT("Lvl_RixeDepot"), FBox(ForceInit), false },
	};
	for (const FCase& Case : Cases)
	{
		UPackage* Package = CreatePackage(*FString::Printf(TEXT("/Temp/RixeSceneDetailTest/%s"), Case.Map));
		UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, Case.Map, Package);
		GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);

		AActor* Detail = RixeSceneDetail::Build(*World);
		TestEqual(FString::Printf(TEXT("%s: detail built"), Case.Map), Detail != nullptr, Case.bBuilt && RixeSceneDetail::IsEnabled());
		if (Detail)
		{
			int32 Parts = 0, Active = 0, InPlay = 0;
			auto Count = [&](const FBox& Box)
			{
				++Parts;
				InPlay += Box.Intersect(Case.Play) ? 1 : 0;
			};
			for (UPrimitiveComponent* Part : TInlineComponentArray<UPrimitiveComponent*>(Detail))
			{
				Active += Part->GetCollisionEnabled() != ECollisionEnabled::NoCollision || Part->GetGenerateOverlapEvents()
					|| Part->CanEverAffectNavigation() || Part->CastShadow;
				if (const auto* Group = Cast<UInstancedStaticMeshComponent>(Part))
				{
					for (int32 Index = 0; Index < Group->GetInstanceCount(); ++Index)
					{
						FTransform Place;
						Group->GetInstanceTransform(Index, Place, true);
						Count(Group->GetStaticMesh()->GetBoundingBox().TransformBy(Place));
					}
				}
				else
				{
					Count(Part->Bounds.GetBox());
				}
			}
			TestTrue(FString::Printf(TEXT("%s: more than 100 parts (%d)"), Case.Map, Parts), Parts > 100);
			TestEqual(FString::Printf(TEXT("%s: parts that collide, overlap, block navigation or cast a shadow"), Case.Map), Active, 0);
			TestEqual(FString::Printf(TEXT("%s: parts inside the play space"), Case.Map), InPlay, 0);
		}
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
	}
	return true;
}

#endif
