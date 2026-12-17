#pragma once

#include "CoreMinimal.h"

#include "ModularVitalSet.h"

#include "ModularVitalSets.generated.h"


/**
 * Health, named as Lyra names it: Health from 0 to Max Health. Effects heal by adding to Healing and hurt by adding to Damage, never by
 * writing Health, so every rule applies and every change says who caused it.
 */
UCLASS()
class MODULARVITALS_API UModularHealthSet : public UModularVitalSet
{
	GENERATED_BODY()

public:
	UModularHealthSet();

	MODULAR_VITAL_ATTRIBUTE(UModularHealthSet, Health);
	MODULAR_VITAL_ATTRIBUTE(UModularHealthSet, MaxHealth);
	MODULAR_VITAL_ATTRIBUTE(UModularHealthSet, Healing);
	MODULAR_VITAL_ATTRIBUTE(UModularHealthSet, Damage);

	virtual void GetVitals(TArray<FModularVitalAttributes>& OutVitals) const override;

private:
	/** The value of Vital.Health. Hidden from effect modifiers: effects add to Healing or Damage instead. */
	UPROPERTY(BlueprintReadOnly, Category = "Health", meta = (HideFromModifiers, AllowPrivateAccess = "true"))
	FGameplayAttributeData Health;

	UPROPERTY(BlueprintReadOnly, Category = "Health", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData MaxHealth;

	/** What effects add to for a gain of health. Moved into Health, then back to 0. */
	UPROPERTY(BlueprintReadOnly, Category = "Health", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData Healing;

	/** What effects add to for a loss of health. Taken off Health, then back to 0. */
	UPROPERTY(BlueprintReadOnly, Category = "Health", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData Damage;
};


/** Stamina, from 0 to Max Stamina, such as for sprinting or swinging. Effects add to Stamina Gain or Stamina Loss. */
UCLASS()
class MODULARVITALS_API UModularStaminaSet : public UModularVitalSet
{
	GENERATED_BODY()

public:
	UModularStaminaSet();

	MODULAR_VITAL_ATTRIBUTE(UModularStaminaSet, Stamina);
	MODULAR_VITAL_ATTRIBUTE(UModularStaminaSet, MaxStamina);
	MODULAR_VITAL_ATTRIBUTE(UModularStaminaSet, StaminaGain);
	MODULAR_VITAL_ATTRIBUTE(UModularStaminaSet, StaminaLoss);

	virtual void GetVitals(TArray<FModularVitalAttributes>& OutVitals) const override;

private:
	/** The value of Vital.Stamina. Hidden from effect modifiers: effects add to Stamina Gain or Stamina Loss instead. */
	UPROPERTY(BlueprintReadOnly, Category = "Stamina", meta = (HideFromModifiers, AllowPrivateAccess = "true"))
	FGameplayAttributeData Stamina;

	UPROPERTY(BlueprintReadOnly, Category = "Stamina", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData MaxStamina;

	UPROPERTY(BlueprintReadOnly, Category = "Stamina", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData StaminaGain;

	UPROPERTY(BlueprintReadOnly, Category = "Stamina", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData StaminaLoss;
};


/** Mana, from 0 to Max Mana, such as for spells. Effects add to Mana Gain or Mana Loss. */
UCLASS()
class MODULARVITALS_API UModularManaSet : public UModularVitalSet
{
	GENERATED_BODY()

public:
	UModularManaSet();

	MODULAR_VITAL_ATTRIBUTE(UModularManaSet, Mana);
	MODULAR_VITAL_ATTRIBUTE(UModularManaSet, MaxMana);
	MODULAR_VITAL_ATTRIBUTE(UModularManaSet, ManaGain);
	MODULAR_VITAL_ATTRIBUTE(UModularManaSet, ManaLoss);

	virtual void GetVitals(TArray<FModularVitalAttributes>& OutVitals) const override;

private:
	/** The value of Vital.Mana. Hidden from effect modifiers: effects add to Mana Gain or Mana Loss instead. */
	UPROPERTY(BlueprintReadOnly, Category = "Mana", meta = (HideFromModifiers, AllowPrivateAccess = "true"))
	FGameplayAttributeData Mana;

	UPROPERTY(BlueprintReadOnly, Category = "Mana", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData MaxMana;

	UPROPERTY(BlueprintReadOnly, Category = "Mana", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData ManaGain;

	UPROPERTY(BlueprintReadOnly, Category = "Mana", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData ManaLoss;
};


/** Oxygen, from 0 to Max Oxygen, such as air left under water. Effects add to Oxygen Gain or Oxygen Loss. */
UCLASS()
class MODULARVITALS_API UModularOxygenSet : public UModularVitalSet
{
	GENERATED_BODY()

public:
	UModularOxygenSet();

	MODULAR_VITAL_ATTRIBUTE(UModularOxygenSet, Oxygen);
	MODULAR_VITAL_ATTRIBUTE(UModularOxygenSet, MaxOxygen);
	MODULAR_VITAL_ATTRIBUTE(UModularOxygenSet, OxygenGain);
	MODULAR_VITAL_ATTRIBUTE(UModularOxygenSet, OxygenLoss);

	virtual void GetVitals(TArray<FModularVitalAttributes>& OutVitals) const override;

private:
	/** The value of Vital.Oxygen. Hidden from effect modifiers: effects add to Oxygen Gain or Oxygen Loss instead. */
	UPROPERTY(BlueprintReadOnly, Category = "Oxygen", meta = (HideFromModifiers, AllowPrivateAccess = "true"))
	FGameplayAttributeData Oxygen;

	UPROPERTY(BlueprintReadOnly, Category = "Oxygen", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData MaxOxygen;

	UPROPERTY(BlueprintReadOnly, Category = "Oxygen", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData OxygenGain;

	UPROPERTY(BlueprintReadOnly, Category = "Oxygen", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData OxygenLoss;
};
