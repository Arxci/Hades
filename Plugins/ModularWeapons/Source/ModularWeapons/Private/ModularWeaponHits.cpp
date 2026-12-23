#include "ModularWeaponHits.h"

#include "GameFramework/Actor.h"

#include "ModularDamageLibrary.h"
#include "ModularWeapon.h"
#include "ModularWeaponComponent.h"

namespace
{
	/** Someone who was hit, and every place where they were. */
	struct FHitTarget
	{
		TWeakObjectPtr<AActor> Actor;
		TArray<FHitResult> Places;
	};

	/** Puts together what belongs to the same target. Leaves out what can't be hit, such as a wall. */
	TArray<FHitTarget> GatherTargets(const TArray<FHitResult>& HitResults)
	{
		TArray<FHitTarget> Targets;
		for (const FHitResult& HitResult : HitResults)
		{
			AActor* Actor = HitResult.GetActor();
			if (!UModularDamageLibrary::CanBeHit(Actor))
			{
				continue;
			}
			FHitTarget* Target = Targets.FindByPredicate([Actor](const FHitTarget& Other) { return Other.Actor == Actor; });
			if (!Target)
			{
				Target = &Targets.AddDefaulted_GetRef();
				Target->Actor = Actor;
			}
			Target->Places.Add(HitResult);
		}
		return Targets;
	}

	/** A weapon's Hit Effects and those a projectile carries are two types. The user of a weapon is one, and a projectile has the source of its hits. */
	template <typename HitEffectType, typename UserType>
	bool IsOneFor(TConstArrayView<HitEffectType> HitEffects, const UserType& User, const AActor& Target)
	{
		return HitEffects.IsEmpty()
			|| HitEffects.ContainsByPredicate([&User, &Target](const FModularHitEffect& HitEffect) { return UModularDamageLibrary::MatchesWho(HitEffect.Who, User, &Target); });
	}
}


bool ModularWeaponHits::AreFor(TConstArrayView<FModularWeaponHitEffect> HitEffects, const AActor* User, const AActor& Target)
{
	return IsOneFor(HitEffects, User, Target);
}

bool ModularWeaponHits::AreFor(TConstArrayView<FModularHitEffect> HitEffects, const FModularHitSource& Source, const AActor& Target)
{
	return IsOneFor(HitEffects, Source, Target);
}

void ModularWeaponHits::Tell(UModularWeapon* Weapon, const FModularHit& Hit)
{
	// Its user can be gone by now, also because of what the last one who heard of it did.
	UModularWeaponComponent* Component = Weapon ? Weapon->GetWeaponComponent() : nullptr;
	if (IsValid(Component))
	{
		Component->OnHit.Broadcast(Component, Weapon, Hit);
	}
}

void ModularWeaponHits::Land(const UModularWeapon& Weapon, const TArray<FHitResult>& HitResults, const TArray<FModularWeaponHitEffect>& HitEffects, float Strength, TFunctionRef<void(const FModularHit&)> OnLanded)
{
	const TArray<FModularHitEffect> Counted = Weapon.GetHitEffects(HitEffects);
	if (Counted.IsEmpty() && !HitEffects.IsEmpty())
	{
		// The weapon has none of what they would do.
		return;
	}

	// All of it is found before the first hit, as whoever hears of that can change the lists, take the weapon away, and remove the next target.
	const FModularHitSource Source = Weapon.MakeHitSource(Strength);
	const TArray<FHitTarget> Targets = GatherTargets(HitResults);
	for (const FHitTarget& Target : Targets)
	{
		FModularHit Hit;
		if (UModularDamageLibrary::ApplyHit(Source, Counted, Target.Actor.Get(), Target.Places, Hit))
		{
			OnLanded(Hit);
		}
	}
}
