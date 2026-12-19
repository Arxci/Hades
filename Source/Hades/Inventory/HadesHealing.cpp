#include "HadesHealing.h"

#include "Hades/HadesGameplayTags.h"
#include "Hades/Condition/HadesConditionMath.h"

#include "Data/InventoryItemDefinition.h"
#include "Data/InventoryItemUse.h"
#include "InventoryComponent.h"
#include "InventorySubsystem.h"
#include "ModularVitalsComponent.h"
#include "ModularVitalsTags.h"

FHadesHealingItems FHadesHealingItems::Find(const AActor* Hero)
{
	FHadesHealingItems Found;
	const UInventoryComponent* Inventory = UInventoryComponent::FindInventoryComponent(Hero);
	const UInventorySubsystem* InventorySubsystem = Inventory ? UInventorySubsystem::Get(Inventory) : nullptr;
	if (!InventorySubsystem)
	{
		return Found;
	}

	TArray<FInventoryItemHandle> Usable;
	TArray<float> Amounts;
	for (const FInventoryItemHandle& Item : Inventory->FindItems(FInventoryItemQuery()))
	{
		// The effective value, so a bonus from an attachment or a neighbour's socket counts.
		const UInventoryItemDefinition* Definition = InventorySubsystem->GetItemDefinition(Item);
		const float Amount = InventorySubsystem->GetEffectiveTagValue(Item, HadesGameplayTags::Item_Stat_Healing);
		if (!Definition || !Definition->FindFragment<FInventoryItemUse>() || Amount <= 0.0f)
		{
			continue;
		}

		Found.Candidates.Add(Item);
		if (Inventory->CanUseItem(Item))
		{
			Usable.Add(Item);
			Amounts.Add(Amount);
		}
	}

	const UModularVitalsComponent* Vitals = UModularVitalsComponent::FindVitalsComponent(Hero);
	const float Missing = Vitals ? Vitals->GetMaxValue(ModularVitalsTags::Vital_Health) - Vitals->GetValue(ModularVitalsTags::Vital_Health) : 0.0f;
	const int32 Chosen = HadesCondition::ChooseHealingItem(Amounts, Missing);
	if (Usable.IsValidIndex(Chosen))
	{
		Found.Choice = Usable[Chosen];
	}
	return Found;
}
