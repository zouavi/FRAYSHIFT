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
	void ServerSetReady(bool bValue, int32 ChoiceRevision);
};

UCLASS()
class FPS_API ARixeLobbyState : public AGameStateBase
{
	GENERATED_BODY()

public:
	virtual void HandleBeginPlay() override;
	virtual void OnRep_ReplicatedHasBegunPlay() override;
	FString MapPackage() const;
	/** Replicated choice shown to guests before readiness; backdrop stays the loaded map. */
	FString SelectedMapPackage() const { return NextMapPackage.IsEmpty() ? MapPackage() : NextMapPackage; }
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out) const override;

	UPROPERTY(Replicated)
	bool bLaunching = false;

	/** The next match is a Gun Game (spec 52), so every guest sees the mode before being ready. */
	UPROPERTY(Replicated)
	bool bGunGame = false;

	UPROPERTY(Replicated)
	bool bAutoRotation = false;

	UPROPERTY(Replicated)
	int32 PlaylistRevision = 0;

	UPROPERTY(Replicated)
	FString NextMapPackage;
};

UCLASS()
class FPS_API ARixeLobbyMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ARixeLobbyMode();
	virtual void InitGame(const FString& MapName, const FString& Options, FString& Error) override;
	virtual void InitGameState() override;
	virtual void StartPlay() override;
	virtual void GenericPlayerInitialization(AController* NewPlayer) override;
	virtual void HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer) override {}
	bool CanLaunch() const;
	bool Launch();
	/** Only called by the local authoritative host lobby panel. Changing the playlist clears readiness. */
	void ToggleRotation();
	/** Map URL of the match started from this lobby. */
	static FString MatchUrl(const FString& MapPackage, bool bGunGame);
	/** Map URL of the lobby a finished match returns to; keeps the mode. */
	static FString ReturnUrl(const FString& MapPackage, bool bGunGame);
private:
	void RefreshPlaylist();
	bool bManualGunGame = false;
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
	/** "Signaler un bug" from the lobby (spec 69.1): players come back here after each match. */
	void OpenBugReport();
	/** The lobby screen while it is shown, for the focus of a gamepad. */
	TSharedPtr<class SWidget> GetVisiblePanel() const;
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
	bool bPanelOnTop = false;
};
