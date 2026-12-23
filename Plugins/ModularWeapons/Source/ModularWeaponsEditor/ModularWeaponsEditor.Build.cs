using UnrealBuildTool;

public class ModularWeaponsEditor : ModuleRules
{
	public ModularWeaponsEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PrivateDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "GameplayTags", "GameplayAbilities", "UnrealEd", "AssetTools", "ModularDamage", "ModularWeapons" });
	}
}
