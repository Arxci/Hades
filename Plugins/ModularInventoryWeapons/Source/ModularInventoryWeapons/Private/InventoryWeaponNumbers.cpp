#include "InventoryWeaponNumbers.h"

#include "Data/InventoryItemDefinition.h"
#include "InventoryGameplayTags.h"
#include "InventoryRegistry.h"
#include "ModularWeaponDefinition.h"
#include "ModularWeaponRules.h"

#include "InventoryWeapon.h"

const FInventoryWeapon* InventoryWeaponNumbers::FindFragment(const FInventoryRegistry& Registry, FInventoryItemHandle Item)
{
	const FInventoryItemRecord* Record = Registry.FindItem(Item);
	return Record && Record->Definition ? Record->Definition->FindFragment<FInventoryWeapon>() : nullptr;
}

const UModularWeaponDefinition* InventoryWeaponNumbers::FindWeapon(const FInventoryRegistry& Registry, FInventoryItemHandle Item)
{
	const FInventoryWeapon* Fragment = FindFragment(Registry, Item);
	return Fragment ? Fragment->Weapon.Get() : nullptr;
}

int32 InventoryWeaponNumbers::GetLevel(const FInventoryRegistry& Registry, FInventoryItemHandle Item)
{
	return FMath::Max(1, FMath::RoundToInt(Registry.GetTagValue(Item, InventoryGameplayTags::Item_Level)));
}

TOptional<float> InventoryWeaponNumbers::FindStat(const FInventoryRegistry& Registry, FInventoryItemHandle Item, const UModularWeaponDefinition& Weapon, const FGameplayTag& Stat)
{
	if (!Stat.IsValid())
	{
		return {};
	}

	// Without a number of the item's own, this is only what its attachments and the sockets next to it add.
	const float FromItem = Registry.GetEffectiveTagValue(Item, Stat);
	if (Registry.HasTagValue(Item, Stat))
	{
		return FromItem;
	}
	const TOptional<float> Listed = Weapon.FindStat(Stat, GetLevel(Registry, Item));
	if (Listed.IsSet())
	{
		return *Listed + FromItem;
	}
	return FromItem != 0.0f ? TOptional<float>(1.0f + FromItem) : TOptional<float>();
}

float InventoryWeaponNumbers::GetValue(const FInventoryRegistry& Registry, FInventoryItemHandle Item, const UModularWeaponDefinition& Weapon, const FGameplayTag& Value)
{
	return Registry.HasTagValue(Item, Value) ? ModularWeaponRules::ClampKeptValue(Registry.GetTagValue(Item, Value)) : GetFirstValue(Registry, Item, Weapon, Value);
}

float InventoryWeaponNumbers::GetFirstValue(const FInventoryRegistry& Registry, FInventoryItemHandle Item, const UModularWeaponDefinition& Weapon, const FGameplayTag& Value)
{
	const TOptional<float> Listed = Weapon.FindStat(Value, GetLevel(Registry, Item));
	if (Listed.IsSet())
	{
		return ModularWeaponRules::ClampKeptValue(*Listed);
	}
	const FModularWeaponMagazine* Magazine = Value.IsValid() ? Weapon.FindMagazine(Value) : nullptr;
	return Magazine ? static_cast<float>(GetMagazineSize(Registry, Item, Weapon, *Magazine)) : 0.0f;
}

int32 InventoryWeaponNumbers::GetMagazineSize(const FInventoryRegistry& Registry, FInventoryItemHandle Item, const UModularWeaponDefinition& Weapon,
	const FModularWeaponMagazine& Magazine)
{
	// As with every number of a weapon, a stat found nowhere counts as 1.
	const FGameplayTag& Stat = Magazine.Size.Stat;
	const float Multiplier = Stat.IsValid() ? FindStat(Registry, Item, Weapon, Stat).Get(1.0f) : 1.0f;
	return ModularWeaponRules::ToCount(ModularWeaponRules::MakeSafe(Magazine.Size.Value * Multiplier));
}
