#include "RixeTrial.h"
#include "Internationalization/Culture.h"
#include "RixeMatchClock.h"
#include "RixeSaveFile.h"
#include "RixeLocalProfileSubsystem.h"
#include "Engine/GameInstance.h"
#include "Materials/MaterialInterface.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "EnhancedPlayerInput.h"
#include "EnhancedInputComponent.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Blueprint/UserWidget.h"
#include "Components/SkeletalMeshComponent.h"
#include "RixeReflect.h"
#include "InputAction.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMeshActor.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Text/STextBlock.h"
#include "Components/AudioComponent.h"
#include "Sound/SoundWaveProcedural.h"

namespace Trial
{
	const FVector Origin(0,0,3500);
	constexpr double Step = 1250;
	double CourseStep(bool Canopy) { return Canopy ? 1600. : Step; }
	double Lane(int32 I, bool Canopy = false)
	{
		if (!Canopy) return I == 0 ? 0 : (I % 2 ? 210 : -210);
		static constexpr double Lanes[] = {0, 360, -300, 420, -420, 0, 460, -360, 0};
		return Lanes[FMath::Clamp(I,0,8)];
	}
	double Height(int32 I, bool Canopy = false)
	{
		if (!Canopy) return I % 3 * 36;
		static constexpr double Heights[] = {0, 36, 72, 108, 144, 108, 72, 36, 0};
		return Heights[FMath::Clamp(I,0,8)];
	}
	double Radius(bool Hard, bool Canopy = false) { return Canopy ? (Hard ? 155 : 260) : (Hard ? 110 : 200); }
	double HalfWidth(bool Canopy) { return Canopy ? 900. : 480.; }
	FVector FinishCenter(bool Canopy) { return FVector(Canopy ? 33000. : 38000., Canopy ? 6500. : 0., 105.); }
	bool FinishEntry(FVector A,FVector B,FVector Center,double& Alpha)
	{
		const FVector Half(200,500,200), D=B-A;
		double Lo=0., Hi=1.;
		for (int32 I=0;I<3;++I)
		{
			const double Min=Center[I]-Half[I], Max=Center[I]+Half[I];
			if (FMath::Abs(D[I])<1.e-6) { if(A[I]<Min || A[I]>Max) return false; continue; }
			double T0=(Min-A[I])/D[I], T1=(Max-A[I])/D[I];
			if(T0>T1) Swap(T0,T1);
			Lo=FMath::Max(Lo,T0); Hi=FMath::Min(Hi,T1);
			if(Lo>Hi) return false;
		}
		Alpha=Lo;
		return true;
	}

	FString L(const TCHAR* En, const TCHAR* Fr, const TCHAR* Zh, const TCHAR* Ja)
	{
		const FString Lang = FInternationalization::Get().GetCurrentLanguage()->GetName();
		if (Lang.StartsWith(TEXT("fr"))) return Fr;
		if (Lang.StartsWith(TEXT("zh"))) return Zh;
		if (Lang.StartsWith(TEXT("ja"))) return Ja;
		return En;
	}
}

void FTrialRun::Sample(FVector P, double Now, double Delta, bool bHard)
{
	if (bInvalid || Finished()) return;
	// Free-flow: sector planes are optional timing markers, not gates to hit.
	// An actual legal path may go left, right, high or low without a penalty.
	if (!FMath::IsFinite(Now) || !FMath::IsFinite(Delta) || Delta<=0 ||
		P.ContainsNaN() || Now < Start+Time-0.000001 ||
		(bDedicated ? (P.Z < -2200 || P.Z > (bCanopy ? 5500 : 3000) ||
			P.X < -2500 || P.X > (bCanopy ? 37000 : 41000) || P.Y < (bCanopy ? -12500 : -7500) ||
			P.Y > (bCanopy ? 14500 : 7500)) : (P.Z < 20 || P.Z > 1100 || FMath::Abs(P.Y)>Trial::HalfWidth(bCanopy)+120 || P.X < -420)) ||
		FVector::Dist(P,Previous)>50+3000*Delta)
	{
		bInvalid=true;
		return;
	}
	const double Elapsed = Now-Start;
	const double Step = bDedicated ? Trial::FinishCenter(bCanopy).X/GateCount() : Trial::CourseStep(bCanopy);
	// A long frame can legitimately span more than one sector. All crossings
	// use the observed continuous segment; backward motion is allowed.
	while (Splits.Num()<GateCount())
	{
		const double X = Step*(Splits.Num()+1);
		if (P.X<X || Previous.X>=X || P.X<=Previous.X) break;
		const double Alpha=FMath::Clamp((X-Previous.X)/(P.X-Previous.X),0.,1.);
		Splits.Add(FMath::Lerp(Time,Elapsed,Alpha));
	}
	double Alpha=0.;
	if (bDedicated && Trial::FinishEntry(Previous,P,Trial::FinishCenter(bCanopy),Alpha))
	{
		bReachedFinish=true;
		Time=FMath::Lerp(Time,Elapsed,Alpha);
	}
	else Time=!bDedicated && Finished() ? Splits.Last() : Elapsed;
	Previous=P;
}

bool ARixeTrial::Enabled(const UWorld* W)
{
	return W && W->GetNetMode()==NM_Standalone &&
		(Dedicated(W) || (W->URL.HasOption(TEXT("RixeTrial")) && W->GetMapName().EndsWith(TEXT("Lvl_RixeRange"))));
}
bool ARixeTrial::Dedicated(const UWorld* W)
{
	return W && (W->GetMapName().EndsWith(TEXT("Lvl_RixeTrialDrift")) || W->GetMapName().EndsWith(TEXT("Lvl_RixeTrialCanopy")));
}
bool ARixeTrial::CanopyWorld(const UWorld* W)
{
	return W && W->GetMapName().EndsWith(TEXT("Lvl_RixeTrialCanopy"));
}

FText ARixeTrial::Title()
{
	return FText::FromString(Trial::L(TEXT("Parkour"),TEXT("Parkour"),TEXT("跑酷"),TEXT("パルクール")));
}

FText ARixeTrial::MapTitle(bool bIsCanopy)
{
    const FString Name = bIsCanopy ? TEXT("Canopy") : TEXT("Drift");
    return FText::FromString(Title().ToString() + TEXT(" - ") + Name);
}

ARixeTrial::ARixeTrial()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
}

void ARixeTrial::Build()
{
	if (bDedicated) return; // baked authored world geometry, never spawn prototype above it
	for (auto& B : Blocks) if (B.IsValid()) B->Destroy();
	Blocks.Reset();
	auto* Mesh = LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
	auto Material = [](const TCHAR* Name)
	{
		return LoadObject<UMaterialInterface>(nullptr,*FString::Printf(TEXT("/Game/Rixe/Materials/MI_Rixe_%s.MI_Rixe_%s"),Name,Name));
	};
	auto* Floor = Material(TEXT("Floor"));
	auto* Gold = Material(TEXT("Gold"));
	auto* Blue = Material(TEXT("Blue"));
	auto* Red = Material(TEXT("Red"));
	auto* Wall = Material(TEXT("Wall"));
	auto Box = [&](FVector P, FVector Size, UMaterialInterface* Mat, bool bRunnable=false)
	{
		auto* A = GetWorld()->SpawnActor<AStaticMeshActor>(Trial::Origin+P,FRotator::ZeroRotator);
		if (!A || !Mesh) return;
		Blocks.Add(A);
		if (bRunnable) A->Tags.AddUnique(TEXT("RixeTrialWallRun"));
		auto* C = A->GetStaticMeshComponent();
		C->SetMobility(EComponentMobility::Movable);
		C->SetStaticMesh(Mesh);
		C->SetWorldScale3D(Size/100);
		C->SetMaterial(0,Mat);
		C->SetCollisionProfileName(TEXT("BlockAll"));
		C->SetCastShadow(false);
	};
	if (bCanopy)
	{
		// Original broad terrace course, with open lower and raised side lines between gates.
		for (int32 I=0; I<=8; ++I)
		{
			const double X=Trial::CourseStep(true)*I, Y=Trial::Lane(I,true), Z=Trial::Height(I,true);
			const double R=Trial::Radius(bHard,true);
			Box({X,0,Z-45},{1600,1800,90},Floor);
			for (int32 Side : {-1,1})
			{
				Box({X,Side*870.0,Z+34},{1600,60,68},Wall);
				// Alternating open terraces leave the direct ground-level route available.
				const double Outer=Side*710;
				if (I>0 && I<8 && ((I+Side+8)%2==0))
				{
					Box({X-510,Outer,Z+42},{420,290,84},Red);
					Box({X-75,Outer,Z+85},{440,290,170},Wall);
					Box({X+360,Outer,Z+42},{420,290,84},Red);
				}
				// Sparse tall structure at the edges, visually distinct from Drift's small gates.
				if (I%2==0) Box({X+430,Side*840.0,Z+390},{160,100,780},Wall);
				if (I>0 && I<8 && ((I+Side+8)%2==0)) Box({X,Side*855.0,Z+190},{850,70,380},Wall,true);
			}
			if (I%2==0) Box({X+430,0,Z+795},{150,1780,38},Red);
			if (!I) continue;
			for (int32 Side : {-1,1}) Box({X,Y+Side*R,Z+195},{45,25,390},Gold);
			Box({X,Y,Z+400},{45,2*R+25,20},I==8 ? Gold : Red);
			Box({X,Y,Z+1},{110,I==8 ? 1760. : 2*R,2},Gold);
			// Optional low obstacle; wide unobstructed alternatives on either side.
			if (I%2==0) Box({X-360,Y,Z+34},{75,180,68},Blue);
		}
		return;
	}
	for (int32 I=0; I<=FTrialRun::Gates; ++I)
	{
		const double X=Trial::Step*I, Y=Trial::Lane(I), Z=Trial::Height(I), R=Trial::Radius(bHard);
		// Keep a landing before each hurdle. Expert gaps precede the other gates.
		const double TrialGap = bHard && I%2 ? 110 : 0;
		Box({X+TrialGap/2,0,Z-45},{Trial::Step-TrialGap,960,90},Floor);
		if (!I) continue;
		auto* Paint = I==FTrialRun::Gates ? Gold : Blue;
		for (int32 Side : {-1,1})
		{
			const double Edge = Y+Side*R;
			// No full-width slalom wall: the central marker and side paths are all legal.
			if (I%2==0) Box({X-140,Side*430.0,Z+130},{500,45,260},Paint,true);
			Box({X,Edge+Side*10,Z+170},{32,20,340},Gold);
		}
		Box({X,Y,Z+350},{32,2*R+40,20},Gold);
		Box({X,Y,Z+1},{90,I==FTrialRun::Gates ? 940. : 2*R,2},Gold);
		if (I==2 || I==4) Box({X-315,0,Z+33},{55,330,66},Blue);
	}
}

FString ARixeTrial::RecordPath() const
{
	const auto* Profile = GetGameInstance()->GetSubsystem<URixeLocalProfileSubsystem>();
	FGuid Id;
	const FString Prefix = Profile && FGuid::ParseExact(Profile->GetLocalId(),EGuidFormats::Digits,Id) ?
		Id.ToString(EGuidFormats::Digits) : TEXT("Guest");
	return FPaths::ProjectSavedDir() / (Prefix + TEXT("-") + (bDedicated ? (bCanopy ? TEXT("Canopy-v3-open-move2.txt") : TEXT("Drift-v3-open-move2.txt")) : ((bCanopy ? TEXT("Canopy-v2-flow-") : TEXT("Drift-v2-flow-")) + FString(bHard ? TEXT("hard-move2.txt") : TEXT("easy-move2.txt")))));
}

void ARixeTrial::ResetRun()
{
	auto* PC = GetWorld()->GetFirstPlayerController();
	auto* C = PC ? PC->GetCharacter() : nullptr;
	if (!C) return;
	Parkour.ResetContact();
	C->GetCharacterMovement()->StopMovementImmediately();
	C->SetActorLocationAndRotation((bDedicated ? FVector(0,0,105) : Trial::Origin+FVector(0,0,100)),FRotator::ZeroRotator,false,nullptr,ETeleportType::TeleportPhysics);
	PC->SetControlRotation(FRotator::ZeroRotator);
	C->SetCanBeDamaged(false);
	Run = {};
	Run.bCanopy = bCanopy;
	Run.bDedicated = bDedicated;
	Run.Previous = C->GetActorLocation()-(bDedicated ? FVector::ZeroVector : Trial::Origin);

	Best = 0;
	FString Saved;
	bool Large = false;
	if (RixeSaveFile::ReadText(RecordPath(),64,Saved,Large) && (!LexTryParseString(Best,*Saved) || !FMath::IsFinite(Best) || Best<0))
		Best = 0;
	bSaveFailed = false;
	Run.Start = FPlatformTime::Seconds();
}

void ARixeTrial::BeginPlay()
{
	Super::BeginPlay();
	bDedicated=Dedicated(GetWorld());
	if (bDedicated)
    {
        bCanopy=CanopyWorld(GetWorld());
        bChill=GetWorld()->URL.HasOption(TEXT("RixeTrialChill"));
    }
	Build();
	ResetRun();
	GetWorld()->GetGameState<ARixeGameState>()->OnOfficialStart.AddWeakLambda(this,[this]()
	{
		bOfficial = true;
		ResetRun();
	});
	if (auto* V = GetWorld()->GetGameViewport())
	{
		Overlay = SNew(SBox).Visibility(EVisibility::HitTestInvisible).HAlign(HAlign_Left).VAlign(VAlign_Center)
			.Padding(20)[SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(FLinearColor(.012f,.026f,.05f,.82f)).Padding(14)
			[SAssignNew(Hud,STextBlock).ColorAndOpacity(FLinearColor(.8f,.96f,1)).Font(FCoreStyle::GetDefaultFontStyle("Bold",12))]];
		V->AddViewportWidgetContent(Overlay.ToSharedRef(),20);
	}
	Tracks.Add(TEXT("Drift"));
	PlayTrack();
}

void ARixeTrial::EndPlay(const EEndPlayReason::Type Reason)
{
	Parkour.Restore();
	if (Player) Player->Stop();
	if (Overlay && GetWorld()->GetGameViewport()) GetWorld()->GetGameViewport()->RemoveViewportWidgetContent(Overlay.ToSharedRef());
	Super::EndPlay(Reason);
}

namespace Trial
{
    // These are the game's existing combat-only actions. Movement, jump, crouch,
    // look, sprint and menu bindings remain intact (including remapped keys).
    bool CombatAction(const UInputAction* Action)
    {
        if(!Action) return false;
        static const TSet<FName> Names={TEXT("IA_Shoot"),TEXT("IA_SwapWeapon"),TEXT("IA_Aim"),TEXT("IA_Reload"),TEXT("IA_Weapon1"),TEXT("IA_Weapon2")};
        return Names.Contains(Action->GetFName());
    }
    int32 StripCombatBindings(UInputComponent* Component)
    {
        auto* Input=Cast<UEnhancedInputComponent>(Component);
        if(!Input) return 0;
        TArray<uint32> Handles;
        for(const auto& Binding: Input->GetActionEventBindings())
            if(Binding && CombatAction(Binding->GetAction())) Handles.Add(Binding->GetHandle());
        for(uint32 Handle:Handles) Input->RemoveBindingByHandle(Handle);
        return Handles.Num();
    }
    void KeepUnarmed(APlayerController* PC, ACharacter* C)
    {
        if(!PC || !C || !ARixeTrial::Enabled(C->GetWorld()) || !PC->IsLocalController()) return;
        const FArrayProperty* Owned=RixeReflect::Find<FArrayProperty>(C,TEXT("Owned Weapons"));
        const FObjectPropertyBase* Inner=Owned?CastField<FObjectPropertyBase>(Owned->Inner):nullptr;
        const FObjectPropertyBase* Current=RixeReflect::Find<FObjectPropertyBase>(C,TEXT("Current Weapon"));
        TArray<AActor*> Items;
        if(Inner)
        {
            FScriptArrayHelper_InContainer List(Owned,C);
            for(int32 I=0;I<List.Num();++I) if(auto* A=Cast<AActor>(Inner->GetObjectPropertyValue(List.GetRawPtr(I)))) Items.AddUnique(A);
            if(List.Num()) List.EmptyValues();
        }
        if(Current)
        {
            if(auto* A=Cast<AActor>(Current->GetObjectPropertyValue_InContainer(C))) Items.AddUnique(A);
            Current->SetObjectPropertyValue_InContainer(C,nullptr);
        }
        if(const auto* Firing=RixeReflect::Find<FBoolProperty>(C,TEXT("bFiringRep"))) Firing->SetPropertyValue_InContainer(C,false);
        if(const auto* Held=RixeReflect::Find<FIntProperty>(C,TEXT("RixeWeaponIdxRep"))) Held->SetPropertyValue_InContainer(C,INDEX_NONE);
        for(AActor* Item:Items) if(IsValid(Item) && Item!=C){Item->SetActorHiddenInGame(true);Item->SetActorEnableCollision(false);Item->Destroy();}
        const int32 Removed=StripCombatBindings(C->InputComponent)+StripCombatBindings(PC->InputComponent);
        // The native first-person weapon arms are rigged for a gun. Hide that
        // presentation only; keep the character body, camera and movement.
        if(const auto* Field=RixeReflect::Find<FObjectPropertyBase>(C,TEXT("FirstPersonMesh")))
            if(auto* Arms=Cast<USkeletalMeshComponent>(Field->GetObjectPropertyValue_InContainer(C)); Arms && Arms!=C->GetMesh()) Arms->SetVisibility(false,true);
        // Hide combat-only widgets, not the pause/settings/menu or parkour overlay.
        TArray<UUserWidget*> Widgets;
        UWidgetBlueprintLibrary::GetAllWidgetsOfClass(C->GetWorld(),Widgets,UUserWidget::StaticClass(),true);
        int32 HudHidden=0;
        for(auto* W:Widgets)
        {
            if(!W) continue;
            const FName Name=W->GetClass()->GetFName();
            if((Name==TEXT("WBP_RixeHUD_C") || Name==TEXT("UI_ShooterBulletCounter_C") || Name==TEXT("RixeCrosshairWidget")) && W->GetVisibility()!=ESlateVisibility::Collapsed)
            {W->SetVisibility(ESlateVisibility::Collapsed);++HudHidden;}
        }
        if(Items.Num() || Removed || HudHidden) UE_LOG(LogTemp,Display,TEXT("TrialUnarmed cleared=%d combatBindings=%d hudHidden=%d"),Items.Num(),Removed,HudHidden);
    }
}

void ARixeTrial::Tick(float Delta)
{
	Super::Tick(Delta);
	auto* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || !PC->GetCharacter()) return;
	// The controller/pawn may have been replaced by the common warm-up respawn.
    // Run once immediately for each new pawn, then every 0.25s to catch deferred BP setup.
    static TWeakObjectPtr<ACharacter> LastUnarmedPawn;
    static double LastUnarmedCheck=-1.;
    const double UnarmedNow=FPlatformTime::Seconds();
    if(LastUnarmedPawn.Get()!=PC->GetCharacter() || UnarmedNow-LastUnarmedCheck>.25)
    {
        LastUnarmedPawn=PC->GetCharacter();LastUnarmedCheck=UnarmedNow;
        Trial::KeepUnarmed(PC,PC->GetCharacter());
    }
    UpdateMusic(PC);
    Parkour.Update(PC->GetCharacter(),Delta,Enabled(GetWorld()));
	if (PC->WasInputKeyJustPressed(EKeys::F5))
	{
		if (bDedicated)
		{
			UGameplayStatics::OpenLevel(this,bCanopy ? FName(TEXT("/Game/Rixe/Maps/Lvl_RixeTrialDrift")) :
				FName(TEXT("/Game/Rixe/Maps/Lvl_RixeTrialCanopy")),true,bChill ? TEXT("RixeTrial?RixeTrialChill") : TEXT("RixeTrial"));
			return;
		}
		bCanopy = !bCanopy;
		Build();
		ResetRun();
	}
	// Mode change is local and permitted after the initial common eight-second warm-up.
    // Entering exploration does not teleport or record. Starting a timed run resets to start.
    if (bDedicated && bOfficial && PC->WasInputKeyJustPressed(EKeys::F9))
    {
        bChill = !bChill;
        if (bChill) { Run={}; Run.bDedicated=true; Run.bCanopy=bCanopy; bSaveFailed=false; }
        else ResetRun();
    }
    if (!bDedicated && PC->WasInputKeyJustPressed(EKeys::F6))
	{
		bHard = !bHard;
		Build();
		ResetRun();
	}
	if (PC->WasInputKeyJustPressed(EKeys::BackSpace)) ResetRun();
	const FVector P = PC->GetCharacter()->GetActorLocation()-(bDedicated ? FVector::ZeroVector : Trial::Origin);
	if (!bOfficial)
	{
		if (P.Z < (bDedicated ? -2000. : 30.)) ResetRun();
	}
	else if (!bChill && !Run.Finished() && !Run.bInvalid)
	{
		Run.Sample(P,FPlatformTime::Seconds(),Delta,bHard);
		if (Run.Finished() && (Best<=0 || Run.Time<Best))
		{
			bSaveFailed = !RixeSaveFile::WriteText(RecordPath(),FString::Printf(TEXT("%.9f"),Run.Time));
			if (!bSaveFailed) Best = Run.Time;
		}
	}
	if (P.Z < (bDedicated ? -2000. : -60.))
	{
		PC->GetCharacter()->GetCharacterMovement()->StopMovementImmediately();
		PC->GetCharacter()->SetActorLocation(bDedicated ? FVector(0,0,105) : Trial::Origin+FVector(0,0,100));
	}
	RefreshHud();
#if WITH_DEV_AUTOMATION_TESTS
    if(FParse::Param(FCommandLine::Get(),TEXT("TrialUnarmedSmoke")) && bOfficial && bDedicated)
    {
        static TWeakObjectPtr<ARixeTrial> SmokeUnarmedOwner;
        static double SmokeUnarmedAt=0.;static FVector SmokeUnarmedStart;
        static bool Injected=false;
        const double Now=FPlatformTime::Seconds();auto* C=PC->GetCharacter();
        if(SmokeUnarmedOwner.Get()!=this){SmokeUnarmedOwner=this;SmokeUnarmedAt=Now;SmokeUnarmedStart=C->GetActorLocation();Injected=false;}
        C->AddMovementInput(FVector(1,0,0),1,true);
        if(!Injected && Now-SmokeUnarmedAt>.25)
        {
            Injected=true;
            if(auto* Input=Cast<UEnhancedPlayerInput>(PC->PlayerInput))
                for(const TCHAR* Path:{TEXT("/Game/Variant_Shooter/Input/Actions/IA_Shoot.IA_Shoot"),TEXT("/Game/Rixe/Input/IA_Reload.IA_Reload"),TEXT("/Game/Rixe/Input/IA_Weapon1.IA_Weapon1")})
                    if(auto* Action=LoadObject<UInputAction>(nullptr,Path)) Input->InjectInputForAction(Action,FInputActionValue(true));
        }
        if(Now-SmokeUnarmedAt>1.5)
        {
            const auto* Owned=RixeReflect::Find<FArrayProperty>(C,TEXT("Owned Weapons"));
            const auto* Current=RixeReflect::Find<FObjectPropertyBase>(C,TEXT("Current Weapon"));
            const int32 Count=Owned?FScriptArrayHelper_InContainer(Owned,C).Num():-1;
            const bool HasCurrent=!Current || Current->GetObjectPropertyValue_InContainer(C)!=nullptr;
            UClass* Base=LoadClass<AActor>(nullptr,TEXT("/Game/Variant_Shooter/Blueprints/Pickups/BP_ShooterWeaponBase.BP_ShooterWeaponBase_C"));
            TArray<AActor*> WorldWeapons;if(Base) UGameplayStatics::GetAllActorsOfClass(GetWorld(),Base,WorldWeapons);
            TArray<UUserWidget*> Widgets;UWidgetBlueprintLibrary::GetAllWidgetsOfClass(GetWorld(),Widgets,UUserWidget::StaticClass(),true);
            int32 CombatVisible=0;for(auto* W:Widgets)if(W && (W->GetClass()->GetFName()==TEXT("WBP_RixeHUD_C") || W->GetClass()->GetFName()==TEXT("UI_ShooterBulletCounter_C") || W->GetClass()->GetFName()==TEXT("RixeCrosshairWidget")) && W->IsVisible()) ++CombatVisible;
            int32 CombatBindings=0;for(UInputComponent* Component:{C->InputComponent.Get(),PC->InputComponent.Get()})if(auto* Input=Cast<UEnhancedInputComponent>(Component))for(const auto& Binding:Input->GetActionEventBindings())if(Binding && Trial::CombatAction(Binding->GetAction()))++CombatBindings;
            const bool Moved=FVector::Dist2D(C->GetActorLocation(),SmokeUnarmedStart)>100.;
            const bool Passed=Injected && Base && Count==0 && !HasCurrent && WorldWeapons.IsEmpty() && CombatVisible==0 && CombatBindings==0 && Moved;
            UE_LOG(LogTemp,Display,TEXT("TrialUnarmedSmoke %s inventory=%d current=%d actors=%d combatHud=%d combatBindings=%d moved=%d"),Passed?TEXT("PASS"):TEXT("FAIL"),Count,HasCurrent,WorldWeapons.Num(),CombatVisible,CombatBindings,Moved);
            FPlatformMisc::RequestExit(false);return;
        }
    }
    // Controlled physics fixtures on the actual Drift map, in exploration only. Teleports
    // position a test pawn for each independent mechanic, never a timed run or record.
    if (FParse::Param(FCommandLine::Get(),TEXT("TrialMovementSmoke")) && bOfficial && bDedicated && !bCanopy)
    {
        auto* C=PC->GetCharacter(); auto* M=Cast<URixeCharacterMovement>(C->GetCharacterMovement());
        if(!bChill || !M){UE_LOG(LogTemp,Error,TEXT("MovementFixture FAIL requires solo exploration"));FPlatformMisc::RequestExit(false);return;}
        static TWeakObjectPtr<ARixeTrial> FixtureOwner;
        static int32 Stage=0;
        static double At=0.;
        static bool SeenSlide=false,SeenMantle=false;
        const double Now=FPlatformTime::Seconds();
        if(FixtureOwner.Get()!=this){FixtureOwner=this;Stage=0;At=Now;SeenSlide=false;SeenMantle=false;}
        const auto Advance=[&](int32 S){Stage=S;At=Now;};
        const auto Fail=[&](const TCHAR* Why){UE_LOG(LogTemp,Error,TEXT("MovementFixture FAIL stage=%d %s p=%s v=%s"),Stage,Why,*C->GetActorLocation().ToString(),*M->Velocity.ToString());FPlatformMisc::RequestExit(false);};
        const auto Place=[&](FVector Pos){C->StopJumping();C->UnCrouch();Parkour.ResetContact();M->StopMovementImmediately();C->SetActorLocationAndRotation(Pos,FRotator::ZeroRotator,false,nullptr,ETeleportType::TeleportPhysics);PC->SetControlRotation(FRotator::ZeroRotator);};
        const double Half=C->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
        if(Stage==0)
        {
            Place(FVector(7100,3780,120+Half+10)); M->SetMovementMode(MOVE_Falling);
            C->LaunchCharacter(FVector(1000,0,180),true,true);Advance(1);return;
        }
        if(Stage==1)
        {
            C->AddMovementInput(FVector(1,0,0),1,true);
            if(Parkour.Contact.bActive && Now-At>.1)
            {
                UE_LOG(LogTemp,Display,TEXT("MovementFixture WALLRUN contact=%s speed=%.1f gravity=%.3f"),*Parkour.Contact.LastNormal.ToString(),M->Velocity.Size2D(),M->GravityScale);
                auto* Input=Cast<UEnhancedPlayerInput>(PC->PlayerInput);
                auto* JumpAction=LoadObject<UInputAction>(nullptr,TEXT("/Game/Input/Actions/IA_Jump.IA_Jump"));
                if(!Input || !JumpAction){Fail(TEXT("jump action unavailable"));return;}
                Input->InjectInputForAction(JumpAction,FInputActionValue(true));Advance(2);
            }
            else if(Now-At>1.) Fail(TEXT("no genuine wall trace contact"));return;
        }
        if(Stage==2)
        {
            if(M->Velocity.Y < -200 && M->Velocity.Z>250)
            {
                UE_LOG(LogTemp,Display,TEXT("MovementFixture WALLJUMP v=%s"),*M->Velocity.ToString());C->StopJumping();
                Place(FVector(9800,-2900,-120+Half+2));M->SetMovementMode(MOVE_Walking);M->RixeSetMoveInputs(true,false,false,1.f,.2f);Advance(3);
            }
            else if(Now-At>.6) Fail(TEXT("wall jump did not produce outward impulse"));return;
        }
        if(Stage==3)
        {
            M->RixeSetMoveInputs(true,false,false,1.f,.2f);C->AddMovementInput(FVector(1,0,0),1,true);
            if(M->Velocity.Size2D()>=750 && C->GetActorLocation().X<10220){C->Crouch();Advance(4);}
            else if(Now-At>2. || C->GetActorLocation().X>=10220) Fail(TEXT("slide setup failed"));return;
        }
        if(Stage==4)
        {
            C->AddMovementInput(FVector(1,0,0),1,true);
            if(M->bRixeSliding && !SeenSlide){SeenSlide=true;UE_LOG(LogTemp,Display,TEXT("MovementFixture SLIDE speed=%.1f capsuleHeight=%.1f"),M->Velocity.Size2D(),2*C->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());}
            if(SeenSlide && C->GetActorLocation().X>10800)
            {
                UE_LOG(LogTemp,Display,TEXT("MovementFixture DUCT traversed p=%s"),*C->GetActorLocation().ToString());C->UnCrouch();Advance(5);
            }
            else if(Now-At>4.) Fail(TEXT("actual duct crossing failed"));return;
        }
        if(Stage==5)
        {
            if(M->IsCrouching()){if(Now-At>1.)Fail(TEXT("unable to stand after duct"));return;}
            Place(FVector(19425,-2900,-120+Half+2));M->SetMovementMode(MOVE_Walking);M->RixeSetMoveInputs(false,false,false,1.f,.2f);Advance(6);return;
        }
        if(Stage==6)
        {
            C->AddMovementInput(FVector(1,0,0),1,true);
            if(Now-At>.08){C->Jump();Advance(7);}return;
        }
        if(Stage==7)
        {
            C->AddMovementInput(FVector(1,0,0),1,true);
            if(M->RixeIsMantling() && !SeenMantle){SeenMantle=true;UE_LOG(LogTemp,Display,TEXT("MovementFixture MANTLE entered"));C->StopJumping();}
            if(SeenMantle && !M->RixeIsMantling() && C->GetActorLocation().X>19500 && C->GetActorLocation().Z>Half-10){UE_LOG(LogTemp,Display,TEXT("MovementFixture PASS real wallrun/walljump/slide/duct/mantle, no timed record"));FPlatformMisc::RequestExit(false);}
            else if(Now-At>3.) Fail(TEXT("mantle not observed on ledge"));return;
        }
    }
    // Development-only real movement smoke; never teleports to finish or sets a record directly.
    if (FParse::Param(FCommandLine::Get(),TEXT("TrialDedicatedSmoke")) && bOfficial && bDedicated)
    {
        static TWeakObjectPtr<ARixeTrial> SmokeOwner;
        static int32 Waypoint=0;
        static double LastReport=-1.;
        if(SmokeOwner.Get()!=this){SmokeOwner=this;Waypoint=0;LastReport=-1.;}
        const TArray<FVector> Route = bCanopy ? TArray<FVector>{
            {4000,0,0},{6600,3500,0},{6600,9000,0},{12500,9000,0},{18500,9000,0},
            {24000,9000,0},{28000,8000,0},{29500,8000,0},{29500,6500,0},{33000,6500,0}} : TArray<FVector>{{38000,0,0}};
        if(Run.Time-LastReport>=5. || Run.bInvalid || Run.Finished())
        {
            LastReport=Run.Time;
            UE_LOG(LogTemp,Display,TEXT("DedicatedTrialSmoke map=%s t=%.3f p=%s point=%d invalid=%d best=%.3f"),bCanopy?TEXT("Canopy"):TEXT("Drift"),Run.Time,*P.ToString(),Waypoint,Run.bInvalid,Best);
        }
        if(Run.bInvalid || Run.Time>120.) {UE_LOG(LogTemp,Error,TEXT("DedicatedTrialSmoke FAIL"));FPlatformMisc::RequestExit(false);return;}
        if(Run.Finished())
        {
            UE_LOG(LogTemp,Display,TEXT("DedicatedTrialSmoke FINISH map=%s record=%.3f"),bCanopy?TEXT("Canopy"):TEXT("Drift"),Best);
            if(!bCanopy) UGameplayStatics::OpenLevel(this,TEXT("/Game/Rixe/Maps/Lvl_RixeTrialCanopy"),true,TEXT("RixeTrial"));
            else {UE_LOG(LogTemp,Display,TEXT("DedicatedTrialSmoke PASS both maps"));FPlatformMisc::RequestExit(false);}
            return;
        }
        if (Waypoint < Route.Num()-1 && FVector::Dist2D(P,Route[Waypoint])<220.) ++Waypoint;
        FVector Dir=Route[FMath::Clamp(Waypoint,0,Route.Num()-1)]-P;Dir.Z=0;
        PC->GetCharacter()->AddMovementInput(Dir.GetSafeNormal(),1.f,true);
    }
    if (FParse::Param(FCommandLine::Get(),TEXT("TrialSmoke")) && bOfficial && !bDedicated)
	{
		auto* C = PC->GetCharacter();
		const double Dist = (Run.Splits.Num()+1)*Trial::CourseStep(bCanopy)-P.X;
		const double Side = Trial::Lane(Run.Splits.Num()+1,bCanopy)-P.Y;
		C->AddMovementInput(FVector(1,FMath::Clamp(Side/240.,-.8,.8),0).GetSafeNormal(),1,true);
		if ((Run.Splits.Num()==1 || Run.Splits.Num()==3) && Dist<515 && Dist>400 && C->CanJump()) C->Jump();
		if (!bCanopy && bHard && Run.Splits.Num()%2==0 && Dist<760 && Dist>660 && C->CanJump()) C->Jump();
		if (bCanopy && Run.Splits.Num()%2==1 && Dist<535 && Dist>425 && C->CanJump()) C->Jump();
		if (int(Run.Time*10)%10==0 || Run.bInvalid || Run.Finished())
			UE_LOG(LogTemp,Display,TEXT("TrialSmoke t=%.3f p=%s gates=%d invalid=%d best=%.3f audio=%d"),Run.Time,*P.ToString(),Run.Splits.Num(),Run.bInvalid,Best,Samples.Num());
		if (Run.Finished() && !bHard && !bCanopy)
		{
			ResetRun();
			UE_LOG(LogTemp,Display,TEXT("TrialSmoke reload=%.3f"),Best);
			bHard=true;
			Build();
			ResetRun();
		}
		else if (Run.Finished() && bHard && !bCanopy)
		{
			bCanopy=true;
			bHard=false;
			Build();
			ResetRun();
			UE_LOG(LogTemp,Display,TEXT("TrialSmoke canopy started"));
		}
		else if (Run.bInvalid || Run.Finished() || Run.Time>45) FPlatformMisc::RequestExit(false);
	}
#endif
}



void ARixeTrial::RefreshHud()
{
	if (!Hud) return;
	using Trial::L;
	const FString Mode = bDedicated ? L(TEXT("Free flow"),TEXT("Libre"),TEXT("自由路线"),TEXT("自由走行")) : bHard ? L(TEXT("Expert"),TEXT("Expert"),TEXT("高手"),TEXT("上級")) : L(TEXT("Easy"),TEXT("Facile"),TEXT("简单"),TEXT("初級"));
    if (bDedicated && bOfficial && bChill)
    {
        const FString Message = FString::Printf(TEXT("%s  |  %s\nF5  %s   F9  %s\n%s\n%s   %.3f s"),
            bCanopy ? TEXT("CANOPY") : TEXT("DRIFT"),
            *L(TEXT("Explore"),TEXT("Exploration"),TEXT("自由探索"),TEXT("自由探索")),
            *L(TEXT("Change map"),TEXT("Changer de carte"),TEXT("切换地图"),TEXT("マップ変更")),
            *L(TEXT("Start timed run"),TEXT("Lancer le chrono"),TEXT("开始计时"),TEXT("タイム計測開始")),
            *L(TEXT("No records in exploration"),TEXT("Aucun record en exploration"),TEXT("探索不记录成绩"),TEXT("探索では記録されません")),
            *L(TEXT("Best"),TEXT("Record"),TEXT("最佳"),TEXT("ベスト")), Best);
        FString Full = Message + TEXT("\n") + L(TEXT("Backspace  Restart   F7  Open WAV   F8  Next"),TEXT("Retour arrière  Repartir   F7  Ouvrir WAV   F8  Suivant"),TEXT("退格键  重来   F7  打开 WAV   F8  下一首"),TEXT("Backspace  リスタート   F7  WAV を開く   F8  次へ"));
        Full += FString::Printf(TEXT("\nP  %s   %d%%"),bPaused ? *L(TEXT("Play"),TEXT("Lire"),TEXT("播放"),TEXT("再生")) : *L(TEXT("Pause"),TEXT("Pause"),TEXT("暂停"),TEXT("一時停止")), FMath::RoundToInt(Volume*100));
        Hud->SetText(FText::FromString(Full));
        return;
    }
	const FString State = !bOfficial ? L(TEXT("Warm-up"),TEXT("Échauffement"),TEXT("热身"),TEXT("準備")) :
		Run.bInvalid ? L(TEXT("Invalid"),TEXT("Invalide"),TEXT("无效"),TEXT("無効")) :
		Run.Finished() ? L(TEXT("Finish"),TEXT("Arrivée"),TEXT("完成"),TEXT("ゴール")) :
		L(TEXT("Sectors"),TEXT("Secteurs"),TEXT("门"),TEXT("ゲート"));
	FString Text = FString::Printf(TEXT("%s   F5  /  %s%s\n%s   %d/%d     %.3f s\n%s   %.3f s\n"),
		bCanopy ? TEXT("CANOPY") : TEXT("DRIFT"),*Mode,bDedicated ? TEXT("") : TEXT("    F6"),*State,Run.Splits.Num(),Run.GateCount(),Run.Time,*L(TEXT("Best"),TEXT("Record"),TEXT("最佳"),TEXT("ベスト")),Best);
	for (int32 I=0;I<Run.Splits.Num();++I) Text+=FString::Printf(TEXT("%02d    %.3f s\n"),I+1,Run.Splits[I]);
	if (bSaveFailed) Text+=L(TEXT("Save failed\n"),TEXT("Échec sauvegarde\n"),TEXT("保存失败\n"),TEXT("保存失敗\n"));
	Text+=L(TEXT("Backspace  Retry\nF7  Open WAV   F8  Next"),TEXT("Retour arrière  Réessayer\nF7  Ouvrir WAV   F8  Suivant"),TEXT("退格键  重试\nF7  打开 WAV   F8  下一首"),TEXT("Backspace  リトライ\nF7  WAV を開く   F8  次へ"));
	Text+=FString::Printf(TEXT("\nP  %s    ↓ −   %d%%   ↑ +\n%s"),bBusy ? TEXT("…") : bError ?
		*L(TEXT("Unavailable"),TEXT("Indisponible"),TEXT("不可用"),TEXT("再生不可")) : bPaused ?
		*L(TEXT("Play"),TEXT("Lire"),TEXT("播放"),TEXT("再生")) : *L(TEXT("Pause"),TEXT("Pause"),TEXT("暂停"),TEXT("一時停止")),
		FMath::RoundToInt(Volume*100),*FPaths::GetCleanFilename(Tracks[Track]).Left(28));
    if (bDedicated && bOfficial) Text += TEXT("\nF9  ") + L(TEXT("Explore"),TEXT("Exploration"),TEXT("自由探索"),TEXT("自由探索"));
	Hud->SetText(FText::FromString(Text));
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FTrialRunTest,"RIXE.Trial.Run",EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FTrialRunTest::RunTest(const FString&)
{
	for (int32 Hz : {30,60,144})
	{
		FTrialRun R;
		R.Start=8;
		R.Previous=FVector(0,0,150);
		for (int32 Frame=0;Frame<=11*Hz;++Frame)
		{
			const double T=double(Frame)/Hz, X=600*T;
			const int32 I=FMath::FloorToInt(X/Trial::Step);
			R.Sample({X,FMath::Lerp(Trial::Lane(I),Trial::Lane(I+1),X/Trial::Step-I),150},8+T,1./Hz,false);
		}
		TestTrue(TEXT("Interpolated finish without practice, frozen after finish"),R.Finished() && FMath::IsNearlyEqual(R.Time,6250./600,1.e-6));
	}
	// Dedicated finish is a real spatial goal independent of sector markers.
	for (bool Canopy : {false,true})
	{
		FTrialRun Open;
		Open.bDedicated=true; Open.bCanopy=Canopy;
		const FVector Goal=Trial::FinishCenter(Canopy);
		Open.Previous=Goal+FVector(-250,0,0);
		Open.Sample(Goal+FVector(-150,0,0),.05,.05,false);
		TestTrue(TEXT("Direct spatial finish without all sectors"),Open.Finished() && !Open.bInvalid && FMath::IsNearlyEqual(Open.Time,.025,1.e-6));
		FTrialRun Bypass;
		Bypass.bDedicated=true; Bypass.bCanopy=Canopy;
		Bypass.Previous=Goal+FVector(-250,650,0);
		Bypass.Sample(Goal+FVector(-150,650,0),.05,.05,false);
		TestTrue(TEXT("Crossing a sector outside spatial finish does not end run"),!Bypass.Finished() && !Bypass.bInvalid);
	}
	// Independent eight-gate course: interpolation and separate completion criterion.
	for (int32 Hz : {30,60,144})
	{
		FTrialRun R;
		R.bCanopy=true;
		R.Start=8;
		R.Previous=FVector(0,0,150);
		for (int32 Frame=0; Frame<=22*Hz; ++Frame)
		{
			const double T=double(Frame)/Hz, X=600*T;
			const int32 I=FMath::FloorToInt(X/Trial::CourseStep(true));
			const double A=X/Trial::CourseStep(true)-I;
			R.Sample({X,FMath::Lerp(Trial::Lane(I,true),Trial::Lane(I+1,true),A),
				150+FMath::Lerp(Trial::Height(I,true),Trial::Height(I+1,true),A)},8+T,1./Hz,false);
		}
		TestTrue(TEXT("Canopy requires eight gates and independent finish time"),R.Finished() && !R.bInvalid &&
			FMath::IsNearlyEqual(R.Time,12800./600,1.e-6));
	}
	// A route outside the decorative marker is valid.
	FTrialRun Shortcut; Shortcut.Previous={1200,-400,120};
	Shortcut.Sample({1250,-400,120},.05,.05,false);
	TestTrue(TEXT("A legal side route crosses timing sector without passing through the marker"),!Shortcut.bInvalid && Shortcut.Splits.Num()==1);
	FTrialRun Backtrack; Backtrack.Previous={1200,0,120};
	Backtrack.Sample({1250,0,120},.05,.05,false);
	Backtrack.Sample({1210,0,120},.1,.05,false);
	Backtrack.Sample({1260,0,120},.15,.05,false);
	TestTrue(TEXT("Backtracking is valid and does not add a duplicate split"),!Backtrack.bInvalid && Backtrack.Splits.Num()==1);
	for (FVector P : {FVector(2500,0,120),FVector(0,0,-1),FVector(400,0,100)})
	{
		FTrialRun R;
		R.Sample(P,.05,.05,false);
		TestTrue(TEXT("Reject fall or implausible teleport"),R.bInvalid);
	}
	return true;
}
#endif
