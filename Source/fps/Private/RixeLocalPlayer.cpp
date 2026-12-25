// RIXE local player, see RixeLocalPlayer.h.
#include "RixeLocalPlayer.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Net/OnlineEngineInterface.h"
#include "RixeVoice.h"

DEFINE_LOG_CATEGORY_STATIC(LogRixeLocalPlayer, Log, All);

namespace
{
	const FName NullPlatform(TEXT("NULL"));

	// 0 keeps the engine's behaviour: Tools/packaged_join_restart_test.py compares both on the same package.
	TAutoConsoleVariable<int32> CVarDropUnplayedController(TEXT("rixe.net.DropUnplayedController"), 1,
		TEXT("Client: when a match restart gives the player a new controller, remove the old one if it never began play."));

	/**
	 * A player whose login is accepted just before a match restart leaves the first world before its game state arrived,
	 * so its controller never began play. In the next world the host replaces that controller, and the client keeps the
	 * old one, without a player, for a round trip. If the game state arrives meanwhile, the old controller begins play
	 * too and its Blueprint builds a HUD for nobody. The host destroys it anyway: do it before it can begin play.
	 */
	void DropUnplayedControllers(const APlayerController& NewController)
	{
		UWorld* World = NewController.GetWorld();
		if (!World || World->GetNetMode() != NM_Client || NewController.GetLocalRole() == ROLE_Authority)
		{
			return;
		}
		TArray<APlayerController*> Unplayed;
		for (APlayerController* Old : TActorRange<APlayerController>(World))
		{
			if (Old != &NewController && !Old->Player && !Old->HasActorBegunPlay() && Old->GetLocalRole() != ROLE_Authority)
			{
				Unplayed.Add(Old);
			}
		}
		const bool bDrop = CVarDropUnplayedController.GetValueOnGameThread() != 0;
		for (APlayerController* Old : Unplayed)
		{
			UE_LOG(LogRixeLocalPlayer, Log, TEXT("Controller %s was replaced by %s before it began play: %s."),
				*Old->GetName(), *NewController.GetName(), bDrop ? TEXT("removed") : TEXT("kept"));
			if (bDrop)
			{
				Old->Destroy(true);	// a client may only destroy a replicated actor when forced
			}
		}
	}
}

bool URixeLocalPlayer::IsIdentityFromThisPc() const
{
	const FUniqueNetIdRepl PlatformId = Super::GetPreferredUniqueNetId();
	return !PlatformId.IsValid() || PlatformId.GetType() == NullPlatform;
}

FUniqueNetIdRepl URixeLocalPlayer::GetPreferredUniqueNetId() const
{
	const FUniqueNetIdRepl PlatformId = Super::GetPreferredUniqueNetId();
	if (!PlatformId.IsValid() || PlatformId.GetType() != NullPlatform)
	{
		return PlatformId;
	}
	// If no id can be made, an empty one is sent (the host accepts it), never the platform one.
	return FUniqueNetIdRepl(UOnlineEngineInterface::Get()->CreateUniquePlayerIdWrapper(SessionId, NullPlatform));
}

FString URixeLocalPlayer::GetNickname() const
{
	return IsIdentityFromThisPc() ? FString() : Super::GetNickname();
}

void URixeLocalPlayer::ReceivedPlayerController(APlayerController* NewController)
{
	Super::ReceivedPlayerController(NewController);
	if (NewController)
	{
		DropUnplayedControllers(*NewController);
	}
	if (NewController && !RixeVoice::IsEnabled())
	{
		RixeVoice::RemoveTalkKey(NewController->InputComponent);
	}
}
