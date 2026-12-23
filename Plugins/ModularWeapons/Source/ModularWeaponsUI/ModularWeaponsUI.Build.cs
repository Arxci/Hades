using UnrealBuildTool;

public class ModularWeaponsUI : ModuleRules
{
	public ModularWeaponsUI(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "GameplayTags", "GameplayAbilities", "Slate", "SlateCore", "UMG", "ModularDamage", "ModularWeapons" });
	}
}
