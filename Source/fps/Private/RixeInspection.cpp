#include "RixeInspection.h"
#include "RixePresentation.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/StaticMesh.h"
#include "PreviewScene.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Text/STextBlock.h"

#include "Materials/MaterialInterface.h"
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
		Light({-38, 15, 0}, 6.f, {1.f, .94f, .85f});
		Light({-24, 155, 0}, 8.f, {.58f, .83f, 1.f});
		Light({48, -30, 0}, 3.f, {.65f, .8f, 1.f});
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
		Post.AutoExposureBias = -1.65f;
		Post.bOverride_ColorOffset = true;
		Post.ColorOffset = FVector4(.004f, .008f, .014f, 0.f);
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
	bool Assemble(const FRixeInspectionChoice& Choice)
	{
		for (auto* Part : Parts) Scene.RemoveComponent(Part);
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
			if (Mount && Mount->Struct == TBaseStructure<FVector>::Get())
				Add(Cast<UStaticMesh>(AssetAt(Defaults, TEXT("RixeAttachMeshes"), i)), *Mount->ContainerPtrToValuePtr<FVector>(Defaults));
		}
		for (int32 i = 0; i < 7; ++i)
		{
			Body[i].Reset(Cast<UMaterialInterface>(AssetAt(Defaults, TEXT("RixeSkinBody"), i)));
			Accent[i].Reset(Cast<UMaterialInterface>(AssetAt(Defaults, TEXT("RixeSkinAccent"), i)));
		}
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
			Texture->InitCustomFormat(960, 400, PF_B8G8R8A8, false);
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
		Camera->TextureTarget = Targets[Index].Get();
		const double Radius = Bounds.GetExtent().Size();
		Camera->SetWorldLocation(FVector(-4.5 * Radius, 0, 0));
		Camera->FOVAngle = FMath::RadiansToDegrees(2.f * FMath::Atan(.267f / Scale));
		Camera->CaptureScene();
	}
};


namespace
{
	// A menu glyph, independent of the model, materials and render target.
	class SRixeWeaponCard : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SRixeWeaponCard) {}
			SLATE_ARGUMENT(FString, Weapon)
		SLATE_END_ARGS()
		void Construct(const FArguments& Args) { Id = Args._Weapon; }
		virtual FVector2D ComputeDesiredSize(float) const override { return {360, 140}; }
		virtual int32 OnPaint(const FPaintArgs&, const FGeometry& G, const FSlateRect&, FSlateWindowElementList& Out,
			int32 Layer, const FWidgetStyle&, bool) const override
		{
			const bool bShort = Id == TEXT("Pistol") || Id == TEXT("Revolver");
			const bool bLong = Id == TEXT("Sniper") || Id == TEXT("DMR");
			const bool bCompact = Id == TEXT("SMG");
			const float Length = bShort ? (Id == TEXT("Pistol") ? 136 : 174) : bLong ? 332 : bCompact ? 234 : 298;
			const float Start = (360 - Length) / 2;
			const float Body = Start + (bShort ? 0 : bCompact ? 49 : 76);
			const FLinearColor Steel(.43f,.62f,.72f);
			auto Stroke = [&](float X, float Y, float U, float V, float Width, FLinearColor Color)
			{
				FSlateDrawElement::MakeLines(Out, ++Layer, G.ToPaintGeometry(), TArray<FVector2f>{{X,Y},{U,V}}, ESlateDrawEffect::None, Color, true, Width);
			};
			if (!bShort)
			{
				Stroke(Start,62,Body,55,18,Steel);
				Stroke(Start,52,Start,84,8,Steel);
			}
			Stroke(Body+20,62,Body+7,107,bShort ? 27 : 15,Steel);
			Stroke(Body,54,Start+Length,54,bShort ? 14 : 9,Steel);
			Stroke(Body,55,Body+(bShort ? 89 : 112),55,29,Steel);
			Stroke(Body+6,48,Body+63,48,4,RixePresentation::Ink);
			if (bLong) Stroke(Body+17,30,Body+96,30,15,RixePresentation::Signal);
			if (!bShort && Id != TEXT("Shotgun"))
				Stroke(Body+74,70,Body+84,bLong ? 90 : 111,Id == TEXT("LMG") ? 48 : 19,RixePresentation::Signal);
			if (!bShort) Stroke(Body+113,56,Start+Length-51,56,17,Steel);
			if (Id == TEXT("Revolver")) Stroke(Body+46,59,Body+80,59,38,RixePresentation::Signal);
			if (Id == TEXT("Pistol")) Stroke(Body+3,39,Start+Length,39,7,RixePresentation::Signal);
			if (Id == TEXT("Shotgun")) Stroke(Body+109,68,Start+Length-54,68,12,RixePresentation::Signal);
			return Layer;
		}
	private:
		FString Id;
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
	if (Compare != INDEX_NONE && OnGallery) OnGallery(false);
	Compare = INDEX_NONE;
	Studio.Reset();
	Current = {};
	bOpen = false;
}

void SRixeInspection::Update(const FRixeInspectionChoice& Choice, bool bInMatch)
{
	if (Current == Choice && bMatch == bInMatch) return;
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
	if (OnGallery) OnGallery(bGallery);
	const TCHAR* Names[] = { TEXT("ORIGINE"), TEXT("ONYX"), TEXT("MAGENTA"), TEXT("ARCTIQUE"), TEXT("TOXIQUE"), TEXT("OR"), TEXT("AURORE") };
	auto Text = [](FString Label, int32 Size, FLinearColor Color)
	{
		return SNew(STextBlock).Text(FText::FromString(Label)).ColorAndOpacity(Color)
			.Font(FCoreStyle::GetDefaultFontStyle("Bold", Size)).Justification(ETextJustify::Center);
	};
	auto Box = SNew(SVerticalBox);
	ChildSlot
	[
		SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
		.BorderBackgroundColor(RixePresentation::Ink).Padding(12)[Box]
	];
	auto Button = [this](FString Label, TFunction<void()> Action)
	{
		return SNew(SButton).HAlign(HAlign_Center).VAlign(VAlign_Center)
			.ButtonColorAndOpacity(FLinearColor(.07f,.17f,.22f)).ContentPadding(FMargin(8,6))
			.OnClicked_Lambda([this, Action]()
			{
				Action();
				return FReply::Handled().SetUserFocus(AsShared());
			})
			[SNew(STextBlock).Text(FText::FromString(Label)).ColorAndOpacity(FLinearColor::White)
				.Font(FCoreStyle::GetDefaultFontStyle("Bold",14))];
	};
	Box->AddSlot().AutoHeight()[Text(Current.Label, 19, RixePresentation::Signal)];
	if (!Studio)
	{
		Box->AddSlot().FillHeight(1)[SNew(SScaleBox)[SNew(SRixeWeaponCard).Weapon(Current.Weapon)]];
		Box->AddSlot().AutoHeight().Padding(0,14)
		[Text(bOpen ? TEXT("Aperçu indisponible") : FString::Printf(TEXT("%s   /   %s"), Current.Model ? *Current.Model->GetName().RightChop(7) : TEXT("STANDARD"), Names[Current.Skin]), 19, FLinearColor::White)];
		if (bMatch) Box->AddSlot().AutoHeight()[Button(bOpen ? TEXT("Retour 2D") : TEXT("Regarder l’arme"), [this](){ bOpen = !bOpen; Refresh(); })];
		return;
	}
	auto Views = SNew(SHorizontalBox);
	Box->AddSlot().FillHeight(1)[Views];
	for (int32 i = 0; i < (bGallery ? 2 : 1); ++i)
	{
		const FString Label = FString(i ? TEXT("APERÇU   /   ") : TEXT("CLASSE   /   ")) + (Current.Model ? Current.Model->GetName().RightChop(7) + TEXT("   /   ") : FString()) + Names[i ? Compare : Current.Skin];
		Views->AddSlot().FillWidth(1).Padding(3)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0,6)[Text(Label,14,i ? RixePresentation::Signal : FLinearColor::White)]
			+ SVerticalBox::Slot().FillHeight(1)
			[
				SNew(SScaleBox).Stretch(EStretch::ScaleToFit)
				[SNew(SBox).WidthOverride(960).HeightOverride(400)[SNew(SImage).Image(&Studio->Images[i])]]
			]
		];
	}
	Box->AddSlot().AutoHeight().Padding(0,6)
	[Text(TEXT("Glisser / flèches / stick droit    ·    Zoom  molette / ± / LB RB"), 11, FLinearColor(.62f,.76f,.81f))];
	auto Bar = SNew(SHorizontalBox);
	Box->AddSlot().AutoHeight()[Bar];
	Bar->AddSlot().FillWidth(1).Padding(2)[Button(TEXT("Inspecter"), [this](){ MagazineMotion = 0; Motion = 3.f; })];
	Bar->AddSlot().FillWidth(1).Padding(2)[Button(bGallery ? TEXT("Autre finition") : TEXT("Comparer"), [this]()
	{
		Compare = ((Compare == INDEX_NONE ? Current.Skin : Compare) + 1) % 7;
		if (Compare == Current.Skin) Compare = (Compare + 1) % 7;
		Refresh();
	})];
	Bar->AddSlot().FillWidth(1).Padding(2)[Button(TEXT("Recentrer"), [this](){ ResetPose(); })];
	if (bGallery) Bar->AddSlot().FillWidth(1).Padding(2)[Button(TEXT("Retour aux classes"), [this](){ Compare = INDEX_NONE; Refresh(); })];
	if (Current.Weapon != TEXT("Revolver") && Current.Weapon != TEXT("Shotgun"))
	{
		Box->AddSlot().AutoHeight().Padding(2)[Button(TEXT("Voir le chargeur  ·  contenu non visible"), [this]()
		{
			ResetPose();
			MagazineMotion = .35f;
		})];
	}
	if (bMatch) Box->AddSlot().AutoHeight().Padding(2)[Button(TEXT("Retour 2D"), [this](){ Compare = INDEX_NONE; bOpen = false; Refresh(); })];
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
	bDirty = false;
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FRixeInspectionTest, "RIXE.Menu.Inspection",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FRixeInspectionTest::RunTest(const FString& Parameters)
{
	auto Panel = SNew(SRixeInspection);
	FRixeInspectionChoice Choice;
	for (const TCHAR* Id : {TEXT("AR"), TEXT("SMG"), TEXT("LMG"), TEXT("DMR"), TEXT("Sniper"), TEXT("Shotgun"), TEXT("Pistol"), TEXT("Revolver")})
	{
		Choice.Weapon = Id;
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
	Panel->bOpen = false;
	Panel->Refresh();
	TestFalse(TEXT("Back releases the studio"), Panel->Studio.IsValid());
	Panel->Close();
	TestTrue(TEXT("Leaving forgets the selection"), Panel->Current.Weapon.IsEmpty());
	return true;
}
#endif
