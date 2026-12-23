#pragma once

#include "CoreMinimal.h"

#include "Templates/SubclassOf.h"

#include "ModularHitTypes.h"
#include "ModularWeaponTypes.h"

class AActor;
class AModularProjectile;
class UModularWeapon;
class UModularWeaponAction_Attack;


/**
 * Launches the projectiles of one attack, from where they're seen to leave the weapon. It takes all it needs from the weapon before the first one,
 * as the game's own code in a projectile's Begin Play can take the weapon away.
 */
class FModularProjectileLauncher
{
public:
	FModularProjectileLauncher(const UModularWeapon& Weapon, TSubclassOf<AModularProjectile> InClass, const TArray<FModularWeaponHitEffect>& InHitEffects, FName MuzzleSocket, float Strength);

	/** Where they start. */
	const FVector& GetStart() const { return Start; }

	/**
	 * Launches one. Null once the user is gone, and when it's gone itself by the end of its Begin Play.
	 * @param ExplosionRadius How far its explosion reaches. 0 keeps the Radius of its own.
	 * @param Attack Hears of its hits. Null tells the weapon itself.
	 */
	AModularProjectile* Launch(const FVector& Velocity, const FRotator& Facing, float ExplosionRadius = 0.0f, UModularWeaponAction_Attack* Attack = nullptr) const;

private:
	/** The muzzle, or whatever is on the way there from the user's eyes, such as the wall that the weapon sticks through. */
	FVector FindStart(const UModularWeapon& Weapon, FName MuzzleSocket) const;

	TSubclassOf<AModularProjectile> Class;
	TWeakObjectPtr<AActor> User;
	FModularHitSource Source;
	TArray<FModularHitEffect> HitEffects;
	FVector Start;
};
