// RIXE local player, see RixeLocalPlayer.h.
#include "RixeLocalPlayer.h"

#include "Net/OnlineEngineInterface.h"

namespace
{
	const FName NullPlatform(TEXT("NULL"));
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
