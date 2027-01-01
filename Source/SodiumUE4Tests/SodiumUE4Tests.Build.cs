// Copyright (c) 2027 Max Enko. Licensed under the MIT License.

using UnrealBuildTool;

/// <summary>Automation tests. An editor module, so it is never part of a packaged game.</summary>
public class SodiumUE4Tests : ModuleRules
{
	public SodiumUE4Tests(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"SodiumUE4",
		});
	}
}
