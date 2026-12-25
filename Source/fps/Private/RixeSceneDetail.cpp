#include "RixeSceneDetail.h"

#include "Components/InstancedStaticMeshComponent.h"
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
	const FName DetailTag(TEXT("RixeSceneDetail"));

	TAutoConsoleVariable<int32> CVarDetail(TEXT("rixe.art.Detail"), 1,
		TEXT("Arena and Range presentation detail: 1 shown, 0 hidden."),
		FConsoleVariableDelegate::CreateLambda([](IConsoleVariable* Variable)
		{
			for (TObjectIterator<AActor> It; It; ++It)
			{
				if (It->ActorHasTag(DetailTag))
				{
					It->SetActorHiddenInGame(Variable->GetInt() == 0);
				}
			}
		}));

	enum class EFinish : uint8 { Dark, Steel, Light, Orange, Brick, Navy, WarmGlow, CoolGlow, Sign, Count };

	// One instance group per shape and finish keeps the whole kit to a few draw calls.
	class FKit
	{
	public:
		explicit FKit(UWorld& World)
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
			UInstancedStaticMeshComponent*& Group = Groups.FindOrAdd(Key);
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
			Group->AddInstance(Place);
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
				Group.Value->RegisterComponent();
			}
			Owner->SetActorHiddenInGame(!RixeSceneDetail::IsEnabled());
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
		TMap<TPair<UStaticMesh*, EFinish>, UInstancedStaticMeshComponent*> Groups;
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

	void AddArenaWalls(FKit& Kit)
	{
		for (const double Side : {-1., 1.})
		{
			const FVector Out(-Side, 0, 0);
			AddRibs(Kit, FVector(Side * 1400., 0, 0), FVector::RightVector, Out, 3300., 500., 412.);
			AddPipes(Kit, FVector(Side * 1400., 0, 522.), FVector::RightVector, Out, 2960.);
			AddRibs(Kit, FVector(0, Side * 1700., 0), FVector::ForwardVector, FVector(0, -Side, 0), 2700., 400., 450.);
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
					Kit.Follow(*Part, Kit.Cylinder, Band, FTransform(FQuat::Identity, FVector(0, 0, 96), FVector(0.79, 0.79, 0.10)));
					Kit.Follow(*Part, Kit.Cylinder, Belt, FTransform(FQuat::Identity, FVector(0, 0, 62), FVector(0.79, 0.79, 0.045)));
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
}

bool RixeSceneDetail::IsEnabled()
{
	return CVarDetail.GetValueOnGameThread() != 0;
}

AActor* RixeSceneDetail::Build(UWorld& World)
{
	const FString Map = World.GetMapName();
	const bool bArena = Map.EndsWith(TEXT("Lvl_ArenaShooter"));
	if (!bArena && !Map.EndsWith(TEXT("Lvl_RixeRange")))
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
		for (TActorIterator<AStaticMeshActor> It(&World); It; ++It)
		{
			UStaticMeshComponent* Block = It->GetStaticMeshComponent();
			const UMaterialInterface* Paint = Block ? Block->GetMaterial(0) : nullptr;
			// Door frames keep their own finish.
			if (Paint && Paint->GetFName() != TEXT("MI_FirstPersonColorway") && Block->Bounds.SphereRadius < 10000.)
			{
				AddTrims(Kit, *Block);
			}
		}
		AddArenaWalls(Kit);
		AddArenaLandmarks(Kit);
		FinishArenaProps(Kit, World);
	}
	else
	{
		AddRangeDetail(Kit, World);
	}
	Kit.Finish();
	return Kit.GetOwner();
}
