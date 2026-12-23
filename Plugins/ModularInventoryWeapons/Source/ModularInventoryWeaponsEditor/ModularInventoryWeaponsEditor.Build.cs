using UnrealBuildTool;

public class ModularInventoryWeaponsEditor : ModuleRules
{
	public ModularInventoryWeaponsEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Core", "CoreUObject", "Engine", "GameplayAbilities", "GameplayTags", "GameplayTasks",
			"UnrealEd", "DataValidation",
			"ModularDamage", "ModularInventory", "ModularInventoryWeapons", "ModularWeapons"
		});
	}
}
