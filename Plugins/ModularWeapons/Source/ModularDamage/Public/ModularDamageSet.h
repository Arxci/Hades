#pragma once

#include "CoreMinimal.h"

#include "AbilitySystemComponent.h"
#include "AttributeSet.h"

#include "ModularDamageSet.generated.h"

/** Declares the four accessors of one attribute, such as GetDamageDealt, SetDamageDealt, InitDamageDealt and GetDamageDealtAttribute. */
#define MODULAR_DAMAGE_ATTRIBUTE(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_GETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_SETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_INITTER(PropertyName)


/**
 * Bonuses and resistances: four multipliers that start at 1, for effects to change. Optional: a character without this set deals and takes
 * hits as they are.
 * A modifier counts for every hit, or only for some when its Source Tags or Target Tags say so:
 * - Half damage from fire: on the character, Damage Taken, Multiply (Compound) 0.5, Source Tags must have Damage.Type.Fire.
 * - 20% more handgun damage: on the character, Damage Dealt, Multiply (Compound) 1.2, Source Tags must have Weapon.Type.Handgun.
 * - Double damage to the undead: on the character, Damage Dealt, Multiply (Compound) 2, Target Tags must have Character.Type.Undead.
 * Source Tags are tested against the attacker's tags, the Kinds of that one hit effect, the hit zone, and what it came from, such as the
 * weapon's tags. Target Tags are tested against the tags of whoever is hit.
 */
UCLASS()
class MODULARDAMAGE_API UModularDamageSet : public UAttributeSet
{
	GENERATED_BODY()

public:
	UModularDamageSet();

	MODULAR_DAMAGE_ATTRIBUTE(UModularDamageSet, DamageDealt)
	MODULAR_DAMAGE_ATTRIBUTE(UModularDamageSet, DamageTaken)
	MODULAR_DAMAGE_ATTRIBUTE(UModularDamageSet, HealingDealt)
	MODULAR_DAMAGE_ATTRIBUTE(UModularDamageSet, HealingTaken)

	//~ Begin UAttributeSet Interface
	virtual void PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const override;
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	//~ End UAttributeSet Interface

private:
	/** Multiplies the damage this character's hits do, such as 1.2 for a perk. */
	UPROPERTY(BlueprintReadOnly, Category = "Damage", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData DamageDealt;

	/** Multiplies the damage this character takes from hits, such as 0.5 for a resistance, 2 for a weakness or 1.5 on a hard difficulty. */
	UPROPERTY(BlueprintReadOnly, Category = "Damage", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData DamageTaken;

	/** Multiplies the healing this character's hits give. */
	UPROPERTY(BlueprintReadOnly, Category = "Healing", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData HealingDealt;

	/** Multiplies the healing this character gets from hits, such as 0.5 for a wound that heals badly. */
	UPROPERTY(BlueprintReadOnly, Category = "Healing", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData HealingTaken;
};
