// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class Hades : ModuleRules
{
	public Hades(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
	
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "GameplayTags", "GameplayAbilities", "GameplayTasks", "Engine", "InputCore", "EnhancedInput", "UMG", "ComponentPicker" });

		PublicDependencyModuleNames.AddRange(new string[] { "CommonUI", "CommonInput", "CommonGame", "AsyncMixin", "ModularGameplayActors", "DeveloperSettings" });

		PublicDependencyModuleNames.AddRange(new string[] { "ModularDamage", "ModularInventory", "ModularInventoryUI", "ModularInventoryWeapons", "ModularUI", "ModularVitals", "ModularVitalsUI", "ModularWeapons", "ModularWeaponsUI" });

		PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });
		
		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
