using UnrealBuildTool;

public class ModularWeaponsUITestSuite : ModuleRules
{
	public ModularWeaponsUITestSuite(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PrivateDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "GameplayTags", "GameplayAbilities", "GameplayTasks", "InputCore", "MovieScene", "MovieSceneTracks", "RHI", "RenderCore", "Slate", "SlateCore", "UMG", "ModularDamage", "ModularWeapons", "ModularWeaponsUI" });

		// Only the editor makes and compiles Widget Blueprints.
		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.AddRange(new string[] { "BlueprintGraph", "UMGEditor", "UnrealEd" });
		}
	}
}
