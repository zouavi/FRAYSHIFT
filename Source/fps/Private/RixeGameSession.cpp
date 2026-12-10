// RIXE game session, see RixeGameSession.h.
#include "RixeGameSession.h"
#include "RixePrivateCodeSubsystem.h"

#include "Engine/GameInstance.h"

FString ARixeGameSession::ApproveLogin(const FString& Options)
{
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
