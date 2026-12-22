#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "Components/Button.h"
#include "RixeKeyBindings.generated.h"

class UEnhancedInputUserSettings;
class UUserWidget;

/**
 * Keys tab of the pause menu (spec 32.2): names the keys that do several things, and gives one action its default
 * keys back. The Blueprint menu keeps its rows and its two boxes per action; both are added to it from here.
 */
namespace RixeKeyBindings
{
	/** Colour of a name whose key also does something else. */
	inline const FLinearColor Warning(1.f, 0.75f, 0.2f);

	/** One action of the list, with every keyboard and mouse key that starts it. */
	struct FAction
	{
		FText Label;
		TArray<FKey> Keys;
	};

	/** One key that does more than one thing. */
	struct FConflict
	{
		FKey Key;
		TArray<int32> Actions;	// indices into the list given to FindConflicts
		FText FixedUse;			// what the game itself does with this key, if anything
	};

	/** What the game does with a key the player cannot change, or empty. */
	FText FixedUse(const FKey& Key);

	/** Keys shared by two actions, or by an action and the game, in the order of the list. No pad key: no box takes one. */
	TArray<FConflict> FindConflicts(const TArray<FAction>& Actions);

	/** One line per key, three at most. Empty without a conflict. */
	FText Describe(const TArray<FConflict>& Conflicts, const TArray<FAction>& Actions);

	/** Settings of the first local player, or null. */
	UEnhancedInputUserSettings* SettingsOf(const UUserWidget& Widget);

	/** Gives one action its default keys back. False for an unknown action. Does not save. */
	bool ResetAction(UEnhancedInputUserSettings& Settings, FName Mapping);

	/** True while the menu shows its Keys tab. */
	bool IsShown(const UUserWidget& Menu);

	/** Brings the warning, the colour of the names and the reset buttons up to date. Touches only what changed. */
	void Refresh(UUserWidget& Menu, const UEnhancedInputUserSettings& Settings);
}

/** "Défaut" button of one row of the key list, shown while the keys of that action are not the default ones. */
UCLASS()
class URixeKeyResetButton : public UButton
{
	GENERATED_BODY()

public:
	TWeakObjectPtr<UUserWidget> KeyRow;
	FName Mapping;
	FSlateColor NormalColour;	// of the action's name, before a warning

	UFUNCTION()
	void ResetKeys();
};
