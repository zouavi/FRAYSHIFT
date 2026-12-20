#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/GameStateBase.h"
#include "RixePlayerState.h"
#include "RixeLobbyMotion.h"
#include "RixeLobby.generated.h"

UCLASS()
class FPS_API ARixeLobbyMember : public ARixePlayerState
{
	GENERATED_BODY()

public:
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;

	UPROPERTY(Replicated)
	bool bLobbyReady = false;

	UPROPERTY(Replicated)
	bool bLobbyHost = false;

	UFUNCTION(Server, Reliable)
	void ServerSetReady(bool bValue);
};

UCLASS()
class FPS_API ARixeLobbyState : public AGameStateBase
{
	GENERATED_BODY()

public:
	virtual void HandleBeginPlay() override;
	virtual void OnRep_ReplicatedHasBegunPlay() override;
	FString MapPackage() const;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;

	UPROPERTY(Replicated)
	bool bLaunching = false;
};

UCLASS()
class FPS_API ARixeLobbyMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ARixeLobbyMode();
	virtual void InitGame(const FString& MapName, const FString& Options, FString& Error) override;
	virtual void StartPlay() override;
	virtual void GenericPlayerInitialization(AController* NewPlayer) override;
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override {}
	bool CanLaunch() const;
	bool Launch();
};

// A local view target. Its models live in the level but are never pawns or replicated.
UCLASS(Transient)
class FPS_API ARixeLobbyView : public AActor
{
	GENERATED_BODY()

public:
	ARixeLobbyView();
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	bool GetBadgePoint(int32 Slot, FVector& Point) const;
	RixeLobby::FMotion Motion;
	bool bFixed = false;

private:
	void FindStage();
	void RefreshPanel();
	TWeakObjectPtr<class UGameViewportClient> Viewport;
	TArray<TWeakObjectPtr<class UUserWidget>> HiddenHUDs;
	void UpdateModels(int32 Count);

	FVector Stage = FVector::ZeroVector;
	FVector Facing = FVector::ForwardVector;
	float Distance = 440.f;
	float Refresh = 0;
	UPROPERTY()
	TObjectPtr<class USkeletalMesh> Body;
	UPROPERTY()
	TObjectPtr<class UAnimSequence> Idle;
	UPROPERTY()
	TArray<TObjectPtr<class USkeletalMeshComponent>> Models;
	TSharedPtr<class SWidget> Overlay;
};
