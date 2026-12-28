#include "GameFramework/InputSettings.h"
#include "Misc/CommandLine.h"
#include "Modules/ModuleManager.h"
#include "RixeKeyBindings.h"

class FRixeGameModule : public FDefaultGameModuleImpl
{
public:
	virtual void StartupModule() override
	{
#if !WITH_EDITOR
		// RIXE: no console key in a game build, its "show" commands let a player see through walls. Done here and not
		// in DefaultInput.ini so that a player's own Input.ini, or the key the engine adds for French keyboards,
		// cannot bring it back.
		GetMutableDefault<UInputSettings>()->ConsoleKeys.Empty();
		// Nor the engine's debug keys: F1 (wireframe) works offline and the view mode stays when joining a match.
		FCommandLine::Append(TEXT(" -NoDebugExecBindings"));
#endif
		if (IsRunningGame())
		{
			RixeKeyBindings::RegisterLocalizedNames();
		}
	}
};

IMPLEMENT_PRIMARY_GAME_MODULE(FRixeGameModule, fps, "fps");
