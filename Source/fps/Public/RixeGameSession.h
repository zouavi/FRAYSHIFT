// RIXE game session: checks connection codes (RixeConnectCode.h) and bans (RixeModeration.h) when a player logs in.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameSession.h"
#include "RixeGameSession.generated.h"

/**
 * The game modes are Blueprints, so URixePrivateCodeSubsystem puts this session in place of the engine's
 * default one when a game mode starts. MaxPlayers still comes from [/Script/Engine.GameSession].
 */
UCLASS()
class FPS_API ARixeGameSession : public AGameSession
{
	GENERATED_BODY()

public:
	virtual FString ApproveLogin(const FString& Options) override;

	/** Removes a player whose address the host has banned (URixeModerationSubsystem). */
	virtual void PostLogin(APlayerController* NewPlayer) override;
};
