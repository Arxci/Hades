#include "ModularDamageSet.h"

#include "ModularDamageRules.h"

UModularDamageSet::UModularDamageSet()
{
	InitDamageDealt(1.0f);
	InitDamageTaken(1.0f);
	InitHealingDealt(1.0f);
	InitHealingTaken(1.0f);
}

void UModularDamageSet::PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const
{
	Super::PreAttributeBaseChange(Attribute, NewValue);
	NewValue = ModularDamageRules::ClampAmount(NewValue);
}

void UModularDamageSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);
	NewValue = ModularDamageRules::ClampAmount(NewValue);
}
