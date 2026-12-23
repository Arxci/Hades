using UnrealBuildTool;

public class ModularInventoryWeaponsTestSuite : ModuleRules
{
	public ModularInventoryWeaponsTestSuite(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"GameplayAbilities",
			"GameplayTags",
			"GameplayTasks",
			"ModularDamage",
			"ModularInventory",
			"ModularInventoryWeapons",
			"ModularWeapons"
		});
	}
}
