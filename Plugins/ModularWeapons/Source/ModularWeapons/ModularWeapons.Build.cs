using UnrealBuildTool;

public class ModularWeapons : ModuleRules
{
	public ModularWeapons(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "GameplayTags", "GameplayAbilities", "GameplayTasks", "AIModule", "DeveloperSettings", "ModularDamage" });
	}
}
