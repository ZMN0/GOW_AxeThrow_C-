// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class GOW_AxeThrow : ModuleRules
{
	public GOW_AxeThrow(ReadOnlyTargetRules Target) : base(Target)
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
			"Niagara",
			"Chaos",
			"FieldSystemEngine",
			"GeometryCollectionEngine"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { });

		PublicIncludePaths.AddRange(new string[] {
			"GOW_AxeThrow",
			"GOW_AxeThrow/AxeThrow",
			"GOW_AxeThrow/Variant_Platforming",
			"GOW_AxeThrow/Variant_Platforming/Animation",
			"GOW_AxeThrow/Variant_Combat",
			"GOW_AxeThrow/Variant_Combat/AI",
			"GOW_AxeThrow/Variant_Combat/Animation",
			"GOW_AxeThrow/Variant_Combat/Gameplay",
			"GOW_AxeThrow/Variant_Combat/Interfaces",
			"GOW_AxeThrow/Variant_Combat/UI",
			"GOW_AxeThrow/Variant_SideScrolling",
			"GOW_AxeThrow/Variant_SideScrolling/AI",
			"GOW_AxeThrow/Variant_SideScrolling/Gameplay",
			"GOW_AxeThrow/Variant_SideScrolling/Interfaces",
			"GOW_AxeThrow/Variant_SideScrolling/UI"
		});

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
