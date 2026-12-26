#include "Actions/ModularWeaponAction.h"

#if WITH_EDITOR

#include "Animation/AnimMontage.h"
#include "Misc/DataValidation.h"

#include "Animation/ModularWeaponPlayback.h"
#include "ModularWeaponDefinition.h"
#include "ModularWeaponValidation.h"
#include "Parts/ModularWeaponCost.h"
#include "Parts/ModularWeaponDelivery.h"
#include "Parts/ModularWeaponTrigger.h"
#include "Projectiles/ModularProjectile.h"

#define LOCTEXT_NAMESPACE "ModularWeaponAction"

// The part of the actions that checks them for the weapon asset's data validation. Each part of an attack checks its own settings, and the attack
// what goes together.

namespace
{
	/** Whether a reload of the weapon fills a magazine. */
	bool IsReloaded(const UModularWeaponDefinition& Weapon, const FModularWeaponMagazine& Magazine)
	{
		return Weapon.Actions.ContainsByPredicate([&Weapon, &Magazine](const UModularWeaponAction* Action)
		{
			const UModularWeaponAction_Reload* Reload = Cast<UModularWeaponAction_Reload>(Action);
			return Reload && Weapon.FindMagazine(Reload->Magazine) == &Magazine;
		});
	}

	void CheckReloadWhenEmpty(const UModularWeaponAction_Attack& Attack, FDataValidationContext& Context)
	{
		const UModularWeaponDefinition* Weapon = Attack.GetTypedOuter<UModularWeaponDefinition>();
		if (!Attack.bReloadWhenEmpty || !Weapon)
		{
			return;
		}

		bool bTakesRounds = false;
		for (const UModularWeaponCost* Cost : Attack.Costs)
		{
			const UModularWeaponCost_Ammo* Ammo = Cast<UModularWeaponCost_Ammo>(Cost);
			if (!Ammo || Ammo->From != EModularAmmoSource::Magazine)
			{
				continue;
			}
			const FModularWeaponMagazine* Magazine = Weapon->FindMagazine(Ammo->Magazine);
			if (!Magazine || IsReloaded(*Weapon, *Magazine))
			{
				// A magazine that isn't there has a warning of its own.
				return;
			}
			bTakesRounds = true;
		}
		Attack.AddWarning(Context, bTakesRounds
			? LOCTEXT("NothingReloads", "Reload When Empty is on, but no Reload of the weapon fills the magazine this takes its rounds from. Add one to the Actions, or turn it off.")
			: LOCTEXT("NothingToReload", "Reload When Empty is on, but none of the Costs takes rounds from a magazine. Add an Ammo cost, or turn it off."));
	}

	/** Whether an attack launches something that does more than its Hit Effects, such as a smoke grenade. */
	bool LaunchesOwnEvents(const UModularWeaponAction_Attack& Attack)
	{
		const UModularWeaponDelivery_Projectile* Delivery = Cast<UModularWeaponDelivery_Projectile>(Attack.Delivery);
		const UClass* Class = Delivery ? Delivery->Projectile.LoadSynchronous() : nullptr;
		return Class && GetDefault<AModularProjectile>(Class)->HasOwnEvents();
	}

	void CheckHitEffects(const UModularWeaponAction_Attack& Attack, FDataValidationContext& Context)
	{
		if (Attack.HitEffects.IsEmpty() && !LaunchesOwnEvents(Attack))
		{
			Attack.AddWarning(Context, LOCTEXT("NoHitEffects", "It has no Hit Effects, so nothing happens to whoever it hits. Add one, such as damage."));
		}

		const UModularWeaponDelivery* Delivery = Attack.Delivery;
		const bool bNeverHitsUser = Delivery && !Delivery->CanReachUser();
		const bool bOnlyHitsUser = Delivery && Delivery->IsA<UModularWeaponDelivery_Self>();
		for (int32 Index = 0; Index < Attack.HitEffects.Num(); ++Index)
		{
			const FModularWeaponHitEffect& HitEffect = Attack.HitEffects[Index];
			const FText Number = FText::AsNumber(Index);
			if (HitEffect.Amount == 0.0f && HitEffect.AmountStat.IsValid())
			{
				Attack.AddWarning(Context, FText::Format(LOCTEXT("HitEffectWithoutAmount", "Hit Effect {0} has an Amount of 0, so its Amount Stat does nothing. Set Amount to 1 for the stat as it is."), Number));
			}
			if (HitEffect.Chance <= 0.0f)
			{
				Attack.AddWarning(Context, FText::Format(LOCTEXT("HitEffectWithoutChance", "Hit Effect {0} has a Chance of 0, so it never happens. Set it to 1 for every hit."), Number));
			}
			if (bNeverHitsUser && HitEffect.Who == EModularHitWho::User)
			{
				Attack.AddWarning(Context, FText::Format(LOCTEXT("HitEffectOnlyForUser", "Hit Effect {0} is only for the user, and a Trace, a Swing, or a Projectile that doesn't explode never hits them. Pick someone else for its Who. To give the user something for each hit, use the Weapon Component's On Hit."), Number));
			}
			if (bOnlyHitsUser && (HitEffect.Who == EModularHitWho::AnyoneButUser || HitEffect.Who == EModularHitWho::Enemies))
			{
				Attack.AddWarning(Context, FText::Format(LOCTEXT("HitEffectNotForUser", "Hit Effect {0} isn't for the user, the only one that Self hits. Set its Who to The user or Anyone."), Number));
			}
		}
	}

	void CheckSpread(const UModularWeaponAction_Attack& Attack, FDataValidationContext& Context)
	{
		const FModularWeaponSpread& Spread = Attack.Spread;
		const bool bHasMaxAdded = !ModularWeaponValidation::IsZero(Spread.MaxAdded);
		const bool bRecovers = !ModularWeaponValidation::IsZero(Spread.RecoveryPerSecond);
		const bool bGrows = !ModularWeaponValidation::IsZero(Spread.GrowthPerSecond);
		if (bGrows && Spread.RecoversWhile.IsEmpty())
		{
			Attack.AddWarning(Context, LOCTEXT("SpreadNeverGrows", "Spread > Growth Per Second does nothing, because Recovers While is empty, so what was added always goes away. Set the tags the user needs for that, such as Weapon.Action.Aim, or set Growth Per Second back to 0."));
		}
		else if (ModularWeaponValidation::IsZero(Spread.AddedPerAttack) && !bGrows)
		{
			if (bHasMaxAdded || bRecovers)
			{
				Attack.AddWarning(Context, LOCTEXT("SpreadAddsNothing", "Spread > Added Per Attack is 0, so Max Added and Recovery Per Second do nothing. Set what each attack adds, or set those back to 0."));
			}
		}
		else if (!bHasMaxAdded)
		{
			Attack.AddWarning(Context, LOCTEXT("SpreadWithoutMost", "Spread > Max Added is 0, so Added Per Attack and Growth Per Second do nothing. Set the most that they can add, or set them back to 0."));
		}
		else if (!bRecovers)
		{
			Attack.AddWarning(Context, LOCTEXT("SpreadStays", "Spread > Recovery Per Second is 0, so what was added never goes away. Set how much of it goes away each second."));
		}
	}

	/** Whether a trigger is done with its first attack, until the next press. */
	bool EndsWithFirstAttack(const UModularWeaponTrigger& Trigger)
	{
		const UModularWeaponTrigger_Charge* Charge = Cast<UModularWeaponTrigger_Charge>(&Trigger);
		return Trigger.IsA<UModularWeaponTrigger_Press>() || (Charge && !Charge->bAttackAtFullCharge);
	}

	void CheckCues(const UModularWeaponAction_Attack& Attack, FDataValidationContext& Context)
	{
		if (Attack.Cues.Charge.IsValid() && Attack.Trigger && !Attack.Trigger->IsA<UModularWeaponTrigger_Charge>())
		{
			Attack.AddWarning(Context, LOCTEXT("ChargeCue", "The Charge cue only plays with the Charge trigger. Use that one, or clear the cue."));
		}
		if (Attack.Cues.Loop.IsValid() && Attack.Trigger && EndsWithFirstAttack(*Attack.Trigger))
		{
			Attack.AddWarning(Context, LOCTEXT("LoopCue", "The Loop cue ends as soon as it starts, because the Trigger attacks only once for each press. Use one that goes on, such as Hold, or clear the cue."));
		}
		if (Attack.Cues.Trail.IsValid() && Attack.Delivery && !Attack.Delivery->IsA<UModularWeaponDelivery_Trace>())
		{
			Attack.AddWarning(Context, LOCTEXT("TrailCue", "The Trail cue only plays for a Trace. Use that Delivery, or clear the cue."));
		}
		if (Attack.Cues.Hit.IsValid() && Attack.Delivery && Attack.Delivery->IsA<UModularWeaponDelivery_Projectile>())
		{
			Attack.AddWarning(Context, LOCTEXT("HitCueOfProjectile", "The Hit cue doesn't play for a Projectile. Set the Impact Cue of the projectile instead, and clear this one."));
		}
		if (Attack.Cues.Empty.IsValid() && Attack.Costs.IsEmpty())
		{
			Attack.AddWarning(Context, LOCTEXT("EmptyCue", "The Empty cue only plays when a cost can't be paid, and there are no Costs. Add one, such as Ammo, or clear the cue."));
		}
	}

	/** Those of the three sections for one round at a time that a montage doesn't have. */
	FText FindMissingSections(const UAnimMontage& Montage)
	{
		TArray<FString> Missing;
		for (const FName Section : { ModularWeaponSections::Start, ModularWeaponSections::Loop, ModularWeaponSections::End })
		{
			if (!Montage.IsValidSectionName(Section))
			{
				Missing.Add(Section.ToString());
			}
		}
		return FText::FromString(FString::Join(Missing, TEXT(", ")));
	}
}


void UModularWeaponAction::Validate(FDataValidationContext& Context) const
{
	Super::Validate(Context);

	if (!Tag.IsValid())
	{
		AddWarning(Context, LOCTEXT("NoTag", "Its Tag is empty, so Start Action can't find it, and its user has no tag while it runs. Pick one, such as Weapon.Action.Attack.Heavy."));
	}
}

void UModularWeaponAction_Attack::Validate(FDataValidationContext& Context) const
{
	Super::Validate(Context);

	if (!Trigger)
	{
		AddWarning(Context, LOCTEXT("NoTrigger", "It has no Trigger, so it never goes off. Pick one, such as Press."));
	}
	for (int32 Index = 0; Index < Costs.Num(); ++Index)
	{
		if (!Costs[Index])
		{
			AddWarning(Context, FText::Format(LOCTEXT("EmptyCost", "Cost {0} is empty, so it takes nothing. Pick one, such as Ammo, or remove it."), FText::AsNumber(Index)));
		}
	}
	CheckReloadWhenEmpty(*this, Context);
	if (!Delivery)
	{
		AddWarning(Context, LOCTEXT("NoDelivery", "It has no Delivery, so it reaches nobody. Pick one, such as Trace."));
	}
	CheckHitEffects(*this, Context);
	if (UsesSpread())
	{
		CheckSpread(*this, Context);
	}
	ModularWeaponValidation::CheckEnds(Animation, LOCTEXT("Animation", "Animation"), [this, &Context](const FText& Warning) { AddWarning(Context, Warning); });
	ModularWeaponValidation::CheckEnds(EmptyAnimation, LOCTEXT("EmptyAnimation", "Empty Animation"), [this, &Context](const FText& Warning) { AddWarning(Context, Warning); });
	if (EmptyAnimation.IsSet() && Costs.IsEmpty())
	{
		AddWarning(Context, LOCTEXT("EmptyAnimationWithoutCosts", "The Empty Animation only plays when a cost can't be paid, and there are no Costs. Add one, such as Ammo, or clear the animation."));
	}
	CheckCues(*this, Context);
	if (ModularWeaponValidation::IsZero(Noise.Loudness) && !ModularWeaponValidation::IsZero(Noise.Range))
	{
		AddWarning(Context, LOCTEXT("SilentNoise", "Noise > Loudness is 0, so nobody hears it, and Range does nothing. Set how loud it is, or set Range back to 0."));
	}
}

void UModularWeaponAction_Reload::Validate(FDataValidationContext& Context) const
{
	Super::Validate(Context);

	ModularWeaponValidation::CheckMagazine(*this, Magazine, Context);
	if (Style == EModularReloadStyle::AllAtOnce)
	{
		ModularWeaponValidation::CheckEnds(Animation, LOCTEXT("ReloadAnimation", "Animation"), [this, &Context](const FText& Warning) { AddWarning(Context, Warning); });
		return;
	}

	if (const UAnimMontage* UserMontage = Animation.UserMontage.LoadSynchronous())
	{
		const FText Missing = FindMissingSections(*UserMontage);
		if (!Missing.IsEmpty())
		{
			AddWarning(Context, FText::Format(LOCTEXT("UserSectionsMissing", "{0} has no section named {1}, so One At A Time plays it as it is, and only one round goes in. Give it sections named Start, Loop and End."),
				FText::FromName(UserMontage->GetFName()), Missing));
		}
	}
	if (const UAnimMontage* WeaponMontage = Cast<UAnimMontage>(Animation.WeaponAnimation.LoadSynchronous()))
	{
		const FText Missing = FindMissingSections(*WeaponMontage);
		if (!Missing.IsEmpty())
		{
			AddWarning(Context, FText::Format(LOCTEXT("WeaponSectionsMissing", "{0} has no section named {1}, so One At A Time plays it once as it is, and not along with each round. Give it sections named Start, Loop and End."),
				FText::FromName(WeaponMontage->GetFName()), Missing));
		}
	}
}

void UModularWeaponAction_CustomAbility::Validate(FDataValidationContext& Context) const
{
	Super::Validate(Context);

	if (Ability.IsNull())
	{
		AddWarning(Context, LOCTEXT("NoAbility", "Its Ability is empty, so it does nothing. Pick one."));
	}
}

#undef LOCTEXT_NAMESPACE

#endif // WITH_EDITOR
