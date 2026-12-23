#include "ModularWeaponDefinition.h"

#include "UObject/UnrealType.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#include "Actions/ModularWeaponAction.h"
#include "ModularWeaponRules.h"
#include "ModularWeaponValidation.h"

namespace
{
	/**
	 * Visits an object and everything it's made of: for a weapon asset its actions, their parts, and whatever a part of the game's own is made
	 * of. What it only refers to, such as a curve, isn't a part of it.
	 */
	void VisitParts(const UObject& Object, TFunctionRef<void(const UObject&)> Visit, TSet<const UObject*>& Visited)
	{
		bool bVisitedAlready = false;
		Visited.Add(&Object, &bVisitedAlready);
		if (bVisitedAlready)
		{
			return;
		}

		Visit(Object);
		for (TPropertyValueIterator<FObjectProperty> It(Object.GetClass(), &Object); It; ++It)
		{
			const UObject* Part = It.Key()->HasAnyPropertyFlags(CPF_InstancedReference) ? It.Key()->GetObjectPropertyValue(It.Value()) : nullptr;
			if (Part)
			{
				VisitParts(*Part, Visit, Visited);
			}
		}
	}
}

const FModularWeaponMagazine* UModularWeaponDefinition::FindMagazine(FGameplayTag Rounds) const
{
	if (!Rounds.IsValid())
	{
		return Magazines.IsEmpty() ? nullptr : &Magazines[0];
	}
	return Magazines.FindByPredicate([&Rounds](const FModularWeaponMagazine& Magazine) { return Magazine.Rounds == Rounds; });
}

TOptional<float> UModularWeaponDefinition::FindStat(FGameplayTag Stat, int32 Level) const
{
	const FModularWeaponStat* Found = Stat.IsValid() ? Stats.FindByPredicate([&Stat](const FModularWeaponStat& Entry) { return Entry.Stat == Stat; }) : nullptr;
	return Found ? ModularWeaponRules::MakeSafe(Found->Number.GetValueAtLevel(static_cast<float>(Level))) : TOptional<float>();
}

void UModularWeaponDefinition::GatherStats(FGameplayTagContainer& OutStats) const
{
	const auto AddStat = [&OutStats](const FGameplayTag& Stat)
	{
		if (Stat.IsValid())
		{
			OutStats.AddTag(Stat);
		}
	};

	TSet<const UObject*> Visited;
	VisitParts(*this, [&AddStat](const UObject& Part)
	{
		for (TPropertyValueIterator<FStructProperty> It(Part.GetClass(), &Part); It; ++It)
		{
			if (It.Key()->Struct->IsChildOf(FModularNumber::StaticStruct()))
			{
				AddStat(static_cast<const FModularNumber*>(It.Value())->Stat);
			}
			else if (It.Key()->Struct->IsChildOf(FModularWeaponHitEffect::StaticStruct()))
			{
				const FModularWeaponHitEffect* HitEffect = static_cast<const FModularWeaponHitEffect*>(It.Value());
				AddStat(HitEffect->AmountStat);
				AddStat(HitEffect->ChanceStat);
			}
		}
	}, Visited);
}

void UModularWeaponDefinition::GatherAssets(TArray<FSoftObjectPath>& OutAssets) const
{
	TSet<const UObject*> Visited;
	VisitParts(*this, [&OutAssets](const UObject& Part)
	{
		// References to classes are among them, as Unreal keeps those the same way.
		for (TPropertyValueIterator<FSoftObjectProperty> It(Part.GetClass(), &Part); It; ++It)
		{
			const FSoftObjectPath Path = It.Key()->GetPropertyValue(It.Value()).ToSoftObjectPath();
			if (!Path.IsNull())
			{
				OutAssets.AddUnique(Path);
			}
		}
	}, Visited);
}

#if WITH_EDITOR

#define LOCTEXT_NAMESPACE "ModularWeaponDefinition"

namespace
{
	/** The names a list has more than once. An empty one doesn't count. */
	TArray<FGameplayTag> FindShared(const TArray<FGameplayTag>& Names)
	{
		TArray<FGameplayTag> Shared;
		TSet<FGameplayTag> Seen;
		for (const FGameplayTag& Name : Names)
		{
			bool bSeenAlready = false;
			Seen.Add(Name, &bSeenAlready);
			if (bSeenAlready && Name.IsValid())
			{
				Shared.AddUnique(Name);
			}
		}
		return Shared;
	}
}

EDataValidationResult UModularWeaponDefinition::IsDataValid(FDataValidationContext& Context) const
{
	const auto AddWarning = [&Context](const FText& Warning) { Context.AddWarning(Warning); };

	TArray<FGameplayTag> StatNames;
	for (int32 Index = 0; Index < Stats.Num(); ++Index)
	{
		StatNames.Add(Stats[Index].Stat);
		if (!Stats[Index].Stat.IsValid())
		{
			AddWarning(FText::Format(LOCTEXT("StatWithoutName", "Stat {0} has no name, so nothing can use it. Pick one, such as Item.Stat.Damage, or remove it."), FText::AsNumber(Index)));
		}
	}
	for (const FGameplayTag& Shared : FindShared(StatNames))
	{
		AddWarning(FText::Format(LOCTEXT("SharedStat", "Two Stats are named {0}, and only the first one counts. Remove the other."), FText::FromName(Shared.GetTagName())));
	}

	TArray<FGameplayTag> MagazineNames;
	for (int32 Index = 0; Index < Magazines.Num(); ++Index)
	{
		MagazineNames.Add(Magazines[Index].Rounds);
		if (!Magazines[Index].Rounds.IsValid())
		{
			AddWarning(FText::Format(LOCTEXT("MagazineWithoutRounds", "Magazine {0} has no Rounds, so it can't keep any, and is always empty. Pick a name for them, such as Item.Stat.Rounds."), FText::AsNumber(Index)));
		}
		if (ModularWeaponValidation::IsZero(Magazines[Index].Size))
		{
			AddWarning(FText::Format(LOCTEXT("MagazineWithoutSize", "Magazine {0} has a Size of 0, so nothing fits in it. Set how many rounds it takes."), FText::AsNumber(Index)));
		}
	}
	for (const FGameplayTag& Shared : FindShared(MagazineNames))
	{
		AddWarning(FText::Format(LOCTEXT("SharedRounds", "Two Magazines have the Rounds {0}, and only the first one can be filled. Give each its own."), FText::FromName(Shared.GetTagName())));
	}

	ModularWeaponValidation::CheckEnds(Draw, LOCTEXT("Draw", "Draw"), AddWarning);
	ModularWeaponValidation::CheckEnds(PutAway, LOCTEXT("PutAway", "Put Away"), AddWarning);
	if (Look.Actor.IsNull() && !(Look.AttachComponent.IsNone() && Look.AttachSocket.IsNone()))
	{
		AddWarning(LOCTEXT("LookWithoutActor", "Look has no Actor, so its Attach Component and Attach Socket do nothing. Pick an actor, or clear those two."));
	}

	if (Actions.IsEmpty())
	{
		AddWarning(LOCTEXT("NoActions", "There are no Actions, so nothing can be done with the weapon. Add one, such as an Attack."));
	}
	TArray<FGameplayTag> ActionNames;
	for (int32 Index = 0; Index < Actions.Num(); ++Index)
	{
		if (Actions[Index])
		{
			ActionNames.Add(Actions[Index]->Tag);
		}
		else
		{
			AddWarning(FText::Format(LOCTEXT("EmptyAction", "Action {0} is empty, so it does nothing. Pick one, such as an Attack, or remove it."), FText::AsNumber(Index)));
		}
	}
	for (const FGameplayTag& Shared : FindShared(ActionNames))
	{
		AddWarning(FText::Format(LOCTEXT("SharedTag", "Two Actions have the Tag {0}, so nothing can tell them apart, such as Start Action. Give each its own, such as Weapon.Action.Attack.Heavy."), FText::FromName(Shared.GetTagName())));
	}

	TSet<const UObject*> Visited;
	VisitParts(*this, [&Context, &AddWarning](const UObject& Object)
	{
		// Something of the game's own that isn't a part itself belongs to the one it's in.
		const UModularWeaponPart* Part = Cast<UModularWeaponPart>(&Object);
		const UModularWeaponPart* NamedPart = Part ? Part : Object.GetTypedOuter<UModularWeaponPart>();
		if (NamedPart)
		{
			ModularWeaponValidation::CheckSettings(Object, [&Context, NamedPart](const FText& Warning) { NamedPart->AddWarning(Context, Warning); });
		}
		else
		{
			ModularWeaponValidation::CheckSettings(Object, AddWarning);
		}
		if (Part)
		{
			Part->Validate(Context);
		}
	}, Visited);

	return CombineDataValidationResults(Super::IsDataValid(Context), EDataValidationResult::Valid);
}

#undef LOCTEXT_NAMESPACE

#endif // WITH_EDITOR
