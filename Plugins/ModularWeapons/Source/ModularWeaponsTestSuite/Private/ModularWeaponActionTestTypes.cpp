#include "ModularWeaponActionTestTypes.h"

#include "ModularWeapon.h"
#include "ModularWeaponComponent.h"
#include "ModularWeaponsLibrary.h"
#include "ModularWeaponsTags.h"

namespace
{
	/** The abilities an input is for. Only their handles, as starting one can change the list. */
	TArray<FGameplayAbilitySpecHandle> FindAbilitiesOfInput(UAbilitySystemComponent& AbilitySystem, FGameplayTag Input)
	{
		TArray<FGameplayAbilitySpecHandle> Handles;
		for (const FGameplayAbilitySpec& Spec : AbilitySystem.GetActivatableAbilities())
		{
			if (Spec.GetDynamicSpecSourceTags().HasTagExact(Input))
			{
				Handles.Add(Spec.Handle);
			}
		}
		return Handles;
	}

	FString TakeAll(TArray<FString>& Calls)
	{
		const FString Taken = FString::Join(Calls, TEXT(", "));
		Calls.Reset();
		return Taken;
	}
}

namespace ModularWeaponTestInput
{
	void Press(const UModularWeaponComponent& User, FGameplayTag Input)
	{
		UAbilitySystemComponent& AbilitySystem = *User.GetAbilitySystem();
		for (const FGameplayAbilitySpecHandle& Handle : FindAbilitiesOfInput(AbilitySystem, Input))
		{
			if (FGameplayAbilitySpec* Spec = AbilitySystem.FindAbilitySpecFromHandle(Handle))
			{
				const bool bWasActive = Spec->IsActive();
				AbilitySystem.AbilitySpecInputPressed(*Spec);
				if (!bWasActive)
				{
					AbilitySystem.TryActivateAbility(Handle);
				}
			}
		}
	}

	void Release(const UModularWeaponComponent& User, FGameplayTag Input)
	{
		UAbilitySystemComponent& AbilitySystem = *User.GetAbilitySystem();
		for (const FGameplayAbilitySpecHandle& Handle : FindAbilitiesOfInput(AbilitySystem, Input))
		{
			if (FGameplayAbilitySpec* Spec = AbilitySystem.FindAbilitySpecFromHandle(Handle))
			{
				AbilitySystem.AbilitySpecInputReleased(*Spec);
			}
		}
	}

	void Forget(const UModularWeaponComponent& User)
	{
		for (FGameplayAbilitySpec& Spec : User.GetAbilitySystem()->GetActivatableAbilities())
		{
			Spec.InputPressed = false;
		}
	}
}

FString UModularTestAction::TakeCalls()
{
	return TakeAll(Calls);
}

void UModularTestAction::AddCall(const FString& Call)
{
	Calls.Add(Call);
	if (React)
	{
		React(Call);
	}
}

UModularTestAbility::UModularTestAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	SetAssetTags(FGameplayTagContainer(ModularWeaponsTags::Weapon_Action_Aim));
}

FString UModularTestAbility::TakeCalls()
{
	return TakeAll(Calls);
}

void UModularTestAbility::End()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UModularTestAbility::InputPressed(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo)
{
	Calls.Add(TEXT("pressed"));
}

void UModularTestAbility::InputReleased(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo)
{
	Calls.Add(TEXT("released"));
}

void UModularTestAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	Calls.Add(TEXT("started"));
	Weapon = UModularWeaponsLibrary::GetWeaponFromAbility(this);

	// What Unreal's Wait Input Press and Wait Input Release listen to.
	UAbilitySystemComponent& AbilitySystem = *ActorInfo->AbilitySystemComponent;
	const FPredictionKey Key = ActivationInfo.GetActivationPredictionKey();
	AbilitySystem.AbilityReplicatedEventDelegate(EAbilityGenericReplicatedEvent::InputPressed, Handle, Key).AddWeakLambda(this, [this]() { Calls.Add(TEXT("(pressed)")); });
	AbilitySystem.AbilityReplicatedEventDelegate(EAbilityGenericReplicatedEvent::InputReleased, Handle, Key).AddWeakLambda(this, [this]() { Calls.Add(TEXT("(released)")); });
}

void UModularTestAbility::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (IsEndAbilityValid(Handle, ActorInfo))
	{
		Calls.Add(bWasCancelled ? TEXT("interrupted") : TEXT("ended"));
	}

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

UModularTestAbility_Stagger::UModularTestAbility_Stagger()
{
	SetAssetTags(FGameplayTagContainer());
	CancelAbilitiesWithTag.AddTag(ModularWeaponsTags::Weapon_Action);
}

UModularTestAbility_PerStart::UModularTestAbility_PerStart()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerExecution;
}

void UModularTestAbilitySystem_TellsTasks::AbilitySpecInputPressed(FGameplayAbilitySpec& Spec)
{
	Super::AbilitySpecInputPressed(Spec);
	TellTasks(Spec, EAbilityGenericReplicatedEvent::InputPressed);
}

void UModularTestAbilitySystem_TellsTasks::AbilitySpecInputReleased(FGameplayAbilitySpec& Spec)
{
	Super::AbilitySpecInputReleased(Spec);
	TellTasks(Spec, EAbilityGenericReplicatedEvent::InputReleased);
}

void UModularTestAbilitySystem_TellsTasks::TellTasks(const FGameplayAbilitySpec& Spec, EAbilityGenericReplicatedEvent::Type Event)
{
	if (const UGameplayAbility* Ability = Spec.IsActive() ? Spec.GetPrimaryInstance() : nullptr)
	{
		InvokeReplicatedEvent(Event, Spec.Handle, Ability->GetCurrentActivationInfo().GetActivationPredictionKey());
	}
}
