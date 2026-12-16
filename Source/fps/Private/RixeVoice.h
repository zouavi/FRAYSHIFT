// RIXE: voice chat is switched off. These helpers take away what the Blueprints still do for it: the push-to-talk key,
// its row in the menu, its hint in the match HUD and the online session.
// The setting is [OnlineSubsystem] bHasVoiceEnabled in DefaultEngine.ini.
#pragma once

#include "CoreMinimal.h"

class UGameInstance;
class UInputComponent;
class UUserWidget;

namespace RixeVoice
{
	/** The setting the engine's voice interface reads at start. */
	bool IsEnabled();

	/** Takes the push-to-talk key out of a player's input. Returns the number of bindings removed. */
	int32 RemoveTalkKey(UInputComponent* Input);

	/** Hides the push-to-talk row in the pause menu's key list. False when there is none. */
	bool HideTalkKeyRow(const UUserWidget& Menu);

	/** Takes the push-to-talk hint out of the help line of the match HUD (WBP_RixeHUD). False for any other widget. */
	bool HideTalkKeyHint(const UUserWidget& Hud);

	/**
	 * The Blueprints open an online session for the sole use of the engine's voice chat, and on the Null platform an
	 * open session answers any search on the local network with the PC name and the Windows login id. Closes each
	 * session as soon as it is created, on players' PCs and on servers.
	 */
	void CloseSessions(UGameInstance& Game);
}
