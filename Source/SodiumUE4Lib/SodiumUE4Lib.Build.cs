// Copyright (c) 2027 Max Enko. Licensed under the MIT License.

using System.IO;
using UnrealBuildTool;

/// <summary>
/// Compiles libsodium from the Source/ThirdParty/libsodium submodule.
/// See Scripts/update_libsodium_wrappers.py for how the sources get here.
/// </summary>
public class SodiumUE4Lib : ModuleRules
{
	public SodiumUE4Lib(ReadOnlyTargetRules Target) : base(Target)
	{
		string LibsodiumSource = Path.GetFullPath(Path.Combine(ModuleDirectory, "..", "ThirdParty", "libsodium", "src", "libsodium"));
		string LibsodiumInclude = Path.Combine(LibsodiumSource, "include");

		if (!File.Exists(Path.Combine(LibsodiumInclude, "sodium.h")))
		{
			throw new BuildException("SodiumUE4: libsodium is missing. Run 'git submodule update --init' in the plugin folder. GitHub's 'Download ZIP' does not include submodules.");
		}

		// C sources cannot use Unreal's C++ precompiled headers, and libsodium files must not be merged with each other.
		PCHUsage = PCHUsageMode.NoPCHs;
		bUseUnity = false;

		// Argon2 and the other primitives are unusably slow without optimization, even in Debug.
		OptimizeCode = CodeOptimization.Always;

#if UE_5_6_OR_LATER
		CppCompileWarningSettings.ShadowVariableWarningLevel = WarningLevel.Off;
		CppCompileWarningSettings.UndefinedIdentifierWarningLevel = WarningLevel.Off;
		CppCompileWarningSettings.UnsafeTypeCastWarningLevel = WarningLevel.Off;
#else
		ShadowVariableWarningLevel = WarningLevel.Off;
		bEnableUndefinedIdentifierWarnings = false;
#endif

		PublicDependencyModuleNames.Add("Core");

		// For version.h, which upstream generates when it is configured.
		string LibsodiumGenerated = Path.GetFullPath(Path.Combine(ModuleDirectory, "..", "ThirdParty", "libsodium_generated"));

		PublicIncludePaths.Add(LibsodiumInclude);
		PublicIncludePaths.Add(LibsodiumGenerated);
		PrivateIncludePaths.Add(Path.Combine(LibsodiumInclude, "sodium"));
		// The generated wrappers include libsodium's .c files relative to this folder.
		PrivateIncludePaths.Add(LibsodiumSource);
		PrivateIncludePaths.Add(Path.Combine(LibsodiumGenerated, "sodium"));

		// Modular targets (the editor) put libsodium in this module's DLL. Everything else links it statically.
		if (Target.LinkType == TargetLinkType.Monolithic)
		{
			PublicDefinitions.Add("SODIUM_STATIC=1");
		}
		else
		{
			PrivateDefinitions.Add("SODIUM_DLL_EXPORT=1");
		}

		if (Target.Platform == UnrealTargetPlatform.Win64)
		{
			PublicSystemLibraries.Add("advapi32.lib");
		}
	}
}
