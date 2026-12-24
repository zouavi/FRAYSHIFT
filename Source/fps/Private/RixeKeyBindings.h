#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "Components/Button.h"
#include "RixeKeyBindings.generated.h"

class UEnhancedInputUserSettings;
class ULocalPlayer;
class UUserWidget;

/**
 * Keys tab of the pause menu (spec 32.2): names the keys that do several things, and gives one action its default
 * keys back. The Blueprint menu keeps its rows and its two boxes per action; both are added to it from here.
 */
namespace RixeKeyBindings
{
	/** The engine names the keys in English ("Left Mouse Button"): gives them French names, for this run of the game. */
	void UseFrenchNames();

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

	/** Key settings of that player, or of the player who owns the widget. Null without one. */
	UEnhancedInputUserSettings* SettingsOf(const ULocalPlayer* Player);
	UEnhancedInputUserSettings* SettingsOf(const UUserWidget& Widget);

	/** Makes every action of the game known to the settings: in the main menu, no pawn has done it yet. False if an asset is missing. */
	bool RegisterContexts(UEnhancedInputUserSettings& Settings);

	/** Gives every action its default keys back. Does not save. */
	void ResetAll(UEnhancedInputUserSettings& Settings);

	/**
	 * The keys the player has changed, as text for the encrypted export: a header, then "<action><TAB><box><TAB><key>" per
	 * line ("None" for a box the player emptied). The save file of the engine is not exported: it names the classes to create.
	 * Registers the contexts first: until then, an emptied box read from the disk looks like one that nobody changed.
	 */
	FString WriteChanges(UEnhancedInputUserSettings& Settings);

	/**
	 * Replaces the player's keys with those of a text made by WriteChanges; an action it does not name gets its default keys.
	 * Does not save. Returns how many lines were ignored (action or key this game does not know), or INDEX_NONE, with nothing
	 * changed, if the text is not a list of keys.
	 */
	int32 ReadChanges(UEnhancedInputUserSettings& Settings, const FString& Text);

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
