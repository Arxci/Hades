#pragma once

#include "CoreMinimal.h"

#include "GameplayTagContainer.h"
#include "ScalableFloat.h"
#include "UObject/SoftObjectPtr.h"

#include "ModularHitTypes.h"

#include "ModularWeaponTypes.generated.h"

class AActor;
class UAnimationAsset;
class UAnimInstance;
class UAnimMontage;
class UModularWeaponDefinition;


/**
 * A number of a weapon, such as its range or its recoil: Value on its own, or Value times one of the weapon's stats.
 * - Value 25 without a Stat is 25, for a weapon that never changes, such as an enemy's.
 * - Value 1 with the Stat Item.Stat.Damage is the weapon's damage, with its level and attachments counted.
 * - Value 2.2 with the same Stat is 2.2 times that, such as for a heavy attack.
 * A stat is the tag value of that name on the item that is the weapon. Without one there, or without an item, it's the one in the weapon
 * asset's Stats. Attachments add to it either way.
 * A stat found nowhere counts as 1, and data validation of the item, or of whoever starts with the weapon, warns about it. Put 0 in Stats for
 * one that only some items have, such as fire damage.
 */
USTRUCT(BlueprintType)
struct MODULARWEAPONS_API FModularNumber
{
	GENERATED_BODY()

	FModularNumber() = default;
	FModularNumber(float InValue) : Value(InValue) {}

	/** The number, or what the Stat is multiplied by. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Number")
	float Value = 0.0f;

	/** The stat Value multiplies, such as Item.Stat.Damage, so attachments, upgrades and levels change the number. Empty is Value on its own. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Number")
	FGameplayTag Stat;
};


/** What one hit of a weapon does: a hit effect whose Amount and Chance can each be multiplied by one of the weapon's stats. */
USTRUCT(BlueprintType)
struct MODULARWEAPONS_API FModularWeaponHitEffect : public FModularHitEffect
{
	GENERATED_BODY()

	/** The stat Amount multiplies, such as Item.Stat.Damage: Amount 1 is the weapon's damage, and 2.2 a heavy attack's. Empty is Amount on its own. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit Effect", meta = (DisplayAfter = "Amount"))
	FGameplayTag AmountStat;

	/** The stat Chance multiplies, such as Item.Stat.BurnChance: Chance 1 is the weapon's own. Empty is Chance on its own. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit Effect", meta = (DisplayAfter = "Chance"))
	FGameplayTag ChanceStat;
};


/** One of a weapon asset's Stats, for when the weapon's item doesn't have it, or when there is no item. */
USTRUCT(BlueprintType)
struct MODULARWEAPONS_API FModularWeaponStat
{
	GENERATED_BODY()

	/** Names it, such as Item.Stat.Damage. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stat")
	FGameplayTag Stat;

	/** The number, or a curve by the weapon's level times it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stat")
	FScalableFloat Number;
};


/** Multiplies a number while the weapon's user has a tag, such as spread by 0.3 while they aim. */
USTRUCT(BlueprintType)
struct MODULARWEAPONS_API FModularTagMultiplier
{
	GENERATED_BODY()

	/** A tag on the user, such as Weapon.Action.Aim, or one of the game's own, such as for crouching. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Multiplier")
	FGameplayTag Tag;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Multiplier", meta = (ClampMin = "0"))
	float Multiplier = 1.0f;
};


/** Where a whole weapon is moved to from its own place, and how it's turned there. */
USTRUCT(BlueprintType)
struct MODULARWEAPONS_API FModularWeaponPose
{
	GENERATED_BODY()

	/** How far it's moved, in centimeters: X to the front, Y to the right and Z up, as seen from what it's attached to, such as the camera. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pose")
	FVector Move = FVector::ZeroVector;

	/** How far it's turned around its own origin, in degrees: Y tips it up, Z turns it to the right, and X rolls it to the right. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pose")
	FRotator Turn = FRotator::ZeroRotator;
};


/** A pose of a Motion, and when the weapon is there. */
USTRUCT(BlueprintType)
struct MODULARWEAPONS_API FModularWeaponTimedPose : public FModularWeaponPose
{
	GENERATED_BODY()

	/** When it's there, in seconds from the start, at Speed 1. At 0 it's there at once, such as below the view for a Draw. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pose", meta = (ClampMin = "0", Units = "s"))
	float Time = 0.0f;
};


/**
 * Moves a whole weapon, such as back for a shot, or down for a reload. It's for a weapon that no animated arms hold, such as in a first-person game
 * without arms. With arms, leave it empty: the User Montage moves them, and the weapon along with them.
 */
USTRUCT(BlueprintType)
struct MODULARWEAPONS_API FModularWeaponMotion
{
	GENERATED_BODY()

	/**
	 * Where it goes. From wherever it is, it passes them smoothly, each at its Time, and stays at the last one until what it's for is over, such as
	 * a reload. Two in a row that are the same hold it there. Empty doesn't move it.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Motion", meta = (TitleProperty = "Time"))
	TArray<FModularWeaponTimedPose> Poses;

	/** How long it takes back to its own place after that, in seconds, at Speed 1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Motion", meta = (ClampMin = "0", Units = "s"))
	float ReturnTime = 0.2f;
};


/**
 * What plays while a weapon is drawn, used, reloaded or put away, on the user and on the weapon, and how long it takes.
 * What it's for happens at the Weapon Moment notify in the User Montage, such as the shell going in. Without that notify, an attack goes off
 * at once, and everything else happens at the end, such as the rounds going in.
 */
USTRUCT(BlueprintType)
struct MODULARWEAPONS_API FModularWeaponAnimation
{
	GENERATED_BODY()

	/** Plays on the Weapon Component's User Mesh, such as the first-person arms. It all takes as long as this does. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	TSoftObjectPtr<UAnimMontage> UserMontage;

	/**
	 * Plays on the weapon's own skeletal mesh at the same time, such as its slide moving back or its magazine dropping out. A montage needs an
	 * Anim Class on that mesh, and a plain animation is for a mesh without one.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	TSoftObjectPtr<UAnimationAsset> WeaponAnimation;

	/** How fast it plays, such as 1 times Item.Stat.ReloadSpeed for attachments that speed it up. 2 is twice as fast. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	FModularNumber Speed = 1.0f;

	/** How long it takes without a User Montage, in seconds, at Speed 1. 0 is at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation", meta = (ClampMin = "0", Units = "s"))
	float Time = 0.0f;

	/** Moves the whole weapon along with it, for one that no animated arms hold. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	FModularWeaponMotion Motion;

	// For C++.
	/** Whether anything plays, or takes time. */
	bool IsSet() const { return !UserMontage.IsNull() || !WeaponAnimation.IsNull() || !Motion.Poses.IsEmpty() || Time > 0.0f; }
};


/** Where a weapon keeps its loaded rounds, how many fit, and what fills it. */
USTRUCT(BlueprintType)
struct MODULARWEAPONS_API FModularWeaponMagazine
{
	GENERATED_BODY()

	/**
	 * Names the rounds that are loaded, such as Item.Stat.Rounds. The item that is the weapon keeps them, as its tag value of that name. Without
	 * one there, or without an item, it starts with the one in the weapon asset's Stats, or else full.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Magazine")
	FGameplayTag Rounds;

	/** How many rounds fit, such as 1 times Item.Stat.Capacity. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Magazine")
	FModularNumber Size = 1.0f;

	/** What fills it, such as Item.Ammo.Handgun: items with that tag in the user's inventory, or else the Weapon Component's Spare Ammo. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Magazine")
	FGameplayTag Ammo;
};


/** How a weapon without an item looks on its user, such as an enemy's rifle. With an item, the item's own meshes do this. */
USTRUCT(BlueprintType)
struct MODULARWEAPONS_API FModularWeaponLook
{
	GENERATED_BODY()

	/**
	 * Attached to the user while the weapon is out. Its meshes are the weapon's, with sockets such as Muzzle. Its collision is off, so an actor that
	 * needs it, such as a shield, turns it on in its Begin Play.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	TSoftClassPtr<AActor> Actor;

	/** What it attaches to: a component of the user, by name or component tag. Empty is the Weapon Component's User Mesh. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	FName AttachComponent;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	FName AttachSocket;

	/** Linked to the User Mesh while the weapon is out: how the user stands and moves with it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Look")
	TSoftClassPtr<UAnimInstance> AnimLayer;
};


/** Whether a weapon is out. */
UENUM(BlueprintType)
enum class EModularWeaponState : uint8
{
	/** The user has it, and it isn't out. */
	PutAway,

	/** Its Draw plays, and it can't be used yet. */
	Drawing,

	/** It's out, and its actions can start. */
	Ready,

	/** Its Put Away plays. */
	PuttingAway
};


/** A weapon someone starts with. */
USTRUCT(BlueprintType)
struct MODULARWEAPONS_API FModularStartingWeapon
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon")
	TObjectPtr<const UModularWeaponDefinition> Weapon;

	/** The level its Stats and its hits' effects use. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon", meta = (ClampMin = "1"))
	int32 Level = 1;

	/** It starts out, next to the others that do, such as the two guns of a tank. Off, it waits for Switch To Weapon. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon")
	bool bDrawn = true;
};


/** One weapon as a save keeps it. */
USTRUCT(BlueprintType)
struct MODULARWEAPONS_API FModularWeaponSnapshotEntry
{
	GENERATED_BODY()

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Weapons")
	TSoftObjectPtr<UModularWeaponDefinition> Weapon;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Weapons")
	int32 Level = 1;

	/** What the weapon keeps itself, such as its loaded rounds and its durability. */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Weapons")
	TMap<FGameplayTag, float> Values;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Weapons")
	bool bDrawn = false;
};


/** Every weapon of someone that isn't an item, and their spare ammo, as a save keeps it: what Get Snapshot returns and Apply Snapshot takes. */
USTRUCT(BlueprintType)
struct MODULARWEAPONS_API FModularWeaponsSnapshot
{
	GENERATED_BODY()

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Weapons")
	TArray<FModularWeaponSnapshotEntry> Weapons;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Weapons")
	TMap<FGameplayTag, int32> SpareAmmo;
};
