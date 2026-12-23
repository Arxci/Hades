#pragma once

#include "CoreMinimal.h"

#include "InventoryWeapon.generated.h"

class UModularWeaponDefinition;


/**
 * Makes an item a weapon. Add it to an item definition's Fragments.
 * When the item is equipped, its owner's Inventory Weapon Component takes the weapon out for them.
 * The item keeps the weapon's numbers as its tag values: a stat such as Item.Stat.Damage with its attachments counted, and its loaded rounds
 * and its durability as they are. Its Inventory.Item.Level is the weapon's level.
 * On an attachment, such as a grenade launcher under a barrel, the weapon comes along with the one it's attached to.
 */
USTRUCT(BlueprintType, meta = (DisplayName = "Inventory Weapon"))
struct MODULARINVENTORYWEAPONS_API FInventoryWeapon
{
	GENERATED_BODY()

	/** What it does when it's used, such as DA_Weapon_Handgun. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon")
	TObjectPtr<const UModularWeaponDefinition> Weapon;
};
