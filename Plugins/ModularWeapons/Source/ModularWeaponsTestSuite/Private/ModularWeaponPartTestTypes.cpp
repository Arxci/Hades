#include "ModularWeaponPartTestTypes.h"


void UModularTestDelivery_Reporting::Deliver_Implementation(const FModularAttack& Attack)
{
	ReportHits(Attack, HitResults);
}


bool UModularTestCost_Jam::CanPay_Implementation() const
{
	return !bJams;
}

void UModularTestCost_Jam::Pay_Implementation()
{
	++TimesPaid;
}

void UModularTestCost_Jam::OnHit_Implementation(const FModularHit& Hit)
{
	++Hits;
	if (ReactToHit)
	{
		ReactToHit(Hit);
	}
}


UModularTestEffect_Tire::UModularTestEffect_Tire()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;

	FGameplayModifierInfo& Modifier = Modifiers.AddDefaulted_GetRef();
	Modifier.Attribute = UModularTestStaminaSet::GetStaminaAttribute();
	Modifier.ModifierMagnitude = FScalableFloat(-20.0f);
}


UModularTestEffect_Exhaust::UModularTestEffect_Exhaust()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;

	FGameplayModifierInfo& Modifier = Modifiers.AddDefaulted_GetRef();
	Modifier.Attribute = UModularTestStaminaSet::GetStaminaLossAttribute();
	Modifier.ModifierMagnitude = FScalableFloat(20.0f);
}


bool UModularTestWeapon_Stack::UseUpOne()
{
	Count = FMath::Max(Count - 1, 0);
	bUsedUp = Count == 0;
	return true;
}
