#include "ModularVitalSets.h"

#include "ModularVitalsTags.h"

UModularHealthSet::UModularHealthSet()
{
	InitHealth(100.0f);
	InitMaxHealth(100.0f);
	InitHealing(0.0f);
	InitDamage(0.0f);
}

void UModularHealthSet::GetVitals(TArray<FModularVitalAttributes>& OutVitals) const
{
	Super::GetVitals(OutVitals);
	OutVitals.Add({ FGameplayTag(ModularVitalsTags::Vital_Health), GetHealthAttribute(), GetMaxHealthAttribute(), GetHealingAttribute(), GetDamageAttribute() });
}

UModularStaminaSet::UModularStaminaSet()
{
	InitStamina(100.0f);
	InitMaxStamina(100.0f);
	InitStaminaGain(0.0f);
	InitStaminaLoss(0.0f);
}

void UModularStaminaSet::GetVitals(TArray<FModularVitalAttributes>& OutVitals) const
{
	Super::GetVitals(OutVitals);
	OutVitals.Add({ FGameplayTag(ModularVitalsTags::Vital_Stamina), GetStaminaAttribute(), GetMaxStaminaAttribute(), GetStaminaGainAttribute(), GetStaminaLossAttribute() });
}

UModularManaSet::UModularManaSet()
{
	InitMana(100.0f);
	InitMaxMana(100.0f);
	InitManaGain(0.0f);
	InitManaLoss(0.0f);
}

void UModularManaSet::GetVitals(TArray<FModularVitalAttributes>& OutVitals) const
{
	Super::GetVitals(OutVitals);
	OutVitals.Add({ FGameplayTag(ModularVitalsTags::Vital_Mana), GetManaAttribute(), GetMaxManaAttribute(), GetManaGainAttribute(), GetManaLossAttribute() });
}

UModularOxygenSet::UModularOxygenSet()
{
	InitOxygen(100.0f);
	InitMaxOxygen(100.0f);
	InitOxygenGain(0.0f);
	InitOxygenLoss(0.0f);
}

void UModularOxygenSet::GetVitals(TArray<FModularVitalAttributes>& OutVitals) const
{
	Super::GetVitals(OutVitals);
	OutVitals.Add({ FGameplayTag(ModularVitalsTags::Vital_Oxygen), GetOxygenAttribute(), GetMaxOxygenAttribute(), GetOxygenGainAttribute(), GetOxygenLossAttribute() });
}
