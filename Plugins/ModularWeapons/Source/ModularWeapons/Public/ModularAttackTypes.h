#pragma once

#include "CoreMinimal.h"

#include "GameplayEffectTypes.h"
#include "GameplayTagContainer.h"

#include "ModularWeaponTypes.h"

#include "ModularAttackTypes.generated.h"

class UModularWeapon;
class UModularWeaponAction_Attack;


/** How far an attack's shots stray from where the user aims. All zeros hits the middle every time. */
USTRUCT(BlueprintType)
struct MODULARWEAPONS_API FModularWeaponSpread
{
	GENERATED_BODY()

	/** The most a shot strays from the middle, in degrees, for the first shot. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spread")
	FModularNumber Angle;

	/** Added by each attack, in degrees, so firing without a pause is less accurate. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spread")
	FModularNumber AddedPerAttack;

	/** The most that can be added, in degrees. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spread")
	FModularNumber MaxAdded;

	/** How much of what was added goes away each second, in degrees. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spread")
	FModularNumber RecoveryPerSecond;

	/** Seconds after an attack before it starts to go away. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spread", meta = (ClampMin = "0", Units = "s"))
	float RecoveryDelay = 0.0f;

	/**
	 * Tags the user must have or must not have for it to go away, such as Weapon.Action.Aim, so a weapon only settles while it's aimed. Empty is
	 * always.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spread")
	FGameplayTagRequirements RecoversWhile;

	/** Added each second while Recovers While doesn't let it go away, in degrees, up to Max Added. 0 leaves it as it is until then. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spread")
	FModularNumber GrowthPerSecond;

	/** Changes how fast it goes away while the user has a tag, such as 1.5 while crouching. Several multiply each other. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spread", meta = (TitleProperty = "Tag"))
	TArray<FModularTagMultiplier> RecoveryMultipliers;

	/** Changes the whole spread while the user has a tag, such as 0.3 while aiming. Several multiply each other. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spread", meta = (TitleProperty = "Tag"))
	TArray<FModularTagMultiplier> Multipliers;
};


/**
 * What an attack looks and sounds like, as Gameplay Cues. Each gets the weapon's tags, so one cue can play a quiet shot for a weapon with a
 * suppressor. Each also gets the weapon's mesh to attach to, and Hit what was hit. All optional.
 */
USTRUCT(BlueprintType)
struct MODULARWEAPONS_API FModularWeaponCues
{
	GENERATED_BODY()

	/** Once for each attack, at the muzzle, such as a shot's flash and sound. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cues", meta = (Categories = "GameplayCue"))
	FGameplayTag Use;

	/** From when it starts to charge until it goes off or is called off, such as a bow's creak. For the Charge trigger. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cues", meta = (Categories = "GameplayCue"))
	FGameplayTag Charge;

	/** From the first attack until the user stops, such as a flamethrower's flame. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cues", meta = (Categories = "GameplayCue"))
	FGameplayTag Loop;

	/**
	 * Once for each ray, from the muzzle to where it ended, whether it hit or not, such as a tracer. In the cue, Location is where it ended, and
	 * the Trace Start of the Effect Context's hit result is the muzzle.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cues", meta = (Categories = "GameplayCue"))
	FGameplayTag Trail;

	/**
	 * Wherever something was hit, a wall included, such as sparks or blood. Someone none of the Hit Effects is for doesn't count. The cue can go by
	 * the surface's physical material. A projectile has an Impact Cue of its own instead.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cues", meta = (Categories = "GameplayCue"))
	FGameplayTag Hit;

	/** The attack couldn't be paid for, such as the click of an empty gun. Once for each press. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cues", meta = (Categories = "GameplayCue"))
	FGameplayTag Empty;
};


/** What an AI hears of an attack, through its hearing sense. The noise is tagged with the action's tag, to tell a shot from a footstep. */
USTRUCT(BlueprintType)
struct MODULARWEAPONS_API FModularWeaponNoise
{
	GENERATED_BODY()

	/** How loud it is, such as 1 times Item.Stat.Noise for a suppressor that lowers it. 0 makes no noise. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Noise")
	FModularNumber Loudness = 1.0f;

	/** The furthest it's heard at a Loudness of 1, in centimeters. 0 leaves it to how far each AI hears. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Noise")
	FModularNumber Range;
};


/** One attack as it goes off: one shot, swing or throw. */
USTRUCT(BlueprintType)
struct MODULARWEAPONS_API FModularAttack
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Attack")
	TObjectPtr<UModularWeapon> Weapon;

	/** The weapon's attack that went off. */
	UPROPERTY(BlueprintReadOnly, Category = "Attack")
	TObjectPtr<UModularWeaponAction_Attack> Action;

	/** Multiplies what its hits do, such as by how far it was charged. */
	UPROPERTY(BlueprintReadOnly, Category = "Attack")
	float Strength = 1.0f;

	/** Where the user aimed from, and which way. */
	UPROPERTY(BlueprintReadOnly, Category = "Attack")
	FVector AimStart = FVector::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "Attack")
	FVector AimDirection = FVector::ForwardVector;

	/** The most its shots stray from there, in degrees. */
	UPROPERTY(BlueprintReadOnly, Category = "Attack")
	float Spread = 0.0f;
};
