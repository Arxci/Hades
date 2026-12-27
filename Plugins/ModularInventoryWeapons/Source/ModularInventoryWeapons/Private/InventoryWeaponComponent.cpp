#include "InventoryWeaponComponent.h"

#include "AbilitySystemComponent.h"
#include "GameFramework/Actor.h"

#include "Actions/ModularWeaponAction.h"
#include "Data/InventoryItemDefinition.h"
#include "Equipment/InventoryEquipmentComponent.h"
#include "InventoryComponent.h"
#include "InventoryRegistry.h"
#include "InventorySubsystem.h"
#include "ModularWeaponDefinition.h"
#include "ModularWeapons.h"

#include "InventoryItemWeapon.h"
#include "InventoryWeapon.h"
#include "InventoryWeaponNumbers.h"

UInventoryWeaponComponent::UInventoryWeaponComponent()
{
	// Reloads take the ammo out of the inventory.
	bEndlessSpareAmmo = false;
}

UInventoryWeaponComponent* UInventoryWeaponComponent::FindInventoryWeaponComponent(const AActor* Actor)
{
	return Actor ? Actor->FindComponentByClass<UInventoryWeaponComponent>() : nullptr;
}

void UInventoryWeaponComponent::BeginPlay()
{
	bHasTicked = false;
	Subsystem = UInventorySubsystem::Get(this);
	Inventory = UInventoryComponent::FindInventoryComponent(GetOwner());
	Equipment = UInventoryEquipmentComponent::FindEquipmentComponent(GetOwner());
	if (!Inventory || !Equipment)
	{
		UE_LOG(LogModularWeapons, Warning, TEXT("[Weapons] %s needs an Inventory Component and an Inventory Equipment Component on %s, as its weapons are items. Add both, or use a Weapon Component instead."), *GetNameSafe(this), *GetNameSafe(GetOwner()));
	}
	if (Inventory)
	{
		Inventory->OnInventoryChanged.AddDynamic(this, &ThisClass::HandleInventoryChanged);
	}
	if (Equipment)
	{
		Equipment->OnItemEquipped.AddDynamic(this, &ThisClass::HandleItemEquipped);
		Equipment->OnItemUnequipped.AddDynamic(this, &ThisClass::HandleItemUnequipped);
		Equipment->OnItemCosmeticsApplied.AddDynamic(this, &ThisClass::HandleItemCosmeticsApplied);
	}

	Super::BeginPlay();

	// With an ability system that was there before play began, nothing did this yet.
	TakeOutAtOnce();
}

void UInventoryWeaponComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Inventory)
	{
		Inventory->OnInventoryChanged.RemoveDynamic(this, &ThisClass::HandleInventoryChanged);
	}
	if (Equipment)
	{
		Equipment->OnItemEquipped.RemoveDynamic(this, &ThisClass::HandleItemEquipped);
		Equipment->OnItemUnequipped.RemoveDynamic(this, &ThisClass::HandleItemUnequipped);
		Equipment->OnItemCosmeticsApplied.RemoveDynamic(this, &ThisClass::HandleItemCosmeticsApplied);
	}

	// Every weapon goes now. Without these, whoever hears of one can't equip something else on someone who is leaving.
	Inventory = nullptr;
	Equipment = nullptr;
	ItemSwitches.Reset();
	ItemsToUnequip.Reset();
	ItemsAskedToUnequip.Reset();

	Super::EndPlay(EndPlayReason);
}

void UInventoryWeaponComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	// By now the Equipment Component has done all it was asked for. An item it should have unequipped was equipped again right after.
	ItemsAskedToUnequip.Reset();
	for (FItemSwitch& Switch : ItemSwitches)
	{
		Switch.bAsked = false;
	}
	for (UModularWeapon* Weapon : GetWeapons())
	{
		UInventoryItemWeapon* ItemWeapon = FindItemWeapon(Weapon);
		if (ItemWeapon && ItemWeapon->Leaving == EInventoryWeaponLeaving::Asked)
		{
			ItemWeapon->Leaving = EInventoryWeaponLeaving::No;
		}
	}
	UpdateItems();
	if (!IsRegistered())
	{
		// Whoever heard of something destroyed the actor.
		return;
	}
	bHasTicked = true;

	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
}

void UInventoryWeaponComponent::GiveStartingWeapons()
{
	Super::GiveStartingWeapons();

	TakeOutAtOnce();
}

// What changed
void UInventoryWeaponComponent::HandleItemEquipped(FInventoryItemHandle Item, FGameplayTag Slot)
{
	ItemSwitches.RemoveAll([&Item, &Slot](const FItemSwitch& Switch) { return Switch.Item == Item && Switch.Slot == Slot; });
	UpdateItems();
}

void UInventoryWeaponComponent::HandleItemCosmeticsApplied(FInventoryItemHandle Item, FGameplayTag Slot)
{
	// At once, or a frame would show the weapon before its Draw.
	DrawWaitingWeapons();
}

void UInventoryWeaponComponent::HandleItemUnequipped(FInventoryItemHandle Item, FGameplayTag Slot)
{
	ItemsAskedToUnequip.Remove(Item);
	for (FItemSwitch& Switch : ItemSwitches)
	{
		Switch.ItemsToReplace.Remove(Item);
	}
	if (UInventoryItemWeapon* Weapon = FindItemWeapon(Item))
	{
		Weapon->Leaving = EInventoryWeaponLeaving::No;
		if (HasLostItem(*Weapon))
		{
			Super::UnequipWeapon(Weapon);
		}
		else if (!Weapon->GetParentWeapon())
		{
			// At once, as its meshes are gone already. Changing slots, it's taken out again right after.
			Super::BeginPutAway(*Weapon, true);
		}
	}
	UpdateItems();
}

void UInventoryWeaponComponent::HandleInventoryChanged(UInventoryComponent* ChangedInventory)
{
	for (UModularWeapon* Weapon : GetWeapons())
	{
		UInventoryItemWeapon* ItemWeapon = FindItemWeapon(Weapon);
		if (ItemWeapon && HasLostItem(*ItemWeapon))
		{
			Super::UnequipWeapon(ItemWeapon);
		}
		else if (ItemWeapon)
		{
			UpdateLevel(*ItemWeapon);
		}
	}
	TellAmmoChanges();
	UpdateItems();
}

// Items, and the weapons they are
FInventoryItemHandle UInventoryWeaponComponent::GetItemForWeapon(const UModularWeapon* Weapon) const
{
	// The weapon says it itself, as whoever hears that it's unequipped doesn't find it here anymore.
	const UInventoryItemWeapon* ItemWeapon = Cast<UInventoryItemWeapon>(Weapon);
	return ItemWeapon ? ItemWeapon->GetItem() : FInventoryItemHandle();
}

UModularWeapon* UInventoryWeaponComponent::GetWeaponForItem(FInventoryItemHandle Item) const
{
	return FindItemWeapon(Item);
}

const FInventoryRegistry* UInventoryWeaponComponent::FindRegistry() const
{
	const UInventorySubsystem* InventorySubsystem = Subsystem.Get();
	return InventorySubsystem ? &InventorySubsystem->GetRegistry() : nullptr;
}

const UModularWeaponDefinition* UInventoryWeaponComponent::FindWeaponAsset(FInventoryItemHandle Item) const
{
	const FInventoryRegistry* Registry = FindRegistry();
	return Registry ? InventoryWeaponNumbers::FindWeapon(*Registry, Item) : nullptr;
}

UInventoryItemWeapon* UInventoryWeaponComponent::FindItemWeapon(FInventoryItemHandle Item) const
{
	for (UModularWeapon* Weapon : GetWeapons())
	{
		UInventoryItemWeapon* ItemWeapon = Cast<UInventoryItemWeapon>(Weapon);
		if (ItemWeapon && ItemWeapon->GetItem() == Item && !ItemWeapon->IsUsedUp())
		{
			return ItemWeapon;
		}
	}
	return nullptr;
}

UInventoryItemWeapon* UInventoryWeaponComponent::FindItemWeapon(const UModularWeapon* Weapon) const
{
	for (UModularWeapon* Other : GetWeapons())
	{
		if (Other == Weapon)
		{
			return Other->IsUsedUp() ? nullptr : Cast<UInventoryItemWeapon>(Other);
		}
	}
	return nullptr;
}

UInventoryItemWeapon* UInventoryWeaponComponent::FindOrMakeWeapon(FInventoryItemHandle Item, bool bLoadAtOnce)
{
	const FInventoryRegistry* Registry = FindRegistry();
	const FInventoryWeapon* Fragment = Registry ? InventoryWeaponNumbers::FindFragment(*Registry, Item) : nullptr;
	if (!Fragment)
	{
		return nullptr;
	}
	const UModularWeaponDefinition* WeaponAsset = Fragment->Weapon;
	if (!WeaponAsset)
	{
		const UInventoryItemDefinition* ItemAsset = Registry->FindItem(Item)->Definition;
		bool bWasWarnedAbout = false;
		ItemsWithoutWeapon.Add(ItemAsset, &bWasWarnedAbout);
		if (!bWasWarnedAbout)
		{
			UE_LOG(LogModularWeapons, Warning, TEXT("[Weapons] %s has an Inventory Weapon without a Weapon, so equipping it takes nothing out. Set its Weapon, or remove the fragment."), *GetNameSafe(ItemAsset));
		}
		return nullptr;
	}

	if (UInventoryItemWeapon* Weapon = FindItemWeapon(Item))
	{
		if (Weapon->GetParentWeapon() == FindParentWeapon(Item))
		{
			return Weapon;
		}

		// It's attached to another weapon now, or to none anymore, so it's a new one there. Whoever hears of it can have changed that already.
		Super::UnequipWeapon(Weapon);
		if (FindItemWeapon(Item) || !FindEntry(Item))
		{
			return FindItemWeapon(Item);
		}
	}

	UInventoryItemWeapon* NewWeapon = NewObject<UInventoryItemWeapon>(this);
	NewWeapon->SetItem(Item, Subsystem.Get(), Equipment);
	RegisterWeapon(*NewWeapon, *WeaponAsset, InventoryWeaponNumbers::GetLevel(*Registry, Item), FindParentWeapon(Item), bLoadAtOnce);
	if (!FindItemWeapon(NewWeapon))
	{
		return nullptr;
	}

	KnownAmmo.Add(NewWeapon, CountAmmo(*NewWeapon));
	NewWeapon->WriteFirstValues();
	return FindItemWeapon(NewWeapon);
}

UInventoryItemWeapon* UInventoryWeaponComponent::FindParentWeapon(FInventoryItemHandle Item) const
{
	for (const FInventoryEquippedItem* Entry = FindEntry(Item); Entry && Entry->ParentItem.IsSet(); Entry = FindEntry(Entry->ParentItem))
	{
		if (UInventoryItemWeapon* ParentWeapon = FindItemWeapon(Entry->ParentItem))
		{
			return ParentWeapon;
		}
	}
	return nullptr;
}

const FInventoryEquippedItem* UInventoryWeaponComponent::FindEntry(FInventoryItemHandle Item) const
{
	return Equipment && Item.IsSet() ? Equipment->GetEquippedEntries().FindByPredicate([&Item](const FInventoryEquippedItem& Entry) { return Entry.Item == Item; }) : nullptr;
}

FInventoryItemHandle UInventoryWeaponComponent::FindTopItem(const UInventoryItemWeapon& Weapon) const
{
	// By the weapons first, as what is attached to one that isn't equipped has no entry to go by.
	const UInventoryItemWeapon* TopWeapon = &Weapon;
	while (const UInventoryItemWeapon* ParentWeapon = Cast<UInventoryItemWeapon>(TopWeapon->GetParentWeapon()))
	{
		TopWeapon = ParentWeapon;
	}
	return FindTopItem(TopWeapon->GetItem());
}

FInventoryItemHandle UInventoryWeaponComponent::FindTopItem(FInventoryItemHandle Item) const
{
	const FInventoryEquippedItem* Entry = FindEntry(Item);
	return Entry && Entry->ParentItem.IsSet() ? FindTopItem(Entry->ParentItem) : Item;
}

TArray<UInventoryItemWeapon*> UInventoryWeaponComponent::FindWeaponsOf(FInventoryItemHandle TopItem) const
{
	TArray<UInventoryItemWeapon*> Found;
	for (UModularWeapon* Weapon : GetWeapons())
	{
		UInventoryItemWeapon* ItemWeapon = FindItemWeapon(Weapon);
		if (ItemWeapon && !ItemWeapon->GetParentWeapon() && FindTopItem(*ItemWeapon) == TopItem)
		{
			Found.Add(ItemWeapon);
		}
	}
	return Found;
}

bool UInventoryWeaponComponent::CarriesItem(FInventoryItemHandle Item, FInventoryItemHandle AttachedTo) const
{
	const FInventoryRegistry* Registry = FindRegistry();
	return Registry && Inventory && Inventory->OwnsItem(Item) && (!AttachedTo.IsSet() || Registry->GetAttachments(AttachedTo).Contains(Item));
}

bool UInventoryWeaponComponent::HasLostItem(const UInventoryItemWeapon& Weapon) const
{
	const UInventoryItemWeapon* ParentWeapon = Cast<UInventoryItemWeapon>(Weapon.GetParentWeapon());
	return !CarriesItem(Weapon.GetItem(), ParentWeapon ? ParentWeapon->GetItem() : FInventoryItemHandle());
}

void UInventoryWeaponComponent::UpdateLevel(UInventoryItemWeapon& Weapon)
{
	UAbilitySystemComponent* UserAbilities = GetAbilitySystem();
	if (!Weapon.UpdateLevel() || !UserAbilities)
	{
		return;
	}

	for (const UModularWeaponAction* Action : Weapon.GetActions())
	{
		if (FGameplayAbilitySpec* Spec = FindSpec(*Action))
		{
			Spec->Level = Weapon.GetLevel();
			UserAbilities->MarkAbilitySpecDirty(*Spec);
		}
	}
}
