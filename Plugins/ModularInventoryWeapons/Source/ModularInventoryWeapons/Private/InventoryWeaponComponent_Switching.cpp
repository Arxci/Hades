#include "InventoryWeaponComponent.h"

#include "GameFramework/Actor.h"

#include "Data/InventoryEquipRules.h"
#include "Data/InventoryItemDefinition.h"
#include "Equipment/InventoryEquipmentComponent.h"
#include "InventoryComponent.h"
#include "InventoryRegistry.h"
#include "InventorySubsystem.h"
#include "ModularWeaponDefinition.h"
#include "ModularWeapons.h"

#include "InventoryItemWeapon.h"

// The part of the Inventory Weapon Component that brings weapons out and away as their items are equipped and unequipped. What is asked for is only
// written down, and Update Items does it. Whoever hears of something can ask for something else, and that's then what is written down.

namespace
{
	/** Someone who switches back and forth whenever they hear of a switch would keep it going forever. What's left waits for the next frame. */
	constexpr int32 MaxUpdatePasses = 8;

	bool IsOut(const UModularWeapon& Weapon)
	{
		return Weapon.GetState() == EModularWeaponState::Drawing || Weapon.GetState() == EModularWeaponState::Ready;
	}
}


// What is asked for
bool UInventoryWeaponComponent::SwitchToItem(FInventoryItemHandle Item, FGameplayTag Slot)
{
	const UInventoryEquipRules* Rules = FindEquipRules(Item);
	const FGameplayTag NewSlot = Slot.IsValid() || !Rules ? Slot : Rules->Slots.First();
	if (!CanEquipInPlace(Item, NewSlot))
	{
		return false;
	}

	const FInventoryEquippedItem* OldEntry = FindEntry(Item);
	const bool bIsThere = OldEntry && OldEntry->Slot == NewSlot && !IsLeaving(Item) && !HasToMakeWay(*OldEntry);
	if (!bIsThere && !FindItemSwitch(Item, NewSlot))
	{
		{
			// The last call wins over every switch whose item can't be equipped next to this one, and a weapon over one that isn't an item. Nothing goes
			// on before everyone has heard of it.
			TGuardValue<bool> UpdatingGuard(bUpdatingItems, true);
			RemoveItemSwitches([this, Item, NewSlot](const FItemSwitch& Other) { return !CanEquipBoth(Item, NewSlot, Other.Item, Other.Slot); });
			if (FindWeaponAsset(Item))
			{
				Super::StartSwitch(nullptr);
			}
		}
		KeepEquipped(Item);
		if (!Equipment)
		{
			// Whoever heard of it ended play.
			return false;
		}

		FItemSwitch NewSwitch;
		NewSwitch.Item = Item;
		NewSwitch.Slot = NewSlot;
		for (const FInventoryEquippedItem& Entry : Equipment->GetEquippedEntries())
		{
			if (IsInTheWay(Entry, NewSwitch))
			{
				NewSwitch.ItemsToReplace.Add(Entry.Item);
			}
		}
		ItemSwitches.Add(MoveTemp(NewSwitch));
		OnSwitchStarted.Broadcast(this, Item);
	}

	// Also for one that is on its way already: while the game is paused, what still plays is away at once.
	UpdateItems();
	return true;
}

bool UInventoryWeaponComponent::PutAwayItem(FInventoryItemHandle Item)
{
	// It calls off a switch to the item, and one that the item is making way for.
	const FInventoryEquippedItem* Entry = FindEntry(Item);
	const auto IsCalledOff = [this, Item, Entry](const FItemSwitch& Switch) { return Switch.Item == Item || (Entry && IsInTheWay(*Entry, Switch)); };
	const bool bCallsOff = ItemSwitches.ContainsByPredicate(IsCalledOff);
	if (!Entry && !bCallsOff)
	{
		return false;
	}
	if (Entry && Entry->ParentItem.IsSet())
	{
		// An attachment comes off, and what it's attached to stays out.
		const bool bComesOff = UnequipItem(Item);
		UpdateItems();
		return bComesOff;
	}

	const bool bPutsAway = Entry && !IsLeaving(Item);
	if (bPutsAway && !CanUnequip(Item))
	{
		return false;
	}

	{
		// Nothing goes on before everyone has heard of this.
		TGuardValue<bool> UpdatingGuard(bUpdatingItems, true);
		const TArray<UInventoryItemWeapon*> ItsWeapons = FindWeaponsOf(Item);
		RemoveItemSwitches(IsCalledOff);
		if (!ItsWeapons.IsEmpty())
		{
			// The last call wins, also over a switch to a weapon that isn't an item, which this one was being put away for.
			Super::StartSwitch(nullptr);
		}
		if (bPutsAway)
		{
			for (UInventoryItemWeapon* Weapon : ItsWeapons)
			{
				Weapon->Leaving = EInventoryWeaponLeaving::WhenAway;
			}
			if (ItsWeapons.IsEmpty())
			{
				ItemsToUnequip.Add(Item);
			}
		}
	}
	if (bPutsAway || bCallsOff)
	{
		OnSwitchStarted.Broadcast(this, GetItemSwitchingTo());
	}
	UpdateItems();
	return true;
}

void UInventoryWeaponComponent::UnequipWeapon(UModularWeapon* Weapon)
{
	const UInventoryItemWeapon* ItemWeapon = FindItemWeapon(Weapon);
	if (!ItemWeapon || !Equipment)
	{
		Super::UnequipWeapon(Weapon);
		return;
	}

	if (Equipment->IsEquipped(ItemWeapon->GetItem()) && !UnequipItem(ItemWeapon->GetItem()))
	{
		UE_LOG(LogModularWeapons, Warning, TEXT("[Weapons] %s can't unequip %s, as there's no room for it in the rest of the inventory. Make room for it first."), *GetNameSafe(GetOwner()), *GetNameSafe(ItemWeapon->GetDefinition()));
	}
	UpdateItems();
}

void UInventoryWeaponComponent::SwitchToWeapon(UModularWeapon* Weapon)
{
	const UInventoryItemWeapon* ItemWeapon = FindItemWeapon(Weapon);
	if (!ItemWeapon || !Equipment)
	{
		Super::SwitchToWeapon(Weapon);
		return;
	}

	const FInventoryItemHandle Item = FindTopItem(*ItemWeapon);
	const FInventoryEquippedItem* Entry = FindEntry(Item);
	if (Entry && Subsystem.IsValid() && Subsystem->IsItemEquipped(Item))
	{
		// In an equipment slot it's out already, or comes back out when it was being put away.
		KeepEquipped(Item);
		UpdateItems();
		return;
	}
	SwitchToItem(Item, Entry ? Entry->Slot : FGameplayTag());
}

void UInventoryWeaponComponent::PutAwayWeapon(UModularWeapon* Weapon)
{
	if (const UInventoryItemWeapon* ItemWeapon = FindItemWeapon(Weapon))
	{
		PutAwayItem(FindTopItem(*ItemWeapon));
		return;
	}

	// One that isn't an item, such as claws, can be on its way out for a weapon that is one. Then the last call wins here too.
	const bool bCallsOff = !Weapon || Weapon->GetState() != EModularWeaponState::PutAway;
	if (bCallsOff && !CallOffWeaponSwitches())
	{
		return;
	}
	Super::PutAwayWeapon(Weapon);
	UpdateItems();
}

FInventoryItemHandle UInventoryWeaponComponent::GetItemSwitchingTo(FGameplayTag Slot) const
{
	const int32 Index = ItemSwitches.FindLastByPredicate([&Slot](const FItemSwitch& Switch) { return !Slot.IsValid() || Switch.Slot == Slot; });
	return ItemSwitches.IsValidIndex(Index) ? ItemSwitches[Index].Item : FInventoryItemHandle();
}

// How weapons come out and are put away
void UInventoryWeaponComponent::StartSwitch(UModularWeapon* Weapon)
{
	// To one that isn't an item, such as claws.
	if (Weapon && (!CallOffWeaponSwitches() || !GetWeapons().Contains(Weapon)))
	{
		return;
	}
	Super::StartSwitch(Weapon);
}

void UInventoryWeaponComponent::UpdateSwitch()
{
	// Items first, so one that is away is unequipped before a weapon that isn't an item comes out.
	UpdateItems();
	Super::UpdateSwitch();
}

void UInventoryWeaponComponent::BeginPutAway(UModularWeapon& Weapon, bool bAtOnce)
{
	// On purpose, whoever asks, so its item is unequipped once it's away.
	UInventoryItemWeapon* ItemWeapon = FindItemWeapon(&Weapon);
	if (ItemWeapon && ItemWeapon->Leaving == EInventoryWeaponLeaving::No && FindEntry(ItemWeapon->GetItem()))
	{
		ItemWeapon->Leaving = EInventoryWeaponLeaving::WhenAway;
	}
	Super::BeginPutAway(Weapon, bAtOnce);
}

void UInventoryWeaponComponent::UpdateItems()
{
	bUpdateItemsAgain = true;
	if (bUpdatingItems)
	{
		return;
	}

	TGuardValue<bool> UpdatingGuard(bUpdatingItems, true);
	RememberNewAmmo();
	for (int32 Pass = 0; Equipment && bUpdateItemsAgain && Pass < MaxUpdatePasses; ++Pass)
	{
		bUpdateItemsAgain = false;

		// A copy, as whoever hears of one switch can start others.
		for (const FItemSwitch& Switch : TArray<FItemSwitch>(ItemSwitches))
		{
			UpdateItemSwitch(Switch.Item, Switch.Slot);
		}
		UnequipPutAwayItems();
		TakeOutEquippedItems(!bHasTicked);
	}
}

void UInventoryWeaponComponent::UpdateItemSwitch(FInventoryItemHandle Item, FGameplayTag Slot)
{
	const auto IsThisOne = [Item, Slot](const FItemSwitch& Switch) { return Switch.Item == Item && Switch.Slot == Slot; };
	FItemSwitch* ThisSwitch = FindItemSwitch(Item, Slot);
	if (!ThisSwitch)
	{
		return;
	}

	// The item can be gone by now. And whoever equipped another one in its way since then made the last call.
	const bool bHasNewItemInTheWay = Equipment->GetEquippedEntries().ContainsByPredicate([this, ThisSwitch](const FInventoryEquippedItem& Entry) { return IsInTheWay(Entry, *ThisSwitch) && !ThisSwitch->ItemsToReplace.Contains(Entry.Item); });
	if (bHasNewItemInTheWay || !CanEquipInPlace(Item, Slot))
	{
		CallOffItemSwitches(IsThisOne);
		return;
	}

	bool bIsWayFree = true;
	for (UModularWeapon* Weapon : GetWeapons())
	{
		// Looked for again each time, as whoever hears that one is away can want something else.
		ThisSwitch = FindItemSwitch(Item, Slot);
		if (!ThisSwitch)
		{
			return;
		}
		if (Weapon->GetState() != EModularWeaponState::PutAway && IsInTheWay(*Weapon, *ThisSwitch))
		{
			// Without a Put Away it's away already, and then this comes again.
			bIsWayFree = false;
			BeginPutAway(*Weapon, Weapon->IsUsedUp());
		}
	}
	if (!bIsWayFree)
	{
		return;
	}

	ThisSwitch->bAsked = true;
	EInventoryError Error = EInventoryError::None;
	const bool bIsEquipped = Equipment->EquipInPlace(Item, Slot, Error);
	ThisSwitch = FindItemSwitch(Item, Slot);
	if (!ThisSwitch)
	{
		// It's there, or whoever heard of it wants something else now.
		return;
	}

	// One that was there all along, such as the one that was just being put away, isn't told as equipped. In the middle of a change of the Equipment
	// Component's own, it's told as soon as that is done.
	if (!bIsEquipped)
	{
		ThisSwitch->bAsked = false;
		CallOffItemSwitches(IsThisOne);
	}
	else if (IsEquippedIn(Item, Slot))
	{
		ItemSwitches.RemoveAll(IsThisOne);
	}
}

void UInventoryWeaponComponent::UnequipPutAwayItems()
{
	while (!ItemsToUnequip.IsEmpty())
	{
		const FInventoryItemHandle Item = ItemsToUnequip.Pop();
		if (FindEntry(Item))
		{
			UnequipItem(Item);
		}
	}

	for (UModularWeapon* Weapon : GetWeapons())
	{
		UInventoryItemWeapon* ItemWeapon = FindItemWeapon(Weapon);
		if (!ItemWeapon || ItemWeapon->Leaving != EInventoryWeaponLeaving::WhenAway)
		{
			continue;
		}

		BeginPutAway(*ItemWeapon);
		const FInventoryItemHandle Item = FindTopItem(*ItemWeapon);
		const TArray<UInventoryItemWeapon*> ItsWeapons = FindWeaponsOf(Item);
		const bool bAreAway = !ItsWeapons.ContainsByPredicate([](const UInventoryItemWeapon* Other) { return Other->GetState() != EModularWeaponState::PutAway; });
		if (!bAreAway || ItemWeapon->Leaving != EInventoryWeaponLeaving::WhenAway || !FindEntry(Item))
		{
			continue;
		}

		for (UInventoryItemWeapon* Other : ItsWeapons)
		{
			Other->Leaving = EInventoryWeaponLeaving::Asked;
		}
		if (!UnequipItem(Item) && Subsystem.IsValid() && Subsystem->IsItemEquipped(Item))
		{
			// A weapon that isn't an item can't come out next to it then. The rest of what is being put away goes on.
			UE_LOG(LogModularWeapons, Warning, TEXT("[Weapons] %s can't put away %s, as there's no room for it in the rest of the inventory, so it's taken out again. Make room for it first."), *GetNameSafe(GetOwner()), *GetNameSafe(ItemWeapon->GetDefinition()));
			ForgetNextWeapon();
			KeepEquipped(Item);
			for (UInventoryItemWeapon* Other : ItsWeapons)
			{
				if (HasToComeOut(*Other))
				{
					BeginDraw(*Other, !bHasTicked);
				}
			}
		}
	}
}

bool UInventoryWeaponComponent::UnequipItem(FInventoryItemHandle Item)
{
	if (!Equipment)
	{
		return false;
	}
	if (ItemsAskedToUnequip.Contains(Item))
	{
		// It was asked already, and does it right after the change it's in the middle of.
		return true;
	}

	TGuardValue<bool> UpdatingGuard(bUpdatingItems, true);
	const bool bWasInSlot = Subsystem.IsValid() && Subsystem->IsItemEquipped(Item);
	EInventoryError Error = EInventoryError::None;
	ItemsAskedToUnequip.Add(Item);
	bool bIsUnequipped = Equipment->UnequipItem(Item, Error);
	if (bIsUnequipped && bWasInSlot && Equipment && Subsystem.IsValid() && Subsystem->IsItemEquipped(Item))
	{
		// It was equipped in place as well, such as one that was moved into the slot after that, and only that has ended.
		ItemsAskedToUnequip.AddUnique(Item);
		bIsUnequipped = Equipment->UnequipItem(Item, Error);
	}
	if (!bIsUnequipped || !FindEntry(Item))
	{
		ItemsAskedToUnequip.Remove(Item);
	}
	return bIsUnequipped;
}

void UInventoryWeaponComponent::TakeOutEquippedItems(bool bAtOnce)
{
	if (!Equipment || !GetAbilitySystem())
	{
		return;
	}

	// First a weapon for each of them, and those they are attached to before that, so a Draw waits for the meshes of everything that comes along.
	for (const FInventoryItemHandle& Item : Equipment->GetEquippedItems())
	{
		const FInventoryEquippedItem* Entry = FindEntry(Item);
		const FInventoryEquippedItem* TopEntry = FindEntry(FindTopItem(Item));
		if (Entry && TopEntry && CarriesItem(Item, Entry->ParentItem) && !IsLeaving(TopEntry->Item) && !HasToMakeWay(*TopEntry))
		{
			FindOrMakeWeapon(Item, bAtOnce);
		}
	}
	for (UModularWeapon* Weapon : GetWeapons())
	{
		UInventoryItemWeapon* ItemWeapon = FindItemWeapon(Weapon);
		if (ItemWeapon && HasToComeOut(*ItemWeapon))
		{
			TakeOut(*ItemWeapon, bAtOnce);
		}
	}

	// A weapon that isn't an item doesn't stay out next to one that is, also when it came out later, such as with a snapshot from the middle of a
	// switch.
	const bool bIsItemOut = GetWeapons().ContainsByPredicate([this](const UModularWeapon* Weapon)
	{
		const UInventoryItemWeapon* ItemWeapon = FindItemWeapon(Weapon);
		return ItemWeapon && !ItemWeapon->GetParentWeapon() && IsOut(*ItemWeapon) && !IsLeaving(FindTopItem(*ItemWeapon));
	});
	for (UModularWeapon* Weapon : bIsItemOut ? GetWeapons() : TArray<UModularWeapon*>())
	{
		if (GetWeapons().Contains(Weapon) && !Weapon->GetParentWeapon() && !Weapon->IsA<UInventoryItemWeapon>())
		{
			Super::BeginPutAway(*Weapon, true);
		}
	}
}

void UInventoryWeaponComponent::TakeOutAtOnce()
{
	{
		TGuardValue<bool> UpdatingGuard(bUpdatingItems, true);
		TakeOutEquippedItems(true);
	}
	UpdateItems();
}

void UInventoryWeaponComponent::TakeOut(UInventoryItemWeapon& Weapon, bool bSkipDraw)
{
	// A weapon that isn't an item never stays out next to it, such as fists. Neither does a thrown one that was the last of its item.
	for (UModularWeapon* Other : GetWeapons())
	{
		if (!Other->GetParentWeapon() && Other->GetState() != EModularWeaponState::PutAway && !FindItemWeapon(Other))
		{
			Super::BeginPutAway(*Other, true);
		}
	}
	Super::StartSwitch(nullptr);

	// Whoever heard of that can want something else now.
	if (HasToComeOut(Weapon))
	{
		BeginDraw(Weapon, bSkipDraw);
	}
}

bool UInventoryWeaponComponent::HasToComeOut(const UInventoryItemWeapon& Weapon) const
{
	const FInventoryEquippedItem* Entry = FindItemWeapon(&Weapon) && !Weapon.GetParentWeapon() ? FindEntry(FindTopItem(Weapon)) : nullptr;
	return Entry && !IsOut(Weapon) && !IsLeaving(Entry->Item) && !HasToMakeWay(*Entry);
}

// Where it's going
UInventoryWeaponComponent::FItemSwitch* UInventoryWeaponComponent::FindItemSwitch(FInventoryItemHandle Item, FGameplayTag Slot)
{
	return ItemSwitches.FindByPredicate([&Item, &Slot](const FItemSwitch& Switch) { return Switch.Item == Item && Switch.Slot == Slot; });
}

bool UInventoryWeaponComponent::RemoveItemSwitches(TFunctionRef<bool(const FItemSwitch&)> Predicate)
{
	const TArray<FItemSwitch> Removed = ItemSwitches.FilterByPredicate(Predicate);
	ItemSwitches.RemoveAll(Predicate);
	for (const FItemSwitch& Switch : Removed)
	{
		if (Switch.bAsked)
		{
			// In the middle of a change of its own, the Equipment Component would still equip it after that.
			UnequipItem(Switch.Item);
		}
	}
	return !Removed.IsEmpty();
}

void UInventoryWeaponComponent::CallOffItemSwitches(TFunctionRef<bool(const FItemSwitch&)> Predicate)
{
	if (RemoveItemSwitches(Predicate))
	{
		OnSwitchStarted.Broadcast(this, GetItemSwitchingTo());
	}
}

bool UInventoryWeaponComponent::CallOffWeaponSwitches()
{
	const auto IsToWeapon = [this](const FItemSwitch& Switch) { return FindWeaponAsset(Switch.Item) != nullptr; };
	CallOffItemSwitches(IsToWeapon);
	return !ItemSwitches.ContainsByPredicate(IsToWeapon);
}

const UInventoryEquipRules* UInventoryWeaponComponent::FindEquipRules(FInventoryItemHandle Item) const
{
	const UInventoryItemDefinition* Definition = Subsystem.IsValid() ? Subsystem->GetItemDefinition(Item) : nullptr;
	return Definition ? Definition->EquipRules.Get() : nullptr;
}

bool UInventoryWeaponComponent::CanEquipBoth(FInventoryItemHandle Item, FGameplayTag Slot, FInventoryItemHandle OtherItem, FGameplayTag OtherSlot) const
{
	const UInventoryEquipRules* Rules = FindEquipRules(Item);
	const UInventoryEquipRules* OtherRules = FindEquipRules(OtherItem);
	const bool bBlocksOther = Rules && Rules->BlocksSlot(OtherSlot);
	const bool bIsBlocked = OtherRules && OtherRules->BlocksSlot(Slot);
	return Item != OtherItem && Slot != OtherSlot && !bBlocksOther && !bIsBlocked;
}

bool UInventoryWeaponComponent::CanEquipInPlace(FInventoryItemHandle Item, FGameplayTag Slot) const
{
	// As the Equipment Component checks it.
	const UInventoryEquipRules* Rules = FindEquipRules(Item);
	return Rules && Equipment && Inventory && Inventory->OwnsItem(Item) && !Subsystem->IsItemEquipped(Item) && Rules->AllowsSlot(Slot) && Rules->MeetsOwnerRequirements(GetOwner());
}

bool UInventoryWeaponComponent::IsEquippedIn(FInventoryItemHandle Item, FGameplayTag Slot) const
{
	const FInventoryEquippedItem* Entry = FindEntry(Item);
	return Entry && Entry->Slot == Slot;
}

bool UInventoryWeaponComponent::CanUnequip(FInventoryItemHandle Item) const
{
	UInventorySubsystem* InventorySubsystem = Subsystem.Get();
	if (!InventorySubsystem || !Inventory || !InventorySubsystem->IsItemEquipped(Item))
	{
		return true;
	}

	// The real move, undone, so it can't disagree with Unequip Item.
	FInventoryRegistry& Registry = InventorySubsystem->GetRegistry();
	const TArray<FInventoryContainerHandle> Stow = Inventory->GetStowContainers();
	return Registry.DryRun([&Registry, &Stow, Item]() { return Registry.MoveItemToContainers(Item, Stow); }) == EInventoryError::None;
}

bool UInventoryWeaponComponent::IsLeaving(FInventoryItemHandle TopItem) const
{
	return ItemsToUnequip.Contains(TopItem) || ItemsAskedToUnequip.Contains(TopItem)
		|| FindWeaponsOf(TopItem).ContainsByPredicate([](const UInventoryItemWeapon* Weapon) { return Weapon->Leaving != EInventoryWeaponLeaving::No; });
}

void UInventoryWeaponComponent::KeepEquipped(FInventoryItemHandle TopItem)
{
	ItemsToUnequip.Remove(TopItem);
	ItemsAskedToUnequip.Remove(TopItem);
	for (UInventoryItemWeapon* Weapon : FindWeaponsOf(TopItem))
	{
		Weapon->Leaving = EInventoryWeaponLeaving::No;
	}
}

bool UInventoryWeaponComponent::IsInTheWay(const FInventoryEquippedItem& Entry, const FItemSwitch& Switch) const
{
	// What sits in an equipment slot never is: equipping something in place leaves it there. Otherwise it's as the Equipment Component decides it.
	const bool bIsInPlace = !Entry.ParentItem.IsSet() && Subsystem.IsValid() && !Subsystem->IsItemEquipped(Entry.Item);
	const bool bIsThere = Entry.Item == Switch.Item && Entry.Slot == Switch.Slot;
	return bIsInPlace && !bIsThere && !CanEquipBoth(Switch.Item, Switch.Slot, Entry.Item, Entry.Slot);
}

bool UInventoryWeaponComponent::IsInTheWay(const UModularWeapon& Weapon, const FItemSwitch& Switch) const
{
	if (Weapon.GetParentWeapon())
	{
		return false;
	}
	if (const UInventoryItemWeapon* ItemWeapon = FindItemWeapon(&Weapon))
	{
		const FInventoryEquippedItem* Entry = FindEntry(FindTopItem(*ItemWeapon));
		return Entry && IsInTheWay(*Entry, Switch);
	}

	// One that isn't an item, such as fists, only makes way for a weapon.
	return FindWeaponAsset(Switch.Item) != nullptr;
}

bool UInventoryWeaponComponent::HasToMakeWay(const FInventoryEquippedItem& Entry) const
{
	return ItemSwitches.ContainsByPredicate([this, &Entry](const FItemSwitch& Switch) { return IsInTheWay(Entry, Switch); });
}
