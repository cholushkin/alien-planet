// Copyright Epic Games, Inc. All Rights Reserved.
// Use of this file is governed by the Unreal Engine End User License Agreement in LICENSE.txt (https://www.unrealengine.com/eula), unless a custom license from Epic governs your use.

using UnrealBuildTool;

public class SuperFlight : ModuleRules
{
	public SuperFlight(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"AIModule",
			"StateTreeModule",
			"GameplayStateTreeModule",
			"UMG",
			"Slate",
			"SynTex"
		});

		PrivateDependencyModuleNames.AddRange(new string[] {
			"Chaos",
			"GeometryCore",
			"GeometryFramework"
		});

		PublicIncludePaths.AddRange(new string[] {
			"SuperFlight",
			"SuperFlight/Flight",
			"SuperFlight/Ocean",
			"SuperFlight/Planet",
			"SuperFlight/Variant_Platforming",
			"SuperFlight/Variant_Platforming/Animation",
			"SuperFlight/Variant_Combat",
			"SuperFlight/Variant_Combat/AI",
			"SuperFlight/Variant_Combat/Animation",
			"SuperFlight/Variant_Combat/Gameplay",
			"SuperFlight/Variant_Combat/Interfaces",
			"SuperFlight/Variant_Combat/UI",
			"SuperFlight/Variant_SideScrolling",
			"SuperFlight/Variant_SideScrolling/AI",
			"SuperFlight/Variant_SideScrolling/Gameplay",
			"SuperFlight/Variant_SideScrolling/Interfaces",
			"SuperFlight/Variant_SideScrolling/UI"
		});

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
