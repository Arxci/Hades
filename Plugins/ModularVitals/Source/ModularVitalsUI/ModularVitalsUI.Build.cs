using UnrealBuildTool;

public class ModularVitalsUI : ModuleRules
{
	public ModularVitalsUI(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "GameplayTags", "Slate", "SlateCore", "UMG", "ModularUI", "ModularVitals" });
	}
}
