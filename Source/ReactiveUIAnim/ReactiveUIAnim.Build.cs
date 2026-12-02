// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class ReactiveUIAnim : ModuleRules
{
	public ReactiveUIAnim(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(
			new string[]
			{
				"Core",
				"CoreUObject",
				"Engine",
				"DeveloperSettings",
				"UMG",
				"Slate",
				"SlateCore"
			}
		);

		PrivateDependencyModuleNames.AddRange(
			new string[]
			{
				"InputCore"
			}
		);
	}
}
