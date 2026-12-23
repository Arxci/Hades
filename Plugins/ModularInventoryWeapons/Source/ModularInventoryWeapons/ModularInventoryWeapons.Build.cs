using UnrealBuildTool;

public class ModularInventoryWeapons : ModuleRules
{
	public ModularInventoryWeapons(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "GameplayTags", "ModularInventory", "ModularWeapons" });

		PrivateDependencyModuleNames.AddRange(new string[] { "GameplayAbilities", "ModularDamage" });
	}
}
