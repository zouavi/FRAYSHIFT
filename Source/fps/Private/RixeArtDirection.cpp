#include "RixeArtDirection.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "RixeSceneDetail.h"

namespace
{
	struct FPanelFinish
	{
		const TCHAR* Name;
		FLinearColor Alloy;
		FLinearColor Inlay;
	};

	// Beyond both playable footprints. Batch the silhouettes into two instance groups
	// and keep them out of shadows, collision, navigation and indirect light.
	void AddSkyline(UWorld& World, UMaterialInterface* Surface)
	{
		UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		if (!Cube)
		{
			return;
		}
		FActorSpawnParameters Spawn;
		Spawn.ObjectFlags |= RF_Transient;
		AActor* Backdrop = World.SpawnActor<AActor>(Spawn);
		if (!Backdrop)
		{
			return;
		}
		FRandomStream Random(412);
		for (int32 Ring = 0; Ring < 2; ++Ring)
		{
			auto* Blocks = NewObject<UInstancedStaticMeshComponent>(Backdrop);
			Blocks->SetStaticMesh(Cube);
			Blocks->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Blocks->SetGenerateOverlapEvents(false);
			Blocks->SetCanEverAffectNavigation(false);
			Blocks->SetCastShadow(false);
			Blocks->SetAffectDistanceFieldLighting(false);
			Blocks->SetAffectDynamicIndirectLighting(false);
			Blocks->SetVisibleInRayTracing(false);
			auto* Glass = UMaterialInstanceDynamic::Create(Surface, Blocks);
			Glass->SetVectorParameterValue(TEXT("Alloy"), Ring ? FLinearColor(0.37f, 0.51f, 0.64f) : FLinearColor(0.075f, 0.145f, 0.22f));
			Glass->SetVectorParameterValue(TEXT("Inlay"), FLinearColor(0.48f, 0.7f, 0.82f));
			Blocks->SetMaterial(0, Glass);
			for (int32 Index = 0; Index < 32; ++Index)
			{
				const FRotator Yaw(0, Index * 11.25f + Ring * 5.f, 0);
				const FVector Site = Yaw.Vector() * (Ring ? 24000.f : 15000.f);
				const float Height = Random.FRandRange(1400.f, 4500.f) * (Ring ? 1.65f : 1.f);
				const float Width = Random.FRandRange(800.f, 2100.f);
				auto Stack = [&](float Z, float H, float W, float Depth)
				{
					Blocks->AddInstance(FTransform(Yaw, Site + FVector(0, 0, Z + H * 0.5f), FVector(Depth, W, H) / 100.f));
				};
				Stack(-1500.f, Height + 1500.f, Width, 1200.f);
				// Break up the roofline with stepped towers and narrow service floors.
				const float Crown = Width * (Index % 2 ? 0.52f : 0.74f);
				Stack(Height, 260.f, Crown, 880.f);
				if (Index % 3 == 0)
				{
					Stack(Height + 260.f, 720.f, 55.f, 55.f);
				}
				else if (Index % 3 == 1)
				{
					Stack(Height + 260.f, 510.f, Crown * 0.72f, 580.f);
				}
				for (float Level = 750.f; Level < Height; Level += 950.f)
				{
					Stack(Level, 55.f, Width + 95.f, 1280.f);
				}
			}
			// Architectural landmarks outside the playable volume, batched with the distant city.
			const bool Depot = World.GetMapName().EndsWith(TEXT("Lvl_RixeDepot"));
			const bool Arena = World.GetMapName().EndsWith(TEXT("Lvl_ArenaShooter"));
			const float R = Depot ? 3300.f : 8600.f;
			const int32 N = Depot ? 4 : 32;
			for (int32 I = 0; I < N; ++I)
			{
				const FRotator Heading(0, I * (360.f / N), 0);
				auto Beam = [&](double X, double Y, double Z, double Depth, double Width, double Height, double Tilt = 0.)
				{
					Blocks->AddInstance(FTransform(Heading.Quaternion() * FRotator(0,0,Tilt).Quaternion(),
						Heading.RotateVector(FVector(R+X,Y,Z)), FVector(Depth,Width,Height)/100.));
				};
				if (Depot)
				{
					// Cantilever cranes beyond the side walls mark the two loading lanes.
					if (I % 2 == 1)
					{
						constexpr double Mast = -1050.;
						if (Ring == 0)
						{
							for (int32 Side : {-1, 1})
							{
								Beam(Mast, Side * 930., 625, 115, 115, 1250);
								Beam(Mast, Side * 930., 1240, 230, 200, 80);
							}
							Beam(Mast, 0, 1360, 150, 3020, 100);
							Beam(Mast, 0, 1580, 75, 3000, 52);
							Beam(Mast, -550, 1240, 185, 345, 135);
						}
						else
						{
							for (int32 Brace = 0; Brace < 16; ++Brace)
							{
								Beam(Mast, -1350 + 180 * Brace, 1460, 35, 29, 277, Brace % 2 ? 41 : -41);
							}
							Beam(Mast, -550, 965, 54, 95, 445);
							Beam(Mast, -550, 748, 90, 245, 60);
						}
					}
					// Service galleries and ventilated sawtooth warehouse roofs.
					const double H = I % 2 ? 1390 : 1860;
					if (!Ring)
					{
						Beam(600,0,(H-320)/2,900,5700,H-320);
						Beam(410,0,H-130,670,5720,55);
						for (int J=-7; J<=7; ++J)
						{
							Beam(125,J*374,H-238,40,346,146);
							Beam(105,J*374+182,H-530,70,26,805);
						}
					}
					else
					{
						for (int J=-3; J<=3; ++J)
						{
							Beam(500,J*810,H+33,930,840,35,19);
							Beam(510,J*810-380,H+45,885,25,265);
						}
						// Roof exhausts with separate caps, clear of the playable courtyard.
						for (int32 Bay = -2; Bay <= 2; Bay += 2)
						{
							Beam(680, Bay * 825, H + 200, 190, 230, 290);
							Beam(680, Bay * 825, H + 372, 235, 280, 34);
						}
						Beam(90,0,H-345,140,5700,22);
						Beam(20,0,H-265,8,5700,9);
					}
				}
				else
				{
					const double H = Arena ? 2450 : 1540;
					const double W = 2*R*FMath::Tan(PI/N);
					if (!Ring)
					{
						Beam(0,0,H,520,W+8,160);
						Beam(0,0,H-310,180,W+8,45);
						if (I%2 == 0)
						{
							Beam(0,0,H/2,360,245,H);
							Beam(-180,0,H-460,125,480,810);
						}
					}
					else
					{
						Beam(-255,0,H+80,95,W,36);
						for (int J=-1; J<=1; ++J)
							Beam(0,J*W/3,H-183,65,41,580,J==0 ? 0 : J*57);
						if (Arena && I % 4 != 0)
						{
							// Cantilevered canopy between the light towers.
							Beam(-290, 0, H + 245, 1090, W - 25, 45);
							Beam(-815, 0, H + 215, 54, W - 25, 93);
							Beam(-115, 0, H + 155, 90, 90, 155);
						}
						else if (!Arena && I % 2 == 0)
						{
							// The range uses open observation bays below its roof ring.
							Beam(-375, 0, H - 765, 550, 940, 48);
							for (int32 Post = -2; Post <= 2; ++Post)
							{
								Beam(-605, Post * 220, H - 600, 20, 20, 328);
							}
							Beam(-605, 0, H - 440, 26, 910, 22);
						}
						if (I%4==0)
						{
							Beam(0,0,H+440,80,85,750);
							for (int Row=0; Row<3; ++Row)
								for (int Col=-3; Col<=3; ++Col)
									Beam(-58,Col*115,H+670+Row*116,90,104,104);
						}
					}
				}
			}
			Blocks->RegisterComponent();
		}
	}

	/**
	 * Each arena zone gets its own metal: a khaki core, pale upper decks, warm south and cool north
	 * blocks. Saturated red and blue stay on small parts, so that players keep standing out.
	 */
	FName ZoneFinish(FName Source, const FBoxSphereBounds& Bounds, bool bArena, bool bRange)
	{
		if (bRange)
		{
			return Source == TEXT("MI_Rixe_Floor") ? FName(TEXT("Range_Floor")) : Source;
		}
		if (!bArena)
		{
			return Source;
		}
		const double Top = Bounds.Origin.Z + Bounds.BoxExtent.Z;
		if (Source == TEXT("MI_Rixe_Gold") && Top > 280.)
		{
			return TEXT("Arena_Core");
		}
		if (Source == TEXT("MI_Rixe_Floor") && Top > 50.)
		{
			if (Top > 350.)
			{
				return TEXT("Arena_Deck");
			}
			return Bounds.Origin.Y < 0. ? TEXT("Arena_South") : TEXT("Arena_North");
		}
		return Source;
	}

	void DressArchitecture(UWorld& World)
	{
		UMaterialInterface* Surface = LoadObject<UMaterialInterface>(nullptr,
			TEXT("/Game/Rixe/Materials/M_FrayPanels.M_FrayPanels"));
		if (!Surface)
		{
			return;
		}

		AddSkyline(World, Surface);
		const bool bRange = World.GetMapName().EndsWith(TEXT("Lvl_RixeRange"));
		const FLinearColor Ice(0.42f, 0.81f, 0.91f);
		const FLinearColor Amber(0.97f, 0.43f, 0.04f);
		const FPanelFinish Finishes[] = {
			{ TEXT("MI_Depot_Rust"), {0.39f, 0.095f, 0.038f}, Amber },
			{ TEXT("MI_Depot_Wrap"), {0.35f, 0.36f, 0.32f}, Ice },
			{ TEXT("MI_Rixe_Floor"), {0.095f, 0.13f, 0.17f}, Ice },
			{ TEXT("MI_Rixe_Wall"), bRange ? FLinearColor(0.095f, 0.16f, 0.19f) : FLinearColor(0.23f, 0.29f, 0.35f), Amber },
			{ TEXT("MI_Rixe_Gold"), {0.58f, 0.255f, 0.042f}, {0.02f, 0.03f, 0.05f} },
			{ TEXT("MI_Rixe_Red"), {0.56f, 0.034f, 0.025f}, FLinearColor::White },
			{ TEXT("MI_Rixe_Blue"), {0.023f, 0.13f, 0.56f}, Ice },
			{ TEXT("MI_PrototypeGrid_Gray"), {0.14f, 0.195f, 0.235f}, Ice },
			{ TEXT("MI_PrototypeGrid_Gray_02"), {0.18f, 0.24f, 0.32f}, Amber },
			{ TEXT("MI_PrototypeGrid_Gray_Round"), {0.19f, 0.27f, 0.34f}, Ice },
			{ TEXT("MI_PrototypeGrid_TopDark"), {0.12f, 0.16f, 0.21f}, Ice },
			{ TEXT("M_PrototypeGrid"), {0.19f, 0.245f, 0.29f}, Amber },
			{ TEXT("MI_Depot_Concrete"), {0.14f, 0.19f, 0.24f}, Amber },
			{ TEXT("MI_Depot_ConcreteDark"), {0.055f, 0.085f, 0.115f}, Ice },
			{ TEXT("MI_Depot_Steel"), {0.25f, 0.31f, 0.36f}, Amber },
			{ TEXT("MI_Depot_SteelDark"), {0.06f, 0.092f, 0.13f}, Ice },
			{ TEXT("MI_Depot_Teal"), {0.02f, 0.21f, 0.25f}, Ice },
			{ TEXT("MI_Depot_Olive"), {0.17f, 0.19f, 0.084f}, Amber },
			// Zone finishes of the arena, chosen by position below.
			{ TEXT("Arena_Core"), {0.175f, 0.165f, 0.140f}, Amber },
			{ TEXT("Arena_Deck"), {0.40f, 0.42f, 0.42f}, {0.12f, 0.14f, 0.16f} },
			{ TEXT("Arena_South"), {0.27f, 0.245f, 0.225f}, Amber },
			{ TEXT("Arena_North"), {0.15f, 0.215f, 0.275f}, Ice },
			{ TEXT("Range_Floor"), {0.030f, 0.036f, 0.043f}, {0.16f, 0.19f, 0.21f} },
		};
		const bool bDetail = RixeSceneDetail::IsEnabled();
		const bool bArena = World.GetMapName().EndsWith(TEXT("Lvl_ArenaShooter"));

		// Share a single material instance per finish, including repeated depot parts.
		TMap<FName, UMaterialInstanceDynamic*> Library;
		for (const FPanelFinish& Finish : Finishes)
		{
			auto* Instance = UMaterialInstanceDynamic::Create(Surface, &World);
			Instance->SetVectorParameterValue(TEXT("Alloy"), Finish.Alloy);
			Instance->SetVectorParameterValue(TEXT("Inlay"), Finish.Inlay);
			Library.Add(FName(Finish.Name), Instance);
		}
		// The training props use a single white material in the original arena.
		if (bArena)
		{
			for (TActorIterator<AActor> It(&World); It; ++It)
			{
				if (It->GetClass()->GetFName() == TEXT("BP_WobbleTarget_C"))
				{
					for (UStaticMeshComponent* Part : TInlineComponentArray<UStaticMeshComponent*>(*It))
					{
						if (Part->GetFName() == TEXT("Dummy"))
						{
							Part->SetMaterial(0, Library.FindChecked(TEXT("MI_Rixe_Gold")));
						}
					}
				}
			}
		}
		for (TActorIterator<AStaticMeshActor> It(&World); It; ++It)
		{
			UStaticMeshComponent* Mesh = It->GetStaticMeshComponent();
			for (int32 Slot = 0; Mesh && Slot < Mesh->GetNumMaterials(); ++Slot)
			{
				if (const UMaterialInterface* Source = Mesh->GetMaterial(Slot))
				{
					FName Name = Source->GetFName();
					if (bDetail)
					{
						Name = ZoneFinish(Name, Mesh->Bounds, bArena, bRange);
					}
					if (auto* Finish = Library.FindRef(Name))
					{
						Mesh->SetMaterial(Slot, Finish);
					}
				}
			}
		}
	}
}

void URixeArtDirection::OnWorldBeginPlay(UWorld& World)
{
	Super::OnWorldBeginPlay(World);
	if (!World.IsGameWorld() || World.GetNetMode() == NM_DedicatedServer)
	{
		return;
	}
	const FString Map = World.GetMapName();
	const bool bArena = Map.EndsWith(TEXT("Lvl_ArenaShooter"));
	if (!bArena && !Map.EndsWith(TEXT("Lvl_RixeDepot")) && !Map.EndsWith(TEXT("Lvl_RixeRange")))
	{
		return;
	}

	DressArchitecture(World);
	RixeSceneDetail::Build(World);
	if (bArena)
	{
		for (TActorIterator<ADirectionalLight> It(&World); It; ++It)
		{
			It->GetLightComponent()->SetTemperature(5850.f);
		}
	}

	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	if (APostProcessVolume* Grade = World.SpawnActor<APostProcessVolume>(Params))
	{
		Grade->bUnbound = true;
		Grade->Priority = 5.f;
		FPostProcessSettings& S = Grade->Settings;
		if (Map.EndsWith(TEXT("Lvl_RixeDepot")))
		{
			// Leave adaptation active while protecting the bright outdoor yard.
			S.bOverride_AutoExposureBias = true;
			S.AutoExposureBias = -0.95f;
		}
		S.bOverride_ColorContrast = true;
		S.ColorContrast = FVector4(1,1,1,1.045);
		S.bOverride_ColorGainHighlights = true;
		S.ColorGainHighlights = bArena ? FVector4(0.94,1.0,1.045,1.0) : FVector4(0.96,0.975,1.0,0.94);
		S.bOverride_MotionBlurAmount = true;
		S.MotionBlurAmount = 0.f;
		S.bOverride_ColorGainShadows = true;
		S.ColorGainShadows = FVector4(0.98, 1.035, 1.085, 1.0);
		S.bOverride_ColorOffsetShadows = true;
		S.ColorOffsetShadows = FVector4(0.003, 0.007, 0.013, 0.0);
		S.bOverride_ColorSaturation = true;
		S.ColorSaturation = FVector4(1, 1, 1, 0.92);
		S.bOverride_BloomIntensity = true;
		S.BloomIntensity = 0.26f;
		S.bOverride_VignetteIntensity = true;
		S.VignetteIntensity = 0.16f;
		S.bOverride_SceneFringeIntensity = true;
		S.SceneFringeIntensity = 0.f;
	}
}
