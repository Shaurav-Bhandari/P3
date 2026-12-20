// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class Antata : ModuleRules
{
	public Antata(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
	
		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core", 
			"CoreUObject", 
			"Engine", 
			"InputCore", 
			"NetCore",
			"GameplayTags", 
			"GameplayTasks", 
			"GameplayAbilities",
			"AIModule", 
			"NavigationSystem",
			"StateTreeModule",
			"GameplayStateTreeModule",
			"DeveloperSettings"

			
		});

		PrivateDependencyModuleNames.AddRange(new string[] { "EnhancedInput", "Imath", "MotionWarping" });

		// Uncomment if you are using Slate UI
		PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });
		
		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
