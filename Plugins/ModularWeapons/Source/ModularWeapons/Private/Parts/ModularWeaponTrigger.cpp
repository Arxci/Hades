#include "Parts/ModularWeaponTrigger.h"

#include "Actions/ModularWeaponAction.h"
#include "ModularWeaponComponent.h"
#include "ModularWeaponRules.h"
#include "ModularWeaponValidation.h"


void UModularWeaponTrigger::OnPressed_Implementation()
{
}

void UModularWeaponTrigger::OnReleased_Implementation()
{
}

void UModularWeaponTrigger::OnTick_Implementation(float DeltaSeconds)
{
}

float UModularWeaponTrigger::GetCharge_Implementation() const
{
	return 0.0f;
}

bool UModularWeaponTrigger::AttackOnce(float Strength)
{
	UModularWeaponAction_Attack* Attack = GetAttack();
	return Attack && Attack->AttackOnce(Strength);
}

void UModularWeaponTrigger::Finish()
{
	if (UModularWeaponAction_Attack* Attack = GetAttack())
	{
		Attack->FinishTrigger();
	}
}

UModularWeaponAction_Attack* UModularWeaponTrigger::GetAttack() const
{
	return Cast<UModularWeaponAction_Attack>(GetAction());
}


void UModularWeaponTrigger_Press::OnPressed_Implementation()
{
	const UModularWeaponComponent* Component = GetWeaponComponent();
	PressedAt = Component ? Component->GetTime() : 0.0;
	TryAttack();
}

void UModularWeaponTrigger_Press::OnTick_Implementation(float DeltaSeconds)
{
	TryAttack();
}

void UModularWeaponTrigger_Press::TryAttack()
{
	const UModularWeaponAction_Attack* Attack = GetAttack();
	if (!Attack || !PressedAt.IsSet())
	{
		return;
	}

	if (Attack->IsDue() && Attack->IsAllowed())
	{
		// Whoever hears of the attack can press it again, and that press waits for the next one.
		PressedAt.Reset();
		AttackOnce();
		if (!PressedAt.IsSet())
		{
			Finish();
		}
	}
	else if (!Attack->IsInTime(*PressedAt))
	{
		PressedAt.Reset();
		Finish();
	}
}


void UModularWeaponTrigger_Hold::OnPressed_Implementation()
{
	AttackWhileDue();
}

void UModularWeaponTrigger_Hold::OnReleased_Implementation()
{
	Finish();
}

void UModularWeaponTrigger_Hold::OnTick_Implementation(float DeltaSeconds)
{
	AttackWhileDue();
}

void UModularWeaponTrigger_Hold::AttackWhileDue()
{
	while (AttackOnce())
	{
	}
}


void UModularWeaponTrigger_Burst::OnPressed_Implementation()
{
	bWantsBurst = true;
	AttackWhileDue();
}

void UModularWeaponTrigger_Burst::OnReleased_Implementation()
{
	bWantsBurst = false;
	if (!IsInBurst())
	{
		Finish();
	}
}

void UModularWeaponTrigger_Burst::OnTick_Implementation(float DeltaSeconds)
{
	AttackWhileDue();
}

void UModularWeaponTrigger_Burst::Reset()
{
	AttacksDone = 0;
	bWantsBurst = false;
}

void UModularWeaponTrigger_Burst::AttackWhileDue()
{
	// Only a burst that began goes on when the user doesn't meet the attack's User Requirements anymore.
	UModularWeaponAction_Attack* Attack = GetAttack();
	while (Attack && !Attack->IsOver() && Attack->IsDue() && (IsInBurst() || Attack->MeetsUserRequirements()))
	{
		// The press counts for this burst. Held on, it also counts for the next one, with Repeat While Held.
		if (!IsInBurst())
		{
			bWantsBurst = bWantsBurst && bRepeatWhileHeld;
		}

		// Counted before it starts, as whoever hears of it can end the burst.
		++AttacksDone;
		if (!AttackOnce())
		{
			return;
		}
		if (AttacksDone < AttacksPerBurst)
		{
			continue;
		}

		AttacksDone = 0;
		Attack->SetTimeAfterLastAttack(ModularWeaponRules::GetInterval(TimeBetweenBursts, GetNumber(AttackSpeed)));
		if (!bWantsBurst)
		{
			Finish();
		}
	}
}


void UModularWeaponTrigger_Charge::OnPressed_Implementation()
{
	bHeld = true;
	GoOnCharging();
}

void UModularWeaponTrigger_Charge::OnReleased_Implementation()
{
	bHeld = false;
	if (bCharging && GetCharge() >= MinCharge - UE_KINDA_SMALL_NUMBER)
	{
		AttackAsCharged(GetWeaponComponent()->GetTime());
	}
	else
	{
		bCharging = false;
	}

	// Whoever hears of the attack can press it again, and then it charges anew.
	if (!bHeld)
	{
		Finish();
	}
}

void UModularWeaponTrigger_Charge::OnTick_Implementation(float DeltaSeconds)
{
	GoOnCharging();
}

float UModularWeaponTrigger_Charge::GetCharge_Implementation() const
{
	const UModularWeaponComponent* Component = GetWeaponComponent();
	return bCharging && Component ? ModularWeaponRules::GetCharge(Component->GetTime() - ChargeStart, GetNumber(ChargeTime)) : 0.0f;
}

void UModularWeaponTrigger_Charge::Reset()
{
	bCharging = false;
	bHeld = false;
}

void UModularWeaponTrigger_Charge::GoOnCharging()
{
	while (TryCharge() && bAttackAtFullCharge)
	{
		const double FullTime = ChargeStart + FMath::Max(GetNumber(ChargeTime), 0.0f);
		if (!ModularWeaponRules::IsDue(GetWeaponComponent()->GetTime(), FullTime) || !AttackAsCharged(FullTime))
		{
			return;
		}
	}
}

bool UModularWeaponTrigger_Charge::TryCharge()
{
	UModularWeaponAction_Attack* Attack = GetAttack();
	if (bCharging || !bHeld || !Attack || Attack->IsOver() || !Attack->IsDue())
	{
		return bCharging;
	}

	// Either way the game's own code can run here, and end the charge or press it anew.
	if (Attack->CanPayCosts())
	{
		bCharging = true;
		ChargeStart = Attack->GetDueTime();
		Attack->SetCharging(true);
	}
	else
	{
		Attack->HandleEmpty();
	}
	return bCharging;
}

bool UModularWeaponTrigger_Charge::AttackAsCharged(double ReadyTime)
{
	UModularWeaponAction_Attack* Attack = GetAttack();
	const float Strength = ModularWeaponRules::GetChargeStrength(GetCharge(), StrengthAtNoCharge);
	bCharging = false;
	Attack->SetCharging(false);
	return Attack->AttackOnce(Strength, ReadyTime);
}


#if WITH_EDITOR
#define LOCTEXT_NAMESPACE "ModularWeaponTrigger"

namespace
{
	/** For a trigger that attacks by itself after its first attack. */
	void CheckTimeBetweenAttacks(const UModularWeaponTrigger& Trigger, FDataValidationContext& Context)
	{
		if (Trigger.TimeBetweenAttacks <= 0.0f)
		{
			Trigger.AddWarning(Context, LOCTEXT("OnceEachFrame", "Time Between Attacks is 0, so it attacks once each frame, and faster on a faster computer. Set the seconds from one attack to the next, such as 0.1."));
		}
	}
}

void UModularWeaponTrigger::Validate(FDataValidationContext& Context) const
{
	Super::Validate(Context);

	if (ModularWeaponValidation::IsZero(AttackSpeed))
	{
		AddWarning(Context, LOCTEXT("NoAttackSpeed", "Attack Speed is 0, which counts as 0.01, so it attacks a hundred times slower. Set it to 1 for Time Between Attacks as it is."));
	}
}

void UModularWeaponTrigger_Hold::Validate(FDataValidationContext& Context) const
{
	Super::Validate(Context);

	CheckTimeBetweenAttacks(*this, Context);
}

void UModularWeaponTrigger_Burst::Validate(FDataValidationContext& Context) const
{
	Super::Validate(Context);

	CheckTimeBetweenAttacks(*this, Context);
}

void UModularWeaponTrigger_Charge::Validate(FDataValidationContext& Context) const
{
	Super::Validate(Context);

	if (ModularWeaponValidation::IsZero(ChargeTime))
	{
		AddWarning(Context, LOCTEXT("NoChargeTime", "Charge Time is 0, so it's fully charged at once. Set how many seconds it takes, or use the Press trigger."));
	}
}

#undef LOCTEXT_NAMESPACE
#endif // WITH_EDITOR
