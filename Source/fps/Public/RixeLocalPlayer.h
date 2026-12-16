// RIXE local player: nothing about this PC or its Windows account is sent to a host or to other players
// (DECISIONS_ZERO_DATA_2026-12-06 sections 2.4 and 3.3).
#pragma once

#include "CoreMinimal.h"
#include "Engine/LocalPlayer.h"
#include "Misc/Guid.h"
#include "RixeLocalPlayer.generated.h"

/**
 * On the Null online platform the engine's login id is "<PC name>-<Windows login id>" and the nickname is that
 * same text. Both are sent at login and replicated to everyone in the match. Here the id is random, new at each
 * game launch, and no nickname is sent, so a ?Name= of the travel URL is kept (otherwise the host picks a
 * default name). Other platforms are unchanged.
 * While voice chat is off (RixeVoice.h), the player also has no push-to-talk key.
 * Set by LocalPlayerClassName in DefaultEngine.ini.
 */
UCLASS(Transient)
class FPS_API URixeLocalPlayer : public ULocalPlayer
{
	GENERATED_BODY()

public:
	virtual FString GetNickname() const override;
	virtual FUniqueNetIdRepl GetPreferredUniqueNetId() const override;
	virtual void ReceivedPlayerController(APlayerController* NewController) override;

private:
	/** True when the platform's id and nickname are made from this PC (or there is no platform id). */
	bool IsIdentityFromThisPc() const;

	const FString SessionId = FGuid::NewGuid().ToString(EGuidFormats::Digits);	// never saved
};
