#pragma once

#include "CoreMinimal.h"

#include "GameplayTagContainer.h"

#include "InventoryTypes.h"

class UModularWeaponDefinition;
struct FInventoryRegistry;
struct FInventoryWeapon;
struct FModularWeaponMagazine;


/**
 * The numbers of an item that is a weapon: the item's own, with its attachments and the sockets next to it counted, or else those in the Stats of
 * its weapon asset. The weapon reads them here while it's equipped, and so does whoever asks about an item that isn't, so the two never disagree.
 */
namespace InventoryWeaponNumbers
{
	/** Null for an item that isn't a weapon. */
	const FInventoryWeapon* FindFragment(const FInventoryRegistry& Registry, FInventoryItemHandle Item);

	/** The weapon asset of an item. Null for an item that isn't a weapon, or whose fragment has none. */
	const UModularWeaponDefinition* FindWeapon(const FInventoryRegistry& Registry, FInventoryItemHandle Item);

	/** At least 1. */
	int32 GetLevel(const FInventoryRegistry& Registry, FInventoryItemHandle Item);

	/** Unset for a stat that nothing has. */
	TOptional<float> FindStat(const FInventoryRegistry& Registry, FInventoryItemHandle Item, const UModularWeaponDefinition& Weapon, const FGameplayTag& Stat);

	/** What the item keeps under a name, such as its loaded rounds. What attachments add doesn't count. */
	float GetValue(const FInventoryRegistry& Registry, FInventoryItemHandle Item, const UModularWeaponDefinition& Weapon, const FGameplayTag& Value);

	/** What that is as long as the item has no number of its own for it: the one in Stats, or else a full magazine for a magazine's Rounds. */
	float GetFirstValue(const FInventoryRegistry& Registry, FInventoryItemHandle Item, const UModularWeaponDefinition& Weapon, const FGameplayTag& Value);

	int32 GetMagazineSize(const FInventoryRegistry& Registry, FInventoryItemHandle Item, const UModularWeaponDefinition& Weapon, const FModularWeaponMagazine& Magazine);
}
