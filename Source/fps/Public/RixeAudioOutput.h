// RIXE audio output check of the "Sons" screen (spec 67.2): which device plays the game, a test signal per side, and why
// nothing may be heard. The Windows volumes and default device are read, never changed, and nothing is stored.
#pragma once

#include "CoreMinimal.h"
#include "AudioMixerBlueprintLibrary.h"
#include "UObject/Object.h"
#include "RixeAudioOutput.generated.h"

class UAudioComponent;

UENUM()
enum class ERixeOutputSide : uint8
{
	Both,
	Left,
	Right
};

/** Owned by URixeAudioSubsystem. The chosen device is kept until the game closes: its identifier only means something on this PC. */
UCLASS()
class FPS_API URixeAudioOutput : public UObject
{
	GENERATED_BODY()

public:
	/** Reads the devices again. The answer comes a moment later. */
	void Refresh();
	/** The default of Windows first, then every device, then the default again. */
	void NextDevice();
	void PlayTest(ERixeOutputSide Side);
	void Stop();

	FString GetDeviceLabel() const;
	const FString& GetStatus() const { return Status; }

	/** Two interleaved channels: one low note on the left, two high notes on the right, three notes on both. */
	static TArray<int16> TestSamples(ERixeOutputSide Side);
	/** What the player should know about this device. Level: 0 to 1, or below 0 when Windows does not tell. */
	static FString Describe(ERixeOutputSide Side, int32 Channels, float Level, bool bMuted);
	/** Identifier after this one in the list, empty for the default of Windows. */
	static FString NextId(const TArray<FAudioOutputDeviceInfo>& Devices, const FString& Current);

	static constexpr int32 TestSampleRate = 48000;

private:
	UFUNCTION()
	void OnDevices(const TArray<FAudioOutputDeviceInfo>& Found);
	UFUNCTION()
	void OnSwapped(const FSwapAudioOutputResult& Result);

	void Swap(const FString& Id);

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> Voice;

	TArray<FAudioOutputDeviceInfo> Devices;
	/** Empty: the default of Windows. */
	FString ChosenId;
	FString Status;
	bool bAsked = false;
};
