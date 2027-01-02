using UnrealBuildTool;

public class ModularUIEditor : ModuleRules
{
	public ModularUIEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PrivateDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "UnrealEd", "UMG", "UMGEditor", "CommonUI", "ModularUI" });
	}
}
