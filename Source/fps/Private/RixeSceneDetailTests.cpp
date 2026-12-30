// Automation tests of the presentation detail of the Arena, the Range and Estuaire (no network).
// Run: UnrealEditor-Cmd fps.uproject -ExecCmds="Automation RunTests RIXE.SceneDetail; Quit" -nullrhi -unattended
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "RixeSceneDetail.h"
#include "RixeArtDirection.h"
#include "Materials/MaterialInstanceDynamic.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "UObject/Package.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeSceneDetailPassiveTest, "RIXE.SceneDetail.Passive",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeSceneDetailPassiveTest::RunTest(const FString& Parameters)
{
	// The space where players walk and shoot, a little inside the walls: nothing may stand in it.
	struct FCase { const TCHAR* Map; TArray<FBox> Play; bool bBuilt; };
	const FCase Cases[] = {
		{ TEXT("Lvl_ArenaShooter"), { FBox(FVector(-1370, -1670, 5), FVector(1370, 1670, 450)) }, true },
		{ TEXT("Lvl_RixeRange"), { FBox(FVector(-3700, -1940, 5), FVector(3900, 1940, 400)) }, true },
		{ TEXT("Lvl_RixeDepot"), {}, false },
		// Estuaire has walls and machines inside: one box per open space, west half, then its mirror image.
		{ TEXT("Lvl_RixeEstuaire"), {
			FBox(FVector(-2340, 960, 5), FVector(0, 1440, 500)),       // quay, along the hall
			FBox(FVector(-3180, 1760, 5), FVector(0, 2190, 500)),      // quay, along the parapet
			FBox(FVector(-3180, -2180, 5), FVector(-2450, 2190, 500)), // camp
			FBox(FVector(-2350, -1390, 5), FVector(-1310, 450, 700)),  // hall, camp side
			FBox(FVector(-1000, -970, 5), FVector(0, -480, 700)),      // hall, below the gallery
			FBox(FVector(-1000, -970, 5), FVector(-480, 290, 700)),    // hall, beside the turbine
			FBox(FVector(-1640, 575, 5), FVector(0, 840, 500)),        // hall, along the sea wall
			FBox(FVector(-600, -1490, 305), FVector(0, -1010, 680)),   // gallery bridge
			FBox(FVector(-890, -2175, 305), FVector(-210, -1510, 620)),// gallery deck
		}, true },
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
				for (const FBox& Play : Case.Play)
				{
					const FBox Mirror(FVector(-Play.Max.X, Play.Min.Y, Play.Min.Z), FVector(-Play.Min.X, Play.Max.Y, Play.Max.Z));
					if (Box.Intersect(Play) || (Case.Play.Num() > 1 && Box.Intersect(Mirror)))
					{
						++InPlay;
						AddInfo(FString::Printf(TEXT("%s: part in the play space at %s"), Case.Map, *Box.GetCenter().ToString()));
						break;
					}
				}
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeSceneFinishQualityTest, "RIXE.SceneDetail.QualityLayers",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeSceneFinishQualityTest::RunTest(const FString& Parameters)
{
	const TCHAR* Maps[] = { TEXT("Lvl_ArenaShooter"), TEXT("Lvl_RixeDepot"), TEXT("Lvl_RixeEstuaire"), TEXT("Lvl_RixeRange") };
	for (const TCHAR* Map : Maps)
	{
		UPackage* Package = CreatePackage(*FString::Printf(TEXT("/Temp/RixeFinishTest/%s"), Map));
		UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, Map, Package);
		GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
		const TArray<AActor*> Layers = RixeSceneDetail::BuildQualityLayers(*World);
		const int32 FirstLevel = FString(Map) == TEXT("Lvl_RixeDepot") ? 2 : 3;
		const int32 Expected = 5 - FirstLevel;
		TestEqual(FString::Printf(TEXT("%s: optional layers"), Map), Layers.Num(), Expected);
		if (Layers.Num() == Expected)
		{
			// Also return from Ultra to the two lowest profiles without reloading.
			for (int32 Quality : {0, 1, 2, 3, 4, 1, 0})
			{
				RixeSceneDetail::SetQualityLayersVisible(*World, Quality);
				for (int32 I = 0; I < Layers.Num(); ++I)
				{
					TestEqual(FString::Printf(TEXT("%s, quality %d: layer %d"), Map, Quality, I),
						!Layers[I]->IsHidden(), RixeSceneDetail::IsEnabled() && Quality >= FirstLevel + I);
				}
			}

			for (AActor* Layer : Layers)
			{
				int32 Parts = 0;
				for (UPrimitiveComponent* Part : TInlineComponentArray<UPrimitiveComponent*>(Layer))
				{
					TestTrue(TEXT("decorative parts never collide, overlap, alter nav or cast shadows"),
						Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Part->GetGenerateOverlapEvents()
						&& !Part->CanEverAffectNavigation() && !Part->CastShadow);
					if (auto* Group = Cast<UInstancedStaticMeshComponent>(Part))
					{
						for (int32 I = 0; I < Group->GetInstanceCount(); ++I)
						{
							FTransform Place;
							Group->GetInstanceTransform(I, Place, true);
							const FBox Bounds = Group->GetStaticMesh()->GetBoundingBox().TransformBy(Place);
							// Check the complete box against the surveyed mesh faces, including
							// the maximum relief, so moving a fitting into a lane fails this test.
							const FVector C = Bounds.GetCenter().GetAbs();
							const FVector E = Bounds.GetExtent();
							if (FString(Map) == TEXT("Lvl_RixeRange"))
							{
								// Six bays centred on X=300. No detail below the 400 cm clearance.
								const bool bRangeFitting =
									(FMath::Abs(Bounds.GetCenter().X - 300.) + E.X <= 1835. && C.Y - E.Y >= 1875. && C.Y + E.Y <= 2000.
										&& Bounds.Min.Z >= 505. && Bounds.Max.Z <= 800.) ||
									(Bounds.Min.X >= 3870. && Bounds.Max.X <= 3960. && C.Y - E.Y >= 700.
										&& C.Y + E.Y <= 1950. && Bounds.Min.Z > 400. && Bounds.Max.Z <= 670.);
								TestTrue(TEXT("range parts stay on the gallery, baffles and backstop"), bRangeFitting);
								++Parts;
								continue;
							}
							const bool bDeck = FString(Map) == TEXT("Lvl_ArenaShooter") &&
								((C.Y - E.Y >= 1691. && C.Y + E.Y <= 1702. && C.X + E.X <= 1320. && Bounds.Min.Z >= 264. && Bounds.Max.Z <= 376.) ||
								(FMath::Abs(C.X - 250.) + E.X <= 42. && C.Y - E.Y >= 98. && C.Y + E.Y <= 103. && Bounds.Min.Z >= 245. && Bounds.Max.Z <= 269.) ||
								(Bounds.Min.Z >= 399.9 && Bounds.Max.Z <= 401.2 && C.Y + E.Y < 150. && C.X + E.X <= 1400.) ||
								(C.Y - E.Y >= 149. && C.Y + E.Y <= 157. && C.X + E.X <= 1400. && Bounds.Min.Z >= 300. && Bounds.Max.Z <= 400.) ||
								(C.X - E.X >= 1377. && C.X + E.X <= 1402. && Bounds.Min.Z >= 500. && Bounds.Max.Z <= 700.));
							// The transom and crest stay on the end wall. The polished strips and
							// track clips must fit the four 22 cm channels and clear both engines.
							const double DX = FMath::Abs(C.X - 700.);
							const double DY = FMath::Abs(C.Y - 1000.);
							const bool bFascia = FString(Map) == TEXT("Lvl_RixeDepot") &&
								Bounds.Min.Z >= 410.99 && Bounds.Max.Z <= 437.01 && Bounds.GetCenter().X * Bounds.GetCenter().Y < 0. &&
								DX + E.X <= 245.1 && DY + E.Y <= 245.1 && (DX - E.X > 230.9 || DY - E.Y > 230.9);
							const bool bTerminus = FString(Map) == TEXT("Lvl_RixeDepot") &&
								C.X - E.X >= 1946. && C.X + E.X <= 2020. && C.Y + E.Y <= 331. &&
								Bounds.Min.Z >= 260. && Bounds.Max.Z <= 692.;
							const bool bRail = FString(Map) == TEXT("Lvl_RixeDepot") &&
								Bounds.Min.Z >= .88 && Bounds.Max.Z <= 2.01 && C.X + E.X <= 960.01 &&
								FMath::Abs(FMath::Abs(C.Y - 280.) - 75.) + E.Y <= 11.01 &&
								FMath::Abs(Bounds.GetCenter().X + FMath::Sign(Bounds.GetCenter().Y) * 150.) - E.X >= 299.99;
							if (FString(Map) == TEXT("Lvl_RixeDepot") && C.Y < 1. && C.Z == 675. && E.Y > 430.)
							{
								AddInfo(FString::Printf(TEXT("Crane plate Xmin %.9f Ymax %.9f"), C.X - E.X, C.Y + E.Y));
							}
							const bool bCrane = FString(Map) == TEXT("Lvl_RixeDepot") &&
								((C.X - E.X >= 152.99 && C.X + E.X <= 175. && C.Y + E.Y <= 440.01 && Bounds.Min.Z >= 625. && Bounds.Max.Z <= 725.) ||
								(FMath::Abs(C.X - 1200.) + E.X <= 55. && C.Y - E.Y >= 1439. && C.Y + E.Y <= 1463. && Bounds.Min.Z >= 316. && Bounds.Max.Z <= 440.) ||
								(C.X - E.X >= 146. && C.X + E.X <= 213. && FMath::Abs(C.Y - 665.) + E.Y <= 97. &&
								Bounds.Min.Z >= 578. && Bounds.Max.Z <= 772.));
							const bool bHarbour = FString(Map) == TEXT("Lvl_RixeEstuaire") &&
								((Bounds.Min.Z >= -0.01 && Bounds.Max.Z < 1.) || Bounds.Min.Y > 2170. ||
								(C.X - E.X >= 2347. && C.X + E.X <= 2362. && C.Y + E.Y <= 1320. && Bounds.Min.Z >= 45. && Bounds.Max.Z <= 637.) ||
								// Door guides and hinges against the baffle (Y=475), grille on the bend (Y=-1760).
								(FMath::Abs(C.X - 1410.) + E.X <= 183. && Bounds.Min.Y >= 452. && Bounds.Max.Y <= 475. &&
									Bounds.Min.Z >= 0. && Bounds.Max.Z <= 430.) ||
								(C.X + E.X <= 160. && Bounds.Min.Y >= -1750. && Bounds.Max.Y <= -1742. &&
									Bounds.Min.Z >= 526. && Bounds.Max.Z <= 622.) ||
								(FMath::Abs(C.X - 1150.) + E.X <= 140. && Bounds.Min.Y >= -430. && Bounds.Max.Y <= -413.));
							TestTrue(FString::Printf(TEXT("%s: fitting outside surveyed surfaces %s"), Map, *Bounds.ToString()),
								Bounds.Min.Z > 800. || bDeck || bCrane || bHarbour || bTerminus || bRail || bFascia);
							++Parts;
						}
					}
				}
				TestTrue(TEXT("layer contains batched details"), Parts >= 20);
			}
		}
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeDepotSurfaceTest, "RIXE.SceneDetail.DepotSurfaces",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeDepotSurfaceTest::RunTest(const FString& Parameters)
{
	UPackage* Package = CreatePackage(TEXT("/Temp/RixeDepotSurfaces/Lvl_RixeDepot"));
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("Lvl_RixeDepot"), Package);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	auto* Roof = World->SpawnActor<AStaticMeshActor>();
	Roof->Tags.Add(TEXT("DepotVisual"));
	auto* Mesh = Roof->GetStaticMeshComponent();
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Rixe/Maps/Depot/Hall/SM_Hall_Roof500.SM_Hall_Roof500")));
	const auto Base = Mesh->GetMaterials();
	const int32 Metal = Base.IndexOfByPredicate([](const UMaterialInterface* M) { return M && M->GetFName() == TEXT("MI_Hall_Metal"); });
	const int32 Glass = Base.IndexOfByPredicate([](const UMaterialInterface* M) { return M && M->GetFName() == TEXT("M_HallGlazing"); });
	if (TestTrue(TEXT("real roof has metal and glazing slots"), Metal != INDEX_NONE && Glass != INDEX_NONE))
	{
		auto* Load = World->SpawnActor<AStaticMeshActor>();
		Load->Tags.Add(TEXT("DepotVisual"));
		auto* Cargo = Load->GetStaticMeshComponent();
		Cargo->SetMobility(EComponentMobility::Movable);
		Cargo->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Rixe/Maps/Depot/Hall/SM_Hall_Load160.SM_Hall_Load160")));
		const auto Packing = Cargo->GetMaterials();
		const int32 Wood = Packing.IndexOfByPredicate([](const UMaterialInterface* M) { return M && M->GetFName() == TEXT("MI_Hall_Wood"); });
		auto* Art = NewObject<URixeArtDirection>(World);
		Art->OnWorldBeginPlay(*World);
		Art->ApplyQuality(2, 0);
		if (TestTrue(TEXT("pallet has a timber slot"), Wood != INDEX_NONE))
		{
			auto* Timber = Cast<UMaterialInstanceDynamic>(Cargo->GetMaterial(Wood));
			TestTrue(TEXT("balanced uses pale packing timber"), Timber &&
				FMath::IsNearlyEqual(Timber->K2_GetVectorParameterValue(TEXT("Tint")).G, 1.65f));
		}
		auto* Paint = Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(Metal));
		auto* Pane = Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(Glass));
		if (TestNotNull(TEXT("painted roof"), Paint) && TestNotNull(TEXT("tinted glazing"), Pane))
		{
			const float Strength = Paint->K2_GetScalarParameterValue(TEXT("NormalStrength"));
			TestTrue(TEXT("glass tint"), FMath::IsNearlyEqual(Pane->K2_GetVectorParameterValue(TEXT("Daylight")).R, 0.20f));
			Art->ApplyQuality(4, 4);
			TestTrue(TEXT("Ultra increases metal relief"), Paint->K2_GetScalarParameterValue(TEXT("NormalStrength")) > Strength);
			Art->ApplyQuality(1, 4);
			TestTrue(TEXT("low shading restores pallet materials"), Cargo->GetMaterials() == Packing);
			TestTrue(TEXT("low shading restores both original slots"), Mesh->GetMaterials() == Base);
			Art->ApplyQuality(2, 2);
			TestTrue(TEXT("Balanced restores its relief"), FMath::IsNearlyEqual(Paint->K2_GetScalarParameterValue(TEXT("NormalStrength")), Strength));
			Art->ApplyQuality(0, 0);
			TestTrue(TEXT("Ultra performance restores the original roof"), Mesh->GetMaterials() == Base);
		}
	}
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeMapMaterialQualityTest, "RIXE.SceneDetail.MaterialQuality",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FRixeMapMaterialQualityTest::RunTest(const FString& Parameters)
{
	UPackage* Package = CreatePackage(TEXT("/Temp/RixeMaterialQualityTest"));
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("RixeMaterialQualityTest"), Package);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	AActor* Owner = World->SpawnActor<AActor>();
	auto* Mesh = NewObject<UStaticMeshComponent>(Owner);
	Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	auto* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Rixe/Materials/M_FrayPanels.M_FrayPanels"));
	auto* DetailParent = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Rixe/Maps/Depot/Hall/MI_Hall_Slabs.MI_Hall_Slabs"));
	if (TestNotNull(TEXT("original panel material"), Base) && TestNotNull(TEXT("original PBR material"), DetailParent))
	{
		auto* HighMaterial = UMaterialInstanceDynamic::Create(DetailParent, Owner);
		auto* Art = NewObject<URixeArtDirection>(World);
		Mesh->SetMaterial(0, Base);
		Art->AddQualitySurface(*Mesh, 0, *Base, *HighMaterial, 3, 0.5f, 0.82f);
		for (int32 Quality = 0; Quality <= 4; ++Quality)
		{
			Art->ApplyQuality(Quality, Quality);
			TestTrue(TEXT("base vs textured surface follows shading (not a changed collision mesh)"),
				Mesh->GetMaterial(0) == (Quality >= 3 ? static_cast<UMaterialInterface*>(HighMaterial) : Base));
		}
		TestTrue(TEXT("Ultra has a distinct normal detail parameter"),
			FMath::IsNearlyEqual(HighMaterial->K2_GetScalarParameterValue(TEXT("NormalStrength")), 0.82f));
		Art->ApplyQuality(0, 4);
		TestTrue(TEXT("custom high post-processing cannot override a low shading choice"), Mesh->GetMaterial(0) == Base);
		auto* Low = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Rixe/Materials/M_RixeSurface.M_RixeSurface"));
		if (TestNotNull(TEXT("original lightweight material"), Low))
		{
			Art->AddPerformanceSurface(*Mesh, 0, *Base, *Low);
			Art->ApplyQuality(0, 0);
			TestTrue(TEXT("Ultra performance uses the explicit cheap material"), Mesh->GetMaterial(0) == Low);
			Art->ApplyQuality(1, 1);
			TestTrue(TEXT("Performance restores the panel material"), Mesh->GetMaterial(0) == Base);
			Art->ApplyQuality(4, 4);
			TestTrue(TEXT("Ultra restores the textured material"), Mesh->GetMaterial(0) == HighMaterial);
		}

		auto* UltraMaterial = UMaterialInstanceDynamic::Create(DetailParent, Owner);
		auto* UltraOnly = NewObject<UStaticMeshComponent>(Owner);
		UltraOnly->SetStaticMesh(Mesh->GetStaticMesh());
		Art->AddQualitySurface(*UltraOnly, 0, *Base, *UltraMaterial, 4, 0.74f, 0.83f);
		Art->ApplyQuality(3, 3);
		TestTrue(TEXT("A level 4 variant leaves High unchanged"), UltraOnly->GetMaterial(0) == Base);
		Art->ApplyQuality(4, 4);
		TestTrue(TEXT("Ultra uses the level 4 material"), UltraOnly->GetMaterial(0) == UltraMaterial);
	}
	GEngine->DestroyWorldContext(World);
	World->DestroyWorld(false);
	return true;
}

#endif
