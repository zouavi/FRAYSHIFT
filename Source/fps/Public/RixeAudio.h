// RIXE sound effects: reads what this machine already knows each frame and plays the matching synthesized sound.
// Local cosmetic feedback only: no RPC, no replicated state, nothing changes the game.
#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Engine/EngineTypes.h"
#include "RixeAudioEvents.h"
#include "RixeSoundIndicator.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "RixeAudio.generated.h"

class AActor;
class APawn;
class APlayerController;
class UAudioComponent;
class UInputAction;
class USoundAttenuation;
class URixeAudioOutput;
class URixeSoundPrefs;
class SRixeSoundPanel;
class ARixeDoor;
struct FHitResult;
struct FKeyEvent;
struct FPointerEvent;

/** Not created on a dedicated server. Console: rixe.audio.Enabled, rixe.audio.Log. */
UCLASS()
class FPS_API URixeAudioSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** The player's choices and indicator settings, loaded on first use. */
	URixeSoundPrefs* GetPrefs();
	const URixeSoundPrefs* FindPrefs() const { return Prefs; }
	void SavePrefs();
	/** True when the last save could not be written: the settings screen says so. */
	bool IsSaveFailed() const { return bSaveFailed; }
	/** Back to the default sounds and settings. */
	void ResetPrefs();
	/** Reads the saved preferences again (after a restore or a reset of the player's data). */
	void ReloadPrefs();

	/** Plays one sound for the settings screen, at the volume of its group. */
	void Preview(ERixeSound Sound, float Volume);

	/** Markers of the visual indicator (only filled while it is on). */
	const TArray<FRixeSoundMarker>& GetMarkers() const { return Markers; }

	/** Output device and test signal of the settings screen, created on first use. */
	URixeAudioOutput* GetOutput();

	void OpenSoundPanel();
	void CloseSoundPanel();
	TSharedPtr<SRixeSoundPanel> GetSoundPanel() const { return SoundPanel; }

	/** Fills the snapshot of a character from its movement and Blueprint variables. */
	static FRixePawnSnapshot Snapshot(const APawn* Pawn, bool bLocal);

	/** The shot sound of a weapon class (None without a weapon). */
	static ERixeSound ShotFor(const UClass* WeaponClass);

	/** The sounds of the others never take the last voices: the player always hears their own hits and damage. */
	static bool HasFreeVoice(int32 Playing, int32 WorldVoices, bool bSpatial);

	/** True for a projectile class that ends on a surface instead of exploding. */
	static bool IsBulletClass(const UClass* Class);

private:
	bool Tick(float DeltaTime);
	void EnterWorld(UWorld* World);
	void LeaveWorld();
	void Play(UWorld* World, const FRixeAudioEvent& Event);
	void Mark(UWorld* World, const FRixeAudioEvent& Event);
	void StopFinished(bool bAll);

	UPROPERTY(Transient)
	TObjectPtr<URixeAudioOutput> Output;
	void CheckTrigger(UWorld* World, APlayerController* PC, const FRixePawnSnapshot& Local);
	void CheckDoors(UWorld* World, TArray<FRixeAudioEvent>& Out);
	void WatchActor(AActor* Actor);
	bool IsOverButton(const FVector2D& ScreenPosition) const;
	void PlayUiClick();
	void HandleMouseDown(const FPointerEvent& Event);
	void HandleKeyDown(const FKeyEvent& Event);
	friend class FRixeClickListener;

	UFUNCTION()
	void HandleProjectileHit(AActor* SelfActor, AActor* OtherActor, FVector NormalImpulse, const FHitResult& Hit);

	UPROPERTY(Transient)
	TArray<TObjectPtr<UAudioComponent>> Voices;
	TArray<double> VoiceEnds;

	UPROPERTY(Transient)
	TObjectPtr<USoundAttenuation> Attenuation;

	UPROPERTY(Transient)
	TObjectPtr<URixeSoundPrefs> Prefs;
	bool bSaveFailed = false;

	TArray<FRixeSoundMarker> Markers;
	TSharedPtr<SRixeSoundPanel> SoundPanel;
	FRixeAudioTracker Tracker;
	TWeakObjectPtr<UWorld> TrackedWorld;
	TWeakObjectPtr<const AActor> TrackedGameState;
	TWeakObjectPtr<APawn> LastLocalPawn;
	TWeakObjectPtr<const UInputAction> FireAction;
	TMap<TWeakObjectPtr<const ARixeDoor>, bool> Doors;
	FString LastChat;
	bool bChatKnown = false;
	double NextChatCheck = 0.0;
	TArray<FRixePawnSnapshot> LocalSnapshot;	// 0 or 1 entry: this frame's local player
	TArray<FRixeAudioEvent> Pending;			// from engine callbacks, played on the next tick
	FTSTicker::FDelegateHandle TickHandle;
	FDelegateHandle SpawnHandle;
	TSharedPtr<class IInputProcessor> ClickListener;	// hears clicks and confirm keys for the menu sound
};
