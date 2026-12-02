// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class ReactiveUIAnimEditor : ModuleRules
{
	public ReactiveUIAnimEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(
			new string[]
			{
				"Core",
				"CoreUObject",
				"Engine",
				"ReactiveUIAnim"
			}
		);

		PrivateDependencyModuleNames.AddRange(
			new string[]
			{
				"AssetRegistry",
				"Slate",
				"SlateCore",
				"InputCore",
				"UMG",
				"UnrealEd",
				"PropertyEditor",
				"WorkspaceMenuStructure"
			}
		);
	}
}
