#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "GameFramework/PlayerController.h"
#include "Misc/AutomationTest.h"
#include "UObject/UnrealType.h"

#include "Hades/Character/HadesCharacterBase.h"
#include "Hades/HadesGameplayTags.h"
#include "Hades/Inventory/HadesInventoryComponent.h"
#include "Hades/Weapons/HadesWeaponComponent.h"

#include "Data/InventoryContainerLayout.h"
#include "Data/InventoryEquipRules.h"
#include "Data/InventoryItemDefinition.h"
#include "Data/InventoryStackRules.h"
#include "Equipment/InventoryEquipmentComponent.h"

/** A hero with a bag, two hands and room for a light, for tests of what the player carries. The player plays it from the start. */
class FHadesTestHero
{
public:
	FHadesTestHero(FAutomationTestBase& InTest, APlayerController& Player) : Test(InTest)
	{
		Character = Player.GetWorld()->SpawnActor<AHadesCharacterBase>();
		Inventory = NewObject<UHadesInventoryComponent>(Character);
		AddContainer(HadesGameplayTags::Container_Inventory, {});
		AddContainer(HadesGameplayTags::Container_LightSource, { HadesGameplayTags::Equipment_Slot_LightSource });

		Equipment = NewObject<UInventoryEquipmentComponent>(Character);
		NewObject<UHadesWeaponComponent>(Character)->RegisterComponent();
		Equipment->RegisterComponent();
		Inventory->RegisterComponent();
		Player.Possess(Character);
	}
	UE_NONCOPYABLE(FHadesTestHero);

	/** Makes a kind of item: one that goes in the equipment slot, or, without a slot, one that stacks up to 30. */
	UInventoryItemDefinition* MakeItem(const FGameplayTag& Slot = FGameplayTag()) const
	{
		UInventoryItemDefinition* Item = NewObject<UInventoryItemDefinition>(Character);
		Item->StackRules = NewObject<UInventoryStackRules>(Item);
		Item->StackRules->MaxStackSize = Slot.IsValid() ? 1 : 30;
		if (Slot.IsValid())
		{
			Item->EquipRules = NewObject<UInventoryEquipRules>(Item);
			Item->EquipRules->Slots.AddTag(Slot);
		}
		return Item;
	}

	/** Puts items into the bag. */
	FInventoryItemHandle Give(UInventoryItemDefinition& Item, int32 Count = 1)
	{
		TArray<FInventoryItemHandle> Added;
		Test.TestEqual(TEXT("How many of the items fit"), Inventory->AddItem(FInventoryItemSpec(&Item, Count), /*bAllowPartial*/ false, Added), Count);
		return Added.IsEmpty() ? FInventoryItemHandle() : Added.Last();
	}

	void Equip(FInventoryItemHandle Item, const FGameplayTag& Slot)
	{
		EInventoryError Error = EInventoryError::None;
		Equipment->EquipInPlace(Item, Slot, Error);
		Test.TestTrue(TEXT("The item can be equipped"), Error == EInventoryError::None);
	}

	AHadesCharacterBase* Character = nullptr;
	UHadesInventoryComponent* Inventory = nullptr;
	UInventoryEquipmentComponent* Equipment = nullptr;

private:
	void AddContainer(const FGameplayTag& Tag, const TArray<FGameplayTag>& Slots)
	{
		UInventoryContainerLayout* Layout = NewObject<UInventoryContainerLayout>(Character);
		Layout->Type = Slots.IsEmpty() ? EInventoryContainerType::List : EInventoryContainerType::Slots;
		Layout->bEquipment = !Slots.IsEmpty();
		for (const FGameplayTag& Slot : Slots)
		{
			Layout->Slots.AddDefaulted_GetRef().Tag = Slot;
		}
		FInventoryContainerConfig& Config = FindFProperty<FArrayProperty>(UInventoryComponent::StaticClass(), TEXT("Containers"))
			->ContainerPtrToValuePtr<TArray<FInventoryContainerConfig>>(Inventory)->AddDefaulted_GetRef();
		Config.Tag = Tag;
		Config.Layout = Layout;
	}

	FAutomationTestBase& Test;
};

#endif // WITH_DEV_AUTOMATION_TESTS
