#pragma once

#include "CoreMinimal.h"

#include "GameplayTagContainer.h"

#include "InventoryTypes.h"
#include "ModularWeapon.h"

#include "InventoryItemWeapon.generated.h"

class UInventoryEquipmentComponent;
class UInventorySubsystem;
struct FInventoryRegistry;


/** Whether a weapon's item is unequipped once the weapon is away. */
enum class EInventoryWeaponLeaving : uint8
{
	/** It stays equipped, so its weapon is out or comes out. */
	No,

	/** The weapon was put away on purpose, and its item follows. */
	WhenAway,

	/** The Equipment Component was asked to unequip it. In the middle of a change of its own, it does that right after. */
	Asked
};


/**
 * A weapon that is an item. Its numbers and tags are the item's, its meshes are what the item's pieces put into the world, and using up one takes
 * one from the item's stack.
 */
UCLASS()
class UInventoryItemWeapon : public UModularWeapon
{
	GENERATED_BODY()

public:
	/** Says which item it is, before the Weapon Component gets it. */
	void SetItem(FInventoryItemHandle InItem, UInventorySubsystem* InSubsystem, UInventoryEquipmentComponent* InEquipment);

	FInventoryItemHandle GetItem() const { return Item; }

	/** Gives the item the numbers the weapon starts with, where it has none of its own, so they are saved with it and go where it goes. */
	void WriteFirstValues();

	/** Takes over the item's level. Returns whether it's another one now. */
	bool UpdateLevel();

	//~ Begin UModularWeapon Interface
	virtual FGameplayTagContainer GetWeaponTags() const override;
	virtual float GetWeaponValue(FGameplayTag Value) const override;
	virtual void SetWeaponValue(FGameplayTag Value, float NewValue) override;
	//~ End UModularWeapon Interface

	EInventoryWeaponLeaving Leaving = EInventoryWeaponLeaving::No;

protected:
	//~ Begin UModularWeapon Interface
	virtual TOptional<float> FindStat(FGameplayTag Stat) const override;
	virtual void ExplainStat(FGameplayTag Stat, TArray<FString>& OutLines) const override;
	virtual void GatherMeshes(TArray<UMeshComponent*>& OutMeshes) const override;
	virtual bool UseUpOne() override;
	virtual void InitializeValues() override;
	virtual bool IsReadyToDraw() const override;
	virtual bool IsKeptElsewhere() const override { return true; }
	//~ End UModularWeapon Interface

private:
	/** Null once the item is gone, such as with the last grenade of a stack. */
	FInventoryRegistry* FindRegistry() const;

	/** Keeps the item's numbers and tags as they are, for an attack that is still on its way once the item is gone. */
	void RememberItem();

	/** Makes what's left of a stack as good as new, such as the second knife once the first one broke. */
	void RenewBrokenValues(FInventoryRegistry& Registry) const;

	FInventoryItemHandle Item;
	TWeakObjectPtr<UInventorySubsystem> Subsystem;
	TWeakObjectPtr<UInventoryEquipmentComponent> Equipment;

	/** What the item's stats and tags were, once it's gone. */
	TMap<FGameplayTag, float> LastStats;
	FGameplayTagContainer LastTags;
};
