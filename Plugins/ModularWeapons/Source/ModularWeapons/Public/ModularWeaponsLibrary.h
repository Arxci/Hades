#pragma once

#include "CoreMinimal.h"

#include "Engine/EngineTypes.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "Templates/SubclassOf.h"

#include "ModularWeaponTypes.h"

#include "ModularWeaponsLibrary.generated.h"

class AModularProjectile;
class UGameplayAbility;
class UModularWeapon;


/** What an attack does, step by step, for abilities and weapon parts of the game's own. */
UCLASS()
class MODULARWEAPONS_API UModularWeaponsLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** The weapon an ability came with, in the ability of a Custom Ability action. Null in any other. */
	UFUNCTION(BlueprintPure, Category = "Weapons", meta = (DefaultToSelf = "Ability"))
	static UModularWeapon* GetWeaponFromAbility(const UGameplayAbility* Ability);

	/**
	 * Finds what the user aims at, as a Trace delivery does: from where they aim, then from the muzzle to what's there. What it can hit blocks
	 * the project's Weapon Channel. Each ray gives one result, whether it hit or not. It knows no Hit Effects, so a friend stops a ray too.
	 * @param Range How far it reaches, in centimeters.
	 * @param Rays How many rays, such as 8 for a shotgun.
	 * @param Spread The most a ray strays from the middle, in degrees, such as the Weapon Component's Get Spread.
	 * @param Radius How far around its line each ray hits, in centimeters.
	 * @param MuzzleSocket The socket on the weapon's mesh the second check starts from, such as Muzzle. None leaves that check out.
	 */
	UFUNCTION(BlueprintCallable, Category = "Weapons", meta = (AdvancedDisplay = "Radius, MuzzleSocket"))
	static TArray<FHitResult> WeaponTrace(UModularWeapon* Weapon, float Range = 5000.0f, int32 Rays = 1, float Spread = 0.0f, float Radius = 0.0f, FName MuzzleSocket = NAME_None);

	/**
	 * Launches a projectile from the weapon with its level and tags, and the credit to its user, as a Projectile delivery does.
	 * @param HitEffects What it does to whoever it hits. It takes its own copy along.
	 * @param Velocity Which way and how fast it starts, in centimeters a second.
	 * @param Strength Multiplies every amount, such as by how far an attack was charged.
	 * @param MuzzleSocket The socket on the weapon's mesh it's seen to leave from, such as Muzzle.
	 */
	UFUNCTION(BlueprintCallable, Category = "Weapons", meta = (AdvancedDisplay = "Strength, MuzzleSocket"))
	static AModularProjectile* LaunchWeaponProjectile(UModularWeapon* Weapon, TSubclassOf<AModularProjectile> Projectile, const TArray<FModularWeaponHitEffect>& HitEffects,
		FVector Velocity, float Strength = 1.0f, FName MuzzleSocket = NAME_None);

	/**
	 * Does something to everyone in a list of hits, with the weapon's level and tags, and the credit to its user. All of one target's results
	 * count as one hit. The Weapon Component's On Hit fires for each target. Returns how many it landed on.
	 * @param Strength Multiplies every amount, such as by how far an attack was charged.
	 */
	UFUNCTION(BlueprintCallable, Category = "Weapons", meta = (AdvancedDisplay = "Strength"))
	static int32 ApplyWeaponHits(UModularWeapon* Weapon, const TArray<FHitResult>& HitResults, const TArray<FModularWeaponHitEffect>& HitEffects, float Strength = 1.0f);
};
