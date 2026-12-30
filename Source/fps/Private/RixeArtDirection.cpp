#include "RixeArtDirection.h"
#include "RixeGraphicsPresets.h"
#include "Engine/GameInstance.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Components/StaticMeshComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/PointLight.h"
#include "Components/PointLightComponent.h"
#include "Engine/SkyLight.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "HAL/IConsoleManager.h"
#include "UObject/UObjectIterator.h"
#include "RixeSceneDetail.h"

namespace
{
	int32 AppliedQuality(const TCHAR* CVar)
	{
		const IConsoleVariable* Setting = IConsoleManager::Get().FindConsoleVariable(CVar);
		return Setting ? FMath::Clamp(Setting->GetInt(), 0, 4) : 2;
	}

	// Do not tick materials or walk the world every frame; react only to the actual
	// shading / post-process group, including presets, custom and benchmark switches.
	FAutoConsoleVariableSink ArtQualitySink(FConsoleCommandDelegate::CreateLambda([]()
	{
		static int32 LastShading = INDEX_NONE, LastPostProcess = INDEX_NONE;
		static bool bLastDetail = true;
		const bool bDetail = RixeSceneDetail::IsEnabled();
		const int32 Shading = AppliedQuality(TEXT("sg.ShadingQuality"));
		const int32 PostProcess = AppliedQuality(TEXT("sg.PostProcessQuality"));
		if (Shading != LastShading || PostProcess != LastPostProcess || bDetail != bLastDetail)
		{
			LastShading = Shading;
			LastPostProcess = PostProcess;
			bLastDetail = bDetail;
			for (TObjectIterator<URixeArtDirection> It; It; ++It)
			{
				if (IsValid(*It) && !It->HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject))
				{
					It->RefreshQuality();
				}
			}
		}
	}));

	// The Hall/Plain materials do not add a new Nanite shader permutation. Use
	// the runtime render-data query, and in the editor also check the build setting.
	bool CanUseStandardFinish(const UStaticMesh* Mesh)
	{
		if (!Mesh || Mesh->HasValidNaniteData()) { return false; }
#if WITH_EDITOR
		if (Mesh->IsNaniteEnabled()) { return false; }
#endif
		return true;
	}

	// The existing original railway PBR texture sets already have normal and roughness
	// maps. Reuse them without altering or importing any asset. The primitive UVs are
	// normalized; a geometric-mean face size limits excessive stretching along either axis.
	void AddFloorPbr(URixeArtDirection& Art, UWorld& World, UStaticMeshComponent& Mesh,
		int32 Slot, UMaterialInterface& Base, const FLinearColor& Tint, bool bDamp, UTexture2D* SealedColour = nullptr)
	{
		// Hall material was authored for standard static meshes, not a new Nanite permutation.
		if (!CanUseStandardFinish(Mesh.GetStaticMesh())) { return; }
		auto* Material = LoadObject<UMaterialInterface>(nullptr,
			TEXT("/Game/Rixe/Maps/Depot/Hall/MI_Hall_Slabs.MI_Hall_Slabs"));
		if (!Material) { return; }
		auto* Detail = UMaterialInstanceDynamic::Create(Material, &World);
		if (!Detail) { return; }
		const double Width = 2. * FMath::Sqrt(Mesh.Bounds.BoxExtent.X * Mesh.Bounds.BoxExtent.Y);
		Detail->SetScalarParameterValue(TEXT("Tile"), float(FMath::Clamp(400. / FMath::Max(Width, 100.), 0.02, 4.)));
		Detail->SetVectorParameterValue(TEXT("Tint"), Tint);
		Detail->SetScalarParameterValue(TEXT("Macro"), bDamp ? 0.58f : 0.42f);
		Detail->SetScalarParameterValue(TEXT("Wet"), bDamp ? 0.68f : 0.f);
		Detail->SetScalarParameterValue(TEXT("Damp"), bDamp ? 0.32f : 0.f);
		if (SealedColour)
		{
			// Retain the slab joints, normal and water mask. The sealed finish has no oil stains.
			Detail->SetTextureParameterValue(TEXT("Colour"), SealedColour);
			Detail->SetScalarParameterValue(TEXT("Macro"), 0.19f);
			Detail->SetScalarParameterValue(TEXT("Roughness"), bDamp ? 0.54f : 0.63f);
			Detail->SetScalarParameterValue(TEXT("WaterLevel"), bDamp ? 0.56f : 0.65f);
			Detail->SetScalarParameterValue(TEXT("Wet"), bDamp ? 0.74f : 0.28f);
			Detail->SetScalarParameterValue(TEXT("Damp"), bDamp ? 0.28f : 0.10f);
		}
		Art.AddQualitySurface(Mesh, Slot, Base, *Detail, 3, 0.50f, 0.82f);
	}

	// Keep paint wear on machinery separate from the mineral finish of the piers.
	void AddPaintedMetal(URixeArtDirection& Art, UWorld& World, UStaticMeshComponent& Mesh,
		int32 Slot, UMaterialInterface& Base, FLinearColor Tint, float Wear)
	{
		if (!CanUseStandardFinish(Mesh.GetStaticMesh())) { return; }
		auto* Source = LoadObject<UMaterialInterface>(nullptr,
			TEXT("/Game/Rixe/Maps/Depot/Hall/MI_Hall_Metal.MI_Hall_Metal"));
		if (!Source) { return; }
		auto* Detail = UMaterialInstanceDynamic::Create(Source, &World);
		if (!Detail) { return; }
		const double Span = Mesh.Bounds.BoxExtent.GetMax() * 2.;
		Detail->SetScalarParameterValue(TEXT("Tile"), float(FMath::Clamp(260. / FMath::Max(Span, 100.), 0.1, 2.)));
		Detail->SetVectorParameterValue(TEXT("Tint"), Tint);
		Detail->SetScalarParameterValue(TEXT("Chips"), Wear);
		Detail->SetScalarParameterValue(TEXT("Grime"), 0.38f);
		Detail->SetScalarParameterValue(TEXT("Macro"), 0.42f);
		Art.AddQualitySurface(Mesh, Slot, Base, *Detail, 3, 0.56f, 0.92f);
	}

	void AddSaltPbr(URixeArtDirection& Art, UWorld& World, UStaticMeshComponent& Mesh, UMaterialInterface& Base)
	{
		if (!CanUseStandardFinish(Mesh.GetStaticMesh())) { return; }
		auto* Material = LoadObject<UMaterialInterface>(nullptr,
			TEXT("/Game/Rixe/Maps/Depot/Hall/MI_Hall_Stone.MI_Hall_Stone"));
		if (!Material) { return; }
		auto* Detail = UMaterialInstanceDynamic::Create(Material, &World);
		if (!Detail) { return; }
		const auto& Bounds = Mesh.Bounds;
		const double Height = 2. * Bounds.BoxExtent.Z;
		// Splash zone facing the sea, drier formwork under the turbine roof.
		const bool bMarine = Bounds.Origin.Y >= 890.;
		Detail->SetScalarParameterValue(TEXT("Tile"), float(FMath::Clamp(200. / FMath::Max(Height, 100.), 0.05, 2.)));
		Detail->SetVectorParameterValue(TEXT("Tint"), bMarine ? FLinearColor(1.14f, 1.22f, 1.30f) : FLinearColor(1.16f, 1.14f, 1.12f));
		Detail->SetScalarParameterValue(TEXT("Grime"), bMarine ? 0.24f : 0.12f);
		Art.AddQualitySurface(Mesh, 0, Base, *Detail, 3, 0.62f, 0.98f);
	}

	void DressDepot(URixeArtDirection& Art, UWorld& World)
	{
		TMap<UMaterialInterface*, UMaterialInstanceDynamic*> Library;
		UMaterialInstanceDynamic* PalletWood = nullptr;
		for (TActorIterator<AStaticMeshActor> It(&World); It; ++It)
		{
			if (!It->ActorHasTag(TEXT("DepotVisual"))) { continue; }
			auto* Mesh = It->GetStaticMeshComponent();
			for (int32 Slot = 0; Mesh && Slot < Mesh->GetNumMaterials(); ++Slot)
			{
				auto* Source = Mesh->GetMaterial(Slot);
				if (!Source) { continue; }
				const FName Name = Source->GetFName();
				float Strength = 0.f;
				if (Name == TEXT("MI_Hall_Metal")) { Strength = 0.65f; }
				else if (Name == TEXT("MI_Hall_Slabs")) { Strength = 0.76f; }
				else if (Name == TEXT("MI_Hall_Brick")) { Strength = 1.22f; }
				else if (Name == TEXT("MI_Hall_Stone")) { Strength = 1.02f; }
				else if (Name == TEXT("MI_Hall_Wood")) { Strength = 1.04f; }
				else if (Name == TEXT("MI_Hall_Glass")) { Strength = 1.f; }
				else if (Name != TEXT("M_HallGlazing")) { continue; }

				// Separate the pale packing timber from the framed crates without
				// changing their baked paint, grain or the metal strapping.
				const bool bPallet = Name == TEXT("MI_Hall_Wood") && Mesh->GetStaticMesh() &&
					Mesh->GetStaticMesh()->GetName().StartsWith(TEXT("SM_Hall_Load"));
				UMaterialInstanceDynamic*& Detail = bPallet ? PalletWood : Library.FindOrAdd(Source);
				if (!Detail)
				{
					Detail = UMaterialInstanceDynamic::Create(Source, &World);
					if (!Detail) { continue; }
					if (Name == TEXT("M_HallGlazing"))
					{
						Detail->SetVectorParameterValue(TEXT("Daylight"), FLinearColor(0.20f, 0.50f, 0.63f));
					}
					else if (Name == TEXT("MI_Hall_Glass"))
					{
						Detail->SetVectorParameterValue(TEXT("EmissiveTint"), FLinearColor(0.51f, 0.81f, 0.90f));
						Detail->SetScalarParameterValue(TEXT("Roughness"), 0.37f);
					}
					else if (Name == TEXT("MI_Hall_Metal"))
					{
						Detail->SetScalarParameterValue(TEXT("Metallic"), 0.36f);
						Detail->SetScalarParameterValue(TEXT("Roughness"), 0.69f);
						Detail->SetVectorParameterValue(TEXT("Rust"), FLinearColor(0.19f, 0.075f, 0.033f));
					}
					else if (Name == TEXT("MI_Hall_Slabs"))
					{
						// Keep the low spots reflective, with drier concrete between them.
						Detail->SetScalarParameterValue(TEXT("WaterLevel"), 0.64f);
						Detail->SetScalarParameterValue(TEXT("Damp"), 0.50f);
					}
					else if (Name == TEXT("MI_Hall_Brick"))
					{
						Detail->SetVectorParameterValue(TEXT("Tint"), FLinearColor(0.91f, 0.96f, 1.02f));
						Detail->SetScalarParameterValue(TEXT("Macro"), 0.56f);
					}
					else if (Name == TEXT("MI_Hall_Stone"))
					{
						Detail->SetScalarParameterValue(TEXT("Grime"), 0.33f);
						Detail->SetVectorParameterValue(TEXT("Tint"), FLinearColor(1.09f, 1.10f, 1.06f));
					}
					else if (Name == TEXT("MI_Hall_Wood"))
					{
						if (bPallet)
						{
							Detail->SetVectorParameterValue(TEXT("Tint"), FLinearColor(1.28f, 1.65f, 1.94f));
						}
						Detail->SetScalarParameterValue(TEXT("Macro"), 0.44f);
						Detail->SetScalarParameterValue(TEXT("Roughness"), 0.90f);
					}
				}
				Art.AddQualitySurface(*Mesh, Slot, *Source, *Detail, 2, Strength, Strength * 1.14f);
			}
		}
	}

	void LightDepot(UWorld& World)
	{
		// Preserve the angle of the roof shadows and the full shadow distance.
		for (TActorIterator<ADirectionalLight> It(&World); It; ++It)
		{
			if (auto* Sun = Cast<UDirectionalLightComponent>(It->GetLightComponent()))
			{
				Sun->SetLightColor(FLinearColor(1.f, 0.79f, 0.59f));
				Sun->SetLightSourceAngle(0.82f);
				Sun->SetCascadeTransitionFraction(0.16f);
			}
		}
		for (TActorIterator<ASkyLight> It(&World); It; ++It)
		{
			It->GetLightComponent()->SetIntensity(2.42f);
			It->GetLightComponent()->SetLightColor(FLinearColor(0.68f, 0.84f, 1.f));
		}
		// Existing pendants only. Reduce the hot spots on the gantry and booth.
		for (TActorIterator<APointLight> It(&World); It; ++It)
		{
			auto* Lamp = It->PointLightComponent.Get();
			if (Lamp && FMath::IsNearlyEqual(Lamp->AttenuationRadius, 435.f) && FMath::IsNearlyEqual(Lamp->Intensity, 75.f))
			{
				Lamp->SetIntensity(58.f);
				Lamp->SetLightColor(FLinearColor(1.f, 0.68f, 0.39f));
			}
		}
	}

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
			const bool Arena = World.GetMapName().EndsWith(TEXT("Lvl_ArenaShooter"));
			constexpr float R = 8600.f;
			constexpr int32 N = 32;
			for (int32 I = 0; I < N; ++I)
			{
				const FRotator Heading(0, I * (360.f / N), 0);
				auto Beam = [&](double X, double Y, double Z, double Depth, double Width, double Height, double Tilt = 0.)
				{
					Blocks->AddInstance(FTransform(Heading.Quaternion() * FRotator(0,0,Tilt).Quaternion(),
						Heading.RotateVector(FVector(R+X,Y,Z)), FVector(Depth,Width,Height)/100.));
				};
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

	void DressArchitecture(URixeArtDirection& Art, UWorld& World)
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
					// Orange and yellow enemy presets blend into the six gold Arena crates.
					if (bArena && Name == TEXT("MI_Rixe_Gold") && Mesh->GetCollisionProfileName() == TEXT("PhysicsActor"))
					{
						Name = TEXT("Arena_North");
					}
					else if (bDetail)
					{
						Name = ZoneFinish(Name, Mesh->Bounds, bArena, bRange);
					}
					// Reuse the level's sky mesh, keeping its atmosphere and volumetric clouds.
					if (bRange && Name == TEXT("M_SimpleSkyDome") && CanUseStandardFinish(Mesh->GetStaticMesh()))
					{
						auto* Sky = LoadObject<UMaterialInterface>(nullptr,
							TEXT("/Game/Rixe/Maps/Depot/Hall/M_HallSky.M_HallSky"));
						if (auto* Clouds = Sky ? UMaterialInstanceDynamic::Create(Sky, &World) : nullptr)
						{
							Clouds->SetScalarParameterValue(TEXT("Cover"), 0.52f);
							Art.AddQualitySurface(*Mesh, Slot, *Mesh->GetMaterial(Slot), *Clouds, 3, 0.f, 0.f);
						}
					}
					if (auto* Finish = Library.FindRef(Name))
					{
						Mesh->SetMaterial(Slot, Finish);
						if (bRange)
						{
							// Only the large slab and the perimeter. The gold distance
							// strips, labels and moving targets keep their original finish.
							if (Name == TEXT("Range_Floor")
								&& FMath::Min(Mesh->Bounds.BoxExtent.X, Mesh->Bounds.BoxExtent.Y) > 250.)
							{
								AddFloorPbr(Art, World, *Mesh, Slot, *Finish, {0.41f, 0.49f, 0.56f}, false);
							}
							else if (Name == TEXT("MI_Rixe_Wall"))
							{
								AddPaintedMetal(Art, World, *Mesh, Slot, *Finish, {0.16f, 0.29f, 0.34f}, 0.13f);
							}
						}
						if (!bArena) { continue; }
						const auto& B = Mesh->Bounds;
						// The large ground plate is painted with the wall material in the source map.
						// Exclude the coloured ribbons inset into it and the moving targets.
						if ((Name == TEXT("MI_Rixe_Wall") || Name == TEXT("MI_Rixe_Floor"))
							&& B.Origin.Z + B.BoxExtent.Z < 10. && FMath::Min(B.BoxExtent.X, B.BoxExtent.Y) > 250.)
						{
							AddFloorPbr(Art, World, *Mesh, Slot, *Finish, {0.72f, 0.84f, 0.98f}, false);
						}
						else if (Name == TEXT("Arena_South") || Name == TEXT("Arena_North"))
						{
							const bool bWarm = Name == TEXT("Arena_South");
							AddPaintedMetal(Art, World, *Mesh, Slot, *Finish,
								bWarm ? FLinearColor(0.39f, 0.34f, 0.30f) : FLinearColor(0.24f, 0.34f, 0.43f), 0.16f);
						}
						else if (Name == TEXT("Arena_Deck") || Name == TEXT("Arena_Core") || Name == TEXT("MI_Rixe_Wall"))
						{
							const FLinearColor Tint = Name == TEXT("Arena_Deck") ? FLinearColor(0.65f, 0.72f, 0.76f)
								: Name == TEXT("Arena_Core") ? FLinearColor(0.31f, 0.29f, 0.24f) : FLinearColor(0.33f, 0.42f, 0.51f);
							AddPaintedMetal(Art, World, *Mesh, Slot, *Finish, Tint, 0.22f);
						}
					}
				}
			}
		}
	}

	// Estuaire keeps its salt concrete, iron, teal and brass. The plain colours become formwork and
	// riveted plates; the camp walls get deeper colours, so that players stand out in front of them.
	void DressEstuaire(URixeArtDirection& Art, UWorld& World)
	{
		UMaterialInterface* Panels = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Rixe/Materials/M_FrayPanels.M_FrayPanels"));
		UMaterialInterface* Plain = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Rixe/Materials/M_RixeSurface.M_RixeSurface"));
		if (!Panels || !Plain)
		{
			return;
		}
		const FPanelFinish Finishes[] = {
			{ TEXT("MI_Estuaire_Salt"), {0.39f, 0.365f, 0.295f}, {0.25f, 0.225f, 0.17f} },
			{ TEXT("MI_Estuaire_Iron"), {0.100f, 0.130f, 0.148f}, {0.060f, 0.080f, 0.092f} },
			{ TEXT("MI_Estuaire_Teal"), {0.022f, 0.285f, 0.250f}, {0.016f, 0.17f, 0.15f} },
			{ TEXT("MI_Estuaire_Red"), {0.330f, 0.040f, 0.028f}, {0.62f, 0.10f, 0.06f} },
			{ TEXT("MI_Estuaire_Blue"), {0.024f, 0.095f, 0.330f}, {0.06f, 0.24f, 0.66f} },
			// Chosen by position below.
			{ TEXT("Hall_Floor"), {0.215f, 0.215f, 0.190f}, {0.13f, 0.13f, 0.115f} },
		};
		TMap<FName, UMaterialInstanceDynamic*> Library;
		TMap<FName, UMaterialInstanceDynamic*> FastLibrary;
		for (const FPanelFinish& Finish : Finishes)
		{
			auto* Instance = UMaterialInstanceDynamic::Create(Panels, &World);
			Instance->SetVectorParameterValue(TEXT("Alloy"), Finish.Alloy);
			Instance->SetVectorParameterValue(TEXT("Inlay"), Finish.Inlay);
			Library.Add(FName(Finish.Name), Instance);
			// Ultra performance: inexpensive lit colour, matching the authored panel palette.
			// Preserve team-coloured surfaces and their painted details unchanged.
			const FName Name(Finish.Name);
			if (Name != TEXT("MI_Estuaire_Red") && Name != TEXT("MI_Estuaire_Blue"))
			{
				auto* Low = UMaterialInstanceDynamic::Create(Plain, &World);
				Low->SetVectorParameterValue(TEXT("BaseColor"), Finish.Alloy);
				Low->SetScalarParameterValue(TEXT("Roughness"), 0.73f);
				Low->SetScalarParameterValue(TEXT("Metallic"), 0.14f);
				Low->SetScalarParameterValue(TEXT("EmissiveStrength"), 0.f);
				FastLibrary.Add(Name, Low);
			}
		}
		auto* SealedColour = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Rixe/Maps/Depot/Hall/T_Hall_Metal_C.T_Hall_Metal_C"));
		auto* Sea = UMaterialInstanceDynamic::Create(Plain, &World);
		Sea->SetVectorParameterValue(TEXT("BaseColor"), FLinearColor(0.018f, 0.126f, 0.165f));
		Sea->SetScalarParameterValue(TEXT("Roughness"), 0.19f);
		Sea->SetScalarParameterValue(TEXT("Metallic"), 0.f);
		Sea->SetScalarParameterValue(TEXT("EmissiveStrength"), 0.f);

		for (TActorIterator<AStaticMeshActor> It(&World); It; ++It)
		{
			UStaticMeshComponent* Mesh = It->GetStaticMeshComponent();
			const UMaterialInterface* Source = Mesh ? Mesh->GetMaterial(0) : nullptr;
			if (!Source)
			{
				continue;
			}
			const double Top = Mesh->Bounds.Origin.Z + Mesh->Bounds.BoxExtent.Z;
			FName Name = Source->GetFName();
			if (Name == TEXT("MI_Estuaire_Salt") && Top < 10.)
			{
				Name = TEXT("Hall_Floor");
			}
			if (Top < -100.)
			{
				Mesh->SetMaterial(0, Sea);
			}
			else if (Name == TEXT("MI_Estuaire_Wet") && Top < 10. && FMath::Min(Mesh->Bounds.BoxExtent.X, Mesh->Bounds.BoxExtent.Y) > 400.)
			{
				AddFloorPbr(Art, World, *Mesh, 0, *Mesh->GetMaterial(0), SealedColour ? FLinearColor(0.24f, 0.265f, 0.30f) : FLinearColor(0.73f, 1.02f, 1.24f), true, SealedColour);
			}
			else if (auto* Finish = Library.FindRef(Name))
			{
				Mesh->SetMaterial(0, Finish);
				const auto& B = Mesh->Bounds;
				if (Name == TEXT("Hall_Floor") && FMath::Min(B.BoxExtent.X, B.BoxExtent.Y) > 400.)
				{
					AddFloorPbr(Art, World, *Mesh, 0, *Finish, SealedColour ? FLinearColor(0.21f, 0.21f, 0.205f) : FLinearColor(1.16f, 1.12f, 1.04f), false, SealedColour);
				}
				else if (Name == TEXT("MI_Estuaire_Salt") && B.BoxExtent.Z >= 250.
					&& FMath::Max(B.BoxExtent.X, B.BoxExtent.Y) >= 100.)
				{
					AddSaltPbr(Art, World, *Mesh, *Finish);
				}
				else if (Name == TEXT("MI_Estuaire_Teal") && B.BoxExtent.Z >= 50.)
				{
					const bool bGate = B.Origin.Y > 2200.;
					AddPaintedMetal(Art, World, *Mesh, 0, *Finish,
						bGate ? FLinearColor(0.04f, 0.43f, 0.40f) : FLinearColor(0.018f, 0.30f, 0.255f), bGate ? 0.15f : 0.045f);
				}
				else if (Name == TEXT("MI_Estuaire_Iron") && B.BoxExtent.Z >= 140.)
				{
					AddPaintedMetal(Art, World, *Mesh, 0, *Finish, {0.22f, 0.265f, 0.30f}, 0.08f);
				}
				if (CanUseStandardFinish(Mesh->GetStaticMesh())
					&& Mesh->GetStaticMesh()->GetPathName().StartsWith(TEXT("/Engine/BasicShapes/")))
				{
					if (auto* Low = FastLibrary.FindRef(Name))
					{
						Art.AddPerformanceSurface(*Mesh, 0, *Finish, *Low);
					}
				}
			}
		}
	}

	// Late afternoon over the sea: the same sun, with its shadow detail kept inside the 64 m map.
	void LightEstuaire(UWorld& World)
	{
		for (TActorIterator<ADirectionalLight> It(&World); It; ++It)
		{
			if (auto* Sun = Cast<UDirectionalLightComponent>(It->GetLightComponent()))
			{
				Sun->SetDynamicShadowDistanceMovableLight(9000.f);
				Sun->SetCascadeDistributionExponent(2.2f);
				Sun->SetCascadeTransitionFraction(0.15f);
				Sun->SetLightSourceAngle(0.68f);
				Sun->SetLightColor(FLinearColor(1.f, 0.875f, 0.72f));
			}
		}
		for (TActorIterator<ASkyLight> It(&World); It; ++It)
		{
			It->GetLightComponent()->SetIntensity(2.32f);
			It->GetLightComponent()->SetLightColor(FLinearColor(0.93f, 0.97f, 1.f));
		}
		FActorSpawnParameters Params;
		Params.ObjectFlags |= RF_Transient;
		if (AExponentialHeightFog* Haze = World.SpawnActor<AExponentialHeightFog>(FVector(0, 0, -200), FRotator::ZeroRotator, Params))
		{
			// Haze on the horizon only: it starts beyond the longest sight line of the map.
			UExponentialHeightFogComponent* Fog = Haze->GetComponent();
			Fog->SetStartDistance(9000.f);
			Fog->SetFogDensity(0.011f);
			Fog->SetFogHeightFalloff(0.12f);
			Fog->SetFogMaxOpacity(0.85f);
			Fog->SetFogInscatteringColor(FLinearColor(0.44f, 0.56f, 0.65f));
		}
	}
}

static float BloomForQuality(int32 Level, int32 Override)
{
	static constexpr float Bloom[] = {0.f, 0.12f, 0.26f, 0.29f, 0.34f};
	return Override ? (Override - 1) * 0.16f : Bloom[FMath::Clamp(Level, 0, 4)];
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
	const bool bEstuaire = Map.EndsWith(TEXT("Lvl_RixeEstuaire"));
	if (!bArena && !Map.EndsWith(TEXT("Lvl_RixeDepot")) && !Map.EndsWith(TEXT("Lvl_RixeRange")) && !bEstuaire)
	{
		return;
	}
	// Without the detail, Estuaire stays exactly as its map file describes it: that is the reference of its measurements.
	if (bEstuaire && !RixeSceneDetail::IsEnabled())
	{
		return;
	}

	// The depot is a finished railway hall with its own materials (Tools/rixe_hall_models.py).
	const bool bDepot = Map.EndsWith(TEXT("Lvl_RixeDepot"));
	if (bEstuaire)
	{
		DressEstuaire(*this, World);
		LightEstuaire(World);
	}
	else if (bDepot)
	{
		DressDepot(*this, World);
		LightDepot(World);
	}
	else
	{
		DressArchitecture(*this, World);
	}
	RixeSceneDetail::Build(World);
	RixeSceneDetail::BuildQualityLayers(World);
	const bool bRange = Map.EndsWith(TEXT("Lvl_RixeRange"));
	if (bArena || bRange)
	{
		for (TActorIterator<ADirectionalLight> It(&World); It; ++It)
		{
			if (auto* Sun = Cast<UDirectionalLightComponent>(It->GetLightComponent()))
			{
				if (bRange)
				{
					// Cross-light the lanes so the long shadows fall away from the shooter.
					if (Sun->IsMovable()) { Sun->SetWorldRotation(FRotator(-36., -62., 0.)); }
					Sun->SetUseTemperature(true);
				}
				Sun->SetTemperature(bRange ? 5650.f : 5850.f);
				Sun->SetLightSourceAngle(bRange ? 1.65f : 1.25f);
				Sun->SetShadowAmount(bRange ? 0.91f : 0.96f);
			}
		}
		for (TActorIterator<ASkyAtmosphere> It(&World); It; ++It)
		{
			It->GetComponent()->SetSkyLuminanceFactor({0.84f, 0.98f, 1.12f});
		}
		for (TActorIterator<ASkyLight> It(&World); It; ++It)
		{
			It->GetLightComponent()->SetIntensity(bRange ? 1.18f : 1.28f);
		}
	}

	FActorSpawnParameters Params;
	Params.ObjectFlags |= RF_Transient;
	if (APostProcessVolume* Grade = World.SpawnActor<APostProcessVolume>(Params))
	{
		GradeVolume = Grade;
		bEstuaireGrade = bEstuaire;
		Grade->bUnbound = true;
		Grade->Priority = 5.f;
		FPostProcessSettings& S = Grade->Settings;
		if (bRange)
		{
			// Retain the white target bands and distance lettering in direct light.
			S.bOverride_AutoExposureBias = true;
			S.AutoExposureBias = -0.30f;
		}
		if (bDepot)
		{
			// Keep the roof bright and let the covered walkways adapt.
			S.bOverride_AutoExposureBias = true;
			S.AutoExposureBias = -0.63f;
			S.bOverride_ColorGammaShadows = true;
			S.ColorGammaShadows = FVector4(1, 1, 1, 1.14);
		}
		if (bEstuaire)
		{
			// Hold back the glare of the glazing and give the covered hall some depth.
			S.bOverride_AutoExposureBias = true;
			S.AutoExposureBias = -0.35f;
			S.bOverride_AmbientOcclusionIntensity = true;
			S.AmbientOcclusionIntensity = 0.8f;
			S.bOverride_AmbientOcclusionRadius = true;
			S.AmbientOcclusionRadius = 150.f;
			// The finished surfaces are darker than bare concrete: keep the shade as readable as before, nobody hides in it.
			S.bOverride_ColorGammaShadows = true;
			S.ColorGammaShadows = FVector4(1, 1, 1, 1.4);
		}
		S.bOverride_ColorContrast = true;
		S.ColorContrast = FVector4(1,1,1,1.045);
		S.bOverride_ColorGainHighlights = true;
		S.ColorGainHighlights = bEstuaire ? FVector4(1.015, 1.005, 0.995, 1.0)
			: bDepot ? FVector4(1.055, 1.005, 0.94, 1.0)
			: bArena ? FVector4(0.94,1.0,1.045,1.0) : FVector4(0.96,0.975,1.0,0.94);
		S.bOverride_MotionBlurAmount = true;
		S.MotionBlurAmount = 0.f;
		S.bOverride_ColorGainShadows = true;
		S.ColorGainShadows = bDepot || bEstuaire ? FVector4(0.98, 1.015, 1.045, 1.0) : FVector4(0.98, 1.035, 1.085, 1.0);
		S.bOverride_ColorOffsetShadows = true;
		S.ColorOffsetShadows = FVector4(0.003, 0.007, 0.013, 0.0);
		S.bOverride_ColorSaturation = true;
		S.ColorSaturation = FVector4(1, 1, 1, bDepot || bEstuaire ? 1.01 : 0.92);
		S.bOverride_BloomIntensity = true;
		S.BloomIntensity = 0.26f;
		S.bOverride_VignetteIntensity = true;
		S.VignetteIntensity = 0.16f;
		S.bOverride_SceneFringeIntensity = true;
		S.SceneFringeIntensity = 0.f;
	}
	RefreshQuality();
	if (UGameInstance* Game = World.GetGameInstance())
	{
		if (auto* Graphics = Game->GetSubsystem<URixeGraphicsSubsystem>())
		{
			ApplyImageOptions(Graphics->GetActive().Applied);
		}
	}
}

void URixeArtDirection::ApplyImageOptions(const FRixeGraphicsValues& V)
{
	BloomChoice = V.Bloom;
	if (auto* Grade = GradeVolume.Get())
	{
		auto& S = Grade->Settings;
		S.bOverride_FilmGrainIntensity = true;
		S.FilmGrainIntensity = V.Grain * 0.12f;
		S.SceneFringeIntensity = V.Fringe * 0.6f;
		S.MotionBlurAmount = V.Blur * 0.15f;
		S.VignetteIntensity = V.Vignette == 0 ? 0.16f : (V.Vignette - 1) * 0.12f;
		S.BloomIntensity = BloomForQuality(V.PostProcess, BloomChoice);
	}
}

void URixeArtDirection::AddQualitySurface(UStaticMeshComponent& Mesh, int32 Slot, UMaterialInterface& Base,
	UMaterialInstanceDynamic& Detailed, int32 MinimumShading, float HighNormal, float UltraNormal)
{
	Surfaces.Add(FQualitySurface{&Mesh, Slot, &Base, &Detailed, nullptr, MinimumShading, HighNormal, UltraNormal});
	SurfaceMaterials.AddUnique(&Base);
	SurfaceMaterials.AddUnique(&Detailed);
}

void URixeArtDirection::AddPerformanceSurface(UStaticMeshComponent& Mesh, int32 Slot, UMaterialInterface& Base, UMaterialInterface& Low)
{
	if (auto* Entry = Surfaces.FindByPredicate([&](const FQualitySurface& Surface)
		{ return Surface.Mesh.Get() == &Mesh && Surface.Slot == Slot; }))
	{
		Entry->Low = &Low;
	}
	else
	{
		FQualitySurface NewEntry;
		NewEntry.Mesh = &Mesh;
		NewEntry.Slot = Slot;
		NewEntry.Base = &Base;
		NewEntry.Low = &Low;
		Surfaces.Add(NewEntry);
	}
	SurfaceMaterials.AddUnique(&Base);
	SurfaceMaterials.AddUnique(&Low);
}

void URixeArtDirection::RefreshQuality()
{
	ApplyQuality(AppliedQuality(TEXT("sg.ShadingQuality")), AppliedQuality(TEXT("sg.PostProcessQuality")));
}

void URixeArtDirection::ApplyQuality(int32 Shading, int32 PostProcess)
{
	Shading = FMath::Clamp(Shading, 0, 4);
	PostProcess = FMath::Clamp(PostProcess, 0, 4);
	const bool bDetail = RixeSceneDetail::IsEnabled();
	for (const FQualitySurface& Surface : Surfaces)
	{
		auto* Mesh = Surface.Mesh.Get();
		auto* Detailed = Surface.Detailed.Get();
		auto* Base = Surface.Base.Get();
		if (!Mesh || !Base) { continue; }
		auto* Low = Surface.Low.Get();
		UMaterialInterface* Material = Base;
		if (bDetail && Shading == 0 && Low)
		{
			Material = Low;
		}
		else if (bDetail && Shading >= Surface.MinimumShading && Detailed)
		{
			Material = Detailed;
		}
		// Unlit roof glazing has no normal input.
		if (Detailed && Material == Detailed && Surface.HighNormal > 0.f)
		{
			Detailed->SetScalarParameterValue(TEXT("NormalStrength"), Shading >= 4 ? Surface.UltraNormal : Surface.HighNormal);
		}
		if (Mesh->GetMaterial(Surface.Slot) != Material)
		{
			Mesh->SetMaterial(Surface.Slot, Material);
		}
	}
	if (auto* Grade = GradeVolume.Get())
	{
		// Subtle bloom only, never gameplay-obscuring DOF, streaks or lens dirt.
		Grade->Settings.BloomIntensity = BloomForQuality(PostProcess, BloomChoice);
		if (bEstuaireGrade)
		{
			// Lift the covered hall without raising the sunlit white point. Retain the warmer highlights at every level.
			auto& Settings = Grade->Settings;
			Settings.AutoExposureBias = PostProcess <= 2 ? 0.12f : -0.35f;
			Settings.ColorGainShadows = FVector4(0.98, 1.015, 1.045, PostProcess <= 2 ? 1.29 : 1.14);
			Settings.ColorGammaShadows = FVector4(1, 1, 1, PostProcess <= 2 ? 1.62 : 1.48);
		}
	}
}
