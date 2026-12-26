#include "HadesAbilitySystemComponent.h"

#include "Hades/AbilitySystem/HadesAbility.h"

#include "ModularWeaponsTags.h"

namespace
{
	/**
	 * Whether the input activates the ability: it's the ability's own Input Tag, or one its spec was given, such as by an item's equip rules
	 * granting it for a key of that item's own, as Lyra's ability sets do.
	 */
	bool HasInputTag(const FGameplayAbilitySpec& Spec, const FGameplayTag& InputTag)
	{
		if (!InputTag.IsValid())
		{
			return false;
		}
		const UHadesAbility* Ability = Cast<UHadesAbility>(Spec.Ability);
		return (Ability && Ability->GetInputTag() == InputTag) || Spec.GetDynamicSpecSourceTags().HasTagExact(InputTag);
	}

	// Wait Input Press/Release listen for the input event under the key the ability was activated with.
	FPredictionKey GetActivationPredictionKey(const FGameplayAbilitySpec& Spec)
	{
		const UGameplayAbility* Instance = Spec.GetPrimaryInstance();
		return Instance ? Instance->GetCurrentActivationInfo().GetActivationPredictionKey() : FPredictionKey();
	}
}

void UHadesAbilitySystemComponent::AbilityInputTagPressed(FGameplayTag InputTag)
{
	ABILITYLIST_SCOPE_LOCK();
	for (FGameplayAbilitySpec& Spec : ActivatableAbilities.Items)
	{
		if (!HasInputTag(Spec, InputTag))
		{
			continue;
		}

		Spec.InputPressed = true;
		PressedSpecHandles.Remove(Spec.Handle);
		PressedSpecHandles.Add(Spec.Handle);

		if (Spec.IsActive())
		{
			AbilitySpecInputPressed(Spec);
			InvokeReplicatedEvent(EAbilityGenericReplicatedEvent::InputPressed, Spec.Handle, GetActivationPredictionKey(Spec));
		}
		else
		{
			TryActivateAbility(Spec.Handle);
		}
	}
}

void UHadesAbilitySystemComponent::AbilityInputTagReleased(FGameplayTag InputTag)
{
	ABILITYLIST_SCOPE_LOCK();

	// Release them all before ending any, so ending one can't restart another on the same input.
	for (FGameplayAbilitySpec& Spec : ActivatableAbilities.Items)
	{
		if (HasInputTag(Spec, InputTag))
		{
			Spec.InputPressed = false;
			if (!Spec.IsActive())
			{
				PressedSpecHandles.Remove(Spec.Handle);
			}
		}
	}

	for (FGameplayAbilitySpec& Spec : ActivatableAbilities.Items)
	{
		if (HasInputTag(Spec, InputTag) && Spec.IsActive())
		{
			AbilitySpecInputReleased(Spec);
			InvokeReplicatedEvent(EAbilityGenericReplicatedEvent::InputReleased, Spec.Handle, GetActivationPredictionKey(Spec));
		}
	}
}

void UHadesAbilitySystemComponent::ClearAbilityInput()
{
	PressedSpecHandles.Reset();
	for (FGameplayAbilitySpec& Spec : ActivatableAbilities.Items)
	{
		Spec.InputPressed = false;
	}
	CancelHeldAbilities();

	// A toggled aim is a weapon's ability, not one of the game's own. What a weapon does by held input ends by itself, as the input is gone.
	const FGameplayTagContainer Aiming(ModularWeaponsTags::Weapon_Action_Aim);
	CancelAbilities(&Aiming);
}

void UHadesAbilitySystemComponent::NotifyAbilityEnded(FGameplayAbilitySpecHandle Handle, UGameplayAbility* Ability, bool bWasCancelled)
{
	Super::NotifyAbilityEnded(Handle, Ability, bWasCancelled);

	// One that finished while its input is still held stays finished until the next press. One that was cancelled may come back.
	const FGameplayAbilitySpec* Spec = FindAbilitySpecFromHandle(Handle);
	if (!bWasCancelled || !Spec || !Spec->InputPressed)
	{
		PressedSpecHandles.Remove(Handle);
	}

	// Only when an ability finishes: restarting after a cancel would fight whatever cancelled it.
	if (!bWasCancelled)
	{
		TryActivateHeldAbilities();
	}
}

void UHadesAbilitySystemComponent::OnRemoveAbility(FGameplayAbilitySpec& AbilitySpec)
{
	Super::OnRemoveAbility(AbilitySpec);

	PressedSpecHandles.Remove(AbilitySpec.Handle);
}

void UHadesAbilitySystemComponent::OnTagUpdated(const FGameplayTag& Tag, bool TagExists)
{
	Super::OnTagUpdated(Tag, TagExists);

	// By the tag, as not every ability that gives one finishes: putting a gun away cancels its aim.
	if (TagExists)
	{
		CancelHeldAbilities(Tag);
	}
	else
	{
		TryActivateHeldAbilities(Tag);
	}
}

void UHadesAbilitySystemComponent::CancelHeldAbilities(const FGameplayTag& BlockedBy)
{
	ABILITYLIST_SCOPE_LOCK();
	for (const FGameplayAbilitySpec& Spec : ActivatableAbilities.Items)
	{
		const UHadesAbility* Ability = Cast<UHadesAbility>(Spec.Ability);
		if (Ability && Ability->EndsOnInputRelease() && Spec.IsActive() && (!BlockedBy.IsValid() || Ability->IsBlockedBy(BlockedBy)))
		{
			CancelAbilityHandle(Spec.Handle);
		}
	}
}

void UHadesAbilitySystemComponent::TryActivateHeldAbilities(const FGameplayTag& BlockedBy)
{
	if (bActivatingHeldAbilities || PressedSpecHandles.IsEmpty())
	{
		return;
	}
	TGuardValue<bool> ActivatingGuard(bActivatingHeldAbilities, true);

	// Oldest press first: each restart cancels what it cancelled the first time, so the latest press still wins.
	const TArray<FGameplayAbilitySpecHandle> Handles = PressedSpecHandles;
	for (int32 Index = 0; Index < Handles.Num(); ++Index)
	{
		const FGameplayAbilitySpec* Spec = FindAbilitySpecFromHandle(Handles[Index]);
		const UHadesAbility* Ability = Spec ? Cast<UHadesAbility>(Spec->Ability) : nullptr;
		if (!Ability || !Ability->EndsOnInputRelease() || !Spec->InputPressed || Spec->IsActive() || Ability->IsInputToggled(AbilityActorInfo.Get())
			|| (BlockedBy.IsValid() && !Ability->IsBlockedBy(BlockedBy)))
		{
			continue;
		}

		// One that was pressed later and still runs, such as a crouch, has won already.
		const bool bWouldEndLaterOne = MakeArrayView(Handles).RightChop(Index + 1).ContainsByPredicate([this, Ability](const FGameplayAbilitySpecHandle& Later)
		{
			const FGameplayAbilitySpec* LaterSpec = FindAbilitySpecFromHandle(Later);
			return LaterSpec && LaterSpec->IsActive() && LaterSpec->Ability && Ability->Cancels(*LaterSpec->Ability);
		});
		if (!bWouldEndLaterOne)
		{
			TryActivateAbility(Handles[Index]);
		}
	}
}
