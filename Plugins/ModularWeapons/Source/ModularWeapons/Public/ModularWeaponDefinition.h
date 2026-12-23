#pragma once

#include "CoreMinimal.h"

#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"

#include "ModularWeaponTypes.h"

#include "ModularWeaponDefinition.generated.h"

class UModularWeaponAction;


/**
 * A weapon: what it does when it's used. That's a list of actions, such as an attack, a reload and aiming, made of parts to pick and set. A
 * gun, a knife, a grenade and a healing pistol only differ in their parts.
 * Give it to someone through their Weapon Component: in its Starting Weapons, or with Equip Weapon. When a weapon is also an item, the item
 * names this asset and keeps the weapon's numbers, such as its damage and its loaded rounds.
 */
UCLASS(BlueprintType, Const)
class MODULARWEAPONS_API UModularWeaponDefinition : public UDataAsset
{
	GENERATED_BODY()

public:
	/** The magazine whose Rounds has the name, or the first one for an empty name. Null when there is none. */
	const FModularWeaponMagazine* FindMagazine(FGameplayTag Rounds) const;

	/** One of its Stats, at a level. Unset when it isn't listed. */
	TOptional<float> FindStat(FGameplayTag Stat, int32 Level) const;

	/** Every stat that its actions and their parts multiply, such as to check that an item has them. */
	void GatherStats(FGameplayTagContainer& OutStats) const;

	/** Everything to load before the weapon is used: every soft reference in the asset, its actions and their parts, those made in Blueprint too. */
	void GatherAssets(TArray<FSoftObjectPath>& OutAssets) const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif

	/** What the weapon is, such as Weapon.Type.Handgun, for bonuses, resistances and cues that only count for some weapons. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon")
	FGameplayTagContainer Tags;

	/** Its numbers by name, for what its item doesn't have, or for a weapon without an item, such as an enemy's. Each can follow a curve by level. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon", meta = (TitleProperty = "Stat"))
	TArray<FModularWeaponStat> Stats;

	/** What it's loaded with. One for most guns, none for a knife, and more for a weapon with two kinds of rounds. The first is the main one. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon", meta = (TitleProperty = "Rounds"))
	TArray<FModularWeaponMagazine> Magazines;

	/** Plays as it's taken out. The weapon can be used from the Weapon Moment notify on, or without one, once it ends. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon")
	FModularWeaponAnimation Draw;

	/** Plays as it's put away. The next weapon comes out at the Weapon Moment notify, or without one, once it ends. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon")
	FModularWeaponAnimation PutAway;

	/** Only for a weapon without an item: how it looks on its user. Leave it empty when an item has its own meshes. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon")
	FModularWeaponLook Look;

	/** What can be done with it, such as an Attack, a Reload and an Aim. */
	UPROPERTY(EditDefaultsOnly, Instanced, BlueprintReadOnly, Category = "Weapon")
	TArray<TObjectPtr<UModularWeaponAction>> Actions;
};
