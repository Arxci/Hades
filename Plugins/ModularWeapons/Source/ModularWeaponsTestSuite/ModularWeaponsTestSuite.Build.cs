using UnrealBuildTool;

public class ModularWeaponsTestSuite : ModuleRules
{
	public ModularWeaponsTestSuite(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PrivateDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "GameplayTags", "GameplayAbilities", "GameplayTasks", "AIModule", "PhysicsCore", "ModularDamage", "ModularWeapons" });

		if (Target.bBuildEditor)
		{
			// For the starting points in the Add menu, and for Blueprints that a test makes.
			PrivateDependencyModuleNames.AddRange(new string[] { "UnrealEd", "BlueprintGraph" });
		}
	}
}
