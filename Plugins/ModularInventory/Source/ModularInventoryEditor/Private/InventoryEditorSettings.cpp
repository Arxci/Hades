#include "InventoryEditorSettings.h"

#include "ISettingsModule.h"
#include "Modules/ModuleManager.h"

UInventoryEditorSettings::UInventoryEditorSettings()
{
	CategoryName = TEXT("Plugins");
	SectionName = TEXT("ModularInventory");

	ItemPrefix = TEXT("DA_");
	CosmeticsPrefix = TEXT("DA_");
	CosmeticsSuffix = TEXT("_Cosmetics");
	IconPrefix = TEXT("T_");
	IconSuffix = TEXT("_Icon");
	SourcePrefixes = { TEXT("SM_"), TEXT("SK_"), TEXT("T_"), TEXT("TX_"), TEXT("UI_") };
}

void UInventoryEditorSettings::Open()
{
	if (ISettingsModule* SettingsModule = FModuleManager::GetModulePtr<ISettingsModule>("Settings"))
	{
		const UInventoryEditorSettings* Settings = GetDefault<UInventoryEditorSettings>();
		SettingsModule->ShowViewer(Settings->GetContainerName(), Settings->GetCategoryName(), Settings->GetSectionName());
	}
}

FString UInventoryEditorSettings::GetBaseName(const FString& AssetName) const
{
	FString BaseName = AssetName;

	TArray<FString> Prefixes = { ItemPrefix, CosmeticsPrefix, IconPrefix };
	Prefixes.Append(SourcePrefixes);
	for (const FString& Prefix : Prefixes)
	{
		if (!Prefix.IsEmpty() && BaseName.RemoveFromStart(Prefix))
		{
			break;
		}
	}

	for (const FString& Suffix : { CosmeticsSuffix, IconSuffix })
	{
		if (!Suffix.IsEmpty() && BaseName.RemoveFromEnd(Suffix))
		{
			break;
		}
	}

	return BaseName.IsEmpty() ? AssetName : BaseName;
}
