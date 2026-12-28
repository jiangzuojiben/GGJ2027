// Copyright Epic Games, Inc. All Rights Reserved.
// Use of this file is governed by the Unreal Engine End User License Agreement in LICENSE.txt (https://www.unrealengine.com/eula), unless a custom license from Epic governs your use.

using UnrealBuildTool;

public class GGJ2027 : ModuleRules
{
	public GGJ2027(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
	
		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"GameplayAbilities",
			"GameplayTasks",
			"GameplayTags",
			"Mover",
			"GameplayCameras",
			"DeveloperSettings",
			"UMG",
			"CommonUI",
			"CommonInput"
		});

		PrivateDependencyModuleNames.AddRange(new string[] {
			"Niagara",
			"EngineCameras",
			"RigVM",
			"ControlRig",
			"AnimationCore",
			"MoverAnimNext",
			"PoseSearch",
			"Chooser",
			"UAF",
			"UAFACLPlugin",
			"UAFAnimGen",
			"UAFAnimGraph",
			"UAFAnimNode",
			"UAFChooser",
			"UAFControlRig",
			"UAFDefaultNotifies",
			"UAFLayering",
			"UAFMass",
			"UAFMirroring",
			"UAFPoseSearch",
			"UAFStateTree",
			"UAFWarping",
			"Slate",
			"SlateCore",
			"AudioMixer"
		});

		PublicIncludePaths.AddRange(new string[] {
			ModuleDirectory
		});

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });
		
		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
