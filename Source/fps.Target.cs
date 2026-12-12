// RIXE game target.
using UnrealBuildTool;

public class fpsTarget : TargetRules
{
	public fpsTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("fps");
	}
}
