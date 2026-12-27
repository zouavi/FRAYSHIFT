#include "RixeArtDirection.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SkyLight.h"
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
					// Orange and yellow enemy presets blend into the six gold Arena crates.
					if (bArena && Name == TEXT("MI_Rixe_Gold") && Mesh->GetCollisionProfileName() == TEXT("PhysicsActor"))
					{
						Name = TEXT("Arena_North");
					}
					else if (bDetail)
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

	// Estuaire keeps its salt concrete, iron, teal and brass. The plain colours become formwork and
	// riveted plates; the camp walls get deeper colours, so that players stand out in front of them.
	void DressEstuaire(UWorld& World)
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
		for (const FPanelFinish& Finish : Finishes)
		{
			auto* Instance = UMaterialInstanceDynamic::Create(Panels, &World);
			Instance->SetVectorParameterValue(TEXT("Alloy"), Finish.Alloy);
			Instance->SetVectorParameterValue(TEXT("Inlay"), Finish.Inlay);
			Library.Add(FName(Finish.Name), Instance);
		}
		auto* Sea = UMaterialInstanceDynamic::Create(Plain, &World);
		Sea->SetVectorParameterValue(TEXT("BaseColor"), FLinearColor(0.014f, 0.062f, 0.070f));
		Sea->SetScalarParameterValue(TEXT("Roughness"), 0.34f);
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
			else if (auto* Finish = Library.FindRef(Name))
			{
				Mesh->SetMaterial(0, Finish);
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
				Sun->SetLightColor(FLinearColor(1.f, 0.80f, 0.58f));
			}
		}
		for (TActorIterator<ASkyLight> It(&World); It; ++It)
		{
			It->GetLightComponent()->SetIntensity(1.7f);
			It->GetLightComponent()->SetLightColor(FLinearColor(1.f, 0.95f, 0.88f));
		}
		FActorSpawnParameters Params;
		Params.ObjectFlags |= RF_Transient;
		if (AExponentialHeightFog* Haze = World.SpawnActor<AExponentialHeightFog>(FVector(0, 0, -200), FRotator::ZeroRotator, Params))
		{
			// Haze on the horizon only: it starts beyond the longest sight line of the map.
			UExponentialHeightFogComponent* Fog = Haze->GetComponent();
			Fog->SetStartDistance(9000.f);
			Fog->SetFogDensity(0.012f);
			Fog->SetFogHeightFalloff(0.12f);
			Fog->SetFogMaxOpacity(0.85f);
			Fog->SetFogInscatteringColor(FLinearColor(0.50f, 0.56f, 0.60f));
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
		DressEstuaire(World);
		LightEstuaire(World);
	}
	else if (!bDepot)
	{
		DressArchitecture(World);
	}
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
		if (bDepot)
		{
			// Keep the roof bright and let the covered walkways adapt.
			S.bOverride_AutoExposureBias = true;
			S.AutoExposureBias = -0.58f;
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
		S.ColorGainHighlights = bDepot || bEstuaire ? FVector4(1.055, 1.005, 0.94, 1.0)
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
}
