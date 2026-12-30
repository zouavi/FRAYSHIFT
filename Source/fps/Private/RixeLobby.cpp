#include "RixeLobby.h"
#include "RixeGraphicsPresets.h"
#include "RixeGameSession.h"
#include "RixeGunGameDirector.h"
#include "RixeLocalProfileSubsystem.h"
#include "RixePrivateCodeSubsystem.h"
#include "Animation/AnimSequence.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Engine/DirectionalLight.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/PackageName.h"
#include "Net/UnrealNetwork.h"
#include "UObject/ConstructorHelpers.h"

void ARixeLobbyMember::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ARixeLobbyMember, bLobbyReady);
	DOREPLIFETIME(ARixeLobbyMember, bLobbyHost);
}

void ARixeLobbyMember::ServerSetReady_Implementation(bool bValue, int32 ChoiceRevision)
{
	const auto* State = GetWorld()->GetGameState<ARixeLobbyState>();
	if (!State || State->bLaunching || bLobbyReady == bValue || (bValue && ChoiceRevision != State->PlaylistRevision)) return;
	bLobbyReady = bValue;
	ForceNetUpdate();
}

namespace RixeLobby
{
	// Depot and Arena ship with level actors that run independently of GameMode.
	// Remove only the runtime copies, before the world's BeginPlay dispatch.
	static void RemoveMatchActors(UWorld* World)
	{
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			const FName Type = It->GetClass()->GetFName();
			if (Type == TEXT("BP_RixeMatchRules_C") || Type == TEXT("BP_RixeBotDirector_C"))
				It->Destroy();
		}
	}
}

void ARixeLobbyState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ARixeLobbyState, bLaunching);
	DOREPLIFETIME(ARixeLobbyState, bGunGame);
	DOREPLIFETIME(ARixeLobbyState, bAutoRotation);
	DOREPLIFETIME(ARixeLobbyState, PlaylistRevision);
	DOREPLIFETIME(ARixeLobbyState, NextMapPackage);
}

void ARixeLobbyState::HandleBeginPlay()
{
	RixeLobby::RemoveMatchActors(GetWorld());
	Super::HandleBeginPlay();
}

void ARixeLobbyState::OnRep_ReplicatedHasBegunPlay()
{
	RixeLobby::RemoveMatchActors(GetWorld());
	Super::OnRep_ReplicatedHasBegunPlay();
}

FString ARixeLobbyState::MapPackage() const
{
	// Read the level actually loaded by the network, never the client's last menu choice.
	const FString Name = UGameplayStatics::GetCurrentLevelName(this, true);
	if (Name == TEXT("Lvl_RixeDepot")) return TEXT("/Game/Rixe/Maps/Lvl_RixeDepot");
	if (Name == TEXT("Lvl_ArenaShooter")) return TEXT("/Game/Variant_Shooter/Lvl_ArenaShooter");
	return FString();
}

ARixeLobbyMode::ARixeLobbyMode()
{
	GameSessionClass = ARixeGameSession::StaticClass();
	GameStateClass = ARixeLobbyState::StaticClass();
	PlayerStateClass = ARixeLobbyMember::StaticClass();
	DefaultPawnClass = nullptr;
	HUDClass = nullptr;
	bUseSeamlessTravel = true;
}

void ARixeLobbyMode::InitGame(const FString& MapName, const FString& Options, FString& Error)
{
	Super::InitGame(MapName, Options, Error);
	if (!Cast<ARixeGameSession>(GameSession))
	{
		Error = NSLOCTEXT("RixeLobby", "LabelPrivateSessionUnavailable299", "Session privée indisponible").ToString();
		return;
	}
	// The existing controller owns the menu, including loadout and settings.
	if (auto* Controller = LoadClass<APlayerController>(nullptr,
		TEXT("/Game/Variant_Shooter/Blueprints/BP_ShooterPlayerController.BP_ShooterPlayerController_C")))
		PlayerControllerClass = Controller;
	else
		Error = NSLOCTEXT("RixeLobby", "LabelLobbyControllerUnavailable300", "Contrôleur du salon indisponible").ToString();
	if (!UGameplayStatics::HasOption(Options, TEXT("RixeLobbyReturn")))
		GetGameInstance()->GetSubsystem<URixePrivateCodeSubsystem>()->BeginPrivateLobby();
}

void ARixeLobbyMode::InitGameState()
{
	Super::InitGameState();
	auto* State = GetGameState<ARixeLobbyState>();
	bManualGunGame = FRixeGunGameNames::IsRequested(OptionsString);
	State->bGunGame = bManualGunGame;
	if (UGameplayStatics::HasOption(OptionsString, TEXT("RixeLobbyReturn")))
		GetGameInstance()->GetSubsystem<URixePrivateCodeSubsystem>()->RecordPlaylist({State->MapPackage(), bManualGunGame});
	RefreshPlaylist();
}

FString ARixeLobbyMode::MatchUrl(const FString& MapPackage, bool bGunGame)
{
	return MapPackage + TEXT("?listen?RixeLobbyMatch") + FRixeGunGameNames::UrlOption(bGunGame);
}

FString ARixeLobbyMode::ReturnUrl(const FString& MapPackage, bool bGunGame)
{
	return MapPackage + TEXT("?listen?game=/Script/fps.RixeLobbyMode?RixeLobbyReturn") + FRixeGunGameNames::UrlOption(bGunGame);
}

void ARixeLobbyMode::StartPlay()
{
	Super::StartPlay();
	if (GetWorld()->URL.HasOption(TEXT("RixeLobbyReturn"))) return;
	auto* Codes = GetGameInstance()->GetSubsystem<URixePrivateCodeSubsystem>();
	Codes->CreateConnectCode(60, URixePrivateCodeSubsystem::DefaultGuestSeats, FString());
}

void ARixeLobbyMode::GenericPlayerInitialization(AController* NewPlayer)
{
	Super::GenericPlayerInitialization(NewPlayer);
	if (auto* Member = NewPlayer->GetPlayerState<ARixeLobbyMember>())
	{
		Member->bLobbyHost = NewPlayer->IsLocalController();
		Member->bLobbyReady = false;
		if (Member->bLobbyHost && !GetWorld()->URL.HasOption(TEXT("RixeLobbyReturn"))) Member->SetPlayerName(URixeLocalProfileSubsystem::MakeMatchAlias());
	}
}

void ARixeLobbyMode::RefreshPlaylist()
{
	auto* State = GetGameState<ARixeLobbyState>();
	auto* Codes = GetGameInstance()->GetSubsystem<URixePrivateCodeSubsystem>();
	if (!State || !Codes) return;
	State->bAutoRotation = Codes->RotationEnabled();
	State->NextMapPackage = State->MapPackage();
	State->bGunGame = bManualGunGame;
	if (State->bAutoRotation && !Codes->RecentPlaylist().IsEmpty())
	{
		TArray<FRixePlaylistChoice> Eligible;
		for (const TCHAR* Map : { TEXT("/Game/Variant_Shooter/Lvl_ArenaShooter"), TEXT("/Game/Rixe/Maps/Lvl_RixeDepot") })
			if (FPackageName::DoesPackageExist(Map))
				for (const bool bGun : { false, true }) Eligible.Add({FString(Map), bGun});
		if (const auto Pick = RixePlaylist::Choose(Eligible, Codes->RecentPlaylist()); Pick.IsSet())
		{
			State->NextMapPackage = Pick->MapPackage;
			State->bGunGame = Pick->bGunGame;
		}
	}
	State->ForceNetUpdate();
}

void ARixeLobbyMode::ToggleRotation()
{
	auto* State = GetGameState<ARixeLobbyState>();
	if (!State || State->bLaunching || !HasAuthority()) return;
	auto* Codes = GetGameInstance()->GetSubsystem<URixePrivateCodeSubsystem>();
	if (!Codes) return;
	Codes->SetRotationEnabled(!Codes->RotationEnabled());
	++State->PlaylistRevision;
	for (APlayerState* PS : State->PlayerArray)
		if (auto* Member = Cast<ARixeLobbyMember>(PS)) { Member->bLobbyReady = false; Member->ForceNetUpdate(); }
	RefreshPlaylist();
}

bool ARixeLobbyMode::CanLaunch() const
{
	const auto* State = GetWorld()->GetGameState<ARixeLobbyState>();
	if (!State || State->SelectedMapPackage().IsEmpty()) return false;
	int32 Ready = 0;
	for (const APlayerState* PS : State->PlayerArray)
	{
		const auto* Member = Cast<ARixeLobbyMember>(PS);
		if (Member && Member->bLobbyReady) ++Ready;
	}
	return RixeLobby::CanLaunch(State->PlayerArray.Num(), Ready, State->bLaunching);
}

bool ARixeLobbyMode::Launch()
{
	if (!CanLaunch()) return false;
	// Drop the lobby GameMode override; travel to the displayed selection, keep the net driver and private seats.
	auto* State = GetWorld()->GetGameState<ARixeLobbyState>();
	State->bLaunching = true;
	State->ForceNetUpdate();
	if (!GetWorld()->ServerTravel(MatchUrl(State->SelectedMapPackage(), State->bGunGame), true))
	{
		State->bLaunching = false;
		State->ForceNetUpdate();
		return false;
	}
	return true;
}

ARixeLobbyView::ARixeLobbyView()
{
	PrimaryActorTick.bCanEverTick = true;
	auto* Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("LobbyCamera"));
	SetRootComponent(Camera);
	Camera->SetFieldOfView(66.f);
	Camera->SetConstraintAspectRatio(false);
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> Mesh(
		TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
	static ConstructorHelpers::FObjectFinder<UAnimSequence> Animation(
		TEXT("/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle.MM_Idle"));
	Body = Mesh.Object;
	Idle = Animation.Object;
}

void ARixeLobbyView::FindStage()
{
	// Search from real spawn points. Check the entire slide and favour a long view behind the group.
	double Best = -1;
	UWorld* World = GetWorld();
	FVector Sun = FVector::ZeroVector;
	for (TActorIterator<ADirectionalLight> Light(World); Light; ++Light)
	{
		Sun = -Light->GetActorForwardVector();
		break;
	}
	for (TActorIterator<APlayerStart> It(World); It; ++It)
	{
		FHitResult Floor;
		const FVector P = It->GetActorLocation();
		if (!World->LineTraceSingleByChannel(Floor, P, P - FVector(0,0,350), ECC_Visibility)) continue;
		const FVector Centre = Floor.ImpactPoint + FVector(0,0,100);
		const bool Lit = !Sun.IsNearlyZero() && !World->LineTraceTestByChannel(
			Centre + FVector(0,0,45), Centre + FVector(0,0,45) + Sun * 5000, ECC_Visibility);
		for (int32 I = 0; I < 8; ++I)
		{
			const FVector Axis = FRotator(0, I * 45, 0).Vector();
			const FVector Side = FVector::CrossProduct(FVector::UpVector, Axis);
			FHitResult Hit;
			World->SweepSingleByChannel(Hit, Centre, Centre + Axis * 450, FQuat::Identity,
				ECC_Visibility, FCollisionShape::MakeSphere(55));
			const double Space = Hit.bBlockingHit ? Hit.Distance : 450;
			World->LineTraceSingleByChannel(Hit, Centre, Centre - Axis * 2400, ECC_Visibility);
			const double Depth = Hit.bBlockingHit ? Hit.Distance : 2400;
			const bool Wide = !World->SweepTestByChannel(Centre - Side * 150, Centre + Side * 150,
				FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(48));
			const bool ClearBack = Wide && !World->SweepTestByChannel(Centre - Axis * 210 - Side * 237,
				Centre - Axis * 210 + Side * 141, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(55))
				&& !World->SweepTestByChannel(Centre - Axis * 340 - Side * 340, Centre - Axis * 340 + Side * 232,
					FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(55));
			// Prefer a sunlit face with the existing level light. Never add a studio light.
			const double LightScore = Lit ? 1900. + 1400. * FVector::DotProduct(Axis, Sun) : 0.;
			const double Score = FMath::Min(Space, 440.) + (Space >= 440 && Wide ?
				Depth + (ClearBack ? 1200 : 0) + LightScore : 0.);
			if (Score > Best)
			{
				Best = Score;
				Stage = Floor.ImpactPoint;
				Facing = Axis;
				Distance = FMath::Clamp(Space, 180., 440.);
			}
		}
	}
}

bool ARixeLobbyView::GetBadgePoint(int32 Slot, FVector& Point) const
{
	if (!Models.IsValidIndex(Slot) || !IsValid(Models[Slot])) return false;
	Point = Models[Slot]->GetComponentLocation() + FVector(0,0,204);
	return true;
}

void ARixeLobbyView::UpdateModels(int32 Count)
{
	if (!Body || !Idle) return;
	while (Models.Num() > Count)
		Models.Pop()->DestroyComponent();
	const FVector Side = FVector::CrossProduct(FVector::UpVector, Facing);
	while (Models.Num() < Count)
	{
		const int32 Index = Models.Num();
		const auto Place = RixeLobby::Formation(Index);
		FVector Feet = Stage;
		if (Index)
		{
			Feet += Side * Place.Side - Facing * Place.Depth;
			FHitResult Hit;
			if (GetWorld()->LineTraceSingleByChannel(Hit, Feet + FVector(0,0,100),
				Feet - FVector(0,0,150), ECC_Visibility)) Feet.Z = Hit.ImpactPoint.Z;
		}
		auto* Model = NewObject<USkeletalMeshComponent>(this);
		Model->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Model->SetSkeletalMeshAsset(Body);
		Model->SetAbsolute(true, true, true);
		Model->SetWorldLocationAndRotation(Feet, (Stage + Facing * Distance - Feet).Rotation() + FRotator(0,-90,0));
		Model->RegisterComponent();
		Model->PlayAnimation(Idle, true);
		Model->SetPosition(Index * .31f, false);
		Models.Add(Model);
	}
}

void ARixeLobbyView::BeginPlay()
{
	Super::BeginPlay();
	FindStage();
	Tick(0);
	if (auto* PC = Cast<APlayerController>(GetOwner()))
		PC->SetViewTarget(this);
}

void ARixeLobbyView::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if ((Refresh -= DeltaSeconds) <= 0)
	{
		Refresh = .2f;
		if (auto* Settings = GetGameInstance()->GetSubsystem<URixeGraphicsSubsystem>())
		{
			const auto Preset = Settings->GetActive().Preset;
			bFixed = Preset == ERixeGraphicsPreset::Performance || Preset == ERixeGraphicsPreset::UltraPerformance;
		}
		if (auto* State = GetWorld()->GetGameState<ARixeLobbyState>())
		{
			int32 Count = 0;
			for (const APlayerState* PS : State->PlayerArray)
				if (IsValid(PS) && PS->IsA<ARixeLobbyMember>()) ++Count;
			UpdateModels(Count);
			RefreshPanel();
		}
	}
	const FVector Side = FVector::CrossProduct(FVector::UpVector, Facing);
	const FVector Eye = Stage + Facing * Distance + Side * Motion.Slide(DeltaSeconds, bFixed) + FVector(0,0,124);
	const FVector Target = Stage + Side * 28 + FVector(0,0,125);
	SetActorLocationAndRotation(Eye, (Target - Eye).Rotation());
}
