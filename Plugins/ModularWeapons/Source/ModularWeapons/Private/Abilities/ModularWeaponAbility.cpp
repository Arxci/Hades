#include "Abilities/ModularWeaponAbility.h"

#include "Actions/ModularWeaponAction.h"
#include "ModularWeaponComponent.h"
#include "ModularWeaponsTags.h"


UModularWeaponAbility::UModularWeaponAbility()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	SetAssetTags(FGameplayTagContainer(ModularWeaponsTags::Weapon_Action));
}

TSubclassOf<UGameplayAbility> UModularWeaponAbility::FindClassFor(const UModularWeaponAction& Action)
{
	if (Action.IsA<UModularWeaponAction_Attack>())
	{
		return UModularWeaponAbility_Attack::StaticClass();
	}
	if (Action.IsA<UModularWeaponAction_Reload>())
	{
		return UModularWeaponAbility_Reload::StaticClass();
	}
	return Action.IsA<UModularWeaponAction_Aim>() ? UModularWeaponAbility_Aim::StaticClass() : UModularWeaponAbility::StaticClass();
}

void UModularWeaponAbility::Finish()
{
	bIsDone = true;
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

bool UModularWeaponAbility::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags,
	FGameplayTagContainer* OptionalRelevantTags) const
{
	const UModularWeaponAction* Action = FindAction(Handle, ActorInfo);
	return Action && Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags)
		&& Action->GetWeaponComponent()->FindStart(*Action) != UModularWeaponComponent::EStart::No;
}

void UModularWeaponAbility::InputPressed(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo)
{
	if (UModularWeaponAction* Action = FindAction(Handle, ActorInfo))
	{
		Action->GetWeaponComponent()->HandlePressed(*Action);
	}
}

void UModularWeaponAbility::InputReleased(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo)
{
	if (UModularWeaponAction* Action = FindAction(Handle, ActorInfo))
	{
		Action->GetWeaponComponent()->HandleReleased(*Action);
	}
}

void UModularWeaponAbility::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	UModularWeaponAction* Action = FindAction(Handle, ActorInfo);
	if (!Action || !Action->GetWeaponComponent()->HandleActivated(*Action))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
	}
}

void UModularWeaponAbility::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	const bool bInterrupted = !bIsDone;
	bIsDone = false;

	const auto End = [&]() { Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled); };
	UModularWeaponAction* Action = IsEndAbilityValid(Handle, ActorInfo) ? FindAction(Handle, ActorInfo) : nullptr;
	if (Action)
	{
		Action->GetWeaponComponent()->HandleEnded(*Action, bInterrupted, End);
	}
	else
	{
		End();
	}
}

UModularWeaponAction* UModularWeaponAbility::FindAction(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo) const
{
	return Cast<UModularWeaponAction>(GetSourceObject(Handle, ActorInfo));
}

UModularWeaponAbility_Attack::UModularWeaponAbility_Attack()
{
	SetAssetTags(FGameplayTagContainer(ModularWeaponsTags::Weapon_Action_Attack));
}

UModularWeaponAbility_Reload::UModularWeaponAbility_Reload()
{
	SetAssetTags(FGameplayTagContainer(ModularWeaponsTags::Weapon_Action_Reload));
}

UModularWeaponAbility_Aim::UModularWeaponAbility_Aim()
{
	SetAssetTags(FGameplayTagContainer(ModularWeaponsTags::Weapon_Action_Aim));
}
