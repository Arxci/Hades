#pragma once

#include "CoreMinimal.h"

#include "InventoryComponent.h"
#include "Templates/SubclassOf.h"

#include "HadesInventoryComponent.generated.h"

class UHadesWeaponComponent;
class UInventoryItemDefinition;
class UInventoryRecipeBook;


/**
 * The player's inventory with the game's rules on top: one item in hand, using, discarding and combining items, and guns and their ammo.
 * The item in hand stays where it is in the inventory. Its equip rules decide which hand slot it's equipped to.
 * Expects a Container.Inventory grid and a Container.KeyItems list, plus an Inventory Equipment Component and a Hades Weapon Component on the
 * same actor. A light source lives in a Container.LightSource equipment container of one Equipment.Slot.LightSource slot, whose New Items is
 * Take, so the light the player finds goes straight into it; give the grid's layout a filter leaving out Item.Type.LightSource, so lights
 * never land there.
 * Give the inventory's layout the grid it starts with as its Grid Size, Grid Growth With Upgrades, and the most rows it grows to as its
 * Max Rows. Pouches are items with an Inventory Capacity Upgrade for Container.Inventory: picking one up adds cells, and this component
 * tells the player so.
 */
UCLASS(ClassGroup = (Inventory), meta = (BlueprintSpawnableComponent))
class HADES_API UHadesInventoryComponent : public UInventoryComponent
{
	GENERATED_BODY()

public:
	// Hands
	/** Takes the item in hand, putting away whatever was held. A weapon in hand plays its Put Away first, and the item follows once it's away. */
	UFUNCTION(BlueprintCallable, Category = "Inventory|Hands")
	bool DrawItem(FInventoryItemHandle Item);

	/** Puts the item in hand away, or calls off the one on its way there. */
	UFUNCTION(BlueprintCallable, Category = "Inventory|Hands")
	bool StowItem(FInventoryItemHandle Item);

	UFUNCTION(BlueprintPure, Category = "Inventory|Hands")
	bool CanDraw(FInventoryItemHandle Item) const;

	UFUNCTION(BlueprintPure, Category = "Inventory|Hands")
	bool IsInHand(FInventoryItemHandle Item) const;

	/**
	 * The item in hand. While one is put away for another, it's the other already, and while one is put away for good, it's none, so whatever
	 * marks the item in hand follows the player's choice at once.
	 */
	UFUNCTION(BlueprintPure, Category = "Inventory|Hands")
	FInventoryItemHandle GetItemInHand() const;

	// Light source: one at a time, in the Equipment.Slot.LightSource slot of a Container.LightSource equipment container, never in the grid.
	/** The light source the player carries, or none. */
	UFUNCTION(BlueprintPure, Category = "Inventory|Light Source")
	FInventoryItemHandle GetLightSource() const;

	/** Whether the light source the player carries is on: its Item.State.LightOn value. */
	UFUNCTION(BlueprintPure, Category = "Inventory|Light Source")
	bool IsLightSourceOn() const;

	/** Whether the item is a light source: it's tagged Item.Type.LightSource. */
	UFUNCTION(BlueprintPure, Category = "Inventory|Light Source")
	bool IsLightSource(FInventoryItemHandle Item) const;

	// Item actions. Using items is the plugin's: items with an Inventory Item Use fragment, such as a herb that heals.
	/** Key items can't be dropped; they go away by themselves once used up. */
	virtual bool CanDropItem(FInventoryItemHandle Item) const override;

	/** Whether Discard Item would work: Can Drop Item. */
	UFUNCTION(BlueprintPure, Category = "Inventory|Actions")
	bool CanDiscardItem(FInventoryItemHandle Item) const { return CanDropItem(Item); }

	/** Drops the whole stack at the owner's feet, in a Dropped Item Class pickup, or destroys it without one. */
	UFUNCTION(BlueprintCallable, Category = "Inventory|Actions")
	bool DiscardItem(FInventoryItemHandle Item) { return DropItem(Item, 0); }

	/** Whether any of Combine Recipes uses the item, or it's a gun or ammo whose partner is in the inventory. */
	UFUNCTION(BlueprintPure, Category = "Inventory|Actions")
	bool CanCombine(FInventoryItemHandle Item) const;

	/** Whether the item is a gun the inventory holds ammo for, or ammo for a gun it holds, so combining the two loads the gun. */
	UFUNCTION(BlueprintPure, Category = "Inventory|Actions")
	bool HasGunPartner(FInventoryItemHandle Item) const;

	/** What Combine can make, which the item menu's Combine lists. */
	UFUNCTION(BlueprintPure, Category = "Inventory|Actions")
	UInventoryRecipeBook* GetCombineRecipes() const { return CombineRecipes; }

	/** Loads a gun from its ammo, or crafts the first of Combine Recipes made from these two items, telling the player when it can't. */
	UFUNCTION(BlueprintCallable, Category = "Inventory|Actions")
	bool CombineItems(FInventoryItemHandle Item, FInventoryItemHandle Other);

	UFUNCTION(BlueprintPure, Category = "Inventory|Actions")
	bool IsKeyItem(FInventoryItemHandle Item) const;

	// Guns: weapon items with a magazine. The weapon asset names what loads them, and the item keeps their numbers, so they show and save with it.
	UFUNCTION(BlueprintPure, Category = "Inventory|Guns")
	bool IsGun(FInventoryItemHandle Item) const;

	/** Whether Ammo loads Gun: it has the tag that the gun's magazine takes, and isn't a weapon itself. */
	UFUNCTION(BlueprintPure, Category = "Inventory|Guns")
	bool IsAmmoFor(FInventoryItemHandle Gun, FInventoryItemHandle Ammo) const;

	/** Rounds in a gun. 0 for anything that isn't a gun. */
	UFUNCTION(BlueprintPure, Category = "Inventory|Guns")
	int32 GetLoadedRounds(FInventoryItemHandle Gun) const;

	/** Rounds a gun holds when full, with its attachments' bonuses, such as an extended magazine's. 0 for anything that isn't a gun. */
	UFUNCTION(BlueprintPure, Category = "Inventory|Guns")
	int32 GetCapacity(FInventoryItemHandle Gun) const;

	/** Rounds that would load a gun, held anywhere in this inventory, not counting those in it. -1 when they never run out, such as with a cheat. */
	UFUNCTION(BlueprintPure, Category = "Inventory|Guns")
	int32 GetSpareRounds(FInventoryItemHandle Gun) const;

	/**
	 * Fills a gun from its ammo in the inventory, at once, in hand or not. The Reload of the gun in hand does the same with its animation. False
	 * when it's full or there's none.
	 */
	UFUNCTION(BlueprintCallable, Category = "Inventory|Guns")
	bool ReloadGun(FInventoryItemHandle Gun);

	/** Takes rounds out of a gun, such as to unload it. Firing takes its own. False, taking none, if it hasn't that many. */
	UFUNCTION(BlueprintCallable, Category = "Inventory|Guns")
	bool SpendRounds(FInventoryItemHandle Gun, int32 Count = 1);

	// Organizing
	/** Repacks the inventory grid, biggest items first. */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	bool OrganizeInventory();

protected:
	//~ Begin UActorComponent Interface
	virtual void BeginPlay() override;
	//~ End UActorComponent Interface

	/** What Combine can make. Each recipe takes one or two ingredients, such as two green herbs or a green and a red. */
	UPROPERTY(EditAnywhere, Category = "Inventory|Hades")
	TObjectPtr<UInventoryRecipeBook> CombineRecipes;

private:
	/** Tells the player a pouch, or any other capacity upgrade, made room for more. */
	UFUNCTION()
	void HandleCapacityUpgraded(UInventoryComponent* Inventory, FGameplayTag ContainerTag, const UInventoryItemDefinition* Upgrade);

	FGameplayTag ChooseHand(FInventoryItemHandle Item) const;
	UHadesWeaponComponent* FindWeapons() const;

	/** Fills a gun from its ammo, taking from Preferred Ammo first when it loads the gun, such as the stack the player combined it with. */
	bool LoadGun(FInventoryItemHandle Gun, FInventoryItemHandle PreferredAmmo);

	/** Whichever of the two is a gun the other one loads. */
	FInventoryItemHandle FindGunLoadedBy(FInventoryItemHandle Item, FInventoryItemHandle Other) const;
};
