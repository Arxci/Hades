#include "Validation/InventoryWeaponItemValidator.h"

#include "Misc/DataValidation.h"

#include "Data/InventoryEquipRules.h"
#include "Data/InventoryItemCosmetics.h"
#include "Data/InventoryItemDefinition.h"
#include "Data/InventoryStackRules.h"
#include "InventoryWeapon.h"
#include "ModularWeaponDefinition.h"

#define LOCTEXT_NAMESPACE "InventoryWeaponItemValidator"

namespace
{
	/** Every stat a weapon multiplies: those of its actions, and the ones its magazines have their size from. */
	FGameplayTagContainer GatherMultipliedStats(const UModularWeaponDefinition& Weapon)
	{
		FGameplayTagContainer Stats;
		Weapon.GatherStats(Stats);
		for (const FModularWeaponMagazine& Magazine : Weapon.Magazines)
		{
			Stats.AddTag(Magazine.Size.Stat);
		}
		return Stats;
	}

	/** Warns about what an item and its weapon asset don't agree on. */
	void ValidateItemWithWeapon(const UInventoryItemDefinition& Item, const UModularWeaponDefinition& Weapon, FDataValidationContext& Context)
	{
		const FText WeaponName = FText::FromName(Weapon.GetFName());

		if (!Item.EquipRules || Item.EquipRules->Slots.IsEmpty())
		{
			Context.AddWarning(LOCTEXT("NoSlot", "The item has no Equip Rules with a slot in them, so it can't be equipped, and its weapon never comes out. Give it the slots it fits in, such as a hand."));
		}

		for (const FGameplayTag& Stat : GatherMultipliedStats(Weapon))
		{
			if (!Item.FindTagValue(Stat) && !Weapon.FindStat(Stat, 1).IsSet())
			{
				Context.AddWarning(FText::Format(LOCTEXT("StatNowhere", "The weapon {0} uses the stat {1}, but it's neither in the item's Tag Values nor in the weapon's Stats, so it counts as 1. Add it to one of them."),
					WeaponName, FText::FromName(Stat.GetTagName())));
			}
		}

		// A magazine's Rounds can be in here too. A 0 is there on purpose: it's for the weapon's other items, which don't have the stat.
		for (const FModularWeaponStat& Stat : Weapon.Stats)
		{
			if (Item.FindTagValue(Stat.Stat) && Weapon.FindStat(Stat.Stat, 1).Get(0.0f) != 0.0f)
			{
				Context.AddWarning(FText::Format(LOCTEXT("StatTwice", "{0} is in the item's Tag Values and in the Stats of its weapon {1}. The item's counts, and the one in Stats does nothing for this item. Remove it from the item, or from Stats when nothing else with this weapon needs it."),
					FText::FromName(Stat.Stat.GetTagName()), WeaponName));
			}
		}

		if (Item.StackRules && Item.StackRules->MaxStackSize > 1 && !Weapon.Magazines.IsEmpty())
		{
			Context.AddWarning(FText::Format(LOCTEXT("StackWithMagazine", "The item stacks, and its weapon {0} has Magazines. All of a stack share the rounds of one, so shooting one empties the others. Set Max Stack Size to 1, or let the weapon do without a magazine."), WeaponName));
		}

		if (!Weapon.Look.Actor.IsNull() && Item.Cosmetics && !Item.Cosmetics->Pieces.IsEmpty())
		{
			Context.AddWarning(FText::Format(LOCTEXT("LookAndPieces", "The item has Pieces, and its weapon {0} has a Look with an Actor, so both show. Clear the Actor of the Look, which is for a weapon without an item."), WeaponName));
		}
	}
}

bool UInventoryWeaponItemValidator::CanValidateAsset_Implementation(const FAssetData& InAssetData, UObject* InObject, FDataValidationContext& InContext) const
{
	return InObject && InObject->IsA<UInventoryItemDefinition>();
}

EDataValidationResult UInventoryWeaponItemValidator::ValidateLoadedAsset_Implementation(const FAssetData& InAssetData, UObject* InAsset, FDataValidationContext& Context)
{
	const UInventoryItemDefinition* Item = CastChecked<UInventoryItemDefinition>(InAsset);

	if (Item->InstanceFragments.ContainsByPredicate([](const FInstancedStruct& Fragment) { return Fragment.GetPtr<FInventoryWeapon>() != nullptr; }))
	{
		Context.AddWarning(LOCTEXT("InstanceFragment", "The Inventory Weapon under Instance Fragments does nothing. Move it to Fragments."));
	}

	if (const FInventoryWeapon* Fragment = Item->FindFragment<FInventoryWeapon>())
	{
		if (Fragment->Weapon)
		{
			ValidateItemWithWeapon(*Item, *Fragment->Weapon, Context);
		}
		else
		{
			Context.AddWarning(LOCTEXT("NoWeapon", "The Inventory Weapon has no Weapon, so equipping the item takes nothing out. Set it to the weapon asset that says what the item does, or remove the fragment."));
		}
	}

	AssetPasses(Item);
	return EDataValidationResult::Valid;
}

#undef LOCTEXT_NAMESPACE
