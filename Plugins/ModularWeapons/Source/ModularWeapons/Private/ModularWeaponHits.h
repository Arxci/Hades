#pragma once

#include "CoreMinimal.h"

#include "Engine/HitResult.h"

#include "ModularHitTypes.h"
#include "ModularWeaponTypes.h"

class AActor;
class UModularWeapon;


/** What a weapon does to whoever it hits. */
namespace ModularWeaponHits
{
	/** Whether at least one of the Hit Effects is for someone, by Who alone. Without any, everyone counts. */
	bool AreFor(TConstArrayView<FModularWeaponHitEffect> HitEffects, const AActor* User, const AActor& Target);
	bool AreFor(TConstArrayView<FModularHitEffect> HitEffects, const FModularHitSource& Source, const AActor& Target);

	/** Tells of a hit that landed, through On Hit of the Weapon Component. Nobody hears of it once that's gone, or without a weapon. */
	void Tell(UModularWeapon* Weapon, const FModularHit& Hit);

	/**
	 * Hits everyone among the results once, from every place they were met, in the order they were met. OnLanded hears of each hit that landed.
	 * Walls and rays that met nothing may be among them.
	 */
	void Land(const UModularWeapon& Weapon, const TArray<FHitResult>& HitResults, const TArray<FModularWeaponHitEffect>& HitEffects, float Strength, TFunctionRef<void(const FModularHit&)> OnLanded);
}
