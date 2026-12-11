// RIXE game session: checks connection codes when a player logs in (see RixeConnectCode.h).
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
};
