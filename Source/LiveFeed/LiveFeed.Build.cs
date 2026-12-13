// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class LiveFeed : ModuleRules
{
	public LiveFeed(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"RHI",   // GPU frame time for the scripted playtest (lf.Playtest)
			"EnhancedInput",
			"AIModule",
			"StateTreeModule",
			"GameplayStateTreeModule",
			"UMG",
			"Slate"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { "RenderCore", "Json", "AnimationCore", "PhysicsCore", "HairStrandsCore", "AudioMixer", "GeometryCore", "GeometryFramework" });

		PublicIncludePaths.AddRange(new string[] {
			"LiveFeed",
			"LiveFeed/Variant_Horror",
			"LiveFeed/Variant_Horror/UI",
			"LiveFeed/Variant_Shooter",
			"LiveFeed/Variant_Shooter/AI",
			"LiveFeed/Variant_Shooter/UI",
			"LiveFeed/Variant_Shooter/Weapons"
		});

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
