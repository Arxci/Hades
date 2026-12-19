#pragma once

#include "CoreMinimal.h"

#include "InventoryTypes.h"

class AActor;


/**
 * The healing items a hero carries, and the one quick heal would use now. The quick heal ability and the heal prompt both ask this, so the
 * prompt never names an item the key wouldn't use.
 */
struct HADES_API FHadesHealingItems
{
	/** Finds them in the hero's Inventory Component, with the health missing from its Vitals Component. */
	static FHadesHealingItems Find(const AActor* Hero);

	/** Every item with an Item.Stat.Healing value above 0 and an Inventory Item Use, in the order the inventory holds them. */
	TArray<FInventoryItemHandle> Candidates;

	/**
	 * The one quick heal would use: of the candidates Can Use Item accepts, the smallest that gives back all the health missing, or when none
	 * is enough, the largest. Unset when none can be used.
	 */
	FInventoryItemHandle Choice;
};
