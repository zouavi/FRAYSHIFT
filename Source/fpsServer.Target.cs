// RIXE community dedicated-server target (Phase 4, ROADMAP required-order step 6).
// Building it needs an Unreal Engine source build: installed (launcher) engines
// do not ship server targets. See docs/DEDICATED_SERVER.md.
using UnrealBuildTool;

public class fpsServerTarget : TargetRules
{
	public fpsServerTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Server;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("fps");

		// Local GPU plugins auto-enable in the project, but never belong on a server.
		DisablePlugins.AddRange(new[] { "FSR", "XeSS" });
	}
}
