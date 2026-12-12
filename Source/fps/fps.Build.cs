using UnrealBuildTool;

public class fps : ModuleRules
{
	public fps(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine" });

		// EOS: the platform handle comes from OnlineSubsystemEOS; the SDK headers from EOSSDK/EOSShared.
		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"CoreOnline",
			"NetCore",	// UNetConnection::Close (ENetCloseResult)
			"OnlineSubsystem",
			"OnlineSubsystemUtils",
			"OnlineSubsystemEOS",
			"EOSShared",
			"EOSSDK",
			"SocketSubsystemEOS", // EOS P2P transport (rixe.net.EOSP2P)
			"Sockets",
			"EngineSettings",
			"ApplicationCore", // clipboard for /code copy
			"UMG", "Slate", "SlateCore", // customisable crosshair overlay
			"InputCore", // Escape key of the friends screen
			"Json", "RenderCore", "RHI", // graphics presets: settings file, Lumen / shadow support checks
			"EnhancedInput", // audio: keys bound to the fire action
		});
	}
}
