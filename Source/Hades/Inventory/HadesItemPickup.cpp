#include "HadesItemPickup.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

#include "Hades/Hades.h"
#include "Hades/HadesGameplayTags.h"
#include "Hades/Interaction/HadesInteractableComponent.h"
#include "Hades/Player/HadesPlayerController.h"

#include "Data/InventoryItemCosmetics.h"
#include "Data/InventoryItemDefinition.h"
#include "Equipment/InventoryEquipmentComponent.h"
#include "InventoryComponent.h"
#include "InventorySubsystem.h"

#include "Messages/ModularMessageSubsystem.h"
#include "ModularUIGameplayTags.h"

#define LOCTEXT_NAMESPACE "HadesItemPickup"

AHadesItemPickup::AHadesItemPickup()
{
	PrimaryActorTick.bCanEverTick = false;

	// The interactable gives it query collision on the interaction channel only.
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	SetRootComponent(Mesh);

	// Its marker names the item while the player looks at it.
	Interactable = CreateDefaultSubobject<UHadesInteractableComponent>(TEXT("Interactable"));
	Interactable->SetDisabledText(LOCTEXT("NoRoomPrompt", "Not enough space"));

	Inventory = CreateDefaultSubobject<UInventoryComponent>(TEXT("Inventory"));

	SwapFormat = LOCTEXT("SwapFormat", "Swap: {Item}");
}

void AHadesItemPickup::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// In the editor, show the first starting item. The level then saves the mesh, so it loads with the level instead of popping in.
	const UWorld* World = GetWorld();
	const TArray<FInventoryItemSpec>& StartingItems = Inventory->GetStartingItems();
	if (!World || World->IsGameWorld() || StartingItems.IsEmpty())
	{
		return;
	}

	const UInventoryItemDefinition* Definition = StartingItems[0].Definition;
	const UInventoryItemCosmetics* Cosmetics = Definition ? Definition->Cosmetics.Get() : nullptr;
	if (UStaticMesh* WorldMesh = Cosmetics ? Cosmetics->WorldMesh.LoadSynchronous() : nullptr)
	{
		Mesh->SetStaticMesh(WorldMesh);
	}
}

void AHadesItemPickup::BeginPlay()
{
	// Components begin play in here, so the inventory has its starting items afterwards.
	Super::BeginPlay();

	Interactable->OnInteractionCompleted.AddDynamic(this, &ThisClass::HandleInteractionCompleted);
	Interactable->OnStateTagChanged.AddDynamic(this, &ThisClass::HandleStateTagChanged);
	Inventory->OnInventoryChanged.AddDynamic(this, &ThisClass::HandleInventoryChanged);
	ShowFirstItem();
	RefreshRoom();
}

void AHadesItemPickup::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UInventoryComponent* Taker = WatchedTaker.Get())
	{
		Taker->OnInventoryChanged.RemoveDynamic(this, &ThisClass::HandleInventoryChanged);
	}

	Super::EndPlay(EndPlayReason);
}

void AHadesItemPickup::HandleInteractionCompleted(AActor* Interactor)
{
	UInventoryComponent* Taker = UInventoryComponent::FindInventoryComponent(Interactor);
	const UInventorySubsystem* Subsystem = UInventorySubsystem::Get(this);
	if (!Taker || !Subsystem)
	{
		return;
	}

	// A pouch is a capacity upgrade the taker applies as it's taken: it grows the inventory and is used up, so it never needs room.
	// A weapon takes a free quick slot by itself as it arrives, as the taker's Quick Slot Component says. A light source goes into its slot,
	// as that container takes new items, or swaps with the one there, which is left here in its place.
	UInventoryEquipmentComponent* TakerEquipment = UInventoryEquipmentComponent::FindEquipmentComponent(Interactor);
	bool bSwapped = false;
	for (const FInventoryItemHandle& Item : GetItems())
	{
		// Read before it moves: topping up a stack the taker has can use it up.
		const UInventoryItemDefinition* Definition = Subsystem->GetItemDefinition(Item);
		const int32 CountBefore = Subsystem->GetItemCount(Item);

		EInventoryError Error;
		bool bTaken = Taker->TakeItem(Item, 0, true, Error);
		if (!bTaken)
		{
			const FGameplayTag SwapSlot = TakerEquipment ? FindSwapSlot(*Taker, Item) : FGameplayTag();
			bTaken = SwapSlot.IsValid() && TakerEquipment->EquipItem(Item, SwapSlot, Error);
			bSwapped |= bTaken;
		}

		// What didn't fit stays here.
		if (bTaken && Definition)
		{
			const int32 CountLeft = Inventory->OwnsItem(Item) ? Subsystem->GetItemCount(Item) : 0;
			ShowTaken(Interactor, *Definition, CountBefore - CountLeft);
		}
	}

	if (Inventory->CountItems(FInventoryItemQuery()) == 0)
	{
		Destroy();
	}
	else if (!bSwapped)
	{
		AHadesPlayerController::ShowNoticeTo(Interactor, LOCTEXT("NoRoomForRest", "Not enough space for the rest."));
	}
}

void AHadesItemPickup::ShowTaken(const AActor* Taker, const UInventoryItemDefinition& Definition, int32 Count) const
{
	const APawn* Pawn = Cast<APawn>(Taker);
	UModularMessageSubsystem* Messages = UModularMessageSubsystem::GetForPlayer(Pawn ? Pawn->GetController<APlayerController>() : nullptr);
	if (!Messages || Count <= 0)
	{
		return;
	}

	// No key, so taking the same again while its message shows adds to its count, such as a second herb.
	FModularMessage Message;
	Message.Channel = ModularUIGameplayTags::UI_Message_Pickup;
	Message.Title = Definition.DisplayName;
	Message.Icon = Definition.Cosmetics ? Definition.Cosmetics->Icon : TSoftObjectPtr<UTexture2D>();
	Message.Count = Count;
	Messages->ShowMessage(Message);
}

void AHadesItemPickup::HandleStateTagChanged(FGameplayTag Tag, bool bAdded)
{
	// Only the player focuses interactables, so the taker is the local player's pawn.
	if (Tag == HadesGameplayTags::Interactable_State_Focused)
	{
		const APlayerController* Player = GetWorld()->GetFirstPlayerController();
		WatchTaker(bAdded && Player ? UInventoryComponent::FindInventoryComponent(Player->GetPawn()) : nullptr);
	}
}

void AHadesItemPickup::HandleInventoryChanged(UInventoryComponent* ChangedInventory)
{
	if (ChangedInventory == Inventory)
	{
		ShowFirstItem();
	}
	RefreshRoom();
}

void AHadesItemPickup::WatchTaker(UInventoryComponent* NewTaker)
{
	if (UInventoryComponent* OldTaker = WatchedTaker.Get())
	{
		OldTaker->OnInventoryChanged.RemoveDynamic(this, &ThisClass::HandleInventoryChanged);
	}

	WatchedTaker = NewTaker;
	if (NewTaker)
	{
		NewTaker->OnInventoryChanged.AddUniqueDynamic(this, &ThisClass::HandleInventoryChanged);
	}
	RefreshRoom();
}

void AHadesItemPickup::RefreshRoom()
{
	// Taken while the player has room for any of it, a pouch counting as room while the inventory can still grow, as taking it applies it.
	// Swapped while what doesn't fit can take the place of what's in one of the player's equipment slots, such as a second light source.
	const UInventoryComponent* Taker = WatchedTaker.Get();
	const UInventorySubsystem* Subsystem = UInventorySubsystem::Get(this);
	const TArray<FInventoryItemHandle> Items = GetItems();
	FInventoryItemHandle TakenItem;
	FInventoryItemHandle SwappedItem;
	if (Taker && Subsystem)
	{
		for (const FInventoryItemHandle& Item : Items)
		{
			if (Taker->CanTakeItem(Item, 0, true))
			{
				TakenItem = Item;
				break;
			}
			if (!SwappedItem.IsSet() && FindSwapSlot(*Taker, Item).IsValid())
			{
				SwappedItem = Item;
			}
		}
	}
	const bool bCanTake = !Taker || !Subsystem || TakenItem.IsSet();
	const bool bSwaps = !bCanTake && SwappedItem.IsSet();

	// It names the item interacting takes, or the one it swaps, and otherwise the first, which is the one shown while there's no room for it.
	const FInventoryItemHandle NamedItem = bSwaps ? SwappedItem : TakenItem.IsSet() ? TakenItem : Items.IsEmpty() ? FInventoryItemHandle() : Items[0];
	if (const UInventoryItemDefinition* Definition = Subsystem && NamedItem.IsSet() ? Subsystem->GetItemDefinition(NamedItem) : nullptr)
	{
		const FText Title = bSwaps ? FText::FormatNamed(SwapFormat, TEXT("Item"), Definition->DisplayName) : Definition->DisplayName;
		if (!Interactable->GetPromptTitle().EqualTo(Title))
		{
			Interactable->SetPromptTitle(Title);
		}

		const UInventoryItemCosmetics* Cosmetics = Definition->Cosmetics;
		const TSoftObjectPtr<UTexture2D> Icon = Cosmetics ? Cosmetics->Icon : TSoftObjectPtr<UTexture2D>();
		if (Interactable->GetPromptIcon() != Icon)
		{
			Interactable->SetPromptIcon(Icon);
		}
	}

	// After the name, so the marker shows what it says about having no room at once.
	Interactable->SetInteractionEnabled(bCanTake || bSwaps);
}

FGameplayTag AHadesItemPickup::FindSwapSlot(const UInventoryComponent& Taker, FInventoryItemHandle Item) const
{
	// Only into an equipment container that takes new items, such as the light source slot, and only with something there to come back here:
	// an empty one takes the item as it's taken.
	const UInventoryEquipmentComponent* Equipment = UInventoryEquipmentComponent::FindEquipmentComponent(Taker.GetOwner());
	const FGameplayTag Slot = Equipment ? Equipment->FindSlotFor(Item) : FGameplayTag();
	const FInventoryContainerHandle Container = Slot.IsValid() ? Equipment->FindEquipmentContainer(Slot) : FInventoryContainerHandle();
	const bool bSwaps = Container.IsSet() && Taker.TakesNewItems(Container) && Equipment->GetEquippedItem(Slot).IsSet() && Equipment->CanEquipItem(Item, Slot);
	return bSwaps ? Slot : FGameplayTag();
}

TArray<FInventoryItemHandle> AHadesItemPickup::GetItems() const
{
	TArray<FInventoryItemHandle> Items;
	if (const UInventorySubsystem* Subsystem = UInventorySubsystem::Get(this))
	{
		for (const FInventoryContainerHandle& Container : Inventory->GetContainers())
		{
			Items.Append(Subsystem->GetContainerItems(Container));
		}
	}
	return Items;
}

void AHadesItemPickup::ShowFirstItem()
{
	const UInventorySubsystem* Subsystem = UInventorySubsystem::Get(this);
	const TArray<FInventoryItemHandle> Items = GetItems();
	const UInventoryItemDefinition* Definition = Subsystem && !Items.IsEmpty() ? Subsystem->GetItemDefinition(Items[0]) : nullptr;
	if (!Definition)
	{
		return;
	}

	// The mesh shows the first item: as set in the editor for its starting item, and loaded once another comes first, such as one swapped in.
	const UInventoryItemCosmetics* Cosmetics = Definition->Cosmetics;
	const bool bShownAlready = ShownMeshDefinition.Get() == Definition || (!ShownMeshDefinition.IsValid() && Mesh->GetStaticMesh());
	if (bShownAlready || !Cosmetics || Cosmetics->WorldMesh.IsNull())
	{
		ShownMeshDefinition = Definition;
		return;
	}
	ShownMeshDefinition = Definition;

	const TSoftObjectPtr<UStaticMesh> WorldMesh = Cosmetics->WorldMesh;
	MeshHandle = UAssetManager::GetStreamableManager().RequestAsyncLoad(WorldMesh.ToSoftObjectPath(), FStreamableDelegate::CreateWeakLambda(this, [this, WorldMesh]()
	{
		Mesh->SetStaticMesh(WorldMesh.Get());
	}));
}

#undef LOCTEXT_NAMESPACE
