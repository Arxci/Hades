#pragma once

#include "CoreMinimal.h"

#include "Shortcuts/InventoryShortcutComponent.h"

#include "HadesQuickSlotComponent.generated.h"

class UHadesInventoryComponent;
class UInputAction;
class UInventoryEquipmentComponent;
class UInventoryWeaponComponent;


/**
 * Shortcuts to the weapons the player carries: the plugin's shortcut slots, with the Hades rules on top. A slot takes only a weapon, which
 * is anything that goes in a hand, and the weapon stays where it is in the inventory. A weapon the player gains takes the first free slot by
 * itself, through the plugin's Auto Assign New Items. Activating a slot draws its weapon, or puts it away if it's the one in hand.
 * Each slot's Tag is the input tag that activates it, such as Input.QuickSlot.1. The hero binds each slot to the input action its input
 * config has for that tag, and widgets show the key the player has bound to that action, so rebinding a slot's key changes both.
 */
UCLASS(ClassGroup = (Inventory), meta = (BlueprintSpawnableComponent))
class HADES_API UHadesQuickSlotComponent : public UInventoryShortcutComponent
{
	GENERATED_BODY()

public:
	UHadesQuickSlotComponent();

	/** The slot whose weapon is in hand, 0 being the first. -1 while the hands are empty, and while the weapon in hand is on no slot. */
	UFUNCTION(BlueprintPure, Category = "Inventory|Shortcuts")
	int32 GetSlotInHand() const;

	/** What the player reads when a slot refuses an item, wherever it's said. */
	static FText GetRefusedText();

protected:
	//~ Begin UActorComponent Interface
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	//~ End UActorComponent Interface

	//~ Begin UInventoryShortcutComponent Interface
	virtual void NativeOnShortcutActivated(int32 SlotIndex, FInventoryItemHandle Item) override;
	virtual bool AcceptsItem_Implementation(int32 SlotIndex, FInventoryItemHandle Item) const override;
	virtual const UInputAction* GetSlotInputAction_Implementation(int32 SlotIndex) const override;
	//~ End UInventoryShortcutComponent Interface

private:
	/**
	 * What's in hand changes without the inventory changing, as it stays in the inventory, so the slots show it changed. Only the two hand
	 * slots count: anything else equipped, such as the light, changes nothing a slot shows.
	 */
	UFUNCTION()
	void HandleEquipmentChanged(FInventoryItemHandle Item, FGameplayTag Slot);

	/** The slot the player chose is marked as they press it, while the weapon in hand is still being put away. */
	UFUNCTION()
	void HandleSwitchStarted(UInventoryWeaponComponent* Component, FInventoryItemHandle Item);

	UHadesInventoryComponent* GetHadesInventory() const;

	UPROPERTY(Transient)
	TObjectPtr<UInventoryEquipmentComponent> Equipment;

	UPROPERTY(Transient)
	TObjectPtr<UInventoryWeaponComponent> Weapons;
};
