#pragma once

#include "CoreMinimal.h"

class UGameInstance;

/**
 * Field of view chosen by the player (spec 75), in degrees: the horizontal field on a 16:9 screen, like the camera's own value.
 * The engine keeps the vertical field, so other screen ratios show more or less on the sides and never less in height.
 * The value lives in the Blueprint game instance and its save; the limits are here. They are the same for every player and mode.
 */
namespace RixeFieldOfView
{
	constexpr double Min = 70.0;
	constexpr double Max = 120.0;
	constexpr double Default = 70.0;

	/** The value inside the limits; the default for something that is not a number. */
	FPS_API double Clamp(double Degrees);

	/** The player's value, from the "FieldOfView" variable of the game instance. False when it has none. */
	FPS_API bool Read(const UGameInstance& Game, double& OutDegrees);

	/** Sets the player's value, inside the limits. Does not write the save file. False when the game instance has none. */
	FPS_API bool Write(UGameInstance& Game, double Degrees);

	/** Once the settings are loaded: a saved value is brought inside the limits, a player without a save gets the default. */
	FPS_API void ApplyAtStart(UGameInstance& Game, bool bHasSave);
}
