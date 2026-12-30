#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RixeTrialParkour.h"
#include "RixeTrial.generated.h"

struct FTrialRun
{
	static constexpr int32 Gates = 5;
	bool bCanopy = false, bDedicated = false, bReachedFinish = false;
	int32 GateCount() const { return bCanopy ? 8 : Gates; }
	double Start = 0, Time = 0;
	TArray<double> Splits;
	FVector Previous = FVector::ZeroVector;
	bool bInvalid = false;
	bool Finished() const { return bDedicated ? bReachedFinish : Splits.Num() == GateCount(); }
	void Sample(FVector P, double Now, double Delta, bool bHard);
};

UCLASS()
class ARixeTrial : public AActor
{
	GENERATED_BODY()
public:
	ARixeTrial();
	static FText Title();
	static FText MapTitle(bool bCanopy);
	static bool Enabled(const UWorld* World);
	static bool Dedicated(const UWorld* World);
	static bool CanopyWorld(const UWorld* World);
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
	void Build();
	void ResetRun();
	void UpdateMusic(APlayerController* PC);
	void PlayTrack();
	void RefreshHud();
	FString RecordPath() const;
	TSharedPtr<class STextBlock> Hud;
	TSharedPtr<class SWidget> Overlay;
	FTrialRun Run;
	FTrialParkour Parkour;
	double Best = 0;
	bool bHard = false, bCanopy = false, bDedicated = false, bOfficial = false, bSaveFailed = false, bChill = false;
	TArray<TWeakObjectPtr<AActor>> Blocks;
	TArray<FString> Tracks;
	int32 Track = 0;
	float Volume = 0.3f;
	bool bPaused = false, bBusy = false, bError = false;
	TArray<uint8> Samples;
	int32 Cursor = 0;
	void FeedAudio();
	UPROPERTY() TObjectPtr<class UAudioComponent> Player;
	UPROPERTY() TObjectPtr<class USoundWaveProcedural> Wave;
};
