#pragma once

#include "CoreMinimal.h"

#include "EditorValidatorBase.h"

#include "InventoryWeaponItemValidator.generated.h"


/**
 * Checks an item with an Inventory Weapon together with its weapon asset, such as that one of the two has every stat the weapon uses. It only
 * warns, so an item that's half done still saves.
 */
UCLASS()
class UInventoryWeaponItemValidator : public UEditorValidatorBase
{
	GENERATED_BODY()

public:
	//~ Begin UEditorValidatorBase Interface
	virtual bool CanValidateAsset_Implementation(const FAssetData& InAssetData, UObject* InObject, FDataValidationContext& InContext) const override;
	virtual EDataValidationResult ValidateLoadedAsset_Implementation(const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& Context) override;
	//~ End UEditorValidatorBase Interface
};
