// Copyright (c) 2027 Max Enko. Licensed under the MIT License.

using UnrealBuildTool;

public class SodiumUE4 : ModuleRules
{
	public SodiumUE4(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			// Public, so that projects can also call libsodium directly through sodium.h.
			"SodiumUE4Lib",
		});
	}
}
