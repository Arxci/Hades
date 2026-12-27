#include "HadesAbility_QuickHeal.h"

#include "Hades/HadesGameplayTags.h"
#include "Hades/Inventory/HadesHealing.h"
#include "Hades/Player/HadesPlayerController.h"

#include "InventoryComponent.h"
#include "ModularVitalsComponent.h"
#include "ModularVitalsTags.h"

#define LOCTEXT_NAMESPACE "HadesAbility_QuickHeal"

UHadesAbility_QuickHeal::UHadesAbility_QuickHeal()
{
	InputTag = HadesGameplayTags::Input_QuickHeal;

	NoItemsMessage = LOCTEXT("NoItems", "You have nothing to heal with.");
	BlockedMessage = LOCTEXT("Blocked", "You can't heal right now.");
}

void UHadesAbility_QuickHeal::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		constexpr bool bReplicateEndAbility = true;
		constexpr bool bWasCancelled = true;
		EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
		return;
	}

	// One press acts once and ends.
	HealHero(GetAvatarActorFromActorInfo());

	constexpr bool bReplicateEndAbility = true;
	constexpr bool bWasCancelled = false;
	EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UHadesAbility_QuickHeal::HealHero(AActor* Hero) const
{
	// Nothing to heal without health, or once it's empty.
	const UModularVitalsComponent* Vitals = UModularVitalsComponent::FindVitalsComponent(Hero);
	if (!Vitals || !Vitals->HasVital(ModularVitalsTags::Vital_Health) || Vitals->IsEmpty(ModularVitalsTags::Vital_Health))
	{
		return;
	}

	UInventoryComponent* Inventory = UInventoryComponent::FindInventoryComponent(Hero);
	const FHadesHealingItems Healing = FHadesHealingItems::Find(Hero);
	if (Inventory && Healing.Choice.IsSet())
	{
		Inventory->UseItem(Healing.Choice);
		return;
	}

	if (Healing.Candidates.IsEmpty())
	{
		AHadesPlayerController::ShowNoticeTo(Hero, NoItemsMessage);
		return;
	}

	// Why the first one can't be used, from the item's own data, such as "Your health is full."
	const FText Reason = Inventory ? Inventory->GetUseBlockedReason(Healing.Candidates[0]) : FText::GetEmpty();
	AHadesPlayerController::ShowNoticeTo(Hero, Reason.IsEmpty() ? BlockedMessage : Reason);
}

#undef LOCTEXT_NAMESPACE
