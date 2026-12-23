#include "HadesInventoryComponent.h"

#include "Engine/World.h"

#include "Hades/Hades.h"
#include "Hades/HadesGameplayTags.h"
#include "Hades/Player/HadesPlayerController.h"
#include "Hades/Weapons/HadesWeaponComponent.h"

#include "Crafting/InventoryRecipe.h"
#include "Data/InventoryEquipRules.h"
#include "Data/InventoryItemDefinition.h"
#include "Equipment/InventoryEquipmentComponent.h"
#include "InventorySubsystem.h"
#include "InventoryWeapon.h"
#include "ModularWeapon.h"
#include "ModularWeaponDefinition.h"

#define LOCTEXT_NAMESPACE "HadesInventory"

namespace
{
	/** Both hands, the one an item goes to first in front. */
	const TArray<FGameplayTag>& GetHands()
	{
		static const TArray<FGameplayTag> Hands = { FGameplayTag(HadesGameplayTags::Equipment_Slot_Hand_Right), FGameplayTag(HadesGameplayTags::Equipment_Slot_Hand_Left) };
		return Hands;
	}
}

void UHadesInventoryComponent::BeginPlay()
{
	// Bound once the starting items are in, so starting with a pouch says nothing.
	Super::BeginPlay();

	OnCapacityUpgraded.AddUniqueDynamic(this, &ThisClass::HandleCapacityUpgraded);

	if (!FindWeapons())
	{
		UE_LOG(LogHadesInventory, Warning, TEXT("[Inventory] %s has no Hades Weapon Component, so it can't take anything in hand. Add one next to its inventory component."), *GetNameSafe(GetOwner()));
	}
}

void UHadesInventoryComponent::HandleCapacityUpgraded(UInventoryComponent* Inventory, FGameplayTag ContainerTag, const UInventoryItemDefinition* Upgrade)
{
	AHadesPlayerController::ShowMessageTo(GetOwner(), FText::Format(LOCTEXT("InventoryGrew", "{0}: you can carry more."), Upgrade ? Upgrade->DisplayName : FText::GetEmpty()));
}

// Hands
bool UHadesInventoryComponent::DrawItem(FInventoryItemHandle Item)
{
	if (IsInHand(Item))
	{
		return true;
	}

	UInventoryEquipmentComponent* Equipment = UInventoryEquipmentComponent::FindEquipmentComponent(GetOwner());
	UHadesWeaponComponent* Weapons = FindWeapons();
	const FGameplayTag Hand = ChooseHand(Item);
	if (!Equipment || !Weapons || !Hand.IsValid() || !OwnsItem(Item) || !Equipment->FindSlotFor(Item).IsValid())
	{
		return false;
	}

	// One item in hand at a time, so whatever is in the other hand goes, and what's only on its way there.
	for (const FGameplayTag& OtherHand : GetHands())
	{
		if (OtherHand != Hand)
		{
			Weapons->PutAwayItem(Weapons->GetItemSwitchingTo(OtherHand));
			Weapons->PutAwayItem(Equipment->GetEquippedItem(OtherHand));
		}
	}
	return Weapons->SwitchToItem(Item, Hand);
}

bool UHadesInventoryComponent::StowItem(FInventoryItemHandle Item)
{
	UHadesWeaponComponent* Weapons = FindWeapons();
	return Weapons && IsInHand(Item) && Weapons->PutAwayItem(Item);
}

bool UHadesInventoryComponent::CanDraw(FInventoryItemHandle Item) const
{
	return OwnsItem(Item) && ChooseHand(Item).IsValid();
}

bool UHadesInventoryComponent::IsInHand(FInventoryItemHandle Item) const
{
	return Item.IsSet() && GetItemInHand() == Item;
}

FInventoryItemHandle UHadesInventoryComponent::GetItemInHand() const
{
	const UInventoryEquipmentComponent* Equipment = UInventoryEquipmentComponent::FindEquipmentComponent(GetOwner());
	const UHadesWeaponComponent* Weapons = FindWeapons();
	if (Weapons && Weapons->GetItemSwitchingTo().IsSet())
	{
		return Weapons->GetItemSwitchingTo();
	}

	for (const FGameplayTag& Hand : GetHands())
	{
		// One that is being put away for good doesn't count, so pressing its quick slot again takes it back out.
		const FInventoryItemHandle Item = Equipment ? Equipment->GetEquippedItem(Hand) : FInventoryItemHandle();
		const UModularWeapon* Weapon = Weapons ? Weapons->GetWeaponForItem(Item) : nullptr;
		if (Item.IsSet() && !(Weapon && Weapon->GetState() == EModularWeaponState::PuttingAway))
		{
			return Item;
		}
	}
	return FInventoryItemHandle();
}

UHadesWeaponComponent* UHadesInventoryComponent::FindWeapons() const
{
	return GetOwner() ? GetOwner()->FindComponentByClass<UHadesWeaponComponent>() : nullptr;
}

// Light source
FInventoryItemHandle UHadesInventoryComponent::GetLightSource() const
{
	const UInventoryEquipmentComponent* Equipment = UInventoryEquipmentComponent::FindEquipmentComponent(GetOwner());
	return Equipment ? Equipment->GetEquippedItem(HadesGameplayTags::Equipment_Slot_LightSource) : FInventoryItemHandle();
}

bool UHadesInventoryComponent::IsLightSourceOn() const
{
	const UInventorySubsystem* InventorySubsystem = UInventorySubsystem::Get(this);
	const FInventoryItemHandle Light = GetLightSource();
	return InventorySubsystem && Light.IsSet() && InventorySubsystem->GetTagValue(Light, HadesGameplayTags::Item_State_LightOn) > 0.5f;
}

bool UHadesInventoryComponent::IsLightSource(FInventoryItemHandle Item) const
{
	const UInventorySubsystem* InventorySubsystem = UInventorySubsystem::Get(this);
	return InventorySubsystem && InventorySubsystem->HasItemTag(Item, HadesGameplayTags::Item_Type_LightSource);
}

FGameplayTag UHadesInventoryComponent::ChooseHand(FInventoryItemHandle Item) const
{
	const UInventorySubsystem* InventorySubsystem = UInventorySubsystem::Get(this);
	const UInventoryItemDefinition* Definition = InventorySubsystem ? InventorySubsystem->GetItemDefinition(Item) : nullptr;
	const UInventoryEquipRules* Rules = Definition ? Definition->EquipRules.Get() : nullptr;
	for (const FGameplayTag& Hand : GetHands())
	{
		if (Rules && Rules->AllowsSlot(Hand))
		{
			return Hand;
		}
	}
	return FGameplayTag();
}

// Item actions
bool UHadesInventoryComponent::CanDropItem(FInventoryItemHandle Item) const
{
	return Super::CanDropItem(Item) && !IsKeyItem(Item);
}

bool UHadesInventoryComponent::CanCombine(FInventoryItemHandle Item) const
{
	return OwnsItem(Item) && (HasGunPartner(Item) || !GetRecipesUsing(CombineRecipes, Item).IsEmpty());
}

bool UHadesInventoryComponent::HasGunPartner(FInventoryItemHandle Item) const
{
	return OwnsItem(Item) && FindItems(FInventoryItemQuery()).ContainsByPredicate([&](const FInventoryItemHandle& Other)
	{
		return FindGunLoadedBy(Item, Other).IsSet();
	});
}

bool UHadesInventoryComponent::CombineItems(FInventoryItemHandle Item, FInventoryItemHandle Other)
{
	// A gun and its ammo: loaded from the stack the player chose first.
	const FInventoryItemHandle Gun = FindGunLoadedBy(Item, Other);
	if (Gun.IsSet())
	{
		if (LoadGun(Gun, Gun == Item ? Other : Item))
		{
			return true;
		}
		const bool bFull = GetLoadedRounds(Gun) >= GetCapacity(Gun);
		AHadesPlayerController::ShowMessageTo(GetOwner(), bFull ? LOCTEXT("GunFull", "It's already fully loaded.") : LOCTEXT("CantLoad", "You can't load that right now."));
		return false;
	}

	// Made from these two, not others like them, so items with their own state are the ones used up.
	const TArray<FInventoryItemHandle> Ingredients = { Item, Other };
	UInventoryRecipe* Recipe = Item != Other ? FindRecipeMadeFrom(CombineRecipes, Ingredients, FGameplayTagContainer()) : nullptr;
	if (!Recipe)
	{
		AHadesPlayerController::ShowMessageTo(GetOwner(), LOCTEXT("CantCombine", "Those can't be combined."));
		return false;
	}

	TArray<FInventoryItemHandle> Made;
	EInventoryError Error = EInventoryError::None;
	if (CraftFromItems(Recipe, Ingredients, FGameplayTagContainer(), Made, Error))
	{
		return true;
	}
	AHadesPlayerController::ShowMessageTo(GetOwner(), Error == EInventoryError::NoSpace
		? LOCTEXT("NoRoomToCombine", "Not enough space.")
		: LOCTEXT("CantCombineNow", "You can't combine those right now."));
	return false;
}

// Guns
bool UHadesInventoryComponent::IsGun(FInventoryItemHandle Item) const
{
	return GetCapacity(Item) > 0;
}

bool UHadesInventoryComponent::IsAmmoFor(FInventoryItemHandle Gun, FInventoryItemHandle Ammo) const
{
	const UHadesWeaponComponent* Weapons = FindWeapons();
	return Weapons && Weapons->IsAmmoForItem(Gun, Ammo);
}

int32 UHadesInventoryComponent::GetLoadedRounds(FInventoryItemHandle Gun) const
{
	const UHadesWeaponComponent* Weapons = FindWeapons();
	return Weapons ? Weapons->GetItemRounds(Gun) : 0;
}

int32 UHadesInventoryComponent::GetCapacity(FInventoryItemHandle Gun) const
{
	const UHadesWeaponComponent* Weapons = FindWeapons();
	return Weapons ? Weapons->GetItemMagazineSize(Gun) : 0;
}

int32 UHadesInventoryComponent::GetSpareRounds(FInventoryItemHandle Gun) const
{
	const UHadesWeaponComponent* Weapons = FindWeapons();
	return Weapons ? Weapons->GetItemSpareRounds(Gun) : 0;
}

bool UHadesInventoryComponent::ReloadGun(FInventoryItemHandle Gun)
{
	return LoadGun(Gun, FInventoryItemHandle());
}

bool UHadesInventoryComponent::LoadGun(FInventoryItemHandle Gun, FInventoryItemHandle PreferredAmmo)
{
	UInventorySubsystem* InventorySubsystem = UInventorySubsystem::Get(this);
	UHadesWeaponComponent* Weapons = FindWeapons();
	if (!InventorySubsystem || !Weapons || !OwnsItem(Gun))
	{
		return false;
	}

	// The stack the player chose first, then any other ammo for it.
	TArray<FInventoryItemHandle> Stacks = FindItems(FInventoryItemQuery()).FilterByPredicate([&](const FInventoryItemHandle& Stack)
	{
		return IsAmmoFor(Gun, Stack);
	});
	if (Stacks.Remove(PreferredAmmo) > 0)
	{
		Stacks.Insert(PreferredAmmo, 0);
	}

	// One change, however many stacks it takes.
	const EInventoryError Error = InventorySubsystem->GetRegistry().RunTransaction([&]() -> EInventoryError
	{
		int32 Loaded = 0;
		for (const FInventoryItemHandle& Stack : Stacks)
		{
			Loaded += Weapons->LoadWeaponFromStack(Gun, Stack);
		}
		return Loaded > 0 ? EInventoryError::None : EInventoryError::MissingIngredients;
	});
	return Error == EInventoryError::None;
}

bool UHadesInventoryComponent::SpendRounds(FInventoryItemHandle Gun, int32 Count)
{
	UInventorySubsystem* InventorySubsystem = UInventorySubsystem::Get(this);
	const UInventoryItemDefinition* Definition = InventorySubsystem ? InventorySubsystem->GetItemDefinition(Gun) : nullptr;
	const FInventoryWeapon* WeaponFragment = Definition ? Definition->FindFragment<FInventoryWeapon>() : nullptr;
	const int32 Loaded = GetLoadedRounds(Gun);
	if (!WeaponFragment || Count <= 0 || Count > Loaded)
	{
		return false;
	}

	// With rounds loaded, its weapon has a magazine, and that one says where the item keeps them.
	return InventorySubsystem->SetTagValue(Gun, WeaponFragment->Weapon->Magazines[0].Rounds, static_cast<float>(Loaded - Count));
}

FInventoryItemHandle UHadesInventoryComponent::FindGunLoadedBy(FInventoryItemHandle Item, FInventoryItemHandle Other) const
{
	return IsAmmoFor(Item, Other) ? Item : IsAmmoFor(Other, Item) ? Other : FInventoryItemHandle();
}

bool UHadesInventoryComponent::IsKeyItem(FInventoryItemHandle Item) const
{
	const UInventorySubsystem* InventorySubsystem = UInventorySubsystem::Get(this);
	return InventorySubsystem && InventorySubsystem->HasItemTag(Item, HadesGameplayTags::Item_Type_KeyItem);
}

// Organizing
bool UHadesInventoryComponent::OrganizeInventory()
{
	UInventorySubsystem* InventorySubsystem = UInventorySubsystem::Get(this);
	EInventoryError Error;
	return InventorySubsystem && InventorySubsystem->SortContainer(GetContainer(HadesGameplayTags::Container_Inventory), Error);
}

#undef LOCTEXT_NAMESPACE
