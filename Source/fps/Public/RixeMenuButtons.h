#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "RixeMenuButtons.generated.h"

class ULocalPlayer;
class UUserWidget;
class UWidget;

/**
 * "Amis" and "Partie privée" buttons in the multiplayer section of the pause menu (WBP_RixeMenu).
 * Added from C++ when the menu is shown; they open the friends screen and the connection code screen.
 */
UCLASS()
class FPS_API URixeMenuButtonsSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** True if the row was added. False for any other widget, or when the menu already has it. */
	bool AddToMenu(UUserWidget* Menu);

private:
	void HandleWidgetAdded(UWidget* Widget, ULocalPlayer* Player);

	UFUNCTION()
	void OpenFriends();

	UFUNCTION()
	void OpenPrivateMatch();

	UFUNCTION()
	void OpenSounds();

	FDelegateHandle WidgetAddedHandle;
};
