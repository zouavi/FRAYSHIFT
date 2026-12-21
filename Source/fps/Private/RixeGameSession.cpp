// RIXE game session, see RixeGameSession.h.
#include "RixeGameSession.h"
#include "RixeGunGameDirector.h"
#include "RixeModeration.h"
#include "RixeLobby.h"
#include "Engine/World.h"
#include "RixePrivateCodeSubsystem.h"

#include "Engine/GameInstance.h"

void ARixeGameSession::InitOptions(const FString& Options)
{
	Super::InitOptions(Options);
	if (FRixeGunGameNames::IsRequested(Options))
	{
		MaxPlayers = FMath::Min(MaxPlayers, GetDefault<URixeGunGameSettings>()->MaxPlayers);
	}
}

FString ARixeGameSession::ApproveLogin(const FString& Options)
{
	// Do not consume a seat while the lobby roster is being transferred.
	if (auto* Lobby = GetWorld() ? GetWorld()->GetGameState<ARixeLobbyState>() : nullptr; Lobby && Lobby->bLaunching)
		return TEXT("Lancement en cours");
	// Engine checks first ("Server full."), so a refused player does not use up the code.
	FString Error = Super::ApproveLogin(Options);
	if (!Error.IsEmpty())
	{
		return Error;
	}
	UGameInstance* GI = GetGameInstance();
	URixePrivateCodeSubsystem* Codes = GI ? GI->GetSubsystem<URixePrivateCodeSubsystem>() : nullptr;
	return Codes ? Codes->ApproveConnect(Options) : FString();
}

void ARixeGameSession::PostLogin(APlayerController* NewPlayer)
{
	Super::PostLogin(NewPlayer);
	UGameInstance* GI = GetGameInstance();
	if (URixePrivateCodeSubsystem* Codes = GI ? GI->GetSubsystem<URixePrivateCodeSubsystem>() : nullptr)
	{
		Codes->BindSeat(NewPlayer);
	}
	if (URixeModerationSubsystem* Moderation = GI ? GI->GetSubsystem<URixeModerationSubsystem>() : nullptr)
	{
		Moderation->HandlePostLogin(NewPlayer);
	}
}
