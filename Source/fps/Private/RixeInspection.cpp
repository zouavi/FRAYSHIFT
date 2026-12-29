#include "RixeInspection.h"
#include "RixePresentation.h"
#include "ImageUtils.h"
#include "Rendering/DrawElements.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "PreviewScene.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Text/STextBlock.h"

#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
namespace
{
	// Project the loadout onto class defaults without spawning gameplay actors in a
	// menu. RIXE.Menu.ArsenalValues checks this against RixeSetupVisual itself.
	struct FArsenalValues
	{
		int32 Magazine;
		double Reload, Range, Spread, Recoil, Ads, Damage, Interval, Mobility, Head;
		int32 Pellets;
		bool bAutomatic;

		static double Read(UObject* Object, FName Key)
		{
			const auto* Field = FindFProperty<FNumericProperty>(Object->GetClass(), Key);
			if (!Field) return 0.;
			const void* Data = Field->ContainerPtrToValuePtr<void>(Object);
			return Field->IsFloatingPoint() ? Field->GetFloatingPointPropertyValue(Data) : double(Field->GetSignedIntPropertyValue(Data));
		}

		FArsenalValues(UClass* Type, int32 Choice)
		{
			auto* Base = Type->GetDefaultObject();
			const int32 Bits = Choice & int32(Read(Base, TEXT("RixeAllowedAttach")));
			Magazine = FMath::RoundToInt(Read(Base, TEXT("RixeBaseMag")) * (Bits & 64 ? 1.5 : 1.));
			Reload = Read(Base, TEXT("RixeBaseReload")) * (Bits & 64 ? 1.15 : 1.);
			Range = Read(Base, TEXT("RixeBaseRange")) * (Bits & 8 ? 1.15 : 1.);
			Spread = Read(Base, TEXT("RixeBaseSpread")) * (Bits & 16 ? .9 : Bits & 32 ? .7 : 1.);
			Recoil = Read(Base, TEXT("RixeBaseRecoil")) * (Bits & 4 ? .75 : 1.) * (Bits & 16 ? .85 : 1.);
			Ads = Bits & 2 ? .55 : Read(Base, TEXT("RixeBaseAdsFov")) * (Bits & 1 ? .95 : 1.);
			Damage = Read(Base, TEXT("RixeDamage"));
			Head = Damage * Read(Base, TEXT("RixeHeadMul"));
			Pellets = int32(Read(Base, TEXT("RixePellets")));
			Interval = Read(Base, TEXT("Refire Rate"));
			Mobility = Read(Base, TEXT("RixeMoveMul"));
			auto* Auto = FindFProperty<FBoolProperty>(Type, TEXT("Full Auto"));
			bAutomatic = Auto && Auto->GetPropertyValue_InContainer(Base);
		}

		FString Describe() const
		{
			if (Interval <= 0 || Magazine <= 0 || Pellets <= 0) return NSLOCTEXT("RixeInspection", "LabelDataUnavailable234", "Données indisponibles").ToString();
			const FString Hit = Pellets > 1 ? FString::Printf(TEXT("%d × %.0f"), Pellets, Damage)
				: FString::Format(*NSLOCTEXT("RixeInspection", "Label0Head1235", "{0}   /   tête {1}").ToString(), {FString::Printf(TEXT("%.0f"), Damage), FString::Printf(TEXT("%.0f"), Head)});
			auto Decimal = [](double Value)
			{
				FString Number = FString::Printf(TEXT("%.5f"), Value);
				while (Number.RemoveFromEnd(TEXT("0"))) {}
				Number.RemoveFromEnd(TEXT("."));
				return Number.Replace(TEXT("."), TEXT(","));
			};
			return FString::Format(*NSLOCTEXT("RixeInspection", "LabelDamage0FireRate1Rpm23RoundsReloa236", "Dégâts    {0}\nCadence    {1} coups/min\n{2}    ·    {3} coups\nRechargement    {4} s\nPortée    {5} m\nMobilité    {6} %\nDispersion    {7}°\nRecul    {8}    ·    FOV ×{9}").ToString(), {
			Hit, FString::Printf(TEXT("%.0f"), 60. / Interval), FString(bAutomatic ? *NSLOCTEXT("RixeInspection", "LabelAuto742", "Auto").ToString() : *NSLOCTEXT("RixeInspection", "LabelSemiAuto743", "Semi-auto").ToString()),
			FString::FromInt(Magazine), Decimal(Reload), Decimal(Range / 100.),
			FString::Printf(TEXT("%.0f"), Mobility * 100.), Decimal(Spread), Decimal(FMath::Abs(Recoil)), Decimal(Ads)});
		}
	};
}

FString FRixeInspectionChoice::Describe() const
{
	const FString Path = FString::Printf(TEXT("/Game/Rixe/Weapons/Blueprints/BP_Rixe_%s.BP_Rixe_%s_C"), *Weapon, *Weapon);
	auto* Type = LoadClass<AActor>(nullptr, *Path);
	return Type ? FArsenalValues(Type, Bits).Describe() : NSLOCTEXT("RixeInspection", "LabelDataUnavailable234", "Données indisponibles").ToString();
}


// A separate, unplayed world. No player, level geometry or gameplay actors enter the capture.
struct FRixeStudio
{
	FPreviewScene Scene{FPreviewScene::ConstructionValues().SetEditor(false).SetCreatePhysicsScene(false)
		.SetTransactional(false).SetCreateDefaultLighting(false)};
	USceneCaptureComponent2D* Camera = nullptr;
	TStrongObjectPtr<UTextureRenderTarget2D> Targets[2];
	FSlateBrush Images[2];
	TArray<UStaticMeshComponent*> Parts;
	TArray<FVector> Offsets;
	FBox Bounds{ForceInit};
	int32 SettlingFrames = 0;

	void Submitted(bool bComplete)
	{
		SettlingFrames = bComplete ? FMath::Max(0, SettlingFrames - 1) : 3;
	}

	bool Ready()
	{
		// In a preview world there is no gameplay tick to publish deferred changes.
		Scene.GetWorld()->SendAllEndOfFrameUpdates();
		for (auto* Part : Parts)
			if (!Part->GetSceneProxy()) return false;
		return true;
	}

	FRixeStudio()
	{
		auto Light = [this](FRotator Angle, float Intensity, FLinearColor Color)
		{
			auto* Source = NewObject<UDirectionalLightComponent>();
			Source->SetMobility(EComponentMobility::Movable);
			Source->SetIntensity(Intensity);
			Source->SetLightColor(Color);
			Source->SetCastShadows(false);
			Scene.AddComponent(Source, FTransform(Angle));
		};
		Light({-46, 35, 0}, 2.45f, {1.f, .86f, .70f});
		Light({-19, 151, 0}, 17.f, {.25f, .88f, 1.f});
		Light({36, -52, 0}, .83f, {.38f, .62f, 1.f});
		Light({-67, 94, 0}, 3.5f, {.84f, .94f, 1.f});
		Camera = NewObject<USceneCaptureComponent2D>();
		Camera->bCaptureEveryFrame = false;
		Camera->bCaptureOnMovement = false;
		Camera->CaptureSource = SCS_FinalColorLDR;
		Camera->ShowFlags.SetAtmosphere(false);
		Camera->ShowFlags.SetFog(false);
		Camera->ShowFlags.SetMotionBlur(false);
		Camera->ShowFlags.SetDynamicShadows(false);
		auto& Post = Camera->PostProcessSettings;
		Post.bOverride_AutoExposureMethod = true;
		Post.AutoExposureMethod = AEM_Manual;
		Post.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
		Post.AutoExposureApplyPhysicalCameraExposure = false;
		Post.bOverride_AutoExposureBias = true;
		Post.AutoExposureBias = -3.75f;
		Post.bOverride_ColorOffset = true;
		Post.ColorOffset = FVector4(.003f, .005f, .007f, 0.f);
		Post.bOverride_BloomIntensity = true;
		Post.BloomIntensity = .10f;
		Scene.AddComponent(Camera, FTransform::Identity);
	}

	void Add(UStaticMesh* Mesh, FVector Offset)
	{
		if (!Mesh) return;
		auto* Part = NewObject<UStaticMeshComponent>();
		Part->SetMobility(EComponentMobility::Movable);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		Part->SetStaticMesh(Mesh);
		Scene.AddComponent(Part, FTransform(Offset));
		Parts.Add(Part);
		Offsets.Add(Offset);
		Bounds += Mesh->GetBoundingBox().ShiftBy(Offset);
	}
	// Raised graphic inlays for the studio only. Local coordinates of the
	// flat side panels in the eight original meshes (Tools/rixe_base_weapons.py).
	void AddInsignia(const FString& Weapon)
	{
		static const TMap<FString, FVector> Panels = {
			{TEXT("AR"), {-2.05, 12, 6.4}}, {TEXT("SMG"), {-2.2, 12, 6.2}},
			{TEXT("LMG"), {-2.9, 12, 5.2}}, {TEXT("DMR"), {-2.3, 10.5, 6.1}},
			{TEXT("Sniper"), {-2.3, 9.3, 5.7}}, {TEXT("Shotgun"), {-2.5, 5, 7.7}},
			{TEXT("Pistol"), {-1.5, 9, 9.25}}, {TEXT("Revolver"), {-1.1, 13.5, 9.25}}
		};
		const FVector* Center = Panels.Find(Weapon);
		auto* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
		if (!Center || !Cube || !Body[0]) return;
		auto* Enamel = UMaterialInstanceDynamic::Create(Body[0].Get(), Scene.GetWorld());
		Enamel->SetVectorParameterValue(TEXT("BaseColor"), FLinearColor(.006f,.012f,.02f));
		Enamel->SetScalarParameterValue(TEXT("Wear"), 0.f);
		Enamel->SetScalarParameterValue(TEXT("Roughness"), .36f);
		Enamel->SetScalarParameterValue(TEXT("Grain"), .18f);
		Enamel->SetScalarParameterValue(TEXT("Metallic"), .24f);
		auto* Cyan = UMaterialInstanceDynamic::Create(Body[0].Get(), Scene.GetWorld());
		Cyan->SetVectorParameterValue(TEXT("Emissive"), RixePresentation::Signal);
		Cyan->SetScalarParameterValue(TEXT("EmissiveStrength"), 11.f);
		const double Unit = Weapon == TEXT("Pistol") || Weapon == TEXT("Revolver") ? .5 : 1.;
		auto Stroke = [&](double Y, double Z, double Width, double Height, double Angle, bool bLit)
		{
			auto* Part = NewObject<UStaticMeshComponent>();
			Part->SetMobility(EComponentMobility::Movable);
			Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Part->SetCanEverAffectNavigation(false);
			Part->SetStaticMesh(Cube);
			Part->SetMaterial(0, bLit ? Cyan : Enamel);
			const FTransform Local(FRotator(0,0,Angle), *Center + Unit * FVector(bLit ? -.11 : -.025, Y, Z),
				Unit * FVector(bLit ? .04 : .12, Width, Height) / 100.);
			Scene.AddComponent(Part, Local);
			Graphics.Emplace(Part, Local);
		};
		Stroke(0,0,5.1,1.9,0,false);
		Stroke(-1.72,0,.32,1.48,-30,true);
		Stroke(-.98,.52,1.28,.25,0,true);
		Stroke(-1.04,-.04,.84,.21,0,true);
		Stroke(.64,-.52,1.58,.15,0,true);
		Stroke(1.76,-.28,.19,.68,-28,true);
		Stroke(2.14,-.28,.19,.68,-28,true);
	}
	TArray<TPair<UStaticMeshComponent*, FTransform>> Graphics;


	bool Assemble(const FRixeInspectionChoice& Choice)
	{
		for (auto* Part : Parts) Scene.RemoveComponent(Part);
		for (auto& Mark : Graphics) Scene.RemoveComponent(Mark.Key);
		Graphics.Reset();
		Parts.Reset();
		Offsets.Reset();
		Bounds = FBox(ForceInit);
		const FString Path = FString::Printf(TEXT("/Game/Rixe/Weapons/Blueprints/BP_Rixe_%s.BP_Rixe_%s_C"), *Choice.Weapon, *Choice.Weapon);
		auto* Class = LoadClass<AActor>(nullptr, *Path);
		if (!Class) return false;
		auto* Defaults = Class->GetDefaultObject();
		auto Mesh = [Defaults](FName Name)
		{
			auto* Field = FindFProperty<FObjectProperty>(Defaults->GetClass(), Name);
			return Field ? Cast<UStaticMesh>(Field->GetObjectPropertyValue_InContainer(Defaults)) : nullptr;
		};
		auto* Base = Choice.Model ? Choice.Model : Mesh(TEXT("RixeVisualMesh"));
		if (!Base) return false;
		Add(Base, Choice.Alignment);
		const auto* Allowed = FindFProperty<FIntProperty>(Class, TEXT("RixeAllowedAttach"));
		const int32 Bits = Allowed ? Allowed->GetPropertyValue_InContainer(Defaults) & Choice.Bits : 0;
		if (!(Bits & 3) && (!Choice.Model || Base->GetFName() == TEXT("SM_Wpn_ORMEAU")))
			Add(Mesh(TEXT("RixeIronsMesh")), FVector::ZeroVector);

		// Blueprint attachment bit order: sights, muzzle, underbarrel, magazine.
		const FName Mounts[] = { TEXT("RixeMountSight"), TEXT("RixeMountMuzzle"), TEXT("RixeMountUnder"), TEXT("RixeMountMag") };
		for (int32 i = 0; i < 7; ++i)
		{
			if (!(Bits & (1 << i))) continue;
			auto* Mount = FindFProperty<FStructProperty>(Class, Mounts[i/2]);
			if (!Mount || Mount->Struct != TBaseStructure<FVector>::Get()) continue;
			FVector Anchor = *Mount->ContainerPtrToValuePtr<FVector>(Defaults);
			if (Choice.Model)
			{
				const FName Sockets[] = { TEXT("Sight"), TEXT("Muzzle"), TEXT("Under") };
				if (i < 6)
				{
					if (const auto* Socket = Base->FindSocket(Sockets[i/2]))
						Anchor = Choice.Alignment + Socket->RelativeLocation;
					else if (Base->GetFName() == TEXT("SM_Wpn_MOUCHE") && i >= 4)
						Anchor = Choice.Alignment + FVector(0, 12, 3);
				}
				else
				{
					// Series 1 has no magazine socket. Use its own floorplate center
					// (Tools/rixe_blender_weapons.py) instead of the standard mesh.
					static const TMap<FName,FVector> Plates = {
						{TEXT("SM_Wpn_DUET"), {0,14.8,-16.9}}, {TEXT("SM_Wpn_KESTREL"), {0,13.7,-16.8}},
						{TEXT("SM_Wpn_ORMEAU"), {0,13,-16.5}}, {TEXT("SM_Wpn_CARREAU"), {0,12,-15.4}},
						{TEXT("SM_Wpn_FLAMBERGE"), {0,19,-15.9}}, {TEXT("SM_Wpn_MOUCHE"), {0,-1.9,-20.2}},
						{TEXT("SM_Wpn_VAPEUR"), {0,11.4,-14.9}}
					};
					if (const auto* Plate = Plates.Find(Base->GetFName())) Anchor = Choice.Alignment + *Plate;
				}
			}
			Add(Cast<UStaticMesh>(AssetAt(Defaults, TEXT("RixeAttachMeshes"), i)), Anchor);
		}
		for (int32 i = 0; i < 7; ++i)
		{
			Body[i].Reset(Cast<UMaterialInterface>(AssetAt(Defaults, TEXT("RixeSkinBody"), i)));
			Accent[i].Reset(Cast<UMaterialInterface>(AssetAt(Defaults, TEXT("RixeSkinAccent"), i)));
		}
		if (!Choice.Model) AddInsignia(Choice.Weapon);
		return true;
	}

	static UObject* AssetAt(UObject* Defaults, FName Name, int32 Index)
	{
		auto* Field = FindFProperty<FArrayProperty>(Defaults->GetClass(), Name);
		auto* Inner = Field ? CastField<FObjectProperty>(Field->Inner) : nullptr;
		if (!Inner) return nullptr;
		FScriptArrayHelper Array(Field, Field->ContainerPtrToValuePtr<void>(Defaults));
		return Array.IsValidIndex(Index) ? Inner->GetObjectPropertyValue(Array.GetRawPtr(Index)) : nullptr;
	}

	TStrongObjectPtr<UMaterialInterface> Body[7], Accent[7];
	void Render(int32 Index, int32 Finish, FQuat Pose, float Scale)
	{
		if (!Targets[Index])
		{
			Targets[Index].Reset(NewObject<UTextureRenderTarget2D>());
			auto* Texture = Targets[Index].Get();
			Texture->ClearColor = FLinearColor::Black;
			Texture->InitCustomFormat(1440, 600, PF_B8G8R8A8, false);
			Texture->UpdateResourceImmediate(true);
			Images[Index].SetResourceObject(Texture);
			Images[Index].ImageSize = FVector2D(960,400);
			Images[Index].DrawAs = ESlateBrushDrawType::Image;
		}
		for (int32 i = 0; i < Parts.Num(); ++i)
		{
			auto* Part = Parts[i];
			Part->SetWorldTransform(FTransform(Pose, Pose.RotateVector(Offsets[i] - Bounds.GetCenter())));
			if (Part->GetMaterialIndex(TEXT("BodyMat")) != INDEX_NONE && Body[Finish])
				Part->SetMaterialByName(TEXT("BodyMat"), Body[Finish].Get());
			if (Part->GetMaterialIndex(TEXT("AccentMat")) != INDEX_NONE && Accent[Finish])
				Part->SetMaterialByName(TEXT("AccentMat"), Accent[Finish].Get());
		}
		const FTransform Orbit(Pose, Pose.RotateVector(-Bounds.GetCenter()));
		for (auto& Mark : Graphics) Mark.Key->SetWorldTransform(Mark.Value * Orbit);
		Camera->TextureTarget = Targets[Index].Get();
		// Fit short, tall sidearms as well as long profiles in the 12:5 frame.
		const FVector Extent = Bounds.GetExtent();
		const double Radius = FMath::Max(Extent.Size(), 2.45 * (Extent.Z + .18 * Extent.X));
		Camera->SetWorldLocation(FVector(-4.5 * Radius, 0, 0));
		Camera->FOVAngle = FMath::RadiansToDegrees(2.f * FMath::Atan(.244f / Scale));
		Camera->CaptureScene();
	}
};


namespace
{
	// Shared framing in local image space, including side-by-side comparison.
	// Keep the centre clear so the finish remains visible without a colour wash.
	class SRixeStudioImage : public SImage
	{
	public:
		virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Cull,
			FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override
		{
			Layer = SImage::OnPaint(Args, Geometry, Cull, Out, Layer, Style, bEnabled) + 1;
			const FVector2f Size = Geometry.GetLocalSize();
			const FLinearColor Tint = Style.GetColorAndOpacityTint();
			const FLinearColor Mist = FLinearColor(.025f,.14f,.19f,.17f) * Tint;
			FSlateDrawElement::MakeGradient(Out, Layer, Geometry.ToPaintGeometry(), {
				{FVector2f::ZeroVector, Mist},
				{Size * .27f, FLinearColor::Transparent},
				{Size * .72f, FLinearColor::Transparent},
				{Size, Mist}
			}, Orient_Horizontal);

			const auto* White = FCoreStyle::Get().GetBrush("WhiteBrush");
			auto Line = [&](float X, float Y, float W, float H, FLinearColor Color)
			{
				FSlateDrawElement::MakeBox(Out, Layer + 1,
					Geometry.ToPaintGeometry(FVector2f(W,H), FSlateLayoutTransform(FVector2f(X,Y))),
					White, ESlateDrawEffect::None, Color * Tint);
			};
			const FLinearColor Edge(.12f,.36f,.42f,.65f);
			for (bool Right : {false, true})
			{
				const float X = Right ? Size.X - 12 : 10;
				for (bool Bottom : {false, true})
				{
					const float Y = Bottom ? Size.Y - 12 : 10;
					Line(X, Bottom ? Y - 12 : Y, 2, 14, Edge);
					Line(Right ? X - 28 : X, Y, 30, 2, Edge);
				}
				for (int32 i = -4; i <= 4; ++i)
				{
					const float Width = i == 0 ? 14 : 5;
					Line(Right ? X + 2 - Width : X, Size.Y * .5f + 12 * i, Width, 2,
						i == 0 ? RixePresentation::Signal : Edge);
				}
			}
			return Layer + 1;
		}
	};

	// Static studio portraits staged as Slate resources. A match card owns only
	// the selected portrait. No preview world or scene capture is needed.
	class SRixeWeaponCard : public SCompoundWidget
	{
	public:
		SLATE_BEGIN_ARGS(SRixeWeaponCard) {}
			SLATE_ARGUMENT(FString, Weapon)
		SLATE_END_ARGS()
		void Construct(const FArguments& Args)
		{
			const FString Path = FPaths::ProjectContentDir() / TEXT("Slate/Arsenal") / (Args._Weapon + TEXT(".png"));
			Texture.Reset(FImageUtils::ImportFileAsTexture2D(Path));
			if (!Texture)
			{
				ChildSlot[SNew(STextBlock).Text(NSLOCTEXT("Rixe", "MissingPortrait", "Miniature indisponible"))];
				return;
			}
			Image.SetResourceObject(Texture.Get());
			Image.ImageSize = FVector2D(Texture->GetSizeX(), Texture->GetSizeY());
			Image.DrawAs = ESlateBrushDrawType::Image;
			ChildSlot[SNew(SBox).WidthOverride(864).HeightOverride(360)[SNew(SRixeStudioImage).Image(&Image).ColorAndOpacity(FLinearColor(.59f,.69f,.78f))]];
		}
	private:
		TStrongObjectPtr<UTexture2D> Texture;
		FSlateBrush Image;
	};
}
void SRixeInspection::Construct(const FArguments&)
{
	SetClipping(EWidgetClipping::ClipToBounds);
}

void SRixeInspection::Close()
{
	if (Current.Weapon.IsEmpty()) return;
	ChildSlot[SNullWidget::NullWidget];
	if ((bExpanded || Compare != INDEX_NONE) && OnGallery) OnGallery(false);
	bExpanded = false;
	Compare = INDEX_NONE;
	Studio.Reset();
	Current = {};
	bOpen = false;
}

bool SRixeInspection::Update(const FRixeInspectionChoice& Choice, bool bInMatch)
{
	if (Current == Choice && bMatch == bInMatch) return false;
	if (Studio && !bInMatch)
	{
		if (Current.Weapon != Choice.Weapon || Current.Model != Choice.Model || Current.Bits != Choice.Bits)
		{
			if (!Studio->Assemble(Choice)) Studio.Reset();
			ResetPose();
		}
		Compare = INDEX_NONE;
	}
	else Close();
	Current = Choice;
	bMatch = bInMatch;
	bOpen = !bMatch;
	Refresh();
	return true;
}

void SRixeInspection::Refresh()
{
	ChildSlot[SNullWidget::NullWidget];
	if (!bOpen) Studio.Reset();
	if (bOpen && !Studio)
	{
		Studio = MakeShared<FRixeStudio>();
		if (!Studio->Assemble(Current)) Studio.Reset();
		ResetPose();
	}
	const bool bGallery = Compare != INDEX_NONE;
	if (OnGallery) OnGallery(bExpanded || bGallery);
	const FString Names[] = { NSLOCTEXT("RixeInspection", "LabelOriginal257", "ORIGINE").ToString(), NSLOCTEXT("RixeInspection", "LabelOnyx258", "ONYX").ToString(), NSLOCTEXT("RixeInspection", "LabelMagenta259", "MAGENTA").ToString(), NSLOCTEXT("RixeInspection", "LabelArctic260", "ARCTIQUE").ToString(), NSLOCTEXT("RixeInspection", "LabelToxic261", "TOXIQUE").ToString(), NSLOCTEXT("RixeInspection", "LabelGold262", "OR").ToString(), NSLOCTEXT("RixeInspection", "LabelAurora263", "AURORE").ToString() };
	auto Text = [](FString Label, int32 Size, FLinearColor Color)
	{
		return SNew(STextBlock).Text(FText::FromString(Label)).ColorAndOpacity(Color)
			.Font(FCoreStyle::GetDefaultFontStyle("Bold", Size)).Justification(ETextJustify::Center);
	};
	auto Box = SNew(SVerticalBox);
	ChildSlot
	[
		SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
		.BorderBackgroundColor(FLinearColor(.002f,.009f,.016f)).Padding(6)[Box]
	];
	auto Button = [this](FString Label, TFunction<void()> Action)
	{
		return SNew(SButton).HAlign(HAlign_Center).VAlign(VAlign_Center)
			.ButtonColorAndOpacity(FLinearColor(.11f,.36f,.42f)).ContentPadding(FMargin(6,3))
			.OnClicked_Lambda([this, Action]()
			{
				Action();
				return FReply::Handled().SetUserFocus(AsShared());
			})
			[SNew(STextBlock).Text(FText::FromString(Label)).ColorAndOpacity(FLinearColor::White)
				.Font(FCoreStyle::GetDefaultFontStyle("Bold",13))];
	};
	Box->AddSlot().AutoHeight()[Text(Current.Label, 24, RixePresentation::Signal)];
	if (!Studio)
	{
		Box->AddSlot().FillHeight(1)[SNew(SScaleBox).Stretch(EStretch::ScaleToFit)[SNew(SRixeWeaponCard).Weapon(Current.Model ? Current.Model->GetName() : Current.Weapon)]];
		Box->AddSlot().AutoHeight().Padding(0,5)
		[Text(bOpen ? NSLOCTEXT("RixeInspection", "LabelPreviewUnavailable264", "Aperçu indisponible").ToString() : FString::Format(*NSLOCTEXT("RixeInspection", "Label0BasePreviewSelectedFinish1265", "{0}   /   Aperçu de base     /     Finition choisie {1}").ToString(), {
			FString(Current.Model ? *Current.Model->GetName().RightChop(7) : TEXT("STANDARD")), Names[Current.Skin]}), 14, FLinearColor::White)];
		if (bMatch) Box->AddSlot().AutoHeight()[Button(bOpen ? NSLOCTEXT("RixeInspection", "LabelBackTo2D267", "Retour 2D").ToString() : NSLOCTEXT("RixeInspection", "LabelViewWeapon268", "Regarder l’arme").ToString(), [this](){ bOpen = !bOpen; Refresh(); })];
		return;
	}
	auto Views = SNew(SHorizontalBox);
	Box->AddSlot().FillHeight(1)[Views];
	for (int32 i = 0; i < (bGallery ? 2 : 1); ++i)
	{
		const FString Label = FString(i ? NSLOCTEXT("RixeInspection", "LabelPreview269", "APERÇU   /   ").ToString() : NSLOCTEXT("RixeInspection", "LabelLoadout270", "CLASSE   /   ").ToString()) + (Current.Model ? Current.Model->GetName().RightChop(7) + TEXT("   /   ") : FString()) + Names[i ? Compare : Current.Skin];
		Views->AddSlot().FillWidth(1).Padding(3)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0,2)[Text(Label,14,i ? RixePresentation::Signal : FLinearColor::White)]
			+ SVerticalBox::Slot().FillHeight(1)
			[
				SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
				[SNew(SBox).WidthOverride(960).HeightOverride(400)[SNew(SRixeStudioImage).Image(&Studio->Images[i]).ColorAndOpacity(FLinearColor(.59f,.69f,.78f))]]
			]
		];
	}
	Box->AddSlot().AutoHeight().Padding(0,6)
	[Text(NSLOCTEXT("RixeInspection", "LabelDragArrowsRightStickZoomWheelLbR271", "Glisser / flèches / stick droit    ·    Zoom  molette / ± / LB RB").ToString(), 11, FLinearColor(.62f,.76f,.81f))];
	auto Bar = SNew(SHorizontalBox);
	Box->AddSlot().AutoHeight()[Bar];
	Bar->AddSlot().FillWidth(1).Padding(2)[Button(NSLOCTEXT("RixeInspection", "LabelInspect272", "Inspecter").ToString(), [this]()
	{
		MagazineMotion = 0;
		Motion = bReduceMotion ? 0.f : 3.f;
		bExpanded = true;
		Refresh();
	})];
	Bar->AddSlot().FillWidth(1).Padding(2)[Button(bGallery ? NSLOCTEXT("RixeInspection", "LabelNextFinish273", "Autre finition").ToString() : NSLOCTEXT("RixeInspection", "LabelCompare274", "Comparer").ToString(), [this]()
	{
		Compare = ((Compare == INDEX_NONE ? Current.Skin : Compare) + 1) % 7;
		if (Compare == Current.Skin) Compare = (Compare + 1) % 7;
		Refresh();
	})];
	Bar->AddSlot().FillWidth(1).Padding(2)[Button(NSLOCTEXT("RixeInspection", "LabelCenter275", "Recentrer").ToString(), [this](){ ResetPose(); })];
	if (bGallery || bExpanded) Bar->AddSlot().FillWidth(1).Padding(2)[Button(NSLOCTEXT("RixeInspection", "LabelBackToLoadouts276", "Retour aux classes").ToString(), [this](){ Compare = INDEX_NONE; bExpanded = false; Refresh(); })];
	if (Current.Weapon != TEXT("Revolver") && Current.Weapon != TEXT("Shotgun"))
	{
		Bar->AddSlot().FillWidth(1).Padding(2)[Button(NSLOCTEXT("RixeInspection", "LabelMagazine277", "Chargeur").ToString(), [this]()
		{
			ResetPose();
			MagazineMotion = bReduceMotion ? 0.f : .35f;
			if (bReduceMotion) { Tilt = -55.f; Zoom = 1.14f; }
		})];
	}
	if (bMatch) Bar->AddSlot().FillWidth(1).Padding(2)[Button(NSLOCTEXT("RixeInspection", "LabelBackTo2D267", "Retour 2D").ToString(), [this](){ Compare = INDEX_NONE; bExpanded = false; bOpen = false; Refresh(); })];
	Studio->SettlingFrames = 3;
	bDirty = true;
}

void SRixeInspection::Tick(const FGeometry&, double, float Delta)
{
	if (!Studio || (!bDirty && Motion <= 0 && MagazineMotion <= 0)) return;
	if (MagazineMotion > 0)
	{
		MagazineMotion = FMath::Max(0.f, MagazineMotion - Delta);
		const float Amount = FMath::SmoothStep(0.f, 1.f, 1.f - MagazineMotion / .35f);
		Tilt = FMath::Lerp(-12.f, -55.f, Amount);
		Zoom = 1.f + .14f * Amount;
	}
	Motion = FMath::Max(0.f, Motion - Delta);
	const float Phase = Motion / 3.f;
	const float Turn = 360.f * FMath::SmoothStep(0.f, 1.f, Phase);
	const float Roll = 38.f * FMath::Sin(2.f * PI * Phase);
	const FQuat Pose = FRotator(0, Spin + Turn, 0).Quaternion() * FRotator(Tilt + Roll, 0, 0).Quaternion();
	Studio->Render(0, Current.Skin, Pose, Zoom);
	if (Compare != INDEX_NONE) Studio->Render(1, Compare, Pose, Zoom);
	// The first capture can precede proxy creation (cold pipeline cache).
	// Keep refreshing until the complete model has been submitted, even at rest.
	if (Studio->SettlingFrames > 0) Studio->Submitted(Studio->Ready());
	bDirty = Studio->SettlingFrames > 0;
}


void SRixeInspection::ResetPose()
{
	Spin = -8;
	Tilt = -12;
	Zoom = 1;
	MagazineMotion = 0;
	Motion = 0;
	bDirty = true;
}

void SRixeInspection::Move(float X, float Y, float Z)
{
	MagazineMotion = 0;
	Motion = 0;
	Spin = FRotator::NormalizeAxis(Spin + X);
	Tilt = FRotator::NormalizeAxis(Tilt + Y);
	Zoom = FMath::Clamp(Zoom + Z, .65f, 2.4f);
	bDirty = true;
}

FReply SRixeInspection::OnMouseButtonDown(const FGeometry&, const FPointerEvent& Event)
{
	if (!Studio || Event.GetEffectingButton() != EKeys::LeftMouseButton) return FReply::Unhandled();
	return FReply::Handled().CaptureMouse(AsShared()).SetUserFocus(AsShared());
}

FReply SRixeInspection::OnMouseButtonUp(const FGeometry&, const FPointerEvent& Event)
{
	return HasMouseCapture() && Event.GetEffectingButton() == EKeys::LeftMouseButton
		? FReply::Handled().ReleaseMouseCapture() : FReply::Unhandled();
}

FReply SRixeInspection::OnMouseMove(const FGeometry&, const FPointerEvent& Event)
{
	if (!HasMouseCapture()) return FReply::Unhandled();
	Move(Event.GetCursorDelta().X * .6f, Event.GetCursorDelta().Y * .6f, 0);
	return FReply::Handled();
}

FReply SRixeInspection::OnMouseWheel(const FGeometry&, const FPointerEvent& Event)
{
	if (!Studio) return FReply::Unhandled();
	Move(0, 0, Event.GetWheelDelta() * .12f);
	return FReply::Handled();
}

FReply SRixeInspection::OnKeyDown(const FGeometry&, const FKeyEvent& Event)
{
	if (!Studio) return FReply::Unhandled();
	const FKey Key = Event.GetKey();
	if (Key == EKeys::Left || Key == EKeys::Right) Move(Key == EKeys::Left ? -8 : 8, 0, 0);
	else if (Key == EKeys::Up || Key == EKeys::Down) Move(0, Key == EKeys::Up ? -8 : 8, 0);
	else if (Key == EKeys::Add || Key == EKeys::Gamepad_RightShoulder || Key == EKeys::Equals) Move(0, 0, .12f);
	else if (Key == EKeys::Subtract || Key == EKeys::Gamepad_LeftShoulder || Key == EKeys::Hyphen) Move(0, 0, -.12f);
	else if (Key == EKeys::R) ResetPose();
	else return FReply::Unhandled();
	return FReply::Handled();
}

FReply SRixeInspection::OnAnalogValueChanged(const FGeometry&, const FAnalogInputEvent& Event)
{
	const FKey Key = Event.GetKey();
	if (!Studio || (Key != EKeys::Gamepad_RightX && Key != EKeys::Gamepad_RightY)) return FReply::Unhandled();
	const float Axis = Event.GetAnalogValue();
	if (FMath::Abs(Axis) > .2f)
	{
		const float Step = Axis * 150.f * FMath::Min(.08f, static_cast<float>(FApp::GetDeltaTime()));
		Move(Key == EKeys::Gamepad_RightX ? Step : 0, Key == EKeys::Gamepad_RightY ? -Step : 0, 0);
	}
	return FReply::Handled();
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeArsenalValuesTest, "RIXE.Menu.ArsenalValues",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRixeArsenalValuesTest::RunTest(const FString& Parameters)
{
	FPreviewScene Sandbox(FPreviewScene::ConstructionValues().SetEditor(false).SetCreatePhysicsScene(true)
		.SetTransactional(false).SetCreateDefaultLighting(false));
	for (const TCHAR* Id : {TEXT("AR"), TEXT("SMG"), TEXT("LMG"), TEXT("DMR"),
		TEXT("Sniper"), TEXT("Shotgun"), TEXT("Pistol"), TEXT("Revolver")})
	{
		const FString Path = FString::Printf(TEXT("/Game/Rixe/Weapons/Blueprints/BP_Rixe_%s.BP_Rixe_%s_C"), Id, Id);
		auto* Type = LoadClass<AActor>(nullptr, *Path);
		if (!TestNotNull(TEXT("Gameplay class"), Type)) return false;
		auto* BitsField = FindFProperty<FIntProperty>(Type, TEXT("RixeAttachBits"));
		auto* Setup = Type->FindFunctionByName(TEXT("RixeSetupVisual"));
		if (!TestTrue(TEXT("Gameplay setup available"), BitsField && Setup && Setup->NumParms == 0)) return false;
		for (int32 Bits : {0, 1, 2, 4, 8, 16, 32, 64, 85, 90, 106})
		{
			auto* Actor = Sandbox.GetWorld()->SpawnActor<AActor>(Type);
			if (!TestNotNull(TEXT("Isolated weapon"), Actor)) return false;
			BitsField->SetPropertyValue_InContainer(Actor, Bits);
			Actor->ProcessEvent(Setup, nullptr);
			const FArsenalValues Stats(Type, Bits);
			auto Check = [&](const TCHAR* Key, double Value)
			{
				TestEqual(FString::Printf(TEXT("%s / %d / %s"), Id, Bits, Key),
					Value, FArsenalValues::Read(Actor, Key), .0001);
			};
			Check(TEXT("Mag Size"), Stats.Magazine);
			Check(TEXT("RixeReloadTime"), Stats.Reload);
			Check(TEXT("RixeRange"), Stats.Range);
			Check(TEXT("RixeSpreadDeg"), Stats.Spread);
			Check(TEXT("Firing Recoil"), Stats.Recoil);
			Check(TEXT("RixeAdsFov"), Stats.Ads);
			Check(TEXT("RixeDamage"), Stats.Damage);
			Check(TEXT("RixePellets"), Stats.Pellets);
			Check(TEXT("Refire Rate"), Stats.Interval);
			Check(TEXT("RixeMoveMul"), Stats.Mobility);
			Actor->Destroy();
		}
	}
	return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeInspectionTest, "RIXE.Menu.Inspection",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRixeInspectionTest::RunTest(const FString& Parameters)
{
	auto Panel = SNew(SRixeInspection);
	FRixeInspectionChoice Choice;
	for (const TCHAR* Id : {TEXT("AR"), TEXT("SMG"), TEXT("LMG"), TEXT("DMR"), TEXT("Sniper"), TEXT("Shotgun"), TEXT("Pistol"), TEXT("Revolver")})
	{
		Choice.Weapon = Id;
		TestTrue(TEXT("Static portrait for the selected category"),
			FPaths::FileExists(FPaths::ProjectContentDir() / TEXT("Slate/Arsenal") / (Choice.Weapon + TEXT(".png"))));
		Panel->Update(Choice, true);
		TestFalse(TEXT("Selecting in a match stays on a card"), Panel->Studio.IsValid());
	}
	Panel->Update(Choice, false);
	if (!TestTrue(TEXT("Lobby opens a model"), Panel->Studio.IsValid())) return false;
	Choice.Weapon = TEXT("AR");
	Choice.Bits = 1;
	Choice.Skin = 2;
	Panel->Update(Choice, false);
	if (!TestTrue(TEXT("Sight and body"), Panel->Studio && Panel->Studio->Parts.Num() == 2)) return false;
	TestEqual(TEXT("Uses the Blueprint sight"), Panel->Studio->Parts[1]->GetStaticMesh()->GetName(), FString(TEXT("SM_Att_RedDot")));
	for (int32 i = 0; i < 7; ++i)
		TestTrue(TEXT("Both finish materials exist"), Panel->Studio->Body[i].Get() && Panel->Studio->Accent[i].Get());
	Panel->Move(360, -360, 20);
	TestTrue(TEXT("Full orbit and bounded zoom"), FMath::IsNearlyEqual(Panel->Spin, -8.f) && Panel->Zoom <= 2.4f);
	Panel->ResetPose();
	TestEqual(TEXT("Restores original zoom"), Panel->Zoom, 1.f);
	Panel->Update(Choice, true);
	TestFalse(TEXT("Entering match releases the lobby studio"), Panel->Studio.IsValid());
	Panel->bOpen = true;
	Panel->Refresh();
	TestTrue(TEXT("Explicit view creates the studio"), Panel->Studio.IsValid());
	if (!Panel->Studio) return false;
	TestTrue(TEXT("Cold open requests follow-up captures without input"), Panel->bDirty && Panel->Studio->SettlingFrames > 1);
	Panel->Studio->Submitted(false);
	Panel->Studio->Submitted(true);
	TestTrue(TEXT("A delayed proxy still gets a follow-up render"), Panel->Studio->SettlingFrames > 0);
	Panel->Studio->Submitted(true);
	Panel->Studio->Submitted(true);
	TestEqual(TEXT("Idle preview stops capturing"), Panel->Studio->SettlingFrames, 0);
	TWeakPtr<FRixeStudio> Released = Panel->Studio;
	Panel->bOpen = false;
	Panel->Refresh();
	TestFalse(TEXT("Back releases the studio"), Panel->Studio.IsValid());
	TestFalse(TEXT("Back drops the last studio owner"), Released.IsValid());
	Panel->bOpen = true;
	Panel->Refresh();
	Released = Panel->Studio;
	TestTrue(TEXT("Reopened for direct exit"), Released.IsValid());
	Panel->Close();
	TestFalse(TEXT("Direct exit drops the last studio owner"), Released.IsValid());

	TestTrue(TEXT("Leaving forgets the selection"), Panel->Current.Weapon.IsEmpty());
	return true;
}
#endif
