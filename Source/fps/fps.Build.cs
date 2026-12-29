using UnrealBuildTool;

public class fps : ModuleRules
{
	public fps(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine" });

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"CoreOnline",
			"AudioMixer", // output devices of the "Sons" screen
			"NetCore",	// UNetConnection::Close (ENetCloseResult)
			"Sockets", // this PC's local address for connection codes
			"EngineSettings",
			"ApplicationCore", // clipboard for connection codes
			"UMG", "Slate", "SlateCore", // customisable crosshair overlay
			"InputCore", // Escape key of the friends screen
			"Json", "RenderCore", "RHI", // graphics presets: settings file, Lumen / shadow support checks
			"EnhancedInput", // audio: keys bound to the fire action
			"GameplayTags", // default keys of one action (Enhanced Input reports failures as tags)
			"ImageCore", "ImageWrapper", "MoviePlayer", // personal loading-screen background
			"OnlineSubsystem", "OnlineSubsystemUtils", // close the session the Blueprints open for voice chat
		});

		if (Target.Platform == UnrealTargetPlatform.Win64)
		{
			if (Target.Type != TargetType.Server && Target.Architecture == UnrealArch.X64)
			{
				PrivateDependencyModuleNames.Add("Reflex");
				PrivateDefinitions.Add("RIXE_WITH_REFLEX=1");
				if (System.IO.File.Exists(System.IO.Path.Combine(ModuleDirectory, "../../Plugins/FSR/FSR.uplugin")))
				{
					PrivateDependencyModuleNames.AddRange(new string[] { "FFXFSRTemporalUpscaling", "FFXFrameInterpolation", "Renderer" });
					PrivateDefinitions.Add("RIXE_WITH_FSR=1");
				}
			}
			PublicSystemLibraries.Add("comdlg32.lib"); // "choose a file" dialog
		}
	}
}
