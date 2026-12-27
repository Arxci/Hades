#pragma once

#include "CoreMinimal.h"

#include "GameplayTagContainer.h"
#include "UObject/ObjectKey.h"

#include "InventoryTypes.h"
#include "ModularWeaponComponent.h"

#include "InventoryWeaponComponent.generated.h"

class UInventoryComponent;
class UInventoryEquipmentComponent;
class UInventoryEquipRules;
class UInventoryItemDefinition;
class UInventoryItemWeapon;
class UInventorySubsystem;
class UInventoryWeaponComponent;
class UModularWeapon;
class UModularWeaponDefinition;
struct FInventoryEquippedItem;
struct FInventoryRegistry;
struct FModularWeaponMagazine;


DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FInventoryWeaponSwitchSignature, UInventoryWeaponComponent*, Component, FInventoryItemHandle, Item);


/**
 * The Weapon Component for an actor whose weapons are items: it needs an Inventory Component and an Inventory Equipment Component next to it.
 * Equipping an item with an Inventory Weapon fragment takes its weapon out, and unequipping it puts the weapon away. From the first time it's
 * equipped, the actor has the weapon for as long as they carry the item, so a hot weapon is still hot after a switch. What's attached to another
 * item, such as a grenade launcher under a rifle, they have for as long as it's attached.
 * Every weapon in an equipment slot is out. Keep those that wait, such as on a belt, in a container that isn't equipment, and take them out
 * with Switch To Item.
 * Reloads take the ammo out of the inventory.
 * To wait for a weapon's Put Away before the next one comes out, use Switch To Item and Put Away Item instead of the Equipment Component's
 * Equip In Place and Unequip Item, which swap at once.
 */
UCLASS(Blueprintable, ClassGroup = (Weapons), HideCategories = (Ammo), meta = (BlueprintSpawnableComponent))
class MODULARINVENTORYWEAPONS_API UInventoryWeaponComponent : public UModularWeaponComponent
{
	GENERATED_BODY()

public:
	UInventoryWeaponComponent();

	UFUNCTION(BlueprintPure, Category = "Weapons|Items", meta = (DefaultToSelf = "Actor"))
	static UInventoryWeaponComponent* FindInventoryWeaponComponent(const AActor* Actor);

	// Switching.
	/**
	 * Puts away what's in the way, then equips the item in place, where it draws. In the way is what equipping it unequips: what the slot holds,
	 * and what the equip rules' Blocked Slots keep apart from it. For a weapon, so is one that isn't an item, such as fists.
	 * Called again meanwhile, the last call wins, and the item that is being put away comes back out when it's the one. Two that can be equipped at
	 * once, such as one for each hand, both arrive. A Put Away that something cuts short, such as a stagger, still finishes the switch. Without a Put
	 * Away to play, or while the game is paused, it switches at once.
	 * Works for any item that can be equipped in place, such as a lantern, so one call serves every quick slot.
	 * @param Slot Where to equip it. Empty is the first of the Slots in its equip rules, so name one when that stands for several, such as
	 * Equipment.Slot.Hand for both hands.
	 * @return False when it can't be equipped in place there, such as an item that sits in an equipment slot. Nothing changes then.
	 */
	UFUNCTION(BlueprintCallable, Category = "Weapons|Items")
	bool SwitchToItem(FInventoryItemHandle Item, FGameplayTag Slot);

	/**
	 * Puts the item away, then unequips it. At once without a Put Away to play, or while the game is paused. For the item Switch To Item is on
	 * its way to, it calls that off and leaves the hands empty. An attachment comes off at once, and what it's on stays out.
	 * @return False when it isn't equipped, and nothing is on its way to it. Also when it's in an equipment slot and there's no room for it in the
	 * rest of the inventory.
	 */
	UFUNCTION(BlueprintCallable, Category = "Weapons|Items")
	bool PutAwayItem(FInventoryItemHandle Item);

	/**
	 * The item Switch To Item is on its way to, until it's equipped, such as to mark its quick slot at once. Unset when there's none.
	 * @param Slot Only the one on its way to this slot, such as to one of two hands. Empty is the one that started last.
	 */
	UFUNCTION(BlueprintPure, Category = "Weapons|Items")
	FInventoryItemHandle GetItemSwitchingTo(FGameplayTag Slot = FGameplayTag()) const;

	// Items and their weapons.
	/**
	 * The item a weapon is, also once the actor no longer has the weapon, such as in On Weapon Unequipped. Unset for one that isn't an item, such as
	 * claws.
	 */
	UFUNCTION(BlueprintPure, Category = "Weapons|Items")
	FInventoryItemHandle GetItemForWeapon(const UModularWeapon* Weapon) const;

	/** The weapon an item is. Null for an item that isn't a weapon, or was never equipped. */
	UFUNCTION(BlueprintPure, Category = "Weapons|Items")
	UModularWeapon* GetWeaponForItem(FInventoryItemHandle Item) const;

	// For any weapon item, equipped or not, such as for an inventory screen.
	/** Whether the item has an Inventory Weapon fragment. */
	UFUNCTION(BlueprintPure, Category = "Weapons|Items")
	bool IsWeaponItem(FInventoryItemHandle Item) const;

	/**
	 * One of its stats, such as Item.Stat.Damage, with its level and attachments counted: what Get Stat says once it's equipped. 1 for a stat it
	 * doesn't have, and 0 for an item that isn't a weapon.
	 */
	UFUNCTION(BlueprintPure, Category = "Weapons|Items")
	float GetItemStat(FInventoryItemHandle Item, FGameplayTag Stat) const;

	/** The rounds loaded in its first magazine. 0 for an item without one. */
	UFUNCTION(BlueprintPure, Category = "Weapons|Items")
	int32 GetItemRounds(FInventoryItemHandle Item) const;

	/** How many rounds fit in its first magazine, with its attachments counted. 0 for an item without one. */
	UFUNCTION(BlueprintPure, Category = "Weapons|Items")
	int32 GetItemMagazineSize(FInventoryItemHandle Item) const;

	/** The rounds in the inventory to load its first magazine with, or to shoot for a weapon without one, such as a bow. -1 when they never run out. */
	UFUNCTION(BlueprintPure, Category = "Weapons|Items")
	int32 GetItemSpareRounds(FInventoryItemHandle Item) const;

	/** Whether Ammo is an item that loads Item, such as to offer combining the two. */
	UFUNCTION(BlueprintPure, Category = "Weapons|Items")
	bool IsAmmoForItem(FInventoryItemHandle Item, FInventoryItemHandle Ammo) const;

	/**
	 * Loads a weapon item from one stack of ammo, as far as both go, such as when the player combines the two in an inventory screen. At once,
	 * without its Reload playing. Returns the rounds that went in.
	 */
	UFUNCTION(BlueprintCallable, Category = "Weapons|Items")
	int32 LoadWeaponFromStack(FInventoryItemHandle Item, FInventoryItemHandle Ammo);

	/**
	 * Switch To Item or Put Away Item was called, before anything is put away. It also comes when a switch is called off, such as because its item
	 * left the inventory meanwhile. Item is what Get Item Switching To gives now: unset once nothing is on its way, such as for empty hands.
	 */
	UPROPERTY(BlueprintAssignable, Category = "Weapons|Items")
	FInventoryWeaponSwitchSignature OnSwitchStarted;

	//~ Begin UModularWeaponComponent Interface
	virtual void UnequipWeapon(UModularWeapon* Weapon) override;
	virtual void SwitchToWeapon(UModularWeapon* Weapon) override;
	virtual void PutAwayWeapon(UModularWeapon* Weapon = nullptr) override;
	virtual void AddSpareAmmo(FGameplayTag Ammo, int32 Count) override;
	//~ End UModularWeaponComponent Interface

protected:
	//~ Begin UActorComponent Interface
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	//~ End UActorComponent Interface

	//~ Begin UModularWeaponComponent Interface
	virtual int32 CountSpareAmmo(FGameplayTag Ammo) const override;
	virtual int32 TakeSpareAmmo(FGameplayTag Ammo, int32 Count) override;
	virtual int32 LoadRounds(UModularWeapon& Weapon, const FModularWeaponMagazine& Magazine, int32 Count) override;
	virtual void GiveStartingWeapons() override;
	virtual void StartSwitch(UModularWeapon* Weapon) override;
	virtual void UpdateSwitch() override;
	virtual void BeginPutAway(UModularWeapon& Weapon, bool bAtOnce = false) override;
	//~ End UModularWeaponComponent Interface

private:
	/** A switch that Switch To Item was called for, until its item is equipped. There can be one for each slot, such as for each of two hands. */
	struct FItemSwitch
	{
		FInventoryItemHandle Item;
		FGameplayTag Slot;

		/** What was equipped in the way of it already. Anything else there was equipped by someone else since, and calls the switch off. */
		TArray<FInventoryItemHandle> ItemsToReplace;

		/** Whether the Equipment Component was asked to equip it. In the middle of a change of its own, it does that right after. */
		bool bAsked = false;
	};

	UFUNCTION()
	void HandleItemEquipped(FInventoryItemHandle Item, FGameplayTag Slot);

	UFUNCTION()
	void HandleItemUnequipped(FInventoryItemHandle Item, FGameplayTag Slot);

	UFUNCTION()
	void HandleItemCosmeticsApplied(FInventoryItemHandle Item, FGameplayTag Slot);

	UFUNCTION()
	void HandleInventoryChanged(UInventoryComponent* ChangedInventory);

	// Items, and the weapons they are.
	/** Null before play begins, and in a world without items. */
	const FInventoryRegistry* FindRegistry() const;

	/** The weapon asset of an item. Null for an item that isn't a weapon. */
	const UModularWeaponDefinition* FindWeaponAsset(FInventoryItemHandle Item) const;

	/** The weapon an item is, once it was made. */
	UInventoryItemWeapon* FindItemWeapon(FInventoryItemHandle Item) const;

	/** The same weapon, when the actor has it and it's an item. Null for every other weapon, such as claws, or a grenade that was the last one. */
	UInventoryItemWeapon* FindItemWeapon(const UModularWeapon* Weapon) const;

	/** The weapon of an equipped item, made now when it's the first time. Null for an item that isn't a weapon. */
	UInventoryItemWeapon* FindOrMakeWeapon(FInventoryItemHandle Item, bool bLoadAtOnce);

	/** The weapon an equipped item is attached to, such as the rifle a grenade launcher is under. Null for most. */
	UInventoryItemWeapon* FindParentWeapon(FInventoryItemHandle Item) const;

	/** What the Equipment Component keeps about an equipped item. Null when it isn't equipped. Anything that equips makes it invalid. */
	const FInventoryEquippedItem* FindEntry(FInventoryItemHandle Item) const;

	/** The item that is equipped and put away with a weapon: its own, or the one that is attached to in the end, such as the rifle. */
	FInventoryItemHandle FindTopItem(const UInventoryItemWeapon& Weapon) const;
	FInventoryItemHandle FindTopItem(FInventoryItemHandle Item) const;

	/**
	 * The weapons to put away before an item can be unequipped: its own, or what is attached to one that isn't a weapon itself, such as a gun on a
	 * shield.
	 */
	TArray<UInventoryItemWeapon*> FindWeaponsOf(FInventoryItemHandle TopItem) const;

	/**
	 * Whether the actor carries an item, and has it on another one when that's given. The Equipment Component can say that a dropped item is
	 * equipped, as it can hear of the change after this component.
	 */
	bool CarriesItem(FInventoryItemHandle Item, FInventoryItemHandle AttachedTo) const;

	/** Whether its item left the inventory, or what it was attached to. */
	bool HasLostItem(const UInventoryItemWeapon& Weapon) const;
	void UpdateLevel(UInventoryItemWeapon& Weapon);

	// Taking them out, and putting them away.
	/**
	 * Brings items and weapons together, whatever changed: goes on with a switch, unequips what was put away, and takes out what is equipped.
	 * Everything that changes something calls it, and it can be called any number of times.
	 */
	void UpdateItems();

	/** Goes on with a switch: puts away what's in the way, and equips its item once that's away. */
	void UpdateItemSwitch(FInventoryItemHandle Item, FGameplayTag Slot);

	/** Unequips every item whose weapon was put away on purpose, once it's away. */
	void UnequipPutAwayItems();

	/**
	 * Has the Equipment Component unequip an item, also one that is equipped in place and sits in an equipment slot as well. What comes of it waits
	 * for Update Items. Returns false when it can't be, such as without room for it.
	 */
	bool UnequipItem(FInventoryItemHandle Item);
	void TakeOutEquippedItems(bool bAtOnce);

	/** Takes out everything that is equipped, without its Draw, as play begins or the ability system comes. */
	void TakeOutAtOnce();
	void TakeOut(UInventoryItemWeapon& Weapon, bool bSkipDraw);

	/** Whether an item's weapon should be out, and isn't. */
	bool HasToComeOut(const UInventoryItemWeapon& Weapon) const;

	// Where Switch To Item is going.
	FItemSwitch* FindItemSwitch(FInventoryItemHandle Item, FGameplayTag Slot);

	/** Forgets switches. What the Equipment Component was asked to equip for one, it's asked to unequip again. Returns whether there was one. */
	bool RemoveItemSwitches(TFunctionRef<bool(const FItemSwitch&)> Predicate);

	/** The same, and tells it. */
	void CallOffItemSwitches(TFunctionRef<bool(const FItemSwitch&)> Predicate);

	/**
	 * Calls off those to a weapon, for empty hands or for a weapon that isn't an item. Returns false when whoever heard of it switches to another
	 * weapon that is an item.
	 */
	bool CallOffWeaponSwitches();

	const UInventoryEquipRules* FindEquipRules(FInventoryItemHandle Item) const;

	/** Whether the Equipment Component keeps an item equipped next to another one: in slots of their own, which the equip rules of neither block. */
	bool CanEquipBoth(FInventoryItemHandle Item, FGameplayTag Slot, FInventoryItemHandle OtherItem, FGameplayTag OtherSlot) const;

	/** Whether the Equipment Component's Equip In Place would work. */
	bool CanEquipInPlace(FInventoryItemHandle Item, FGameplayTag Slot) const;
	bool IsEquippedIn(FInventoryItemHandle Item, FGameplayTag Slot) const;

	/** Whether there's room for it. One that is equipped in place needs none. */
	bool CanUnequip(FInventoryItemHandle Item) const;

	/** Whether an equipped item was put away on purpose, and is about to be unequipped. */
	bool IsLeaving(FInventoryItemHandle TopItem) const;

	/** Takes that back. */
	void KeepEquipped(FInventoryItemHandle TopItem);

	/** Whether an equipped item, or a weapon that is out, has to go before the item of a switch can be equipped. */
	bool IsInTheWay(const FInventoryEquippedItem& Entry, const FItemSwitch& Switch) const;
	bool IsInTheWay(const UModularWeapon& Weapon, const FItemSwitch& Switch) const;

	/** The same for any of the switches. */
	bool HasToMakeWay(const FInventoryEquippedItem& Entry) const;

	// Ammo.
	/** Every stack in the inventory that is an ammo, in the inventory's order. */
	TArray<FInventoryItemHandle> FindAmmoItems(FGameplayTag Ammo) const;
	int32 CountRounds(FInventoryItemHandle Item, const UModularWeaponDefinition& Weapon, const FModularWeaponMagazine& Magazine) const;

	/** Everything On Ammo Changed tells about: the rounds in each magazine, how many fit, and those left for it. */
	TArray<int32> CountAmmo(const UModularWeapon& Weapon) const;

	/** Keeps the numbers of a weapon that is new. */
	void RememberNewAmmo();

	/** Tells about every weapon whose numbers aren't what they were. */
	void TellAmmoChanges();

	UPROPERTY(Transient)
	TObjectPtr<UInventoryComponent> Inventory;

	UPROPERTY(Transient)
	TObjectPtr<UInventoryEquipmentComponent> Equipment;

	TWeakObjectPtr<UInventorySubsystem> Subsystem;

	/** The one that started last comes last. */
	TArray<FItemSwitch> ItemSwitches;

	/** Items that aren't weapons, and that Put Away Item was called for. */
	TArray<FInventoryItemHandle> ItemsToUnequip;

	/** Items that the Equipment Component was asked to unequip. In the middle of a change of its own, it does that right after. */
	TArray<FInventoryItemHandle> ItemsAskedToUnequip;

	bool bUpdatingItems = false;
	bool bUpdateItemsAgain = false;

	/** Until then play begins, and what is equipped comes out without its Draw. The owner's own Begin Play counts too, in C++ and in Blueprint. */
	bool bHasTicked = false;

	/** What Count Ammo said last, for each weapon. */
	TMap<TObjectKey<UModularWeapon>, TArray<int32>> KnownAmmo;

	/** Items whose Inventory Weapon has no Weapon, and that were warned about. */
	TSet<TObjectKey<UInventoryItemDefinition>> ItemsWithoutWeapon;
};
