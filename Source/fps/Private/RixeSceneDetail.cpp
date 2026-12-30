#include "RixeSceneDetail.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/TextRenderActor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/UObjectIterator.h"

namespace
{
	// Only optional workmanship follows the actual shading group. Base landmarks
	// are identical on every preset, including custom settings.
	const FName DetailTag(TEXT("RixeSceneDetail"));
	const FName BalancedFinishTag(TEXT("RixeSceneFinishBalanced"));
	const FName HighFinishTag(TEXT("RixeSceneFinishHigh"));
	const FName UltraFinishTag(TEXT("RixeSceneFinishUltra"));

	int32 CurrentShading()
	{
		const IConsoleVariable* Quality = IConsoleManager::Get().FindConsoleVariable(TEXT("sg.ShadingQuality"));
		return Quality ? FMath::Clamp(Quality->GetInt(), 0, 4) : 2;
	}

	void RefreshActor(AActor& Actor, int32 Quality, bool bDetail)
	{
		const int32 Minimum = Actor.ActorHasTag(UltraFinishTag) ? 4 : Actor.ActorHasTag(HighFinishTag) ? 3 :
			Actor.ActorHasTag(BalancedFinishTag) ? 2 : 0;
		Actor.SetActorHiddenInGame(!bDetail || Quality < Minimum);
	}

	void RefreshAll(int32 Quality, bool bDetail)
	{
		for (TObjectIterator<AActor> It; It; ++It)
		{
			if (It->ActorHasTag(DetailTag))
			{
				RefreshActor(**It, Quality, bDetail);
			}
		}
	}

	TAutoConsoleVariable<int32> CVarDetail(TEXT("rixe.art.Detail"), 1,
		TEXT("Local presentation detail: 1 shown, 0 hidden."),
		FConsoleVariableDelegate::CreateLambda([](IConsoleVariable* Variable)
		{
			RefreshAll(CurrentShading(), Variable->GetInt() != 0);
		}));

	// The engine's applied scalability, including custom settings and benchmark steps.
	// No per-frame actor scan: refresh only when the shading group changes.
	FAutoConsoleVariableSink FinishQualitySink(FConsoleCommandDelegate::CreateLambda([]()
	{
		static int32 LastQuality = INDEX_NONE;
		const int32 Quality = CurrentShading();
		if (LastQuality != Quality)
		{
			LastQuality = Quality;
			RefreshAll(Quality, CVarDetail.GetValueOnGameThread() != 0);
		}
	}));

	enum class EFinish : uint8 { Dark, Steel, Light, Orange, Brick, Navy, WarmGlow, CoolGlow, Sign, Glazing, Count };

	// One instance group per shape and finish keeps the whole kit to a few draw calls.
	class FKit
	{
	public:
		explicit FKit(UWorld& World, int32 MinimumShading = 0)
		{
			Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
			Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
			Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
			Panels = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Rixe/Materials/M_FrayPanels.M_FrayPanels"));
			Plain = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Rixe/Materials/M_RixeSurface.M_RixeSurface"));
			if (!Cube || !Cylinder || !Sphere || !Panels || !Plain)
			{
				return;
			}
			FActorSpawnParameters Spawn;
			Spawn.ObjectFlags |= RF_Transient;
			Owner = World.SpawnActor<AActor>(Spawn);
			if (!Owner)
			{
				return;
			}
			Owner->Tags.Add(DetailTag);
			if (MinimumShading == 2) { Owner->Tags.Add(BalancedFinishTag); }
			else if (MinimumShading >= 3)
			{
				Owner->Tags.Add(MinimumShading >= 4 ? UltraFinishTag : HighFinishTag);
			}
			auto Panel = [this](EFinish Finish, const FLinearColor& Alloy, const FLinearColor& Inlay)
			{
				Finishes[int32(Finish)] = PanelFinish(Alloy, Inlay);
			};
			Panel(EFinish::Dark, {0.030f, 0.038f, 0.048f}, {0.055f, 0.070f, 0.085f});
			Panel(EFinish::Steel, {0.185f, 0.215f, 0.245f}, {0.08f, 0.10f, 0.12f});
			Panel(EFinish::Light, {0.46f, 0.47f, 0.45f}, {0.14f, 0.16f, 0.18f});
			Panel(EFinish::Orange, {0.66f, 0.225f, 0.025f}, {0.30f, 0.09f, 0.012f});
			Panel(EFinish::Brick, {0.30f, 0.085f, 0.055f}, {0.62f, 0.58f, 0.50f});
			Panel(EFinish::Navy, {0.075f, 0.135f, 0.215f}, {0.42f, 0.72f, 0.80f});
			Finishes[int32(EFinish::WarmGlow)] = Surface({1.f, 0.62f, 0.30f}, 0.5f, 0.f, 5.f);
			Finishes[int32(EFinish::CoolGlow)] = Surface({0.16f, 0.78f, 0.86f}, 0.5f, 0.f, 2.6f);
			// Matt, so that the sky never washes out the white words painted on it.
			Finishes[int32(EFinish::Sign)] = Surface({0.012f, 0.017f, 0.024f}, 0.9f, 0.f);
		}

		bool IsValid() const { return Owner != nullptr; }
		AActor* GetOwner() const { return Owner; }

		/** Gives a map its own colour for one finish. Call it before any part uses that finish. */
		void Repaint(EFinish Finish, const FLinearColor& Alloy, const FLinearColor& Inlay)
		{
			Finishes[int32(Finish)] = PanelFinish(Alloy, Inlay);
		}

		void Glazing()
		{
			Finishes[int32(EFinish::Glazing)] = Surface({0.024f, 0.095f, 0.135f}, 0.22f, 0.52f, 0.23f);
		}

		/** Original PBR metal for small decorative parts, with each map's palette. */
		void PbrMetal(EFinish Finish, const FLinearColor& Tint, bool bUltra, bool bPolished = false)
		{
			auto* Source = LoadObject<UMaterialInterface>(nullptr,
				TEXT("/Game/Rixe/Maps/Depot/Hall/MI_Hall_Metal.MI_Hall_Metal"));
			if (!Source) { return; }
			auto* Material = UMaterialInstanceDynamic::Create(Source, Owner);
			if (!Material) { return; }
			Material->SetVectorParameterValue(TEXT("Tint"), Tint);
			Material->SetScalarParameterValue(TEXT("Tile"), 0.8f);
			Material->SetScalarParameterValue(TEXT("NormalStrength"), bUltra ? 0.90f : 0.62f);
			Material->SetScalarParameterValue(TEXT("Chips"), bPolished ? 0.02f : 0.24f);
			if (bPolished)
			{
				Material->SetScalarParameterValue(TEXT("Roughness"), 0.46f);
				Material->SetScalarParameterValue(TEXT("Metallic"), 0.84f);
			}
			Finishes[int32(Finish)] = Material;
		}

		/** Original painted clouds from the hall, with the physical sun and atmosphere. */
		void CloudSky()
		{
			auto* Material = LoadObject<UMaterialInterface>(nullptr,
				TEXT("/Game/Rixe/Maps/Depot/Hall/M_HallSky.M_HallSky"));
			if (!Material) { return; }
			auto* Dome = NewObject<UStaticMeshComponent>(Owner);
			Dome->SetStaticMesh(Sphere);
			auto* Clouds = UMaterialInstanceDynamic::Create(Material, Owner);
			Clouds->SetScalarParameterValue(TEXT("Cover"), 0.84f);
			Clouds->SetScalarParameterValue(TEXT("CloudLight"), 0.185f);
			Dome->SetMaterial(0, Clouds);
			Passive(*Dome);
			Dome->SetWorldScale3D(FVector(2000.));
			Dome->RegisterComponent();
		}

		/** Small lamp without shadows, for a covered place that daylight does not reach. */
		void Lamp(const FVector& Place, float Candelas, float Reach, const FLinearColor& Colour, float Specular = 1.f)
		{
			auto* Light = NewObject<UPointLightComponent>(Owner);
			Light->SetMobility(EComponentMobility::Movable);
			Light->SetIntensityUnits(ELightUnits::Candelas);
			Light->SetIntensity(Candelas);
			Light->SetAttenuationRadius(Reach);
			Light->SetLightColor(Colour);
			Light->SetSpecularScale(Specular);
			Light->SetCastShadows(false);
			Light->SetWorldLocation(Place);
			Light->RegisterComponent();
		}

		UMaterialInstanceDynamic* PanelFinish(const FLinearColor& Alloy, const FLinearColor& Inlay) const
		{
			auto* Material = UMaterialInstanceDynamic::Create(Panels, Owner);
			Material->SetVectorParameterValue(TEXT("Alloy"), Alloy);
			Material->SetVectorParameterValue(TEXT("Inlay"), Inlay);
			return Material;
		}

		/** Plain finish for engine shapes only: it has no permutation for instances or Nanite meshes. */
		UMaterialInstanceDynamic* Surface(const FLinearColor& Colour, float Roughness, float Metallic, float Glow = 0.f) const
		{
			auto* Material = UMaterialInstanceDynamic::Create(Plain, Owner);
			Material->SetVectorParameterValue(TEXT("BaseColor"), Colour);
			Material->SetVectorParameterValue(TEXT("Emissive"), Colour);
			Material->SetScalarParameterValue(TEXT("Roughness"), Roughness);
			Material->SetScalarParameterValue(TEXT("Metallic"), Metallic);
			Material->SetScalarParameterValue(TEXT("EmissiveStrength"), Glow);
			return Material;
		}

		void Add(UStaticMesh* Mesh, EFinish Finish, const FTransform& Place)
		{
			if (Finish >= EFinish::WarmGlow)
			{
				// The plain material has no instancing permutation: a cooked build would lose it.
				auto* Part = NewObject<UStaticMeshComponent>(Owner);
				Part->SetStaticMesh(Mesh);
				Part->SetMaterial(0, Finishes[int32(Finish)]);
				Passive(*Part);
				Part->SetWorldTransform(Place);
				Part->RegisterComponent();
				return;
			}
			const TPair<UStaticMesh*, EFinish> Key(Mesh, Finish);
			auto& Batch = Groups.FindOrAdd(Key);
			UInstancedStaticMeshComponent*& Group = Batch.Mesh;
			if (!Group)
			{
				Group = NewObject<UInstancedStaticMeshComponent>(Owner);
				Group->SetStaticMesh(Mesh);
				Passive(*Group);
				for (int32 Slot = 0; Slot < Group->GetNumMaterials(); ++Slot)
				{
					Group->SetMaterial(Slot, Finishes[int32(Finish)]);
				}
			}
			Batch.Transforms.Add(Place);
		}

		void Box(EFinish Finish, const FVector& Centre, const FVector& Size, const FRotator& Turn = FRotator::ZeroRotator)
		{
			Add(Cube, Finish, FTransform(Turn, Centre, Size / 100.));
		}

		/** Cylinder whose axis follows Axis. */
		void Rod(EFinish Finish, const FVector& Centre, double Radius, double Length, const FVector& Axis = FVector::UpVector)
		{
			Add(Cylinder, Finish, FTransform(FRotationMatrix::MakeFromZ(Axis).ToQuat(), Centre,
				FVector(Radius / 50., Radius / 50., Length / 100.)));
		}

		void Link(EFinish Finish, const FVector& From, const FVector& To, double Radius)
		{
			Rod(Finish, (From + To) * 0.5, Radius, (To - From).Size(), To - From);
		}

		void Ball(EFinish Finish, const FVector& Centre, double Radius)
		{
			Add(Sphere, Finish, FTransform(FQuat::Identity, Centre, FVector(Radius / 50.)));
		}

		/** One part that follows a moving component, in the space of that component. */
		void Follow(USceneComponent& Parent, UStaticMesh* Mesh, UMaterialInterface* Material, const FTransform& Place)
		{
			auto* Part = NewObject<UStaticMeshComponent>(Owner);
			Part->SetStaticMesh(Mesh);
			Part->SetMaterial(0, Material);
			Passive(*Part);
			Part->RegisterComponent();
			Part->AttachToComponent(&Parent, FAttachmentTransformRules::KeepRelativeTransform);
			Part->SetRelativeTransform(Place);
		}

		void Text(const FString& Words, const FVector& Place, float Yaw, float Size, const FColor& Colour)
		{
			auto* Label = NewObject<UTextRenderComponent>(Owner);
			Label->SetText(FText::AsCultureInvariant(Words));
			Label->SetWorldSize(Size);
			Label->SetTextRenderColor(Colour);
			Label->SetHorizontalAlignment(EHTA_Center);
			Label->SetVerticalAlignment(EVRTA_TextCenter);
			Label->SetWorldLocationAndRotation(Place, FRotator(0, Yaw, 0));
			Passive(*Label);
			Label->RegisterComponent();
		}

		void Finish()
		{
			for (const auto& Group : Groups)
			{
				// Upload a whole finish in one operation. These parts never participate in navigation.
				Group.Value.Mesh->AddInstances(Group.Value.Transforms, false, false, false);
				Group.Value.Mesh->RegisterComponent();
			}
			RefreshActor(*Owner, CurrentShading(), RixeSceneDetail::IsEnabled());
		}

		UStaticMesh* Cube = nullptr;
		UStaticMesh* Cylinder = nullptr;
		UStaticMesh* Sphere = nullptr;

	private:
		static void Passive(UPrimitiveComponent& Part)
		{
			Part.SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Part.SetGenerateOverlapEvents(false);
			Part.SetCanEverAffectNavigation(false);
			Part.SetCastShadow(false);
			Part.SetAffectDistanceFieldLighting(false);
			Part.SetAffectDynamicIndirectLighting(false);
			Part.SetVisibleInRayTracing(false);
		}

		AActor* Owner = nullptr;
		UMaterialInterface* Panels = nullptr;
		UMaterialInterface* Plain = nullptr;
		UMaterialInterface* Finishes[int32(EFinish::Count)] = {};
		struct FBatch
		{
			UInstancedStaticMeshComponent* Mesh = nullptr;
			TArray<FTransform> Transforms;
		};
		TMap<TPair<UStaticMesh*, EFinish>, FBatch> Groups;
	};

	// A dark lip under the top edge and a skirting at the foot, cut from the block's own mesh so
	// that rounded corners stay rounded. They stand 2.5 cm proud and stay below the walkable top.
	void AddTrims(FKit& Kit, UStaticMeshComponent& Block)
	{
		UStaticMesh* Mesh = Block.GetStaticMesh();
		const FBoxSphereBounds World = Block.Bounds;
		if (!Mesh || World.Origin.Z < 0. || Mesh->GetName().Contains(TEXT("Ramp")) || World.BoxExtent.Z < 45.)
		{
			return;
		}
		const FTransform Place = Block.GetComponentTransform();
		const FBox Local = Mesh->GetBoundingBox();
		const FVector Centre = Local.GetCenter();
		const FVector Half = Local.GetExtent();
		const FVector Scale = Place.GetScale3D();
		const FVector Size = Half * Scale.GetAbs();
		if (Size.GetMin() < 1.)
		{
			return;
		}
		auto Slice = [&](EFinish Finish, double Height, double Offset, double Proud)
		{
			const FVector Factor(1. + Proud / Size.X, 1. + Proud / Size.Y, Height * 0.5 / Size.Z);
			const FVector Aim = Place.TransformPosition(Centre + FVector(0, 0, Offset / Scale.Z));
			const FVector Pivot = Place.GetRotation().RotateVector(Centre * Scale * Factor);
			Kit.Add(Mesh, Finish, FTransform(Place.GetRotation(), Aim - Pivot, Scale * Factor));
		};
		const bool bCrate = Mesh->GetName().Contains(TEXT("Chamfer"));
		if (bCrate)
		{
			// Crates get a strap instead: their chamfered edges already read well.
			Slice(EFinish::Dark, 9., Size.Z * 0.42, 1.2);
			Slice(EFinish::Dark, 9., -Size.Z * 0.42, 1.2);
			return;
		}
		const bool bCentral = World.Origin.Z > 145. && World.Origin.Z < 155. && FMath::Abs(World.Origin.Y) < 320.;
		Slice(bCentral ? EFinish::Orange : EFinish::Dark, 11., Size.Z - 6.5, 2.5);
		Slice(EFinish::Dark, 15., -Size.Z + 7.5, 2.);
	}

	// Ribs on a straight wall. Along: direction of the wall. Out: towards the players.
	void AddRibs(FKit& Kit, const FVector& Middle, const FVector& Along, const FVector& Out, double Length, double Height, double Step)
	{
		const FRotator Turn = Out.Rotation();
		const int32 Count = FMath::FloorToInt32(Length * 0.5 / Step);
		for (int32 I = -Count; I <= Count; ++I)
		{
			const FVector Foot = Middle + Along * (I * Step);
			Kit.Box(EFinish::Steel, Foot + FVector(0, 0, Height * 0.5), FVector(10, 34, Height - 4), Turn);
			Kit.Box(EFinish::Dark, Foot + FVector(0, 0, Height * 0.5), FVector(12, 8, Height - 30), Turn);
			Kit.Box(EFinish::Dark, Foot + FVector(0, 0, 22), FVector(13, 46, 44), Turn);
		}
	}

	// Two service pipes with brackets, above the reach of the players.
	void AddPipes(FKit& Kit, const FVector& Middle, const FVector& Along, const FVector& Out, double Length)
	{
		Kit.Rod(EFinish::Light, Middle + Out * 11., 7., Length, Along);
		Kit.Rod(EFinish::Orange, Middle + Out * 9. + FVector(0, 0, 19), 4.5, Length, Along);
		for (double S = -Length * 0.5 + 60.; S < Length * 0.5; S += 240.)
		{
			Kit.Box(EFinish::Dark, Middle + Along * S + Out * 10. + FVector(0, 0, 8), FVector(21, 9, 44), Out.Rotation());
		}
	}

	// Keep the service fittings flush with the solid spans. The two door openings
	// and the curved ends are separate meshes and receive no extra cladding.
	void DressArenaSpan(FKit& Kit, const FBoxSphereBounds& Bounds)
	{
		const FVector C = Bounds.Origin;
		const FVector E = Bounds.BoxExtent;
		if (E.Equals(FVector(100, 375, 50), 1.) && FMath::Abs(C.Z - 350.) < 1.)
		{
			for (double Side : {-1., 1.})
			{
				Kit.Box(EFinish::Dark, C + FVector(Side * 99., 0, 0), {5, 746, 37});
				for (double Y : {-300., -150., 0., 150., 300.})
				{
					const FVector Panel = C + FVector(Side * 102., Y, 0);
					Kit.Box(Y == 0. ? EFinish::Orange : EFinish::Steel, Panel, {3, 138, 30});
					if (Y == 0.)
					{
						for (int32 I = -2; I <= 2; ++I)
						{
							Kit.Box(EFinish::Dark, Panel + FVector(Side * 2., I * 24., 0), {2, 11, 29}, FRotator(0, 0, 30));
						}
					}
					else
					{
						Kit.Box(EFinish::Orange, Panel + FVector(Side * 2., -56., 0), {1.5, 7, 27});
						Kit.Box(EFinish::Light, Panel + FVector(Side * 2., 12., 0), {2, 85, 6});
					}
				}
			}
			Kit.Box(EFinish::Dark, C + FVector(0, 0, -50), {44, 746, 3});
			Kit.Box(EFinish::WarmGlow, C + FVector(0, 0, -52), {18, 240, 2});
		}
		if (FMath::Abs(C.Y) < 1. && FMath::Abs(C.Z - 150.) < 1. &&
			FMath::Abs(E.Y - 150.) < 1. && FMath::Abs(E.Z - 150.) < 1. && E.X >= 198.)
		{
			const int32 Bays = FMath::RoundToInt(E.X / 100.);
			const double Pitch = 2. * E.X / Bays;
			for (double Side : {-1., 1.})
			{
				for (int32 I = 0; I < Bays; ++I)
				{
					const FVector P = C + FVector((I + 0.5) * Pitch - E.X, Side * E.Y, 0);
					Kit.Box(EFinish::Dark, P, {Pitch - 10., 3, 231});
					Kit.Box(EFinish::Steel, P + FVector(0, Side * 2., 0), {Pitch - 17., 2, 222});
					Kit.Box(EFinish::Light, P + FVector(0, Side * 3., 90), {Pitch - 28., 2, 20});
					for (double Z : {-88., -76., -64.})
					{
						Kit.Box(EFinish::Dark, P + FVector(0, Side * 3., Z), {Pitch * .48, 2, 5});
					}
				}
			}
		}
	}

	// Beyond the parapets: a glazed control room overlooking the north tank
	// and a braced loading canopy tied to the south roller door.
	void AddArenaGalleries(FKit& Kit)
	{
		for (double Side : {-1., 1.})
		{
			Kit.Box(EFinish::Dark, {0, Side * 1980., 185}, {3180, 320, 420});
			Kit.Box(EFinish::Light, {0, Side * 1748., 410}, {2820, 110, 22});
			Kit.Box(EFinish::Steel, {0, Side * 1810., 452}, {2800, 155, 64});
			Kit.Box(EFinish::Dark, {0, Side * 1740., 486}, {2810, 58, 12});
			for (int32 I = -3; I <= 3; ++I)
			{
				Kit.Box(EFinish::Dark, {I * 450., Side * 1714., 445}, {29, 48, 76});
			}
		}
		Kit.Glazing();
		Kit.Box(EFinish::Glazing, {450, 1742, 609}, {1800, 12, 202}, FRotator(0, 0, -6));
		Kit.Box(EFinish::Dark, {450, 1930, 606}, {1840, 330, 238});
		Kit.Box(EFinish::Light, {450, 1870, 734}, {1930, 502, 32});
		Kit.Box(EFinish::Orange, {450, 1617, 735}, {1932, 9, 14});
		for (int32 I = 0; I < 8; ++I)
		{
			const double X = -337.5 + I * 225.;
			Kit.Box(EFinish::Steel, {X - 112.5, 1720, 605}, {13, 118, 230});
			Kit.Box(EFinish::Dark, {X, 1727, 656}, {218, 28, 8});
			Kit.Box(EFinish::Light, {X, 1702, 512}, {215, 90, 14});
		}
		Kit.Box(EFinish::Steel, {1350, 1720, 605}, {13, 118, 230});
		Kit.Box(EFinish::Dark, {-675, -1860, 720}, {1410, 80, 36});
		Kit.Box(EFinish::Dark, {-675, -1910, 768}, {1510, 530, 36});
		Kit.Box(EFinish::Orange, {-675, -1646, 752}, {1510, 18, 26});
		for (double X : {-1350., -900., -450., 0.})
		{
			Kit.Box(EFinish::Steel, {X, -1860, 621}, {52, 84, 280});
			Kit.Box(EFinish::Light, {X, -1860, 736}, {56, 440, 28});
			Kit.Link(EFinish::Orange, {X, -1820, 535}, {X, -1655, 730}, 13);
			if (X < 0.)
			{
				Kit.Link(EFinish::Steel, {X, -1860, 494}, {X + 225., -1860, 728}, 11);
				Kit.Link(EFinish::Steel, {X + 225., -1860, 728}, {X + 450., -1860, 494}, 11);
			}
		}
	}

	void AddArenaWalls(FKit& Kit)
	{
		for (const double Side : {-1., 1.})
		{
			const FVector Out(-Side, 0, 0);
			AddRibs(Kit, FVector(Side * 1400., 0, 0), FVector::RightVector, Out, 3300., 500., 412.);
			AddPipes(Kit, FVector(Side * 1400., 0, 522.), FVector::RightVector, Out, 2960.);
			AddRibs(Kit, FVector(0, Side * 1700., 0), FVector::ForwardVector, FVector(0, -Side, 0), 2700., 400., 450.);
			// West gallery: paired insulated mains in recessed trays above the team stripe.
			for (int32 Bay = 0; Bay < 4; ++Bay)
			{
				const double Y = Side * (206. + Bay * 412.);
				Kit.Box(EFinish::Dark, {-1396, Y, 383}, {10, 376, 114});
				for (double Z : {360., 406.})
				{
					Kit.Rod(Z < 383. ? EFinish::Orange : EFinish::Steel, {-1384, Y, Z}, 11, 374, FVector::RightVector);
				}
				for (double Offset : {-133., 133.})
				{
					Kit.Box(EFinish::Light, {-1383, Y + Offset, 383}, {24, 17, 100});
				}
			}
		}
	}

	void AddArenaLandmarks(FKit& Kit)
	{
		// South, inside: hangar gate. Outside: brick-red fuel tower.
		{
			const double X = -850., Y = -1700.;
			Kit.Box(EFinish::Dark, FVector(X, Y, 180), FVector(760, 8, 360));
			for (int32 Slat = 0; Slat < 8; ++Slat)
			{
				Kit.Box(EFinish::Steel, FVector(X, Y, 24 + Slat * 41), FVector(690, 14, 33));
			}
			for (const double Side : {-1., 1.})
			{
				Kit.Box(EFinish::Orange, FVector(X + Side * 368, Y, 178), FVector(34, 18, 356));
				Kit.Box(EFinish::Dark, FVector(X + Side * 368, Y, 40), FVector(40, 19, 80));
			}
			Kit.Box(EFinish::Orange, FVector(X, Y, 362), FVector(770, 18, 34));
			Kit.Box(EFinish::Dark, FVector(X, Y, 392), FVector(810, 20, 14));

			const FVector Tower(-850, -2700, 0);
			Kit.Rod(EFinish::Brick, Tower + FVector(0, 0, 800), 260, 1600);
			for (const double Z : {520., 900., 1280., 1600.})
			{
				Kit.Rod(EFinish::Dark, Tower + FVector(0, 0, Z), 272, 34);
			}
			Kit.Rod(EFinish::Light, Tower + FVector(0, 0, 1090), 264, 150);
			Kit.Rod(EFinish::Dark, Tower + FVector(0, 0, 1655), 205, 90);
			Kit.Rod(EFinish::Steel, Tower + FVector(0, 0, 1790), 34, 220);
			Kit.Ball(EFinish::WarmGlow, Tower + FVector(0, 0, 1912), 24);
			for (const double Side : {-26., 26.})
			{
				Kit.Box(EFinish::Light, Tower + FVector(Side, 284, 1000), FVector(7, 7, 1240));
			}
			for (double Z = 420; Z < 1600; Z += 48)
			{
				Kit.Box(EFinish::Light, Tower + FVector(0, 284, Z), FVector(52, 5, 5));
			}
		}
		// North, inside: round pressure door. Outside: spherical tank.
		{
			const FVector Door(0, 1700, 196);
			const FVector Axis = FVector::RightVector;
			Kit.Rod(EFinish::Dark, Door, 190, 10, Axis);
			Kit.Rod(EFinish::Light, Door, 172, 15, Axis);
			Kit.Rod(EFinish::CoolGlow, Door, 134, 17, Axis);
			Kit.Rod(EFinish::Dark, Door, 126, 20, Axis);
			Kit.Rod(EFinish::Steel, Door, 108, 24, Axis);
			for (int32 Spoke = 0; Spoke < 4; ++Spoke)
			{
				Kit.Box(EFinish::Dark, Door, FVector(196, 29, 17), FRotator(Spoke * 45., 0, 0));
			}
			Kit.Rod(EFinish::Orange, Door, 33, 36, Axis);
			for (int32 Bolt = 0; Bolt < 12; ++Bolt)
			{
				const double A = Bolt * UE_DOUBLE_TWO_PI / 12.;
				Kit.Rod(EFinish::Dark, Door + FVector(FMath::Cos(A) * 153., 0, FMath::Sin(A) * 153.), 9, 21, Axis);
			}

			const FVector Tank(0, 2850, 1080);
			Kit.Ball(EFinish::Navy, Tank, 600);
			Kit.Rod(EFinish::Light, Tank, 612, 46);
			Kit.Rod(EFinish::Dark, Tank + FVector(0, 0, 30), 640, 12);
			Kit.Rod(EFinish::Dark, Tank + FVector(0, 0, 612), 120, 40);
			for (int32 Leg = 0; Leg < 8; ++Leg)
			{
				const FVector Dir = FRotator(0, 22.5 + Leg * 45., 0).Vector();
				Kit.Link(EFinish::Steel, Tank + Dir * 598., Tank + Dir * 690. - FVector(0, 0, 1080), 26);
				Kit.Rod(EFinish::Light, Tank + Dir * 634. + FVector(0, 0, 66), 4, 80);
			}
			Kit.Rod(EFinish::Light, Tank + FVector(0, 0, 108), 640, 6);
		}
		// East, outside: travelling crane. Inside: turbine intakes on the upper band.
		{
			for (const double Y : {-1150., 1150.})
			{
				Kit.Box(EFinish::Orange, FVector(2400, Y - 90, 740), FVector(70, 55, 1480), FRotator(0, 0, 4));
				Kit.Box(EFinish::Orange, FVector(2400, Y + 90, 740), FVector(70, 55, 1480), FRotator(0, 0, -4));
				Kit.Box(EFinish::Dark, FVector(2400, Y, 900), FVector(60, 230, 45));
				Kit.Rod(EFinish::Dark, FVector(1400, FMath::Sign(Y) * 750, 602), 88, 12, FVector::ForwardVector);
				Kit.Rod(EFinish::Light, FVector(1400, FMath::Sign(Y) * 750, 602), 80, 17, FVector::ForwardVector);
				Kit.Rod(EFinish::Dark, FVector(1400, FMath::Sign(Y) * 750, 602), 70, 20, FVector::ForwardVector);
				for (int32 Blade = 0; Blade < 4; ++Blade)
				{
					Kit.Box(EFinish::Steel, FVector(1400, FMath::Sign(Y) * 750, 602), FVector(25, 132, 17), FRotator(0, 0, 20 + Blade * 45.));
				}
				Kit.Rod(EFinish::Orange, FVector(1400, FMath::Sign(Y) * 750, 602), 18, 34, FVector::ForwardVector);
			}
			Kit.Box(EFinish::Orange, FVector(2400, 0, 1530), FVector(150, 3300, 110));
			Kit.Box(EFinish::Dark, FVector(2322, 0, 1530), FVector(8, 3240, 40));
			Kit.Box(EFinish::Dark, FVector(2400, 480, 1420), FVector(230, 330, 130));
			Kit.Box(EFinish::Light, FVector(2283, 480, 1420), FVector(8, 210, 64));
			for (const double Side : {-70., 70.})
			{
				Kit.Rod(EFinish::Dark, FVector(2400, 480 + Side, 1190), 5, 400);
			}
			Kit.Box(EFinish::Light, FVector(2400, 480, 965), FVector(90, 220, 70));
		}
		// West, outside: dark control tower with lit fins. Inside: louvres on the upper band.
		{
			const FVector Tower(-2600, 0, 0);
			Kit.Box(EFinish::Dark, Tower + FVector(0, 0, 950), FVector(520, 900, 1900));
			Kit.Box(EFinish::Steel, Tower + FVector(60, 0, 1965), FVector(640, 1020, 130));
			Kit.Box(EFinish::Light, Tower + FVector(0, 250, 2170), FVector(60, 60, 280));
			for (int32 Fin = -3; Fin <= 3; ++Fin)
			{
				Kit.Box(EFinish::Steel, Tower + FVector(272, Fin * 128, 1000), FVector(46, 30, 1760));
				if (Fin % 2 == 0)
				{
					Kit.Box(EFinish::CoolGlow, Tower + FVector(264, Fin * 128 + 40, 1330), FVector(10, 12, 980));
				}
			}
			for (const double Y : {-750., 750.})
			{
				Kit.Box(EFinish::Dark, FVector(-1400, Y, 604), FVector(12, 420, 150));
				for (int32 Slat = 0; Slat < 5; ++Slat)
				{
					Kit.Box(EFinish::Light, FVector(-1400, Y, 550 + Slat * 27), FVector(22, 392, 11), FRotator(0, 0, 0));
				}
			}
		}
		// Centre: suspended light ring, visible from every route.
		{
			constexpr int32 Segments = 28;
			constexpr double Radius = 560.;
			constexpr double Z = 1180.;
			const double Length = 2. * Radius * FMath::Tan(UE_DOUBLE_PI / Segments) + 6.;
			for (int32 I = 0; I < Segments; ++I)
			{
				const FRotator Turn(0, I * 360. / Segments, 0);
				const FVector Dir = Turn.Vector();
				Kit.Box(EFinish::Dark, Dir * Radius + FVector(0, 0, Z), FVector(74, Length, 46), Turn);
				Kit.Box(EFinish::Orange, Dir * (Radius + 38.) + FVector(0, 0, Z + 12), FVector(5, Length, 13), Turn);
				Kit.Box(EFinish::WarmGlow, Dir * Radius + FVector(0, 0, Z - 25), FVector(30, Length - 34., 7), Turn);
			}
			for (int32 I = 0; I < 4; ++I)
			{
				const FVector Dir = FRotator(0, 45. + I * 90., 0).Vector();
				Kit.Link(EFinish::Dark, Dir * Radius + FVector(0, 0, Z + 20), Dir * 8300. + FVector(0, 0, 2360), 7);
				Kit.Link(EFinish::Dark, Dir * Radius + FVector(0, 0, Z), -Dir * Radius + FVector(0, 0, Z), 4);
			}
		}
		// Sector numbers: same glyphs in every language, no team colour.
		const FColor Paint(214, 218, 212);
		Kit.Text(TEXT("01"), FVector(-250, -1698, 300), 90, 150, Paint);
		Kit.Text(TEXT("02"), FVector(560, 1698, 300), -90, 150, Paint);
		Kit.Text(TEXT("03"), FVector(1398, 360, 602), 180, 130, Paint);
		Kit.Text(TEXT("04"), FVector(-1398, -360, 602), 0, 130, Paint);
	}

	// The template's white pads and dummies, finished. Their size and their movement do not change.
	void FinishArenaProps(FKit& Kit, UWorld& World)
	{
		UMaterialInterface* Pad = Kit.PanelFinish({0.040f, 0.050f, 0.062f}, {0.66f, 0.225f, 0.025f});
		UMaterialInterface* Body = Kit.PanelFinish({0.50f, 0.46f, 0.39f}, {0.40f, 0.36f, 0.30f});
		UMaterialInterface* Band = Kit.Surface({0.78f, 0.20f, 0.02f}, 0.5f, 0.f);
		UMaterialInterface* Belt = Kit.Surface({0.030f, 0.036f, 0.044f}, 0.5f, 0.2f);
		for (TActorIterator<AActor> It(&World); It; ++It)
		{
			const FName Kind = It->GetClass()->GetFName();
			const bool bDummy = Kind == TEXT("BP_WobbleTarget_C");
			if (!bDummy && Kind != TEXT("BP_ShooterPickup_C") && Kind != TEXT("BP_JumpPad_C") && Kind != TEXT("BP_ShooterNPCSpawner_C"))
			{
				continue;
			}
			for (UStaticMeshComponent* Part : TInlineComponentArray<UStaticMeshComponent*>(*It))
			{
				const FName Name = Part->GetFName();
				if (bDummy && Name == TEXT("Dummy"))
				{
					Part->SetMaterial(0, Body);
					Kit.Follow(*Part, Kit.Cylinder, Belt, FTransform(FQuat::Identity, FVector(0, 0, 96), FVector(0.78, 0.78, 0.21)));
					Kit.Follow(*Part, Kit.Cylinder, Band, FTransform(FQuat::Identity, FVector(0, 0, 96), FVector(0.79, 0.79, 0.10)));
					Kit.Follow(*Part, Kit.Cylinder, Belt, FTransform(FQuat::Identity, FVector(0, 0, 62), FVector(0.79, 0.79, 0.14)));
					Kit.Follow(*Part, Kit.Cylinder, Band, FTransform(FQuat::Identity, FVector(0, 0, 62), FVector(0.80, 0.80, 0.035)));
				}
				else if (Name == TEXT("BasePlate") || Name == TEXT("Cylinder") || Name == TEXT("Base Mesh"))
				{
					Part->SetMaterial(0, Pad);
					const FBoxSphereBounds Edge = Part->Bounds;
					Kit.Rod(EFinish::Orange, Edge.Origin - FVector(0, 0, Edge.BoxExtent.Z - 2.), Edge.BoxExtent.X + 5., 5.);
				}
			}
		}
	}

	// Keep the centre open to the sky. The gallery and the staggered acoustic
	// baffles sit on the side walls, above both the targets and the distance boards.
	void AddRangeGallery(FKit& Kit)
	{
		Kit.Glazing();
		Kit.Box(EFinish::Dark, {300, -2190, 665}, {3600, 370, 340});
		Kit.Box(EFinish::Glazing, {300, -1988, 663}, {3590, 16, 253}, FRotator(0, 0, 6));
		Kit.Box(EFinish::Light, {300, -2030, 815}, {3700, 780, 40});
		Kit.Box(EFinish::Orange, {300, -1638, 814}, {3700, 12, 21});
		Kit.Box(EFinish::Steel, {300, -1980, 517}, {3640, 206, 44});
		for (int32 I = -3; I <= 3; ++I)
		{
			const double X = 300. + I * 600.;
			Kit.Box(EFinish::Light, {X, -1965, 662}, {41, 126, 276});
			Kit.Link(EFinish::Steel, {X, -1920, 539}, {X, -1680, 800}, 14);
			Kit.Box(EFinish::Steel, {X, 1990, 635}, {44, 80, 278});
			if (I < 3)
			{
				Kit.Box(EFinish::Navy, {X + 300, 1985, 628}, {560, 46, 260});
				Kit.Box(EFinish::Light, {X + 300, 1815, 773}, {600, 440, 26}, FRotator(0, 0, -6));
				Kit.Box(EFinish::Orange, {X + 300, 1595, 750}, {600, 18, 30});
			}
		}

		// Cap the firing truss. Carry the far crest and its wings on a solid
		// central pier, framed by two sloping shoulders over the dark backstop.
		Kit.Box(EFinish::Steel, {-3480, 0, 610}, {860, 4080, 43});
		Kit.Box(EFinish::Orange, {-3050, 0, 607}, {12, 4080, 20});
		for (int32 I = -4; I <= 4; ++I)
		{
			const double Y = I * 450.;
			Kit.Box(EFinish::Dark, {-3590, Y, 581}, {640, 34, 24});
			Kit.Link(EFinish::Steel, {-3860, Y, 585}, {-3330, Y, 505}, 9);
		}
		// Side channels on the suspended sign leave both lines of text clear.
		for (double Side : {-1., 1.})
		{
			Kit.Box(EFinish::Steel, {-1780, Side * 761, 717}, {48, 24, 350});
			Kit.Box(EFinish::Orange, {-1806, Side * 761, 633}, {6, 14, 146});
			Kit.Link(EFinish::Steel, {-1780, Side * 770, 744}, {-1780, Side * 1030, 886}, 10);
		}
		Kit.Box(EFinish::Navy, {3980, 0, 618}, {84, 1340, 524});
		Kit.Box(EFinish::Light, {3920, 0, 892}, {285, 1430, 29});
		for (double Side : {-1., 1.})
		{
			Kit.Box(EFinish::Steel, {3956, Side * 676, 620}, {104, 35, 534});
			Kit.Box(EFinish::Dark, {3978, Side * 1334, 516}, {80, 1270, 324});
			Kit.Box(EFinish::Light, {3930, Side * 1334, 690}, {200, 1285, 32});
			Kit.Link(EFinish::Orange, {3890, Side * 676, 846}, {3890, Side * 1100, 697}, 15);
		}
	}

	void FinishRange(FKit& Kit, bool bUltra)
	{
		Kit.PbrMetal(EFinish::Steel, {0.40f, 0.49f, 0.52f}, bUltra);
		for (int32 I = -3; I < 3; ++I)
		{
			const double X = 600. + I * 600.;
			if (!bUltra)
			{
				Kit.Box(EFinish::Steel, {X, -1972, 661}, {16, 47, 270});
				Kit.Box(EFinish::Dark, {X, -1957, 712}, {566, 18, 11});
				for (int32 Row = 0; Row < 5; ++Row)
				{
					Kit.Box(EFinish::Steel, {X, 1935, 538. + Row * 43.}, {551, 80, 11}, FRotator(0, 0, -18));
				}
			}
			else
			{
				// Cleats and lock pins on the gallery braces and the baffle ends.
				for (double Side : {-1., 1.})
				{
					for (double Z : {555., 730.})
					{
						Kit.Box(EFinish::Steel, {X - 300, Side * 1924, Z}, {64, 66, 54});
						for (double DX : {-20., 20.})
						{
							Kit.Rod(EFinish::Dark, {X - 300 + DX, Side * 1888, Z}, 6, 12, FVector::RightVector);
						}
					}
				}
			}
		}
		for (double Side : {-1., 1.})
		{
			for (int32 I = 0; I < 8; ++I)
			{
				const double Y = Side * (754. + 165. * I);
				if (!bUltra)
				{
					Kit.Box(EFinish::Steel, {3918, Y, 535}, {56, 32, 260}, FRotator(0, Side * 24., 0));
				}
				else
				{
					for (double Z : {428., 640.})
					{
						Kit.Box(EFinish::Light, {3886, Y, Z}, {29, 48, 14});
					}
				}
			}
		}
	}


	void AddRangeDetail(FKit& Kit, UWorld& World)
	{
		// Side walls: relief, plinth and pipes. Inner faces at y = +/-1975.
		for (const double Side : {-1., 1.})
		{
			const FVector Out(0, -Side, 0);
			const FVector Foot(300, Side * 1975., 0);
			AddRibs(Kit, Foot, FVector::ForwardVector, Out, 7200., 500., 600.);
			AddPipes(Kit, Foot + FVector(0, 0, 420), FVector::ForwardVector, Out, 7280.);
			Kit.Box(EFinish::Dark, Foot + FVector(0, 0, 30), FVector(7300, 6, 60));
			Kit.Box(EFinish::Dark, Foot + FVector(0, 0, 497), FVector(7300, 16, 14));
			// Acoustic cassettes on the firing half only. Leave the far backdrop quiet.
			for (int32 Bay = -5; Bay <= 0; ++Bay)
			{
				const FVector Panel(Bay * 600., Side * 1970., 303);
				Kit.Box(EFinish::Dark, Panel, {532, 12, 146});
				for (int32 Slat = -3; Slat <= 3; ++Slat)
				{
					Kit.Box(EFinish::Steel, Panel + FVector(Slat * 73., -Side * 10., 0),
						{60, 10, 124}, FRotator(0, Side * 12., 0));
				}
				Kit.Box(EFinish::Orange, Panel + FVector(0, -Side * 7., -72), {532, 10, 8});
			}
		}
		// Back wall: a calm dark field behind the targets, colour only above them.
		Kit.Box(EFinish::Sign, FVector(3925, 0, 170), FVector(8, 3700, 340));
		Kit.Box(EFinish::Orange, FVector(3925, 0, 347), FVector(12, 3700, 14));
		// The crest stays above the targets of every row, seen from the firing line.
		const FVector Crest(3925, 0, 690);
		Kit.Rod(EFinish::Dark, Crest, 104, 10, FVector::ForwardVector);
		Kit.Rod(EFinish::Light, Crest, 95, 14, FVector::ForwardVector);
		Kit.Rod(EFinish::Dark, Crest, 70, 18, FVector::ForwardVector);
		Kit.Rod(EFinish::Light, Crest, 46, 22, FVector::ForwardVector);
		Kit.Rod(EFinish::Orange, Crest, 22, 26, FVector::ForwardVector);
		for (const double Side : {-1., 1.})
		{
			for (int32 Bar = 0; Bar < 3; ++Bar)
			{
				Kit.Box(EFinish::Light, FVector(3925, Side * (380 + Bar * 40), 690 + 48 - Bar * 48), FVector(12, 420 - Bar * 80, 20));
			}
		}

		// Firing line: a light truss from wall to wall and five floor plates, nothing at body height.
		for (const double X : {-3330., -3130.})
		{
			Kit.Box(EFinish::Dark, FVector(X, 0, 505), FVector(26, 3960, 18));
			Kit.Box(EFinish::Dark, FVector(X, 0, 585), FVector(20, 3960, 14));
		}
		for (int32 I = -10; I <= 10; ++I)
		{
			Kit.Box(EFinish::Steel, FVector(-3230, I * 190., 505), FVector(200, 12, 12));
			for (const double X : {-3330., -3130.})
			{
				Kit.Box(EFinish::Steel, FVector(X, I * 190., 545), FVector(10, 10, 112), FRotator(0, 0, I % 2 ? 42 : -42));
			}
		}
		for (int32 Lane = -2; Lane <= 2; ++Lane)
		{
			const double Y = Lane * 360.;
			Kit.Box(EFinish::Dark, FVector(-3230, Y, 488), FVector(44, 200, 14));
			Kit.Box(EFinish::WarmGlow, FVector(-3230, Y, 480), FVector(30, 184, 4));
			Kit.Box(EFinish::Dark, FVector(-3300, Y, 0.4), FVector(230, 270, 1.6));
			for (const double Side : {-1., 1.})
			{
				Kit.Box(EFinish::Orange, FVector(-3300, Y + Side * 139., 0.6), FVector(230, 6, 2));
			}
		}

		// Title: a beam between the side walls carries the board behind the existing text.
		Kit.Box(EFinish::Dark, FVector(-1780, 0, 892), FVector(36, 3990, 30));
		for (const double Side : {-1., 1.})
		{
			Kit.Box(EFinish::Steel, FVector(-1780, Side * 1985., 700), FVector(44, 44, 414));
		}
		Kit.Box(EFinish::Sign, FVector(-1782, 0, 715), FVector(14, 1500, 324));
		Kit.Box(EFinish::Orange, FVector(-1784, 0, 548), FVector(20, 1500, 8));

		// Distance boards behind the existing texts, repeated on the right-hand side.
		for (TActorIterator<ATextRenderActor> It(&World); It; ++It)
		{
			const FVector Place = It->GetActorLocation();
			if (It->ActorHasTag(DetailTag) || FMath::Abs(Place.Y) < 1000.)
			{
				continue;
			}
			UTextRenderComponent* Source = It->GetTextRender();
			for (const double Side : {-1., 1.})
			{
				// The existing texts stand on their origin: the board is centred half a line higher.
				const FVector Board(Place.X + 8., Side * FMath::Abs(Place.Y), Place.Z + Source->WorldSize * 0.5);
				const double Width = Source->WorldSize * 3.6;
				const double Height = Source->WorldSize * 1.7;
				Kit.Box(EFinish::Sign, Board, FVector(8, Width, Height));
				Kit.Box(EFinish::Orange, Board - FVector(1, 0, Height * 0.5 + 4.), FVector(12, Width, 8));
				Kit.Box(EFinish::Light, Board - FVector(1, 0, -Height * 0.5 - 2.), FVector(12, Width, 4));
				for (const double Post : {-0.36, 0.36})
				{
					Kit.Rod(EFinish::Steel, FVector(Board.X + 9., Board.Y + Post * Width, (Board.Z + Height * 0.5) * 0.5), 5, Board.Z + Height * 0.5);
					Kit.Box(EFinish::Dark, FVector(Board.X + 9., Board.Y + Post * Width, 4), FVector(36, 36, 8));
				}
				if (Side * Place.Y < 0.)
				{
					Kit.Text(Source->Text.ToString(), FVector(Place.X, Board.Y, Board.Z), 180, Source->WorldSize, FColor(236, 238, 232));
				}
			}
		}

		// Painted rings turn with the target when it falls.
		UMaterialInterface* Ring = Kit.Surface({0.72f, 0.73f, 0.70f}, 0.6f, 0.f);
		UMaterialInterface* Mark = Kit.Surface({0.78f, 0.20f, 0.02f}, 0.5f, 0.f);

		// Target stands: floor rail and two low posts beside each target, clear of its fall. The posts stay
		// below the eyes of a standing player: they never cover a distance board.
		for (TActorIterator<AActor> It(&World); It; ++It)
		{
			if (It->GetClass()->GetFName() != TEXT("BP_RixeTarget_C"))
			{
				continue;
			}
			// Keep the live health and hit feedback on the blue base, below the distance signs.
			// Num is a sibling of the moving pivot, so it remains visible when the target falls.
			for (UTextRenderComponent* Label : TInlineComponentArray<UTextRenderComponent*>(*It))
			{
				if (Label->GetFName() == TEXT("Num"))
				{
					Label->SetRelativeLocation(FVector(36., 0., 30.));
				}
			}
			for (UStaticMeshComponent* Part : TInlineComponentArray<UStaticMeshComponent*>(*It))
			{
				if (Part->GetFName() == TEXT("Body"))
				{
					Kit.Follow(*Part, Kit.Cylinder, Ring, FTransform(FQuat::Identity, FVector(0, 0, 31), FVector(1.025, 1.025, 0.05)));
					Kit.Follow(*Part, Kit.Cylinder, Mark, FTransform(FQuat::Identity, FVector(0, 0, 18), FVector(1.03, 1.03, 0.10)));
					Kit.Follow(*Part, Kit.Cylinder, Ring, FTransform(FQuat::Identity, FVector(0, 0, 5), FVector(1.025, 1.025, 0.05)));
				}
			}
			const FVector Foot = It->GetActorLocation();
			Kit.Box(EFinish::Dark, Foot + FVector(0, 0, 2), FVector(190, 210, 4));
			Kit.Box(EFinish::Orange, Foot + FVector(-93, 0, 3), FVector(8, 210, 6));
			for (const double Side : {-1., 1.})
			{
				Kit.Box(EFinish::Steel, Foot + FVector(40, Side * 98., 60), FVector(12, 12, 120));
				Kit.Box(EFinish::Orange, Foot + FVector(40, Side * 98., 110), FVector(14, 14, 20));
				Kit.Link(EFinish::Steel, Foot + FVector(90, Side * 98., 4), Foot + FVector(42, Side * 98., 90), 4);
				Kit.Box(EFinish::Dark, Foot + FVector(40, Side * 98., 12), FVector(34, 30, 24));
			}
		}
	}

	// Estuaire: a tidal lock in front of a turbine hall. Colours of the map, not of the Arena.
	void AddEstuaireLock(FKit& Kit)
	{
		for (const double Side : {-1., 1.})
		{
			// Lock gate: girders, stiffeners and a footbridge with a brass handrail.
			const FTransform Gate(FRotator(0, Side * 13., 0), FVector(Side * 780., 2390., 0));
			auto On = [&](EFinish Finish, const FVector& Place, const FVector& Size)
			{
				Kit.Box(Finish, Gate.TransformPosition(Place), Size, Gate.Rotator());
			};
			for (const double Z : {140., 235., 330.})
			{
				On(EFinish::Brick, FVector(0, -55, Z), FVector(1090, 12, 16));
			}
			for (int32 I = -3; I <= 3; ++I)
			{
				On(EFinish::Brick, FVector(I * 170., -54, 85), FVector(18, 9, 530));
				On(EFinish::Steel, FVector(I * 170., -44, 408), FVector(6, 6, 90));
				On(EFinish::Steel, FVector(I * 170., 44, 408), FVector(6, 6, 90));
			}
			On(EFinish::Dark, FVector(0, 0, 360), FVector(1110, 112, 9));
			for (const double Edge : {-44., 44.})
			{
				On(EFinish::Orange, FVector(0, Edge, 454), FVector(1060, 7, 7));
				On(EFinish::Steel, FVector(0, Edge, 410), FVector(1060, 4, 4));
			}
			// Salt-white leading edges and staggered draft marks face the quay.
			const double Lip = -Side * 527.;
			On(EFinish::Light, {Lip, -63, 233}, {30, 8, 232});
			for (int32 Mark = 0; Mark < 4; ++Mark)
			{
				On(EFinish::Orange, {Lip, -69, 150. + Mark * 54.}, {31, 5, 25});
			}
			On(EFinish::Light, {0, -64, 331}, {974, 6, 9});
			// Rack arm that opens the gate.
			Kit.Link(EFinish::Steel, Gate.TransformPosition(FVector(Side * 120., 0, 372)), FVector(Side * 1400., 2480., 430), 11);

			// Machine tower: tide gauge, ladder, window and lamp.
			const FVector Tower(Side * 1400., 2385., 0);
			Kit.Box(EFinish::Light, Tower + FVector(-Side * 70., -3, 320), FVector(34, 6, 420));
			for (int32 Mark = 0; Mark < 21; ++Mark)
			{
				const bool bMetre = Mark % 5 == 0;
				Kit.Box(EFinish::Dark, Tower + FVector(-Side * (bMetre ? 70. : 77.), -7, 120. + Mark * 20.), FVector(bMetre ? 34 : 18, 2, bMetre ? 7 : 4));
			}
			Kit.Box(EFinish::Dark, Tower + FVector(Side * 45., -3, 505), FVector(110, 8, 90));
			Kit.Box(EFinish::WarmGlow, Tower + FVector(Side * 45., -8, 505), FVector(92, 4, 62));
			Kit.Box(EFinish::Dark, Tower + FVector(Side * 45., -11, 505), FVector(5, 4, 62));
			Kit.Box(EFinish::Orange, Tower + FVector(0, 0, 590), FVector(252, 8, 12));
			for (const double Edge : {-18., 18.})
			{
				Kit.Box(EFinish::Steel, Tower + FVector(Side * 45. + Edge, -12, 280), FVector(5, 5, 340));
			}
			for (double Z = 130.; Z < 450.; Z += 32.)
			{
				Kit.Box(EFinish::Steel, Tower + FVector(Side * 45., -12, Z), FVector(36, 4, 4));
			}
			Kit.Rod(EFinish::Steel, FVector(Side * 1400., 2560., 780), 6, 300);
			Kit.Box(EFinish::Steel, FVector(Side * 1400., 2560., 850), FVector(150, 5, 5));
			Kit.Ball(EFinish::WarmGlow, FVector(Side * 1400., 2560., 940), 14);
		}
		// Mooring posts on the parapet and the painted edge of the quay.
		for (int32 I = -3; I <= 3; ++I)
		{
			Kit.Rod(EFinish::Dark, FVector(I * 900., 2222., 135), 13, 22);
			Kit.Rod(EFinish::Dark, FVector(I * 900., 2222., 149), 18, 7);
		}
		Kit.Box(EFinish::Orange, FVector(0, 2120, 0.4), FVector(6380, 12, 0.8));
		// Recessed markers sit entirely on the parapet face.
		for (int32 I = -4; I <= 4; ++I)
		{
			Kit.Box(EFinish::Dark, {I * 640., 2196, 91}, {55, 7, 16});
			Kit.Box(EFinish::WarmGlow, {I * 640., 2193, 90}, {43, 4, 8});
		}
		// Slab joints of the wet quay.
		for (int32 I = -7; I <= 7; ++I)
		{
			Kit.Box(EFinish::Dark, FVector(I * 400., 1530., 0.2), FVector(5, 1160, 0.5));
		}
		Kit.Box(EFinish::Dark, FVector(0, 1550, 0.2), FVector(6380, 5, 0.5));
		Kit.Box(EFinish::Dark, FVector(0, 975, 0.4), FVector(3300, 26, 0.9));
	}

	// Behind the lock: harbour entrance, lighthouse, far shore. Everything stands beyond the closed quay.
	void AddEstuaireHorizon(FKit& Kit)
	{
		for (const double Side : {-1., 1.})
		{
			Kit.Box(EFinish::Navy, FVector(Side * 7400., 15000., -80), FVector(12000, 900, 300));
			Kit.Box(EFinish::Light, FVector(Side * 7400., 14600., 90), FVector(12000, 120, 60));
			for (int32 I = 0; I < 14; ++I)
			{
				const double Bend = (I * 37) % 11 - 5.;
				Kit.Box(EFinish::Navy, FVector(Side * (1700. + I * 830.), 14450. + Bend * 18., -150), FVector(420, 380, 240), FRotator(Bend * 4., Bend * 9., Bend * 5.));
			}
			// Channel buoys.
			for (int32 I = 0; I < 3; ++I)
			{
				const FVector Buoy(Side * (900. + I * 260.), 6800. + I * 2600., -200);
				Kit.Rod(EFinish::Orange, Buoy + FVector(0, 0, 20), 75, 70);
				Kit.Rod(EFinish::Dark, Buoy + FVector(0, 0, 150), 22, 210);
				Kit.Ball(EFinish::Orange, Buoy + FVector(0, 0, 270), 34);
			}
		}
		const FVector Light(-1500, 15000, 70);
		Kit.Rod(EFinish::Light, Light + FVector(0, 0, 850), 210, 1700);
		Kit.Rod(EFinish::Brick, Light + FVector(0, 0, 620), 214, 300);
		Kit.Rod(EFinish::Brick, Light + FVector(0, 0, 1280), 214, 300);
		Kit.Rod(EFinish::Dark, Light + FVector(0, 0, 1730), 300, 50);
		Kit.Rod(EFinish::WarmGlow, Light + FVector(0, 0, 1870), 120, 230);
		Kit.Rod(EFinish::Dark, Light + FVector(0, 0, 2020), 170, 70);
		Kit.Rod(EFinish::Brick, FVector(1500, 15000, 420), 110, 700);
		Kit.Ball(EFinish::WarmGlow, FVector(1500, 15000, 820), 70);

		// Low far shore.
		for (int32 I = 0; I < 15; ++I)
		{
			const double X = -56000. + I * 8000.;
			const double Height = 1500. + ((I * 53) % 17) * 110.;
			Kit.Add(Kit.Sphere, EFinish::Navy, FTransform(FQuat::Identity, FVector(X, 82000. + ((I * 29) % 7) * 900., -500),
				FVector(130, 60, Height / 50.)));
		}
		// A second, broken ridge beyond the east and west camp walls.
		for (double Side : {-1., 1.})
		{
			for (int32 I = 0; I < 12; ++I)
			{
				const double Height = 4100. + (I * 1373) % 3100;
				Kit.Add(Kit.Sphere, EFinish::Navy, FTransform(FRotator(0, 0, (I % 3 - 1) * 12.),
					FVector(Side * (33500. + I * 410.), -21000. + I * 4800., -1400.), FVector(100, 145, Height / 50.)));
			}
		}
		// Crests on the water.
		for (int32 I = 0; I < 46; ++I)
		{
			const double X = -9000. + ((I * 7919) % 18000);
			const double Y = 5600. + ((I * 4481) % 8200);
			Kit.Box(EFinish::Light, FVector(X, Y, -199), FVector(260 + (I * 97) % 520, 26, 3), FRotator(0, (I * 31) % 13 - 6., 0));
		}
		// Quay cranes above the end walls: one landmark behind each camp.
		for (const double Side : {-1., 1.})
		{
			const FVector Foot(Side * 5200., -1500., 0);
			for (const double X : {-260., 260.})
			{
				for (const double Y : {-420., 420.})
				{
					Kit.Box(EFinish::Navy, Foot + FVector(X, Y, 950), FVector(80, 80, 1900));
				}
				Kit.Link(EFinish::Navy, Foot + FVector(X, -420, 700), Foot + FVector(X, 420, 1700), 24);
			}
			Kit.Box(EFinish::Navy, Foot + FVector(0, 0, 1900), FVector(640, 980, 110));
			Kit.Box(EFinish::Brick, Foot + FVector(0, 120, 2090), FVector(420, 460, 280));
			Kit.Box(EFinish::Navy, Foot + FVector(0, 900, 2030), FVector(130, 3300, 100));
			Kit.Box(EFinish::Navy, Foot + FVector(0, 0, 2550), FVector(80, 80, 800));
			Kit.Link(EFinish::Navy, Foot + FVector(0, 0, 2930), Foot + FVector(0, 2350, 2090), 12);
			Kit.Link(EFinish::Navy, Foot + FVector(0, 0, 2930), Foot + FVector(0, -720, 2090), 12);
			Kit.Link(EFinish::Dark, Foot + FVector(0, 1900, 1990), Foot + FVector(0, 1900, 1380), 6);
			Kit.Box(EFinish::Orange, Foot + FVector(0, 1900, 1340), FVector(110, 110, 90));
		}
	}

	void AddEstuaireHall(FKit& Kit)
	{
		const FVector Along = FVector::ForwardVector;
		// Sea wall: service pipes on both faces, above the players, and shallow pilasters on the quay side.
		AddPipes(Kit, FVector(0, 860, 560), Along, FVector(0, -1, 0), 3200.);
		AddPipes(Kit, FVector(0, 940, 560), Along, FVector(0, 1, 0), 3200.);
		for (int32 I = -4; I <= 4; ++I)
		{
			Kit.Box(EFinish::Light, FVector(I * 400., 944, 325), FVector(46, 12, 650));
			Kit.Box(EFinish::Dark, FVector(I * 400., 945, 20), FVector(56, 14, 40));
		}
		Kit.Box(EFinish::Orange, FVector(0, 942, 116), FVector(3300, 5, 7));

		// Formwork joints and hooded downlights between the quay pilasters.
		for (int32 Bay = -3; Bay < 3; ++Bay)
		{
			const double X = Bay * 400. + 200.;
			for (double Z : {229., 437.})
			{
				Kit.Box(EFinish::Navy, {X, 940.5, Z}, {354, 2, 1.6});
			}
			Kit.Box(EFinish::Dark, {X, 948, 415}, {68, 16, 16});
			Kit.Box(EFinish::WarmGlow, {X, 950, 407}, {55, 11, 5});
		}
		for (double Z : {223., 441.})
		{
			Kit.Box(EFinish::Navy, {0, 859, Z}, {3300, 3, 1.8});
		}
		for (double X : {-1200., -400., 0., 400., 1200.})
		{
			Kit.Box(EFinish::Navy, {X, 859, 383}, {2, 3, 526});
		}

		// Sealed inspection hatches in the sea wall. The brass rail is continuous below them.
		for (double Side : {-1., 1.})
		{
			const double X = Side * 625.;
			Kit.Box(EFinish::Dark, {X, 857, 321}, {436, 8, 382});
			for (double Leaf : {-1., 1.})
			{
				const double Centre = X + Leaf * 102.;
				Kit.Box(EFinish::Brick, {Centre, 851, 320}, {198, 6, 352});
				Kit.Box(EFinish::Orange, {Centre, 847, 205}, {198, 4, 12});
				Kit.Box(EFinish::Dark, {Centre, 847, 391}, {145, 5, 65});
				Kit.Box(EFinish::Steel, {Centre, 844, 391}, {126, 4, 44});
				Kit.Box(EFinish::Steel, {X + Leaf * 21., 846, 284}, {10, 7, 68});
			}
			Kit.Box(EFinish::WarmGlow, {X, 851, 503}, {142, 5, 8});
			// A contrasting enamel panel breaks the long quay elevation between pilasters.
			Kit.Box(EFinish::Brick, {Side * 1400., 942, 334}, {344, 6, 390});
			Kit.Box(EFinish::Orange, {Side * 1400., 946, 167}, {344, 4, 16});
			// Keep the berth number on the enamel itself at every quality.
			Kit.Text(Side < 0 ? TEXT("01") : TEXT("02"), {Side * 1400., 949, 355}, 90, 156, FColor(248, 237, 199));
			for (double Edge : {-1., 1.})
			{
				const double Post = Side * 1400. + Edge * 146.;
				Kit.Box(EFinish::Steel, {Post, 946, 350}, {38, 6, 330});
				for (int32 Tick = -4; Tick <= 4; ++Tick)
				{
					const bool bMajor = Tick % 2 == 0;
					Kit.Box(bMajor ? EFinish::Light : EFinish::Orange,
						{Post - Edge * (bMajor ? 0. : 7.), 950, 350. + Tick * 36.}, {bMajor ? 30. : 16., 3, 10});
				}
			}
		}

		// Turned rims on the turbine pedestal and the two edges of the casing.
		for (double Z : {12., 106.})
		{
			Kit.Rod(EFinish::Steel, {0, 0, Z}, 397, 9);
		}
		for (double Z : {129., 593.})
		{
			Kit.Rod(EFinish::Dark, {0, 0, Z}, 355, 10);
			Kit.Rod(EFinish::Light, {0, 0, Z + 6.}, 356, 3);
		}

		// Turbine: bolted flanges, access hatches, pressure gauges and a painted safety ring.
		for (int32 I = 0; I < 32; ++I)
		{
			const double Angle = I * UE_DOUBLE_PI / 16.;
			const FVector Out(FMath::Cos(Angle), FMath::Sin(Angle), 0);
			Kit.Rod(EFinish::Steel, Out * 372. + FVector(0, 0, 124), 7, 9);
			Kit.Rod(EFinish::Dark, Out * 352. + FVector(0, 0, 648), 8, 8);
			Kit.Rod(EFinish::Dark, Out * 372. + FVector(0, 0, 622), 6, 6, Out);
			if (I % 2 == 0)
			{
				Kit.Box(EFinish::Orange, Out * 470. + FVector(0, 0, 0.4), FVector(10, 62, 0.8), Out.Rotation());
			}
		}
		for (int32 I = 0; I < 4; ++I)
		{
			// Between two ribs of the casing.
			const double Angle = (I * 4 + 1.5) * UE_DOUBLE_PI / 8.;
			const FVector Out(FMath::Cos(Angle), FMath::Sin(Angle), 0);
			const FRotator Turn = Out.Rotation();
			const FVector Right = FVector::CrossProduct(FVector::UpVector, Out);
			Kit.Box(EFinish::Steel, Out * 345. + FVector(0, 0, 300), FVector(10, 74, 130), Turn);
			Kit.Box(EFinish::Dark, Out * 349. + FVector(0, 0, 300), FVector(8, 56, 110), Turn);
			Kit.Rod(EFinish::Orange, Out * 355. + FVector(0, 0, 300), 13, 6, Out);
			for (const double Edge : {-18., 18.})
			{
				Kit.Rod(EFinish::Light, Out * 347. + Right * Edge + FVector(0, 0, 425), 14, 10, Out);
				Kit.Rod(EFinish::Dark, Out * 351. + Right * Edge + FVector(0, 0, 425), 2.5, 6, Out);
			}
		}

		for (const double Side : {-1., 1.})
		{
			// Bridge crane between the piers and the camp, under the roof trusses.
			const double X = Side * 1500.;
			for (const double Rail : {-28., 28.})
			{
				Kit.Box(EFinish::Orange, FVector(X + Rail, -300, 960), FVector(18, 2360, 66));
			}
			Kit.Box(EFinish::Dark, FVector(X, -620, 1002), FVector(110, 150, 24));
			Kit.Box(EFinish::Steel, FVector(X, -620, 930), FVector(84, 110, 60));
			Kit.Rod(EFinish::Dark, FVector(X, -620, 855), 2.5, 100);
			Kit.Box(EFinish::Orange, FVector(X, -620, 795), FVector(30, 34, 36));
			Kit.Rod(EFinish::Dark, FVector(X, -620, 768), 8, 22);

			// Pier: strap, conduit and lamp on the camp side.
			for (const double Z : {420., 760.})
			{
				Kit.Box(EFinish::Dark, FVector(Side * 1150., -240, Z), FVector(288, 358, 14));
			}
			Kit.Box(EFinish::Brick, {Side * 1292., -240, 290}, {6, 268, 200});
			Kit.Box(EFinish::Dark, {Side * 1296., -240, 294}, {5, 216, 131});
			for (int32 Row = 0; Row < 4; ++Row)
			{
				Kit.Box(EFinish::Steel, {Side * 1300., -240, 249. + Row * 30.}, {10, 198, 19}, FRotator(24, 0, 0));
			}
			Kit.Box(EFinish::Dark, FVector(Side * 1293., -240, 480), FVector(8, 90, 26));
			Kit.Box(EFinish::WarmGlow, FVector(Side * 1298., -240, 480), FVector(5, 78, 14));

			// Wrap the grille frame and kick plate around the exposed corner.
			for (double Edge : {-1., 1.})
			{
				Kit.Box(EFinish::Steel, {Side * 1296., -240. + Edge * 143., 290}, {11, 9, 222});
				Kit.Box(EFinish::Steel, {Side * 1296., -240, 290. + Edge * 109.}, {11, 295, 8});
			}
			Kit.Box(EFinish::Steel, {Side * 1293., -240, 58}, {8, 350, 116});
			Kit.Box(EFinish::Orange, {Side * 1297., -240, 105}, {6, 350, 8});
			Kit.Box(EFinish::Dark, {Side * 1295., -240, 8}, {12, 350, 16});

			// Pump: bolts and valve wheel on its cap.
			for (const double PX : {-1., 1.})
			{
				for (const double PY : {-1., 1.})
				{
					Kit.Rod(EFinish::Orange, FVector(Side * 780. + PX * 104., 410 + PY * 99., 132), 6, 6);
				}
			}

			// Closed pressure doors sit on the solid baffles. Keep the two open ends clear.
			const double Centre = Side * 1410.;
			Kit.Box(EFinish::Dark, {Centre, 473, 207}, {328, 6, 414});
			for (double Leaf : {-1., 1.})
			{
				const double DoorX = Centre + Leaf * 78.;
				Kit.Box(EFinish::Brick, {DoorX, 469, 199}, {151, 5, 394});
				Kit.Box(EFinish::Dark, {DoorX, 465, 310}, {108, 4, 56});
				Kit.Box(EFinish::Steel, {DoorX, 462, 310}, {94, 4, 40});
				Kit.Box(EFinish::Orange, {DoorX, 465, 89}, {151, 4, 10});
				Kit.Box(EFinish::Steel, {Centre + Leaf * 16., 464, 158}, {9, 6, 55});
			}
			Kit.Box(EFinish::Steel, {Centre, 467, 428}, {354, 16, 24});
			Kit.Box(EFinish::WarmGlow, {Centre, 458, 424}, {122, 4, 8});
			// Entrance baffle: painted edge, so that the way round it reads from far.
			Kit.Box(EFinish::Orange, FVector(Side * 1410., 474, 600), FVector(480, 4, 10));
			Kit.Box(EFinish::Orange, FVector(Side * 1410., 566, 600), FVector(480, 4, 10));
		}
		// Lower flanges and web stiffeners on the seven existing cross beams.
		for (int32 Beam = -3; Beam <= 3; ++Beam)
		{
			const double X = Beam * 600.;
			Kit.Box(EFinish::Steel, {X, -300, 1017}, {62, 2400, 8});
			for (double Y : {-1260., -550., 150., 820.})
			{
				Kit.Box(EFinish::Steel, {X, Y, 1057}, {56, 9, 74});
			}
		}
		// Purlins and lamp rows of the roof.
		for (const double Y : {-1250., -900., -550., -200., 150., 500.})
		{
			Kit.Box(EFinish::Dark, FVector(0, Y, 1090), FVector(3880, 14, 20));
		}
		for (const double X : {-1200., -600., 600., 1200.})
		{
			for (const double Y : {-760., 250.})
			{
				Kit.Box(EFinish::Dark, FVector(X, Y, 1008), FVector(34, 190, 14));
				Kit.Box(EFinish::WarmGlow, FVector(X, Y, 1000), FVector(22, 172, 5));
			}
		}
	}

	void AddEstuaireGallery(FKit& Kit)
	{
		// Enamel fascia at the bend, above the deck. Carry the ochre rail around the corner.
		Kit.Box(EFinish::Brick, {0, -1757, 502}, {396, 6, 382});
		Kit.Box(EFinish::Dark, {0, -1752, 575}, {348, 5, 126});
		Kit.Box(EFinish::Orange, {0, -1751, 396}, {396, 5, 12});
		for (double Side : {-1., 1.})
		{
			// Ramp-facing grille and segmented brass lintel, clear of the headroom below.
			Kit.Box(EFinish::Dark, {Side * 202., -1980, 511}, {6, 344, 242});
			Kit.Box(EFinish::Brick, {Side * 205., -1980, 511}, {5, 318, 218});
			for (int32 Slat = 0; Slat < 5; ++Slat)
			{
				Kit.Box(EFinish::Steel, {Side * 207., -1980, 451. + Slat * 30.}, {4, 272, 13});
			}
			for (double Edge : {-1., 1.})
			{
				Kit.Box(EFinish::Dark, {Side * 757., -1850. + Edge * 288., 662}, {6, 46, 70});
				Kit.Box(EFinish::WarmGlow, {Side * 761., -1850. + Edge * 288., 662}, {4, 20, 48});
			}
			Kit.Box(EFinish::Steel, {Side * 188., -1750, 501}, {12, 8, 382});
			Kit.Box(EFinish::Orange, {Side * 197., -1977, 396}, {10, 438, 12});
			Kit.Box(EFinish::Brick, {Side * 1225., -1503, 573}, {1190, 5, 144});
			Kit.Box(EFinish::Orange, {Side * 1225., -1507, 494}, {1190, 4, 9});
		}
		// Panel returns along the solid bridge cheeks, below the existing rail.
		for (double Side : {-1., 1.})
		{
			Kit.Box(EFinish::Steel, {Side * 602., -1240, 295}, {5, 520, 10});
			Kit.Box(EFinish::Navy, {Side * 601., -1240, 148}, {3, 520, 2});
			Kit.Box(EFinish::Navy, {Side * 601., -1240, 150}, {3, 2, 300});
		}
		// Riveted front of the bridge, seen from the hall.
		for (int32 I = -3; I <= 3; ++I)
		{
			Kit.Box(EFinish::Steel, FVector(I * 190., -978, 150), FVector(14, 7, 290));
		}
		Kit.Box(EFinish::Orange, FVector(0, -977, 288), FVector(1200, 6, 12));
		// Back wall and canopy: frames, conduit and lamps.
		AddPipes(Kit, FVector(0, -2200, 640), FVector::ForwardVector, FVector::RightVector, 3700.);
		for (int32 I = -4; I <= 4; ++I)
		{
			Kit.Box(EFinish::Steel, FVector(I * 420., -1850, 694), FVector(20, 690, 12));
		}
		Kit.Box(EFinish::Orange, FVector(0, -1498, 725), FVector(3800, 6, 14));
		for (const double Side : {-1., 1.})
		{
			for (const double X : {430., 1080., 1650.})
			{
				Kit.Box(EFinish::Dark, FVector(Side * X, -1850, 692), FVector(150, 30, 12));
				Kit.Box(EFinish::WarmGlow, FVector(Side * X, -1850, 685), FVector(134, 18, 4));
			}
			Kit.Lamp(FVector(Side * 430., -1850, 640), 9.f, 900.f, FLinearColor(1.f, 0.72f, 0.44f));
			// Screens beside the ramps, both faces.
			for (int32 I = -2; I <= 2; ++I)
			{
				for (const double Face : {-1., 1.})
				{
					Kit.Box(EFinish::Steel, FVector(Side * 1225. + I * 240., -1450 + Face * 51., 520), FVector(12, 6, 350));
				}
			}
			Kit.Box(EFinish::Orange, FVector(Side * 1225., -1398, 690), FVector(1250, 5, 14));
		}
	}

	void AddEstuaireQuayAndCamps(FKit& Kit)
	{
		for (const double Side : {-1., 1.})
		{
			// Winch housing: louvres, doors, handwheel and hazard band, flat on its faces.
			const FVector Winch(Side * 1020., 1600., 0);
			for (const double Face : {-1., 1.})
			{
				const double Y = Face * 151.;
				Kit.Box(EFinish::Orange, Winch + FVector(0, Y, 296), FVector(400, 5, 20));
				Kit.Box(EFinish::Dark, Winch + FVector(0, Y, 12), FVector(404, 6, 24));
				for (int32 I = 0; I < 6; ++I)
				{
					Kit.Box(EFinish::Steel, Winch + FVector(-95, Y, 130 + I * 22.), FVector(150, 7, 9));
				}
				Kit.Box(EFinish::Brick, Winch + FVector(90, Y, 150), FVector(130, 5, 220));
				Kit.Box(EFinish::Dark, Winch + FVector(136, Y + Face * 2., 150), FVector(8, 6, 40));
				Kit.Rod(EFinish::Orange, Winch + FVector(70, Y + Face * 2., 200), 20, 5, FVector::RightVector);
				Kit.Rod(EFinish::Dark, Winch + FVector(70, Y + Face * 3., 200), 13, 6, FVector::RightVector);
				Kit.Box(EFinish::Brick, Winch + FVector(Face * 201., 0, 161), FVector(4, 271, 243));
				Kit.Box(EFinish::Orange, Winch + FVector(Face * 204., 0, 279), FVector(5, 271, 12));
				for (double Edge : {-1., 1.})
				{
					Kit.Box(EFinish::Light, Winch + FVector(Face * 204., Edge * 119., 161), FVector(6, 9, 199));
				}
				Kit.Box(EFinish::Dark, Winch + FVector(Face * 203., 0, 160), FVector(5, 200, 200));
				// Sloping blades with a projecting lip catch the sky even in shadow.
				for (int32 I = 0; I < 8; ++I)
				{
					const double Z = 77. + I * 24.;
					Kit.Box(EFinish::Steel, Winch + FVector(Face * 208., 0, Z), {10, 190, 18}, FRotator(30, 0, 0));
					Kit.Box(EFinish::Navy, Winch + FVector(Face * 214., 0, Z - 5.), {3, 190, 3});
				}
				Kit.Box(EFinish::Light, Winch + FVector(Face * 203., 0, 20), {8, 300, 40});
				for (double Edge : {-1., 1.})
				{
					Kit.Box(EFinish::Steel, Winch + FVector(Face * 209., Edge * 101., 160), {9, 6, 208});
					for (int32 Slot = 0; Slot < 3; ++Slot)
					{
						Kit.Box(EFinish::Dark, Winch + FVector(Face * 208., Edge * 95., 12. + Slot * 8.), {3, 54, 4});
					}
				}
			}

			// Camp shield: concrete frame and a clear team band above the heads.
			for (const double Face : {-1., 1.})
			{
				const double X = Side * 2400. + Face * 41.;
				for (int32 I = -3; I <= 3; ++I)
				{
					Kit.Box(EFinish::Steel, FVector(X, I * 440., 360), FVector(8, 30, 716));
				}
				Kit.Box(EFinish::Light, FVector(X, 0, 700), FVector(9, 2720, 36));
				Kit.Box(EFinish::Dark, FVector(X, 0, 16), FVector(9, 2720, 32));
			}
			// End wall behind the camp.
			AddRibs(Kit, FVector(Side * 3200., 0, 0), FVector::RightVector, FVector(-Side, 0, 0), 4200., 740., 520.);
			AddPipes(Kit, FVector(Side * 3200., 0, 560.), FVector::RightVector, FVector(-Side, 0, 0), 4300.);
		}
	}

	void AddEstuaireDetail(FKit& Kit)
	{
		Kit.Repaint(EFinish::Dark, {0.032f, 0.042f, 0.046f}, {0.055f, 0.070f, 0.075f});
		Kit.Repaint(EFinish::Steel, {0.125f, 0.155f, 0.170f}, {0.070f, 0.085f, 0.095f});
		Kit.Repaint(EFinish::Light, {0.46f, 0.435f, 0.355f}, {0.26f, 0.24f, 0.19f});
		Kit.Repaint(EFinish::Orange, {0.60f, 0.285f, 0.045f}, {0.34f, 0.15f, 0.022f});
		Kit.Repaint(EFinish::Brick, {0.020f, 0.235f, 0.205f}, {0.015f, 0.14f, 0.125f});
		Kit.Repaint(EFinish::Navy, {0.150f, 0.195f, 0.215f}, {0.12f, 0.16f, 0.18f});
		AddEstuaireLock(Kit);
		AddEstuaireHorizon(Kit);
		AddEstuaireHall(Kit);
		AddEstuaireGallery(Kit);
		AddEstuaireQuayAndCamps(Kit);
	}
	// Flush inlays follow the two 14 m spans of the upper deck. The broken
	// centre line leaves the pickup and the intersection clear.
	void ArenaTrack(FKit& Kit, bool bUltra)
	{
		for (double Side : {-1., 1.})
		{
			for (double Edge : {-1., 1.})
			{
				const double Y = Edge * 128.;
				if (!bUltra)
				{
					Kit.Box(EFinish::Steel, {Side * 760., Y, 400.25}, {1240, 27, 0.5});
					Kit.Box(EFinish::Orange, {Side * 760., Y - Edge * 17., 400.35}, {1240, 4, 0.7});
					for (int32 I = 0; I < 6; ++I)
					{
						const double X = Side * (235. + I * 205.);
						Kit.Box(EFinish::Dark, {X, Y, 400.6}, {80, 16, 0.4});
						Kit.Box(EFinish::Dark, {X, Edge * 151., 351}, {170, 3, 60});
						Kit.Box(EFinish::Steel, {X, Edge * 153., 351}, {156, 2, 48});
						Kit.Box(EFinish::Orange, {X - Side * 68., Edge * 155., 351}, {8, 2, 44});
					}
				}
				else
				{
					for (int32 I = 0; I < 6; ++I)
					{
						const double X = Side * (235. + I * 205.);
						for (int32 Slat = -3; Slat <= 3; ++Slat)
						{
							Kit.Box(EFinish::Light, {X + Slat * 10., Y, 400.9}, {3, 15, 0.35});
						}
						for (double Z : {341., 351., 361.})
						{
							Kit.Box(EFinish::Dark, {X + Side * 28., Edge * 154.5, Z}, {67, 1.5, 4});
						}
					}
				}
			}
			// Deep louvres flank the numbered sector on each end wall.
			for (double Y : {-1040., 1040.})
			{
				if (!bUltra)
				{
					Kit.Box(EFinish::Dark, {Side * 1397., Y, 600}, {8, 470, 158});
					for (int32 I = -4; I <= 4; ++I)
					{
						Kit.Box(EFinish::Steel, {Side * 1390., Y, 600. + I * 15.}, {14, 448, 7}, FRotator(20, 0, 0));
					}
				}
				else
				{
					for (int32 I = -2; I <= 2; ++I)
					{
						Kit.Box(EFinish::Orange, {Side * 1381., Y + I * 105., 600}, {6, 8, 156});
					}
				}
			}
		}
	}

	// Double-sided railway clocks on the outer webs of the overhead travelling crane.
	void DepotClock(FKit& Kit, bool bUltra)
	{
		for (double Side : {-1., 1.})
		{
			const FVector Face(Side, 0, 0);
			const FVector Centre(Side * 170., -Side * 665., 675.);
			if (!bUltra)
			{
				Kit.Rod(EFinish::Dark, Centre, 96, 46, Face);
				Kit.Rod(EFinish::Orange, Centre + Face * 24., 89, 6, Face);
				Kit.Rod(EFinish::Light, Centre + Face * 28., 81, 5, Face);
				for (int32 I = 0; I < 12; ++I)
				{
					const double A = I * UE_DOUBLE_PI / 6.;
					Kit.Box(EFinish::Dark, Centre + Face * 32. + FVector(0, 67.*FMath::Sin(A), 67.*FMath::Cos(A)),
						{3, 5, 15}, FRotator(0, 0, I * 30.));
				}
				const FVector Hub = Centre + Face * 36.;
				Kit.Link(EFinish::Dark, Hub, Hub + FVector(0, -Side * 33., 26), 5);
				Kit.Link(EFinish::Dark, Hub, Hub + FVector(0, Side * 53., 32), 3);
				Kit.Rod(EFinish::Orange, Hub, 9, 12, Face);
			}
			else
			{
				for (int32 I = 0; I < 24; ++I)
				{
					const double A = I * UE_DOUBLE_PI / 12.;
					Kit.Rod(EFinish::Light, Centre + Face * 24. + FVector(0, 92.*FMath::Sin(A), 92.*FMath::Cos(A)), 2, 4, Face);
				}
			}
		}
	}

	// The pump inspection panels sit on the south-facing approach to each
	// concrete pier. Drain channels and paint are less than 1 cm above the slabs.
	void EstuaireServices(FKit& Kit, bool bUltra)
	{
		for (double Side : {-1., 1.})
		{
			// Recessed gallery louvers and the lock's circular bearing covers.
			const FTransform Gate(FRotator(0, Side * 13., 0), FVector(Side * 780., 2390., 0));
			const FVector Axis = Gate.TransformVector(FVector::RightVector);
			if (!bUltra)
			{
				Kit.Rod(EFinish::Dark, Gate.TransformPosition({0, -85, 235}), 65, 16, Axis);
				Kit.Rod(EFinish::Orange, Gate.TransformPosition({0, -96, 235}), 52, 9, Axis);
				Kit.Rod(EFinish::Steel, Gate.TransformPosition({0, -104, 235}), 40, 10, Axis);
				for (int32 I = 0; I < 5; ++I)
				{
					Kit.Box(EFinish::Steel, {Side * 83., -1746, 532. + I * 21.}, {150, 6, 10});
				}
				// Recessed horizontal joints and brushed thresholds on both pressure leaves.
				for (double Leaf : {-1., 1.})
				{
					const double Centre = Side * 1410. + Leaf * 78.;
					Kit.Box(EFinish::Steel, {Centre, 464, 18}, {151, 6, 36});
					for (double Z : {122., 246., 370.})
					{
						Kit.Box(EFinish::Dark, {Centre, 466, Z}, {151, 3, 3});
					}
				}
				// Separate the shutter bays with two long hydraulic guide rails.
				for (double Edge : {-1., 1.})
				{
					Kit.Box(EFinish::Steel, {Side * 1410. + Edge * 174., 467, 215}, {16, 12, 430});
				}
			}
			else
			{
				for (int32 I = 0; I < 8; ++I)
				{
					const double Angle = I * UE_DOUBLE_PI / 4.;
					Kit.Rod(EFinish::Light, Gate.TransformPosition({46. * FMath::Cos(Angle), -103, 235. + 46. * FMath::Sin(Angle)}), 3, 6, Axis);
				}
				for (double Edge : {-1., 1.})
				{
					for (double Z : {48., 212., 354.})
					{
						Kit.Box(EFinish::Steel, {Side * 1410. + Edge * 145., 461, Z}, {34, 8, 17});
						Kit.Rod(EFinish::Light, {Side * 1410. + Edge * 145., 455, Z}, 4, 5, FVector::RightVector);
					}
				}
			}
			const double X = Side * 1150.;
			if (!bUltra)
			{
				Kit.Box(EFinish::Dark, {X, -421, 480}, {84, 12, 24});
				Kit.Box(EFinish::WarmGlow, {X, -427, 480}, {71, 4, 12});
				Kit.Box(EFinish::Brick, {X, -417, 263}, {230, 5, 246});
				Kit.Box(EFinish::Dark, {X, -421, 215}, {186, 4, 93});
				Kit.Text(Side < 0 ? TEXT("P-01") : TEXT("P-02"), {X, -422, 328}, -90, 72, FColor(248, 237, 199));
				for (int32 I = -3; I <= 3; ++I)
				{
					Kit.Box(EFinish::Steel, {X, -425, 215. + I * 12.}, {175, 6, 6}, FRotator(0, 0, 20));
				}
				Kit.Box(EFinish::Dark, {X, -418, 64}, {278, 7, 102});
				Kit.Box(EFinish::Orange, {X, -423, 105}, {278, 4, 8});
				for (double Edge : {-1., 1.})
				{
					Kit.Box(EFinish::Steel, {X + Edge * 129., -419, 271}, {10, 10, 295});
				}
				// Twin sluice bracing follows the actual thirteen-degree leaf angle.
				const FTransform Leaf(FRotator(0, Side * 13., 0), FVector(Side * 780., 2390., 0));
				for (int32 I = -3; I < 3; ++I)
				{
					const double A = I % 2 == 0 ? 145. : 322.;
					Kit.Link(EFinish::Steel, Leaf.TransformPosition({I * 170., -68, A}),
						Leaf.TransformPosition({(I + 1) * 170., -68, 467. - A}), 8);
				}
				for (double Y : {-540., 1000.})
				{
					Kit.Box(EFinish::Dark, {Side * 1130., Y, 0.2}, {1480, 26, 0.4});
					Kit.Box(EFinish::Orange, {Side * 1130., Y - 20., 0.25}, {1480, 4, 0.5});
					for (int32 I = 0; I < 16; ++I)
					{
						Kit.Box(EFinish::Steel, {Side * (436. + I * 92.), Y, 0.5}, {87, 20, 0.4});
					}
				}
			}
			else
			{
				for (double Edge : {-1., 1.})
				{
					for (int32 I = 0; I < 6; ++I)
					{
						Kit.Rod(EFinish::Light, {X + Edge * 105., -421, 155. + I * 43.}, 3.2, 4, FVector::RightVector);
					}
				}
				for (double Y : {-540., 1000.})
				{
					for (int32 I = 0; I < 96; ++I)
					{
						Kit.Box(EFinish::Dark, {Side * (402. + I * 15.3), Y, 0.8}, {6, 16, 0.3});
					}
				}
			}
		}
	}

	// Roof workmanship stays above the playable volume or outside the
	// perimeter. Nothing adds cover, shadow-casting occluders or navigation.
	void FinishArenaRoof(FKit& Kit, bool bUltra)
	{
		Kit.PbrMetal(EFinish::Steel, FLinearColor(0.34f, 0.39f, 0.46f), bUltra);
		Kit.PbrMetal(EFinish::Light, FLinearColor(0.63f, 0.66f, 0.68f), bUltra);
		Kit.PbrMetal(EFinish::Orange, FLinearColor(0.91f, 0.34f, 0.045f), bUltra);
		ArenaTrack(Kit, bUltra);
		// Inset acoustic banks on the two long walls. Keep the centre of each cover quiet.
		for (double Side : {-1., 1.})
		{
			for (double X : {-1125., -675., 675., 1125.})
			{
				// Leave the roller shutter, tank hatch and sector number 02 exposed.
				if ((Side < 0. && X < 0.) || (Side > 0. && FMath::Abs(X) < 700.)) { continue; }
				if (!bUltra)
				{
					Kit.Box(EFinish::Dark, {X, Side * 1699., 320}, {380, 4, 112});
					Kit.Box(EFinish::Steel, {X, Side * 1696., 320}, {361, 4, 96});
					Kit.Box(EFinish::Orange, {X, Side * 1693., 279}, {126, 2, 6});
				}
				else
				{
					for (int32 I = -4; I <= 4; ++I)
					{
						Kit.Box(EFinish::Dark, {X + I * 36., Side * 1693., 325}, {11, 3, 60},
							FRotator(X * Side > 0 ? 24. : -24., 0, 0));
					}
				}
			}
			for (double Face : {-1., 1.})
			{
				const double X = Side * 250.;
				Kit.Box(bUltra ? EFinish::Orange : EFinish::Steel, {X, Face * (bUltra ? 102. : 100.), 257},
					bUltra ? FVector(44, 1, 5) : FVector(82, 3, 24));
			}
		}
		for (const double Side : {-1., 1.})
		{
			const double X = Side * 1540.;
			if (!bUltra)
			{
				Kit.Box(EFinish::Dark, FVector(X, 0, 940), FVector(190, 3100, 34));
				Kit.Box(EFinish::Steel, FVector(X, 0, 982), FVector(132, 3100, 16));
				for (int32 I = -3; I <= 3; ++I)
				{
					const double Y = I * 430.;
					Kit.Box(EFinish::Dark, FVector(X, Y, 1100), FVector(145, 35, 245));
					Kit.Link(EFinish::Steel, FVector(X, Y - 202, 995), FVector(X, Y + 202, 1220), 9);
					Kit.Box(EFinish::Steel, FVector(X, Y, 1230), FVector(135, 165, 18));
				}
				Kit.Box(EFinish::Dark, FVector(X, 0, 1242), FVector(120, 3100, 14));
				Kit.Rod(EFinish::Orange, FVector(Side * 1480., 0, 1003), 9, 3060, FVector::RightVector);
			}
			else
			{
				for (int32 I = -3; I <= 3; ++I)
				{
					const double Y = I * 430.;
					Kit.Box(EFinish::Light, FVector(Side * 1460., Y, 1100), FVector(8, 85, 100));
					for (const double DZ : {-35., 35.})
						for (const double DY : {-28., 28.})
							Kit.Rod(EFinish::Dark, FVector(Side * 1455., Y + DY, 1100 + DZ), 4, 5, FVector::ForwardVector);
					Kit.Box(EFinish::Light, FVector(Side * 1474., Y, 1003), FVector(24, 16, 24));
				}
			}
		}
	}

	// Both station ends have a five-bay stone arcade (rixe_hall_models.arcade).
	// Set the fanlight inside the central opening, behind the inner wall face.
	void DepotTerminus(FKit& Kit, bool bUltra)
	{
		for (double Side : {-1., 1.})
		{
			const FVector Front(-Side, 0, 0);
			const FVector Boss(Side * 1978., 0, 616.);
			if (!bUltra)
			{
				// Repeat the terminus wings on the outer crane webs, between the clocks.
				const FVector Hub(Side * 156., 0, 675);
				Kit.Box(EFinish::Steel, Hub, {6, 880, 98});
				for (double Wing : {-1., 1.})
				{
					for (int32 Row = 0; Row < 3; ++Row)
					{
						const double Span = 338. - 80. * Row;
						Kit.Box(EFinish::Light, Hub + FVector(Side * 5., Wing * (62. + Span / 2.), 24. - Row * 24.), {5, Span, 11});
					}
				}
				Kit.Rod(EFinish::Light, Hub - Front * 6., 47, 8, Front);
				Kit.Rod(EFinish::Dark, Hub - Front * 11., 36, 5, Front);
				Kit.Rod(EFinish::Orange, Hub - Front * 15., 21, 6, Front);

				Kit.Box(EFinish::Steel, {Side * 2012., 0, 302}, {14, 488, 13});
				for (int32 I = -4; I <= 4; ++I)
				{
					const double Angle = I * UE_DOUBLE_PI / 10.;
					Kit.Link(EFinish::Steel, {Side * 2012., 0, 302},
						{Side * 2012., 242. * FMath::Sin(Angle), 300. + 217. * FMath::Cos(Angle)}, 3.2);
				}
				// Winged railway wheel on stepped enamel bands, clear of the arch.
				Kit.Box(EFinish::Steel, {Side * 1991., 0, 611}, {18, 660, 82});
				for (double Wing : {-1., 1.})
				{
					for (int32 I = 0; I < 3; ++I)
					{
						const double Span = 244. - 38. * I;
						Kit.Box(EFinish::Orange, {Side * 1979., Wing * (60. + Span * .5), 635. - I * 24.}, {8, Span, 12});
					}
				}
				Kit.Rod(EFinish::Orange, Boss, 75, 22, Front);
				Kit.Rod(EFinish::Steel, Boss + Front * 12., 63, 6, Front);
				for (int32 I = 0; I < 4; ++I)
				{
					Kit.Box(EFinish::Light, Boss + Front * 17., {5, 9, 126}, FRotator(0, 0, I * 45.));
				}
				Kit.Rod(EFinish::Orange, Boss + Front * 21., 24, 11, Front);
			}
			else
			{
				Kit.Rod(EFinish::Light, Boss + Front * 28., 12, 6, Front);
				for (int32 I = 0; I < 16; ++I)
				{
					const double A = I * UE_DOUBLE_PI / 8.;
					Kit.Rod(EFinish::Light, Boss + Front * 12. + FVector(0, 69.*FMath::Sin(A), 69.*FMath::Cos(A)), 2.4, 5, Front);
				}
				Kit.Rod(EFinish::Orange, {Side * 2009., 0, 303}, 39, 20, Front);
				Kit.Rod(EFinish::Steel, {Side * 1998., 0, 303}, 29, 6, Front);
			}
		}
	}

	// Track sections run from -960 to +960. Only dress the exposed ends
	// outside the 600 cm shunters. The existing rail head tops out at 1.8 cm.
	void DepotRails(FKit& Kit, bool bUltra)
	{
		for (double Side : {-1., 1.})
		{
			for (double Gauge : {-75., 75.})
			{
				const double Y = Side * 280. + Gauge;
				for (double End : {-1., 1.})
				{
					const double Nose = -Side * 150. + End * 300.;
					const double Stop = End * 960.;
					if (!bUltra)
					{
						Kit.Box(EFinish::Navy, {(Nose + Stop) * .5, Y, 1.88}, {FMath::Abs(Stop - Nose), 5, .24});
						Kit.Box(EFinish::Steel, {Stop - End * 8., Y, 1.12}, {16, 22, .45});
					}
					else
					{
						for (int32 X = -920; X <= 920; X += 80)
						{
							if ((X - Nose) * End < 10.) { continue; }
							Kit.Box(EFinish::Orange, {double(X), Y + FMath::Sign(Gauge) * 7., 1.42}, {9, 5, .56});
						}
					}
				}
			}
		}
	}

	// North lights rise from 1016 to 1300 cm. Fit open louvres to the
	// outer vent bays, keeping the central glass and its sun path clear.
	void DepotVents(FKit& Kit, bool bUltra)
	{
		for (double Side : {-1., 1.})
		{
			for (double Ridge : {700., 1200., 1700.})
			{
				const double X = Side * Ridge;
				for (double Y : {-750., 750.})
				{
					if (!bUltra)
					{
						for (int32 I = 0; I < 4; ++I)
						{
							Kit.Box(EFinish::Steel, {X, Y, 1063. + I * 62.}, {49, 496, 7}, FRotator(Side * 27., 0, 0));
						}
						Kit.Box(EFinish::Orange, {X, Y, 1158}, {12, 10, 284});
					}
					else
					{
						for (double Edge : {-1., 1.})
						{
							Kit.Box(EFinish::Steel, {X, Y + Edge * 122., 1158}, {8, 8, 284});
							Kit.Box(EFinish::Orange, {X, Y + Edge * 122., 1024}, {24, 24, 18});
						}
					}
				}
			}
		}
	}


	// Echo the terminal wings on the four faces of each platform fascia.
	// Keep every return on the existing roof edge, above the 411 cm soffit.
	void DepotShelters(FKit& Kit, bool bUltra)
	{
		for (double Side : {-1., 1.})
		{
			const FVector Roof(-Side * 700., Side * 1000., 424.);
			for (int32 I = 0; I < 4; ++I)
			{
				const FRotator Turn(0, I * 90., 0);
				const FVector Face = Turn.Vector();
				const FVector Along = FVector::CrossProduct(FVector::UpVector, Face);
				const FVector Rim = Roof + Face * 235.;
				if (!bUltra)
				{
					Kit.Box(EFinish::Orange, Rim + FVector(0, 0, 8), {5, 466, 5}, Turn);
					Kit.Box(EFinish::Steel, Rim, {7, 92, 26}, Turn);
					for (double Wing : {-1., 1.})
					{
						Kit.Box(EFinish::Orange, Rim + Face * 5. + Along * Wing * 26., {4, 30, 5}, Turn);
					}
					Kit.Rod(EFinish::Orange, Rim + Face * 5., 12, 6, Face);
				}
				else
				{
					Kit.Rod(EFinish::Light, Rim + Face * 8., 6, 4, Face);
					for (double Offset : {-212., -178., 178., 212.})
					{
						Kit.Box(EFinish::Steel, Rim + Along * Offset, {8, 8, 26}, Turn);
					}
				}
			}
		}
	}


	void FinishDepotRoof(FKit& Kit, int32 Level)
	{
		const bool bUltra = Level == 4;
		// Match the existing railway hall green steel, rust and stone.
		Kit.Repaint(EFinish::Steel, {0.11f, 0.19f, 0.15f}, {0.06f, 0.10f, 0.08f});
		Kit.Repaint(EFinish::Light, {0.45f, 0.40f, 0.28f}, {0.20f, 0.15f, 0.08f});
		Kit.Repaint(EFinish::Orange, {0.50f, 0.20f, 0.025f}, {0.22f, 0.065f, 0.012f});
		Kit.PbrMetal(EFinish::Steel, FLinearColor(0.22f, 0.35f, 0.27f), bUltra);
		Kit.PbrMetal(EFinish::Orange, FLinearColor(0.75f, 0.29f, 0.05f), bUltra);
		if (Level == 2 || bUltra)
		{
			DepotTerminus(Kit, bUltra);
			DepotShelters(Kit, bUltra);
		}
		if (Level == 2) { return; }
		// The running surface is burnished steel, distinct from chipped body paint.
		if (!bUltra)
		{
			Kit.PbrMetal(EFinish::Navy, FLinearColor(0.66f, 0.72f, 0.75f), false, true);
		}
		DepotRails(Kit, bUltra);
		DepotVents(Kit, bUltra);
		DepotClock(Kit, bUltra);
		// Mount on the steel column at |Y| 1480. Its front flange reaches 1463.
		for (double Side : {-1., 1.})
		{
			for (double X : {-1200., 1200.})
			{
				const FVector Centre(X, Side * 1456., 377.);
				const FVector Front(0, -Side, 0);
				if (!bUltra)
				{
					Kit.Box(EFinish::Steel, Centre, {104, 14, 122});
					Kit.Box(EFinish::Dark, Centre + Front * 8., {94, 4, 112});
					if (Side < 0)
					{
						Kit.Box(EFinish::Light, Centre + Front * 11., {12, 3, 76});
					}
					else
					{
						for (int32 I : {-1, 0, 1})
						{
							Kit.Box(EFinish::Light, Centre + FVector(0, -11, I * 34.), {48, 3, 10});
						}
						for (double End : {-1., 1.})
						{
							Kit.Box(EFinish::Light, Centre + FVector(End * 19., -11, End * 17.), {10, 3, 30});
						}
					}
				}
				else
				{
					Kit.Box(EFinish::Orange, Centre + Front * 10. + FVector(0, 0, 59), {110, 14, 6});
					for (double Edge : {-40., 40.})
					{
						Kit.Rod(EFinish::Light, Centre + Front * 11. + FVector(Edge, 0, -47), 3, 4, Front);
					}
				}
			}
		}
		for (const double Side : {-1., 1.})
		{
			const double Y = Side * 1120.;
			if (!bUltra)
			{
				// Suspended cable tray under the existing 9 m trusses.
				Kit.Box(EFinish::Dark, FVector(0, Y, 862), FVector(3650, 26, 13));
				Kit.Rod(EFinish::Steel, FVector(0, Y - Side * 17., 876), 6, 3650, FVector::ForwardVector);
				Kit.Rod(EFinish::Orange, FVector(0, Y + Side * 16., 876), 4, 3650, FVector::ForwardVector);
				for (const double X : {-1700., -1200., -700., -250., 250., 700., 1200., 1700.})
				{
					Kit.Box(EFinish::Steel, FVector(X, Y, 891), FVector(16, 42, 48));
					Kit.Box(EFinish::Dark, FVector(X, Y, 870), FVector(36, 44, 9));
				}
			}
			else
			{
				for (int32 I = -10; I <= 10; ++I)
				{
					const double X = I * 168.;
					Kit.Box(EFinish::Light, FVector(X, Y, 882), FVector(8, 42, 7));
					Kit.Box(EFinish::Steel, FVector(X, Y - Side * 17., 871), FVector(9, 12, 14));
				}
			}
		}
	}

	void FinishEstuaireRoof(FKit& Kit, bool bUltra)
	{
		if (!bUltra) { Kit.CloudSky(); }
		Kit.Repaint(EFinish::Steel, {0.11f, 0.145f, 0.16f}, {0.055f, 0.075f, 0.085f});
		Kit.Repaint(EFinish::Light, {0.45f, 0.41f, 0.34f}, {0.22f, 0.19f, 0.14f});
		Kit.Repaint(EFinish::Brick, {0.027f, 0.23f, 0.20f}, {0.015f, 0.13f, 0.12f});
		Kit.PbrMetal(EFinish::Steel, FLinearColor(0.22f, 0.28f, 0.33f), bUltra);
		Kit.PbrMetal(EFinish::Brick, FLinearColor(0.04f, 0.38f, 0.34f), bUltra);
		Kit.Repaint(EFinish::Orange, {0.83f, 0.365f, 0.038f}, {0.46f, 0.19f, 0.021f});
		EstuaireServices(Kit, bUltra);
		// Painted team panels remain visible between the hydraulic shutter rails.
		for (double Side : {-1., 1.})
		{
			for (int32 Bay = -3; Bay < 3; ++Bay)
			{
				const double Y = Bay * 440. + 220.;
				if (!bUltra)
				{
					Kit.Box(EFinish::Steel, {Side * 2358., Y, 411}, {6, 412, 22});
					Kit.Box(EFinish::Dark, {Side * 2358., Y, 562}, {6, 346, 149});
					Kit.Box(EFinish::Brick, {Side * 2354., Y, 562}, {4, 322, 128});
					Kit.Box(EFinish::Steel, {Side * 2359., Y, 64}, {6, 410, 38});
				}
				else
				{
					for (int32 I = -2; I <= 2; ++I)
					{
						Kit.Box(EFinish::Steel, {Side * 2350., Y, 562 + I * 22.}, {6, 296, 10});
					}
				}
			}
			if (!bUltra)
			{
				Kit.Box(EFinish::Steel, {Side * 1750., 1590., 0.18}, {28, 1070, 0.36});
				Kit.Box(EFinish::Orange, {Side * 1770., 1590., 0.2}, {5, 1070, 0.4});
			}
		}
		for (const double Side : {-1., 1.})
		{
			const double X = Side * 1540.;
			if (!bUltra)
			{
				// Twin service mains below the turbine hall's 10.9 m canopy.
				Kit.Rod(EFinish::Steel, FVector(X, -340, 981), 13, 1840, FVector::RightVector);
				Kit.Rod(EFinish::Brick, FVector(X - Side * 48, -340, 981), 9, 1840, FVector::RightVector);
				for (int32 I = -2; I <= 2; ++I)
				{
					const double Y = -340 + I * 360.;
					Kit.Box(EFinish::Dark, FVector(X - Side * 24, Y, 1003), FVector(86, 24, 28));
					Kit.Box(EFinish::Steel, FVector(X, Y, 1040), FVector(12, 16, 68));
				}
			}
			else
			{
				for (int32 I = -3; I <= 3; ++I)
				{
					const double Y = -340 + I * 248.;
					Kit.Rod(EFinish::Dark, FVector(X, Y, 981), 17, 7, FVector::RightVector);
					Kit.Rod(EFinish::Light, FVector(X, Y + 7, 981), 18, 8, FVector::RightVector);
					Kit.Rod(EFinish::Dark, FVector(X - Side * 48., Y, 981), 12, 8, FVector::RightVector);
				}
			}
		}
	}

}

bool RixeSceneDetail::IsEnabled()
{
	return CVarDetail.GetValueOnGameThread() != 0;
}

AActor* RixeSceneDetail::Build(UWorld& World)
{
	const FString Map = World.GetMapName();
	const bool bArena = Map.EndsWith(TEXT("Lvl_ArenaShooter"));
	const bool bEstuaire = Map.EndsWith(TEXT("Lvl_RixeEstuaire"));
	if (!bArena && !bEstuaire && !Map.EndsWith(TEXT("Lvl_RixeRange")))
	{
		return nullptr;
	}
	FKit Kit(World);
	if (!Kit.IsValid())
	{
		return nullptr;
	}
	if (bArena)
	{
		Kit.PbrMetal(EFinish::Steel, {0.39f, 0.46f, 0.50f}, false);
		for (TActorIterator<AStaticMeshActor> It(&World); It; ++It)
		{
			UStaticMeshComponent* Block = It->GetStaticMeshComponent();
			const UMaterialInterface* Paint = Block ? Block->GetMaterial(0) : nullptr;
			// Door frames keep their own finish.
			if (Paint && Paint->GetFName() != TEXT("MI_FirstPersonColorway") && Block->Bounds.SphereRadius < 10000.)
			{
				AddTrims(Kit, *Block);
				DressArenaSpan(Kit, Block->Bounds);
			}
		}
		AddArenaWalls(Kit);
		AddArenaGalleries(Kit);
		// Neutral bounce under the two arms and in the west arch. Keep the
		// radius short so the deck and adjacent lanes retain their sun contrast.
		for (double Y : {-342., 342.})
		{
			Kit.Lamp({0, Y, 267}, 6.f, 465.f, {1.f, 0.93f, 0.84f}, 0.08f);
		}
		Kit.Lamp({-950, 0, 184}, 3.f, 310.f, {1.f, 0.93f, 0.84f}, 0.08f);
		AddArenaLandmarks(Kit);
		FinishArenaProps(Kit, World);
	}
	else if (bEstuaire)
	{
		AddEstuaireDetail(Kit);
	}
	else
	{
		AddRangeGallery(Kit);
		AddRangeDetail(Kit, World);
	}
	Kit.Finish();
	return Kit.GetOwner();
}

TArray<AActor*> RixeSceneDetail::BuildQualityLayers(UWorld& World)
{
	TArray<AActor*> Result;
	const FString Map = World.GetMapName();
	const bool bArena = Map.EndsWith(TEXT("Lvl_ArenaShooter"));
	const bool bDepot = Map.EndsWith(TEXT("Lvl_RixeDepot"));
	const bool bEstuaire = Map.EndsWith(TEXT("Lvl_RixeEstuaire"));
	const bool bRange = Map.EndsWith(TEXT("Lvl_RixeRange"));
	if (!bArena && !bDepot && !bEstuaire && !bRange)
	{
		return Result;
	}
	for (int32 Level = bDepot ? 2 : 3; Level <= 4; ++Level)
	{
		FKit Kit(World, Level);
		if (!Kit.IsValid()) { continue; }
		if (bArena) { FinishArenaRoof(Kit, Level == 4); }
		else if (bDepot) { FinishDepotRoof(Kit, Level); }
		else if (bRange) { FinishRange(Kit, Level == 4); }
		else { FinishEstuaireRoof(Kit, Level == 4); }
		Kit.Finish();
		Result.Add(Kit.GetOwner());
	}
	return Result;
}

void RixeSceneDetail::SetQualityLayersVisible(UWorld& World, int32 AppliedShading)
{
	for (TActorIterator<AActor> It(&World); It; ++It)
	{
		if (It->ActorHasTag(DetailTag))
		{
			RefreshActor(**It, AppliedShading, IsEnabled());
		}
	}
}
