#include "Parts/ModularWeaponCost.h"

#include "AbilitySystemComponent.h"
#include "GameplayEffect.h"
#include "GameplayEffectTypes.h"

#include "Actions/ModularWeaponAction.h"
#include "ModularWeapon.h"
#include "ModularWeaponComponent.h"
#include "ModularWeaponDefinition.h"
#include "ModularWeaponRules.h"
#include "ModularWeaponValidation.h"
#include "ModularWeapons.h"
#include "ModularWeaponsLog.h"
#include "ModularWeaponsTags.h"

namespace
{
	/** The ability system of whoever pays. Null for a cost of the weapon asset itself, and once the user is gone. */
	UAbilitySystemComponent* FindPayer(const UModularWeaponCost& Cost)
	{
		const UModularWeaponComponent* Component = Cost.GetWeaponComponent();
		return Component ? Component->GetAbilitySystem() : nullptr;
	}
}


bool UModularWeaponCost::CanPay_Implementation() const
{
	return true;
}

void UModularWeaponCost::Pay_Implementation()
{
}

void UModularWeaponCost::OnHit_Implementation(const FModularHit& Hit)
{
}

void UModularWeaponCost::UseUpWeapon()
{
	if (UModularWeapon* Weapon = GetWeapon())
	{
		Weapon->UseUpOne();
	}
}


bool UModularWeaponCost_Ammo::CanPay_Implementation() const
{
	const int32 Count = GetRoundsToPay();
	const UModularWeapon* Weapon = GetWeapon();
	if (Count == 0 || !Weapon)
	{
		return Count == 0;
	}

	if (From == EModularAmmoSource::SpareAmmo)
	{
		// Below 0 they never run out.
		const int32 Left = Weapon->CountSpareAmmo(Ammo);
		return Left < 0 || Left >= Count;
	}
	const FModularWeaponMagazine* Found = Weapon->GetDefinition()->FindMagazine(Magazine);
	return Found && Weapon->GetRounds(*Found) >= Count;
}

void UModularWeaponCost_Ammo::Pay_Implementation()
{
	const int32 Count = GetRoundsToPay();
	UModularWeapon* Weapon = GetWeapon();
	if (Count == 0 || !Weapon)
	{
		return;
	}

	if (From == EModularAmmoSource::SpareAmmo)
	{
		Weapon->TakeSpareAmmo(Ammo, Count);
	}
	else if (const FModularWeaponMagazine* Found = Weapon->GetDefinition()->FindMagazine(Magazine))
	{
		Weapon->SetWeaponValue(Found->Rounds, static_cast<float>(Weapon->GetRounds(*Found) - Count));
	}
}

int32 UModularWeaponCost_Ammo::GetRoundsToPay() const
{
#if !UE_BUILD_SHIPPING
	const UAbilitySystemComponent* AbilitySystem = FindPayer(*this);
	if (AbilitySystem && AbilitySystem->HasMatchingGameplayTag(ModularWeaponsTags::Cheat_EndlessAmmo))
	{
		return 0;
	}
#endif

	return ModularWeaponRules::ToCount(GetNumber(Rounds));
}


bool UModularWeaponCost_Heat::CanPay_Implementation() const
{
	return !IsOverheated();
}

void UModularWeaponCost_Heat::Pay_Implementation()
{
	const UModularWeaponComponent* Component = GetWeaponComponent();
	if (!Component)
	{
		return;
	}

	const UModularWeaponAction_Attack* Attack = GetTypedOuter<UModularWeaponAction_Attack>();
	const double Time = Attack ? Attack->GetAttackTime() : Component->GetTime();
	HeatAfterAttack = ModularWeaponRules::AddHeat(GetHeatAt(Time), GetNumber(HeatPerAttack));
	AttackTime = Time;
	bOverheated = HeatAfterAttack >= 1.0f;
}

float UModularWeaponCost_Heat::GetHeat() const
{
	const UModularWeaponComponent* Component = GetWeaponComponent();
	return Component ? GetHeatAt(Component->GetTime()) : 0.0f;
}

bool UModularWeaponCost_Heat::IsOverheated() const
{
	return bOverheated && GetHeat() > CoolEnough;
}

float UModularWeaponCost_Heat::GetHeatAt(double Time) const
{
	return ModularWeaponRules::GetLeftAfter(HeatAfterAttack, Time - AttackTime, CoolingDelay, GetNumber(CoolingPerSecond));
}


bool UModularWeaponCost_WeaponValue::CanPay_Implementation() const
{
	const UModularWeapon* Weapon = GetWeapon();
	if (!Weapon)
	{
		return false;
	}

	// What breaks holds until nothing is left.
	const float Left = Weapon->GetWeaponValue(Value);
	return WhenEmpty == EModularValueCostEmpty::Breaks ? Left > 0.0f : ModularWeaponRules::IsEnough(Left, GetNumber(Amount));
}

void UModularWeaponCost_WeaponValue::Pay_Implementation()
{
	if (PaidFor == EModularValueCostTime::EachAttack)
	{
		TakeAmount();
	}
}

void UModularWeaponCost_WeaponValue::OnHit_Implementation(const FModularHit& Hit)
{
	if (PaidFor == EModularValueCostTime::EachHit)
	{
		TakeAmount();
	}
}

void UModularWeaponCost_WeaponValue::TakeAmount()
{
	UModularWeapon* Weapon = GetWeapon();
	if (!Weapon)
	{
		return;
	}

	const float OldValue = Weapon->GetWeaponValue(Value);
	const float NewValue = ModularWeaponRules::TakeAway(OldValue, GetNumber(Amount));
	Weapon->SetWeaponValue(Value, NewValue);

	// Once, as it gets there: a swing that hits several more after that doesn't use up another one of a stack.
	if (WhenEmpty == EModularValueCostEmpty::Breaks && OldValue > 0.0f && NewValue <= 0.0f)
	{
		UseUpWeapon();
	}
}


bool UModularWeaponCost_Effect::CanPay_Implementation() const
{
	const FGameplayEffectSpecHandle Spec = MakeSpec();
	if (!Spec.IsValid())
	{
		return !Effect;
	}

	// What it takes from each attribute. With Paid From, that one has to hold all of it, whichever ones the effect changes.
	TMap<FGameplayAttribute, float> Taken;
	Spec.Data->CalculateModifierMagnitudes();
	const TArray<FGameplayModifierInfo>& Modifiers = Spec.Data->Def->Modifiers;
	for (int32 Index = 0; Index < Modifiers.Num(); ++Index)
	{
		const FGameplayModifierInfo& Modifier = Modifiers[Index];
		if (Modifier.ModifierOp != EGameplayModOp::AddBase && Modifier.ModifierOp != EGameplayModOp::AddFinal)
		{
			continue;
		}
		const float Magnitude = Spec.Data->GetModifierMagnitude(Index);
		if (PaidFrom.IsValid())
		{
			Taken.FindOrAdd(PaidFrom) += FMath::Abs(Magnitude);
		}
		else if (Modifier.Attribute.IsValid())
		{
			Taken.FindOrAdd(Modifier.Attribute) -= Magnitude;
		}
	}

	const UAbilitySystemComponent* AbilitySystem = FindPayer(*this);
	for (const TPair<FGameplayAttribute, float>& Pair : Taken)
	{
		// It's 0 for someone who doesn't have that attribute.
		if (Pair.Value <= 0.0f || ModularWeaponRules::IsEnough(AbilitySystem->GetNumericAttribute(Pair.Key), Pair.Value))
		{
			continue;
		}
		const UObject& Asset = *GetWeapon()->GetDefinition();
		if (!AbilitySystem->HasAttributeSetForAttribute(Pair.Key) && ModularWeaponsLog::IsFirst(*this, Asset, *Pair.Key.GetName()))
		{
			UE_LOG(LogModularWeapons, Warning, TEXT("[Weapons] %s has no %s attribute, so they can never pay the %s of %s, and its attack never goes off. Give them the attribute set it belongs to, or a weapon asset without that cost."),
				*GetNameSafe(GetUser()), *Pair.Key.GetName(), *GetNameSafe(Effect), *Asset.GetName());
		}
		return false;
	}
	return true;
}

void UModularWeaponCost_Effect::Pay_Implementation()
{
	const FGameplayEffectSpecHandle Spec = MakeSpec();
	if (Spec.IsValid())
	{
		FindPayer(*this)->ApplyGameplayEffectSpecToSelf(*Spec.Data);
	}
}

FGameplayEffectSpecHandle UModularWeaponCost_Effect::MakeSpec() const
{
	const UModularWeapon* Weapon = GetWeapon();
	const UAbilitySystemComponent* AbilitySystem = FindPayer(*this);
	if (!Effect || !Weapon || !AbilitySystem)
	{
		return FGameplayEffectSpecHandle();
	}

	FGameplayEffectContextHandle Context = AbilitySystem->MakeEffectContext();
	Context.AddSourceObject(Weapon);
	return AbilitySystem->MakeOutgoingSpec(Effect, static_cast<float>(Weapon->GetLevel()), Context);
}


bool UModularWeaponCost_UseUp::CanPay_Implementation() const
{
	const UModularWeapon* Weapon = GetWeapon();
	return Weapon && !Weapon->IsUsedUp();
}

void UModularWeaponCost_UseUp::Pay_Implementation()
{
	UseUpWeapon();
}


#if WITH_EDITOR
#define LOCTEXT_NAMESPACE "ModularWeaponCost"

void UModularWeaponCost_Ammo::Validate(FDataValidationContext& Context) const
{
	Super::Validate(Context);

	if (ModularWeaponValidation::IsZero(Rounds))
	{
		AddWarning(Context, LOCTEXT("NoRounds", "Rounds is 0, so it takes nothing. Set how many rounds each attack takes, or remove the cost."));
	}
	if (From == EModularAmmoSource::Magazine)
	{
		ModularWeaponValidation::CheckMagazine(*this, Magazine, Context);
	}
	else if (!Ammo.IsValid())
	{
		AddWarning(Context, LOCTEXT("NoAmmo", "Its Ammo is empty, so nobody carries any, and only someone with Endless Spare Ammo can attack. Pick one, such as Item.Ammo.Arrow."));
	}
}

void UModularWeaponCost_Heat::Validate(FDataValidationContext& Context) const
{
	Super::Validate(Context);

	if (ModularWeaponValidation::IsZero(HeatPerAttack))
	{
		AddWarning(Context, LOCTEXT("NoHeat", "Heat Per Attack is 0, so it never gets hot. Set what each attack adds, such as 0.1, or remove the cost."));
	}
	if (ModularWeaponValidation::IsZero(CoolingPerSecond))
	{
		AddWarning(Context, LOCTEXT("NoCooling", "Cooling Per Second is 0, so it never cools, and once it overheated it can't attack again. Set what it loses each second, such as 0.5."));
	}
	if (CoolEnough >= 1.0f)
	{
		AddWarning(Context, LOCTEXT("AlwaysCoolEnough", "Cool Enough is 1, so it can go on right after it overheated. Set the heat it has to get down to, such as 0."));
	}
}

void UModularWeaponCost_WeaponValue::Validate(FDataValidationContext& Context) const
{
	Super::Validate(Context);

	if (!Value.IsValid())
	{
		AddWarning(Context, LOCTEXT("NoValue", "Its Value is empty, so there's never any left, and the attack never goes off. Pick one, such as Item.Stat.Durability."));
	}
	if (ModularWeaponValidation::IsZero(Amount))
	{
		AddWarning(Context, LOCTEXT("NoAmount", "Amount is 0, so it takes nothing. Set how much it takes, or remove the cost."));
	}
}

void UModularWeaponCost_Effect::Validate(FDataValidationContext& Context) const
{
	Super::Validate(Context);

	if (!Effect)
	{
		AddWarning(Context, LOCTEXT("NoEffect", "Its Effect is empty, so it takes nothing. Pick one, such as GE_Cost_Swing, or remove the cost."));
	}
	else if (Effect.GetDefaultObject()->DurationPolicy != EGameplayEffectDurationType::Instant)
	{
		AddWarning(Context, FText::Format(LOCTEXT("LastingEffect", "{0} isn't an instant effect, so each attack leaves another one on the user that lasts. Set its Duration Policy to Instant, or pick one that is."),
			Effect->GetDisplayNameText()));
	}
}

#undef LOCTEXT_NAMESPACE
#endif // WITH_EDITOR
