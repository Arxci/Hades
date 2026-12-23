#include "ModularHitTypes.h"

#include "ModularDamageRules.h"

float FModularHit::GetTotal(EModularHitType Type) const
{
	float Total = 0.0f;
	for (const FModularHitAmount& HitAmount : Amounts)
	{
		if (HitAmount.CountsAs == Type)
		{
			Total += HitAmount.Amount;
		}
	}
	return Total;
}

bool FModularHit::HasKind(FGameplayTag Kind) const
{
	return Amounts.ContainsByPredicate([&Kind](const FModularHitAmount& HitAmount) { return HitAmount.Kinds.HasTag(Kind); });
}

void FModularHit::Scale(EModularHitType Type, float Multiplier)
{
	for (FModularHitAmount& HitAmount : Amounts)
	{
		if (HitAmount.CountsAs == Type)
		{
			HitAmount.Amount = ModularDamageRules::ClampAmount(HitAmount.Amount * Multiplier);
		}
	}
}
