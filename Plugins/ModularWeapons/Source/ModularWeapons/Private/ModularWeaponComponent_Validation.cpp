#include "ModularWeaponComponent.h"

#if WITH_EDITOR

#include "Misc/DataValidation.h"

#include "Actions/ModularWeaponAction.h"
#include "ModularWeaponDefinition.h"
#include "Parts/ModularWeaponCost.h"

#define LOCTEXT_NAMESPACE "ModularWeaponComponent"

// The part of the Weapon Component that checks its Starting Weapons for data validation: what's only wrong for someone who has them, such as a
// stat that no item gives here. A weapon asset checks everything else itself.

namespace
{
	/** Warns about numbers that a weapon only gets from an item. */
	void CheckNumbers(const UModularWeaponDefinition& Weapon, FDataValidationContext& Context)
	{
		const FText Name = FText::FromName(Weapon.GetFName());
		FGameplayTagContainer Stats;
		Weapon.GatherStats(Stats);
		for (const FGameplayTag& Stat : Stats)
		{
			if (!Weapon.FindStat(Stat, 1).IsSet())
			{
				Context.AddWarning(FText::Format(LOCTEXT("StatNotFound", "{0} uses {1}, which isn't in its Stats, so it counts as 1. Add it there, with 0 for one that only some items have."),
					Name, FText::FromName(Stat.GetTagName())));
			}
		}

		for (const UModularWeaponAction* Action : Weapon.Actions)
		{
			const UModularWeaponAction_Attack* Attack = Cast<UModularWeaponAction_Attack>(Action);
			if (!Attack)
			{
				continue;
			}
			for (const UModularWeaponCost* Cost : Attack->Costs)
			{
				// A magazine's Rounds start full without being there.
				const UModularWeaponCost_WeaponValue* Kept = Cast<UModularWeaponCost_WeaponValue>(Cost);
				if (Kept && Kept->Value.IsValid() && !Weapon.FindStat(Kept->Value, 1).IsSet() && !Weapon.FindMagazine(Kept->Value))
				{
					Context.AddWarning(FText::Format(LOCTEXT("ValueNotFound", "{0} uses up {1}, which isn't in its Stats, so it starts at 0, and the attack never goes off. Add what it starts with there."),
						Name, FText::FromName(Kept->Value.GetTagName())));
				}
			}
		}
	}

	/** Warns about reloads that never find any rounds, for someone who can run out of them. */
	void CheckReloads(const UModularWeaponDefinition& Weapon, FDataValidationContext& Context)
	{
		for (const UModularWeaponAction* Action : Weapon.Actions)
		{
			const UModularWeaponAction_Reload* Reload = Cast<UModularWeaponAction_Reload>(Action);
			const FModularWeaponMagazine* Magazine = Reload ? Weapon.FindMagazine(Reload->Magazine) : nullptr;
			if (Magazine && !Magazine->Ammo.IsValid())
			{
				Context.AddWarning(FText::Format(LOCTEXT("MagazineWithoutAmmo", "{0} can never be reloaded, as its magazine {1} has no Ammo and Endless Spare Ammo is off. Pick what fills it, such as Item.Ammo.Handgun."),
					FText::FromName(Weapon.GetFName()), FText::FromName(Magazine->Rounds.GetTagName())));
			}
		}
	}

	/** Every input that starts one of a weapon's actions. */
	FGameplayTagContainer GatherInputs(const UModularWeaponDefinition& Weapon)
	{
		FGameplayTagContainer Inputs;
		for (const UModularWeaponAction* Action : Weapon.Actions)
		{
			if (Action && Action->InputTag.IsValid())
			{
				Inputs.AddTag(Action->InputTag);
			}
		}
		return Inputs;
	}
}


EDataValidationResult UModularWeaponComponent::IsDataValid(FDataValidationContext& Context) const
{
	TSet<const UModularWeaponDefinition*> Checked;
	for (int32 Index = 0; Index < StartingWeapons.Num(); ++Index)
	{
		const FModularStartingWeapon& Start = StartingWeapons[Index];
		if (!Start.Weapon)
		{
			Context.AddWarning(FText::Format(LOCTEXT("EmptyStartingWeapon", "Starting Weapon {0} is empty, so it's skipped. Pick a weapon asset for it, or remove it."), FText::AsNumber(Index)));
			continue;
		}

		bool bCheckedAlready = false;
		Checked.Add(Start.Weapon, &bCheckedAlready);
		if (!bCheckedAlready)
		{
			CheckNumbers(*Start.Weapon, Context);
			if (!bEndlessSpareAmmo)
			{
				CheckReloads(*Start.Weapon, Context);
			}
		}

		for (int32 Before = 0; Before < Index; ++Before)
		{
			const FModularStartingWeapon& Other = StartingWeapons[Before];
			const FGameplayTagContainer Shared = Other.Weapon && Other.bDrawn && Start.bDrawn ? GatherInputs(*Other.Weapon).FilterExact(GatherInputs(*Start.Weapon)) : FGameplayTagContainer();
			if (!Shared.IsEmpty())
			{
				Context.AddWarning(FText::Format(LOCTEXT("SharedInput", "{0} and {1} both start out, so {2} uses both at once. Unless that's meant, let only one of them start out, or give their actions different Input Tags."),
					FText::FromName(Other.Weapon->GetFName()), FText::FromName(Start.Weapon->GetFName()), FText::FromString(Shared.ToStringSimple())));
			}
		}
	}

	return CombineDataValidationResults(Super::IsDataValid(Context), EDataValidationResult::Valid);
}

#undef LOCTEXT_NAMESPACE

#endif // WITH_EDITOR
