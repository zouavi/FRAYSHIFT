// RIXE sound choices (spec 77) and visual sound indicator settings (spec 76): personal, saved on this PC only.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "RixeAudioEvents.h"
#include "RixeSoundPrefs.generated.h"

/** The sounds a player may choose. No assist: the game does not track assists yet. */
enum class ERixeSoundCategory : uint8 { HitBody, HitHead, Elimination, DamageTaken, Count };

/** The groups of sounds with their own volume (spec 22.3). Doors, objects and deaths only follow the general volume. */
enum class ERixeVolumeGroup : uint8 { Weapons, Steps, Explosions, Interface, Messages, Count };

/** The kinds of sound the visual indicator can show (spec 76.1). */
enum class ERixeIndicatorCategory : uint8 { Steps, Shots, Reloads, Explosions, Interactions, Count };

USTRUCT()
struct FRixeSoundChoice
{
	GENERATED_BODY()

	UPROPERTY()
	bool bEnabled = true;

	UPROPERTY()
	int32 Choice = 0;

	/** 0..1 of the default level: a choice is never louder than the default, so it cannot cover game sounds. */
	UPROPERTY()
	float Volume = 1.f;
};

UCLASS()
class FPS_API URixeSoundPrefs : public USaveGame
{
	GENERATED_BODY()

public:
	static constexpr int32 NumChoices = 3;
	static const TCHAR* const SlotName;

	URixeSoundPrefs();

	UPROPERTY()
	TArray<FRixeSoundChoice> Choices;

	/** One volume per ERixeVolumeGroup, 0..1 of the default level: never louder than the default, for nobody. */
	UPROPERTY()
	TArray<float> GroupVolumes;

	/** Indicator: off by default. */
	UPROPERTY()
	bool bIndicator = false;

	UPROPERTY()
	float Opacity = 0.8f;

	UPROPERTY()
	float Size = 1.f;

	/** Distance from the screen centre, as a fraction of the screen height. */
	UPROPERTY()
	float Radius = 0.22f;

	/** One bit per ERixeIndicatorCategory. */
	UPROPERTY()
	uint8 Categories = 0x1F;

	/** Brings every value back into range (a save file can be edited by hand). */
	void Sanitize();

	FRixeSoundChoice& Choice(ERixeSoundCategory Category) { return Choices[static_cast<int32>(Category)]; }

	bool Shows(ERixeIndicatorCategory Category) const
	{
		return bIndicator && Category < ERixeIndicatorCategory::Count && (Categories & (1 << static_cast<int32>(Category))) != 0;
	}

	float& GroupVolume(ERixeVolumeGroup Group) { return GroupVolumes[static_cast<int32>(Group)]; }

	/** The player's volume for the group of this sound, 1 for a sound without a group. */
	float VolumeOf(ERixeSound Sound) const;

	/** Count when the sound only follows the general volume. */
	static ERixeVolumeGroup GroupOf(ERixeSound Sound);

	/** Replaces a choosable sound by the player's pick and volume. False: the player turned it off. */
	bool Apply(FRixeAudioEvent& Event) const;

	/** The sound of one entry of the library. */
	static ERixeSound Variant(ERixeSoundCategory Category, int32 Index);

	/** Count when the sound is not one the player may choose. */
	static ERixeSoundCategory CategoryOf(ERixeSound Sound);
};
