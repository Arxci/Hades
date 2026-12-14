#include "Widgets/InventoryEquippedItemWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/TextBlock.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

#if WITH_EDITOR
#include "Editor/WidgetCompilerLog.h"
#endif

#include "Data/InventoryItemDefinition.h"
#include "Equipment/InventoryEquipmentComponent.h"
#include "InventoryRegistry.h"
#include "InventorySubsystem.h"
#include "InventoryWidgetHelpers.h"
#include "Widgets/InventoryItemWidget.h"
#include "Widgets/InventoryStatWidget.h"

#if WITH_EDITOR
void UInventoryEquippedItemWidget::ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledWidgetTree(BlueprintWidgetTree, CompileLog);

	// Only where the Blueprint has a designer of its own: one made from another widget's Blueprint shows that one's designer, which was
	// checked as it compiled.
	if (!BlueprintWidgetTree.RootWidget)
	{
		return;
	}

	// A marker placed inside the other one never shows, without a word.
	InventoryWidgets::WarnOfSlotMarkerPlacement(BlueprintWidgetTree, CompileLog, GET_MEMBER_NAME_CHECKED(UInventoryEquippedItemWidget, FilledMarker),
		GET_MEMBER_NAME_CHECKED(UInventoryEquippedItemWidget, EmptyMarker), GET_MEMBER_NAME_CHECKED(UInventoryEquippedItemWidget, ItemWidget));

	// A stat widget placed in the designer shows a stat of the equipped item by itself, so one that could show nothing is named here.
	UInventoryStatWidget::ValidatePlacedStatWidgets(BlueprintWidgetTree, CompileLog);
}
#endif

void UInventoryEquippedItemWidget::NativeConstruct()
{
	Super::NativeConstruct();

	// A HUD is often made before the pawn exists, so the component is found again as the pawn changes.
	if (APlayerController* Player = GetOwningPlayer())
	{
		Player->OnPossessedPawnChanged.AddUniqueDynamic(this, &ThisClass::HandlePawnChanged);
	}
	RegistryListener.Bind(this, FOnInventoryRegistryChanged::FDelegate::CreateWeakLambda(this, [this](const FInventoryChangeSet& Changes)
	{
		if (ShouldRefreshFor(Changes))
		{
			Refresh();
		}
	}));
	BindEquipment(UInventoryEquipmentComponent::FindEquipmentComponent(GetOwningPlayerPawn()));
}

void UInventoryEquippedItemWidget::NativeDestruct()
{
	if (APlayerController* Player = GetOwningPlayer())
	{
		Player->OnPossessedPawnChanged.RemoveDynamic(this, &ThisClass::HandlePawnChanged);
	}
	RegistryListener.Unbind();

	// Unbound without refreshing, so no Blueprint event fires as the widget goes.
	if (UInventoryEquipmentComponent* Previous = Equipment.Get())
	{
		Previous->OnItemEquipped.RemoveDynamic(this, &ThisClass::HandleEquipmentChanged);
		Previous->OnItemUnequipped.RemoveDynamic(this, &ThisClass::HandleEquipmentChanged);
	}
	Equipment.Reset();

	Super::NativeDestruct();
}

void UInventoryEquippedItemWidget::HandlePawnChanged(APawn* OldPawn, APawn* NewPawn)
{
	BindEquipment(UInventoryEquipmentComponent::FindEquipmentComponent(NewPawn));
}

void UInventoryEquippedItemWidget::BindEquipment(UInventoryEquipmentComponent* NewEquipment)
{
	if (UInventoryEquipmentComponent* Previous = Equipment.Get())
	{
		Previous->OnItemEquipped.RemoveDynamic(this, &ThisClass::HandleEquipmentChanged);
		Previous->OnItemUnequipped.RemoveDynamic(this, &ThisClass::HandleEquipmentChanged);
	}

	Equipment = NewEquipment;
	if (NewEquipment)
	{
		NewEquipment->OnItemEquipped.AddUniqueDynamic(this, &ThisClass::HandleEquipmentChanged);
		NewEquipment->OnItemUnequipped.AddUniqueDynamic(this, &ThisClass::HandleEquipmentChanged);
	}
	Refresh();
}

void UInventoryEquippedItemWidget::HandleEquipmentChanged(FInventoryItemHandle Item, FGameplayTag EquipSlot)
{
	Refresh();
}

void UInventoryEquippedItemWidget::SetSlots(const TArray<FGameplayTag>& InSlots)
{
	Slots = InSlots;
	Refresh();
}

bool UInventoryEquippedItemWidget::ShouldRefreshFor(const FInventoryChangeSet& Changes) const
{
	if (ShownItem.IsSet() && Changes.Items.Contains(ShownItem))
	{
		return true;
	}

	const UInventoryEquipmentComponent* Component = Equipment.Get();
	return Component && Slots.ContainsByPredicate([&](const FGameplayTag& EquipSlot)
	{
		const FInventoryContainerHandle Container = Component->FindEquipmentContainer(EquipSlot);
		return Container.IsSet() && Changes.Containers.Contains(Container);
	});
}

bool UInventoryEquippedItemWidget::IsItemActive(FInventoryItemHandle Item) const
{
	const UInventorySubsystem* Subsystem = UInventorySubsystem::Get(this);
	return Subsystem && Item.IsSet() && ActiveTag.IsValid() && (Subsystem->HasItemTag(Item, ActiveTag) || Subsystem->GetTagValue(Item, ActiveTag) > 0.0f);
}

void UInventoryEquippedItemWidget::Refresh()
{
	const UInventoryEquipmentComponent* Component = Equipment.Get();
	FInventoryItemHandle Item;
	FGameplayTag ItemSlot;
	for (const FGameplayTag& EquipSlot : Slots)
	{
		const FInventoryItemHandle Equipped = Component && EquipSlot.IsValid() ? Component->GetEquippedItem(EquipSlot) : FInventoryItemHandle();
		if (Equipped.IsSet())
		{
			Item = Equipped;
			ItemSlot = EquipSlot;
			break;
		}
	}
	const bool bActive = IsItemActive(Item);

	// Kept before anything shows, so a subclass's Native On Refresh reads the new item.
	const bool bFirstShow = !bShownOnce;
	const bool bItemChanged = Item != ShownItem || ItemSlot != ShownSlot || bFirstShow;
	const bool bActiveChanged = bActive != bShownActive || bFirstShow;
	ShownItem = Item;
	ShownSlot = ItemSlot;
	bShownActive = bActive;
	bShownOnce = true;

	if (ItemWidget)
	{
		// Hidden, not collapsed, so a Size Box around it keeps its size. It never takes clicks itself: an item widget would start dragging
		// the item out of its slot.
		ItemWidget->SetItem(Item);
		ItemWidget->SetVisibility(Item.IsSet() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}
	if (NameText)
	{
		const UInventorySubsystem* Subsystem = UInventorySubsystem::Get(this);
		const UInventoryItemDefinition* Definition = Subsystem && Item.IsSet() ? Subsystem->GetItemDefinition(Item) : nullptr;
		NameText->SetText(Definition ? Definition->DisplayName : EmptyText);
	}
	if (EmptyMarker)
	{
		EmptyMarker->SetVisibility(Item.IsSet() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
	if (FilledMarker)
	{
		FilledMarker->SetVisibility(Item.IsSet() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (ActiveMarker)
	{
		ActiveMarker->SetVisibility(bActive ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}

	// Stat widgets in the designer show the equipped item by themselves.
	UInventoryStatWidget::ShowItemIn(*this, Item);

	NativeOnRefresh(Item);

	if (bItemChanged)
	{
		OnEquippedItemChanged(Item, ItemSlot);
	}
	if (bActiveChanged)
	{
		OnActiveChanged(bActive);
	}
}
