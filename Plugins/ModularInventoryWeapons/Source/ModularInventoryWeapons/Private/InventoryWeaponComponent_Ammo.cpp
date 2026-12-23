#include "InventoryWeaponComponent.h"

#include "Actions/ModularWeaponAction.h"
#include "Data/InventoryItemDefinition.h"
#include "InventoryComponent.h"
#include "InventoryRegistry.h"
#include "InventorySubsystem.h"
#include "ModularWeaponDefinition.h"
#include "ModularWeaponRules.h"
#include "ModularWeapons.h"
#include "Parts/ModularWeaponCost.h"

#include "InventoryItemWeapon.h"
#include "InventoryWeapon.h"
#include "InventoryWeaponNumbers.h"

// The part of the Inventory Weapon Component that counts: the numbers of any weapon item, and the ammo in the inventory.

namespace
{
	/** A stack of an ammo, or of one under it. A weapon with the ammo's tag, such as to say what it takes, isn't ammo itself. */
	bool IsAmmo(const FInventoryRegistry& Registry, FInventoryItemHandle Item, const FGameplayTag& Ammo)
	{
		const FInventoryItemRecord* Record = Registry.FindItem(Item);
		if (!Record || !Record->Definition || Record->Definition->FindFragment<FInventoryWeapon>())
		{
			return false;
		}
		return Record->Definition->Tags.HasTag(Ammo) || Record->Tags.HasTag(Ammo);
	}

	/** What the weapon is loaded with, and then what its attacks take straight from the inventory, such as a bow's arrows. */
	TArray<FGameplayTag> GatherAmmo(const UModularWeaponDefinition& Weapon)
	{
		TArray<FGameplayTag> Ammo;
		for (const FModularWeaponMagazine& Magazine : Weapon.Magazines)
		{
			Ammo.AddUnique(Magazine.Ammo);
		}
		for (const UModularWeaponAction* Action : Weapon.Actions)
		{
			const UModularWeaponAction_Attack* Attack = Cast<UModularWeaponAction_Attack>(Action);
			for (const UModularWeaponCost* Cost : Attack ? Attack->Costs : TArray<TObjectPtr<UModularWeaponCost>>())
			{
				const UModularWeaponCost_Ammo* AmmoCost = Cast<UModularWeaponCost_Ammo>(Cost);
				if (AmmoCost && AmmoCost->From == EModularAmmoSource::SpareAmmo)
				{
					Ammo.AddUnique(AmmoCost->Ammo);
				}
			}
		}
		return Ammo;
	}
}


// The numbers of any weapon item
bool UInventoryWeaponComponent::IsWeaponItem(FInventoryItemHandle Item) const
{
	const FInventoryRegistry* Registry = FindRegistry();
	return Registry && InventoryWeaponNumbers::FindFragment(*Registry, Item);
}

float UInventoryWeaponComponent::GetItemStat(FInventoryItemHandle Item, FGameplayTag Stat) const
{
	const UModularWeaponDefinition* Weapon = FindWeaponAsset(Item);
	return Weapon ? ModularWeaponRules::MakeSafe(InventoryWeaponNumbers::FindStat(*FindRegistry(), Item, *Weapon, Stat).Get(1.0f)) : 0.0f;
}

int32 UInventoryWeaponComponent::GetItemRounds(FInventoryItemHandle Item) const
{
	const UModularWeaponDefinition* Weapon = FindWeaponAsset(Item);
	return Weapon && !Weapon->Magazines.IsEmpty() ? CountRounds(Item, *Weapon, Weapon->Magazines[0]) : 0;
}

int32 UInventoryWeaponComponent::GetItemMagazineSize(FInventoryItemHandle Item) const
{
	const UModularWeaponDefinition* Weapon = FindWeaponAsset(Item);
	return Weapon && !Weapon->Magazines.IsEmpty() ? InventoryWeaponNumbers::GetMagazineSize(*FindRegistry(), Item, *Weapon, Weapon->Magazines[0]) : 0;
}

int32 UInventoryWeaponComponent::GetItemSpareRounds(FInventoryItemHandle Item) const
{
	const UModularWeaponDefinition* Weapon = FindWeaponAsset(Item);
	const TArray<FGameplayTag> Ammo = Weapon ? GatherAmmo(*Weapon) : TArray<FGameplayTag>();
	return Ammo.IsEmpty() ? 0 : CountSpareAmmo(Ammo[0]);
}

bool UInventoryWeaponComponent::IsAmmoForItem(FInventoryItemHandle Item, FInventoryItemHandle Ammo) const
{
	const UModularWeaponDefinition* Weapon = FindWeaponAsset(Item);
	return Weapon && Weapon->Magazines.ContainsByPredicate([this, Ammo](const FModularWeaponMagazine& Magazine) { return Magazine.Rounds.IsValid() && IsAmmo(*FindRegistry(), Ammo, Magazine.Ammo); });
}

int32 UInventoryWeaponComponent::CountRounds(FInventoryItemHandle Item, const UModularWeaponDefinition& Weapon, const FModularWeaponMagazine& Magazine) const
{
	// A weapon the actor has says it itself, as it remembers what it started with.
	const UInventoryItemWeapon* ItemWeapon = FindItemWeapon(Item);
	return ItemWeapon ? ItemWeapon->GetRounds(Magazine) : ModularWeaponRules::ToCount(InventoryWeaponNumbers::GetValue(*FindRegistry(), Item, Weapon, Magazine.Rounds));
}

// Ammo in the inventory
int32 UInventoryWeaponComponent::LoadWeaponFromStack(FInventoryItemHandle Item, FInventoryItemHandle Ammo)
{
	if (!IsAmmoForItem(Item, Ammo))
	{
		return 0;
	}

	FInventoryRegistry& Registry = Subsystem->GetRegistry();
	const UModularWeaponDefinition& Weapon = *FindWeaponAsset(Item);
	int32 Loaded = 0;
	const EInventoryError Result = Registry.RunTransaction([this, &Registry, &Weapon, &Loaded, Item, Ammo]()
	{
		for (const FModularWeaponMagazine& Magazine : Weapon.Magazines)
		{
			if (!Magazine.Rounds.IsValid() || !IsAmmo(Registry, Ammo, Magazine.Ammo))
			{
				continue;
			}
			const int32 Rounds = CountRounds(Item, Weapon, Magazine);
			const int32 Size = InventoryWeaponNumbers::GetMagazineSize(Registry, Item, Weapon, Magazine);
			const int32 Count = ModularWeaponRules::GetRoundsToLoad(Rounds, Size, Registry.FindItem(Ammo)->Count);
			if (Count <= 0)
			{
				continue;
			}
			const EInventoryError Error = Registry.SetTagValue(Item, Magazine.Rounds, static_cast<float>(Rounds + Count));
			if (Error != EInventoryError::None)
			{
				return Error;
			}
			Loaded += Registry.RemoveItem(Ammo, Count);
		}
		return EInventoryError::None;
	});
	return Result == EInventoryError::None ? Loaded : 0;
}

void UInventoryWeaponComponent::AddSpareAmmo(FGameplayTag Ammo, int32 Count)
{
	UE_LOG(LogModularWeapons, Warning, TEXT("[Weapons] Add Spare Ammo does nothing on %s, as its ammo is in the inventory. Add an item with the tag %s to the Inventory Component instead."), *GetPathNameSafe(this), *Ammo.ToString());
}

int32 UInventoryWeaponComponent::CountSpareAmmo(FGameplayTag Ammo) const
{
	if (bEndlessSpareAmmo)
	{
		return INDEX_NONE;
	}

	int32 Count = 0;
	for (const FInventoryItemHandle& Item : FindAmmoItems(Ammo))
	{
		Count += Subsystem->GetItemCount(Item);
	}
	return Count;
}

int32 UInventoryWeaponComponent::TakeSpareAmmo(FGameplayTag Ammo, int32 Count)
{
	if (bEndlessSpareAmmo)
	{
		return FMath::Max(Count, 0);
	}

	// All of it is one change, so whoever hears of it finds it done.
	const TArray<FInventoryItemHandle> Items = Count > 0 ? FindAmmoItems(Ammo) : TArray<FInventoryItemHandle>();
	if (Items.IsEmpty())
	{
		return 0;
	}
	FInventoryRegistry& Registry = Subsystem->GetRegistry();
	int32 Taken = 0;
	Registry.RunTransaction([&Registry, &Items, &Taken, Count]()
	{
		for (const FInventoryItemHandle& Item : Items)
		{
			if (Taken < Count)
			{
				Taken += Registry.RemoveItem(Item, Count - Taken);
			}
		}
		return EInventoryError::None;
	});
	return Taken;
}

int32 UInventoryWeaponComponent::LoadRounds(UModularWeapon& Weapon, const FModularWeaponMagazine& Magazine, int32 Count)
{
	UInventorySubsystem* InventorySubsystem = Subsystem.Get();
	if (!InventorySubsystem)
	{
		return Super::LoadRounds(Weapon, Magazine, Count);
	}

	// One change of the inventory, so whoever hears of it finds the rounds in the weapon.
	int32 Loaded = 0;
	InventorySubsystem->GetRegistry().RunTransaction([this, &Weapon, &Magazine, &Loaded, Count]()
	{
		Loaded = Super::LoadRounds(Weapon, Magazine, Count);
		return EInventoryError::None;
	});
	return Loaded;
}

TArray<FInventoryItemHandle> UInventoryWeaponComponent::FindAmmoItems(FGameplayTag Ammo) const
{
	const FInventoryRegistry* Registry = FindRegistry();
	if (!Registry || !Inventory || !Ammo.IsValid())
	{
		return {};
	}
	TArray<FInventoryItemHandle> Items = Inventory->FindItems(FInventoryItemQuery());
	Items.RemoveAll([Registry, &Ammo](const FInventoryItemHandle& Item) { return !IsAmmo(*Registry, Item, Ammo); });
	return Items;
}

// Telling about it
TArray<int32> UInventoryWeaponComponent::CountAmmo(const UModularWeapon& Weapon) const
{
	TArray<int32> Counts;
	const UModularWeaponDefinition* WeaponAsset = Weapon.GetDefinition();
	if (!WeaponAsset)
	{
		return Counts;
	}

	// The rounds in one that isn't an item are told about as they change.
	if (Weapon.IsA<UInventoryItemWeapon>())
	{
		for (const FModularWeaponMagazine& Magazine : WeaponAsset->Magazines)
		{
			Counts.Add(Weapon.GetRounds(Magazine));
			Counts.Add(Weapon.GetMagazineSize(Magazine));
		}
	}
	for (const FGameplayTag& Ammo : GatherAmmo(*WeaponAsset))
	{
		Counts.Add(CountSpareAmmo(Ammo));
	}
	return Counts;
}

void UInventoryWeaponComponent::RememberNewAmmo()
{
	for (UModularWeapon* Weapon : GetWeapons())
	{
		if (!KnownAmmo.Contains(Weapon))
		{
			KnownAmmo.Add(Weapon, CountAmmo(*Weapon));
		}
	}
}

void UInventoryWeaponComponent::TellAmmoChanges()
{
	const TArray<UModularWeapon*> AllWeapons = GetWeapons();
	for (auto It = KnownAmmo.CreateIterator(); It; ++It)
	{
		if (!AllWeapons.Contains(It.Key().ResolveObjectPtr()))
		{
			It.RemoveCurrent();
		}
	}

	for (UModularWeapon* Weapon : AllWeapons)
	{
		// Kept first, as whoever hears of it can change the ammo again.
		TArray<int32> Counts = CountAmmo(*Weapon);
		const TArray<int32>* Known = KnownAmmo.Find(Weapon);
		if (GetWeapons().Contains(Weapon) && (!Known || *Known != Counts))
		{
			KnownAmmo.Add(Weapon, MoveTemp(Counts));
			NotifyAmmoChanged(*Weapon);
		}
	}
}
