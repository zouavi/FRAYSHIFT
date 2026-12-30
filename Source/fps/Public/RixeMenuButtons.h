#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Containers/Ticker.h"
#include "GameFramework/SaveGame.h"
#include "RixeMenuButtons.generated.h"

class ULocalPlayer;
class UUserWidget;
class UWidget;

/** The map and the mode this player hosts, and the weapon models of the classes page: kept on this computer only. */
UCLASS()
class FPS_API URixeMenuChoices : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY() bool bDepot = false;
	UPROPERTY() bool bGunGame = false;
	/** Rifle, submachine gun, pistol. */
	UPROPERTY() TArray<FString> Models;
};

/**
 * Map choice (Arena or Depot) and mode choice (team deathmatch or Gun Game) for the hosted match, and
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

	/** Package name of the map the player chose to host. Kept for the next start of the game. */
	const FString& GetHostMap() const;

	/** True if the player chose to host a Gun Game (spec 52). Kept for the next start of the game. */
	bool IsGunGameChosen() const { return HostModeIndex == 1; }

	/** Takes the choices saved in this slot, if any, and saves the next ones there. */
	void KeepChoices(const FString& SlotName);

	/** Back to the choices of a first start, when the player erases their data. Saves nothing: their file is gone. */
	void ForgetChoices();

	/** The chosen map, with "?GunGame" when a Gun Game is chosen. */
	FString GetHostUrl() const;

	/** The node the menu's Host button gives to Open Level: GetHostUrl(), or Arena outside a game. */
	UFUNCTION(BlueprintPure, Category = "RIXE|Menu", meta = (WorldContext = "WorldContext"))
	static FName HostMapName(const UObject* WorldContext);

	void OpenLobbyTab(FName Tab);
	bool IsMenuVisible() const;

	/** What Start and B do with a gamepad: the same Blueprint functions as Escape. False when it is not possible now. */
	bool ShowPauseMenu(bool bShow);
	/** True on the start page: there is no match behind the menu. */
	bool IsHomePage() const;
	/** The screen a gamepad moves in: the menu, or the lobby. Null during a match. */
	TSharedPtr<class SWidget> GetPadRoot() const;
	/** The button of the menu where a gamepad starts: Resume, or Play on the start page. */
	TSharedPtr<class SWidget> GetPadStart() const;

	/** Shows a line above the start page, which covers the chat box; empty: hides it. False when the menu is not that page. */
	bool ShowHomeNotice(const FString& Text);

	/** True while the start page of the current map has still to open. */
	bool IsHomeComing() const;
	UFUNCTION()
	void LeaveMatch();

	/** Install the main navigation on the start screen or a lobby menu. */
	void AddHomeNavigation();

private:
	UFUNCTION()
	void NextLanguage();
	UFUNCTION()
	void ShowSettings();
	UFUNCTION()
	void ShowHomeTabs();
	UFUNCTION()
	void ShowProfile();
	UFUNCTION()
	void ShowStatistics();
	UFUNCTION()
	void SaveName();

	void SetSettingsTabs(bool bSettings);
	void ShowCareer(bool bStats);
	TWeakObjectPtr<class UEditableTextBox> NameInput;
	TWeakObjectPtr<class UTextBlock> NameStatus;

	void HandleWidgetAdded(UWidget* Widget, ULocalPlayer* Player);

	/** Takes push-to-talk out of the menu's key list while voice chat is off (RixeVoice.h). */
	UFUNCTION()
	void HideTalkKey();

	UFUNCTION()
	void OpenFriends();
	UFUNCTION()
	void OpenTrial();

	UFUNCTION()
	void OpenTrialCanopy();

	UFUNCTION()
	void CreateLobby();
	UFUNCTION()
	void ReturnToLobby();
	TWeakObjectPtr<class ARixeLobbyView> LobbyView;

	UFUNCTION()
	void OpenPrivateMatch();

	UFUNCTION()
	void OpenSounds();

	UFUNCTION()
	void OpenColours();

	UFUNCTION()
	void OpenRadar();

	/** Field of view row of the settings (spec 75): approved limits, a button back to the default, and a note. */
	void AddFieldOfView(class UWidgetTree& Tree, const class UButton& LikeButton, const class UTextBlock& LikeText);
	UFUNCTION()
	void ResetFieldOfView();
	TWeakObjectPtr<class USlider> FieldOfViewSlider;

	/** Sprint row of the settings (spec 22.3), under the aim row it looks like: hold the key, or press it once. */
	void AddSprintMode(class UWidgetTree& Tree);
	UFUNCTION()
	void HoldToSprint();
	UFUNCTION()
	void PressToSprint();
	void ShowSprintMode();
	TWeakObjectPtr<class UButton> SprintButtons[2];

	UFUNCTION()
	void OpenCrosshair();

	UFUNCTION()
	void OpenLoadingScreen();

	UFUNCTION()
	void ChooseArena();

	UFUNCTION()
	void ChooseDepot();

	void ChooseMap(int32 Index);
	void ShowChoices();

	UFUNCTION()
	void ChooseTeamMatch();

	UFUNCTION()
	void ChooseGunGame();

	void ChooseMode(int32 Index);

	int32 HostMapIndex = 0;
	int32 HostModeIndex = 0;
	void SaveChoices() const;
	/** Empty: the choices are not saved. */
	FString ChoiceSlot;
	TWeakObjectPtr<class UButton> MapButtons[2];
	TWeakObjectPtr<class UButton> ModeButtons[2];

	UFUNCTION()
	void NextRifle();
	UFUNCTION()
	void NextCompact();
	UFUNCTION()
	void NextSidearm();

	void CycleModel(int32 Group);
	void UpdateLobby();
	TWeakObjectPtr<UUserWidget> LobbyMenu;
	/** The last map that began play: its start page, if it has one, has been opened. */
	TWeakObjectPtr<UWorld> SeenWorld;
	TWeakObjectPtr<class UTextBlock> LobbySummary;
	int32 LobbyTicks = 0;
	void RefreshModels();
	void UpdateInspection();
	TWeakPtr<class SRixeInspection> Inspection;
	void ApplyModels();
	int32 Selection[3] = {};
	TWeakObjectPtr<class UTextBlock> ModelLabels[3];
	UPROPERTY(Transient)
	TObjectPtr<class UStaticMesh> Chosen[3];
	FTSTicker::FDelegateHandle ModelTicker;
	FDelegateHandle WidgetAddedHandle;
	TSharedPtr<class FRixePadMenu> PadMenu;
};
