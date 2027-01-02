#include "Widgets/InventoryShortcutWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/TextBlock.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

#if WITH_EDITOR
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Editor/WidgetCompilerLog.h"
#endif

#include "Data/InventoryItemDefinition.h"
#include "InventoryRegistry.h"
#include "InventorySubsystem.h"
#include "InventoryWidgetHelpers.h"
#include "Shortcuts/InventoryShortcutComponent.h"
#include "Widgets/InventoryItemWidget.h"
#include "Widgets/InventoryStatWidget.h"
#include "Widgets/ModularInputKeyWidget.h"

#if WITH_EDITOR
void UInventoryShortcutWidget::ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledWidgetTree(BlueprintWidgetTree, CompileLog);

	// Only where the Blueprint has a designer of its own: one made from another slot's Blueprint shows that one's designer, which was checked
	// as it compiled.
	if (!BlueprintWidgetTree.RootWidget)
	{
		return;
	}

	// Item Cell Size lays Item Widget out, so without one it would do nothing, without a word.
	const UWidget* ItemWidgetInDesigner = BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(UInventoryShortcutWidget, ItemWidget));
	if (ItemCellSize > 0.0f && !(ItemWidgetInDesigner && ItemWidgetInDesigner->IsA<UInventoryItemWidget>()))
	{
		CompileLog.Warning(NSLOCTEXT("InventoryShortcutWidget", "CellSizeWithoutItemWidget", "Item Cell Size is set, but the designer has no Inventory Item Widget named ItemWidget to lay out on cells, so it does nothing. Add one, or set Item Cell Size to 0."));
	}

	// A marker placed inside the other one never shows, without a word.
	const FName FilledMarkerName = GET_MEMBER_NAME_CHECKED(UInventoryShortcutWidget, FilledMarker);
	const FName EmptyMarkerName = GET_MEMBER_NAME_CHECKED(UInventoryShortcutWidget, EmptyMarker);
	InventoryWidgets::WarnOfSlotMarkerPlacement(BlueprintWidgetTree, CompileLog, FilledMarkerName, EmptyMarkerName, GET_MEMBER_NAME_CHECKED(UInventoryShortcutWidget, ItemWidget));

	// A lit slot shows Empty Highlight while it's empty, or Highlight without one, and Highlight while it's filled. Either one placed inside
	// what's collapsed or hidden just then never shows, and the slot can look unlit.
	const FName HighlightName = GET_MEMBER_NAME_CHECKED(UInventoryShortcutWidget, Highlight);
	const FName EmptyHighlightName = GET_MEMBER_NAME_CHECKED(UInventoryShortcutWidget, EmptyHighlight);
	const bool bHasEmptyHighlight = BlueprintWidgetTree.FindWidget(EmptyHighlightName) != nullptr;
	const bool bEmptySlotLightsEmptyHighlight = InventoryWidgets::GetShortcutHighlight(/*bHighlighted*/ true, /*bSlotFilled*/ false, bHasEmptyHighlight)
		== InventoryWidgets::EInventoryShortcutHighlight::EmptyHighlight;
	if (bEmptySlotLightsEmptyHighlight && InventoryWidgets::IsPlacedInside(BlueprintWidgetTree, EmptyHighlightName, FilledMarkerName))
	{
		CompileLog.Warning(NSLOCTEXT("InventoryShortcutWidget", "EmptyHighlightInFilledMarker", "EmptyHighlight is inside FilledMarker in the designer, which is collapsed while the slot is empty, the only time EmptyHighlight shows, so it never shows, and an empty slot that's lit can look unlit. Move EmptyHighlight out of FilledMarker."));
	}
	if (!bEmptySlotLightsEmptyHighlight && InventoryWidgets::IsPlacedInside(BlueprintWidgetTree, HighlightName, FilledMarkerName))
	{
		CompileLog.Warning(NSLOCTEXT("InventoryShortcutWidget", "HighlightInFilledMarker", "Highlight is inside FilledMarker in the designer, which is collapsed while the slot is empty, so an empty slot that's lit doesn't show it, and can look unlit. Move Highlight out of FilledMarker, or name a widget EmptyHighlight for the lit look of an empty slot."));
	}
	if (InventoryWidgets::IsPlacedInside(BlueprintWidgetTree, HighlightName, EmptyMarkerName))
	{
		CompileLog.Warning(NSLOCTEXT("InventoryShortcutWidget", "HighlightInEmptyMarker", "Highlight is inside EmptyMarker in the designer, which is collapsed while the slot holds an item, so a filled slot that's lit doesn't show it, and can look unlit. Move Highlight out of EmptyMarker. For a lit look of an empty slot alone, name a widget EmptyHighlight."));
	}
	if (InventoryWidgets::IsPlacedInside(BlueprintWidgetTree, EmptyHighlightName, HighlightName) || InventoryWidgets::IsPlacedInside(BlueprintWidgetTree, HighlightName, EmptyHighlightName))
	{
		CompileLog.Warning(NSLOCTEXT("InventoryShortcutWidget", "HighlightsNested", "One of Highlight and EmptyHighlight is inside the other in the designer. Only one of the two shows at a time, so the inner one never shows: the outer one is hidden whenever it would. Place the two side by side."));
	}

	// A stat widget placed in the designer shows a stat of the slot's item by itself, so one that could show nothing is named here.
	UInventoryStatWidget::ValidatePlacedStatWidgets(BlueprintWidgetTree, CompileLog);
}

bool UInventoryShortcutWidget::ShowsHighlight() const
{
	// Asked of one placed in another Blueprint's designer, which has no widgets of its own there, so its Blueprint's are looked through.
	const UWidgetBlueprintGeneratedClass* WidgetClass = Cast<UWidgetBlueprintGeneratedClass>(GetClass());
	const UWidgetBlueprintGeneratedClass* DesignedClass = WidgetClass ? WidgetClass->FindWidgetTreeOwningClass() : nullptr;
	const UWidgetTree* Designer = DesignedClass ? DesignedClass->GetWidgetTreeArchetype() : nullptr;
	return (Designer && Designer->FindWidget(GET_MEMBER_NAME_CHECKED(UInventoryShortcutWidget, Highlight)))
		|| GetClass()->IsFunctionImplementedInScript(GET_FUNCTION_NAME_CHECKED(UInventoryShortcutWidget, OnHighlightChanged));
}
#endif

void UInventoryShortcutWidget::NativePreConstruct()
{
	Super::NativePreConstruct();

	// For its number, in the designer.
	if (IsDesignTime())
	{
		Refresh();
	}
}

void UInventoryShortcutWidget::NativeConstruct()
{
	Super::NativeConstruct();

	// Each time, so a light left on in the designer starts out.
	RefreshHighlight();

	if (bInMenuEntry)
	{
		return;
	}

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
	BindShortcuts(UInventoryShortcutComponent::FindShortcutComponent(GetOwningPlayerPawn()));
}

void UInventoryShortcutWidget::NativeDestruct()
{
	if (APlayerController* Player = GetOwningPlayer())
	{
		Player->OnPossessedPawnChanged.RemoveDynamic(this, &ThisClass::HandlePawnChanged);
	}
	RegistryListener.Unbind();

	// Unbound without refreshing, so no Blueprint event says the slot changed as the widget goes.
	if (UInventoryShortcutComponent* Previous = Shortcuts.Get())
	{
		Previous->OnShortcutsChanged.RemoveDynamic(this, &ThisClass::HandleShortcutsChanged);
		Previous->OnShortcutActivated.RemoveDynamic(this, &ThisClass::HandleShortcutActivated);
		Previous->OnShortcutSelected.RemoveDynamic(this, &ThisClass::HandleShortcutSelected);
	}
	Shortcuts.Reset();

	// Put out as it goes, so it lights afresh if it's shown again. The Blueprint hears of it, as a Modular Button's does of its highlight, so
	// whatever On Highlight Changed did on true, such as darkening the words, isn't left that way on a HUD that's reused.
	SetHighlighted(false);

	Super::NativeDestruct();
}

void UInventoryShortcutWidget::HandlePawnChanged(APawn* OldPawn, APawn* NewPawn)
{
	BindShortcuts(UInventoryShortcutComponent::FindShortcutComponent(NewPawn));
}

void UInventoryShortcutWidget::BindShortcuts(UInventoryShortcutComponent* NewShortcuts)
{
	if (UInventoryShortcutComponent* Previous = Shortcuts.Get())
	{
		Previous->OnShortcutsChanged.RemoveDynamic(this, &ThisClass::HandleShortcutsChanged);
		Previous->OnShortcutActivated.RemoveDynamic(this, &ThisClass::HandleShortcutActivated);
		Previous->OnShortcutSelected.RemoveDynamic(this, &ThisClass::HandleShortcutSelected);
	}

	Shortcuts = NewShortcuts;
	if (NewShortcuts)
	{
		NewShortcuts->OnShortcutsChanged.AddUniqueDynamic(this, &ThisClass::HandleShortcutsChanged);
		NewShortcuts->OnShortcutActivated.AddUniqueDynamic(this, &ThisClass::HandleShortcutActivated);
		NewShortcuts->OnShortcutSelected.AddUniqueDynamic(this, &ThisClass::HandleShortcutSelected);
	}
	Refresh();
}

void UInventoryShortcutWidget::SetSlotIndex(int32 InSlotIndex)
{
	SetSlot(InSlotIndex, SlotTag);
}

void UInventoryShortcutWidget::SetSlot(int32 InSlotIndex, const FGameplayTag& InSlotTag)
{
	SlotIndex = FMath::Max(0, InSlotIndex);
	SlotTag = InSlotTag;
	Refresh();
}

void UInventoryShortcutWidget::ShowSlotOnce(UInventoryShortcutComponent* InShortcuts, int32 InSlotIndex)
{
	Shortcuts = InShortcuts;
	SetSlot(InSlotIndex, FGameplayTag());
}

int32 UInventoryShortcutWidget::GetSlotIndex() const
{
	const UInventoryShortcutComponent* Component = Shortcuts.Get();
	if (SlotTag.IsValid())
	{
		return Component ? Component->FindSlotWithTag(SlotTag) : INDEX_NONE;
	}
	return SlotIndex;
}

FInventoryItemHandle UInventoryShortcutWidget::GetSlotItem() const
{
	const UInventoryShortcutComponent* Component = Shortcuts.Get();
	return Component ? Component->GetSlotItem(GetSlotIndex()) : FInventoryItemHandle();
}

const UInputAction* UInventoryShortcutWidget::GetShownInputAction() const
{
	return KeyWidget ? KeyWidget->GetInputAction() : nullptr;
}

void UInventoryShortcutWidget::HandleShortcutsChanged()
{
	Refresh();
}

void UInventoryShortcutWidget::HandleShortcutActivated(int32 ActivatedSlot, FInventoryItemHandle Item)
{
	if (ActivatedSlot != INDEX_NONE && ActivatedSlot == GetSlotIndex())
	{
		OnShortcutActivated(Item);
	}
}

void UInventoryShortcutWidget::HandleShortcutSelected(int32 SelectedSlot, FInventoryItemHandle Item)
{
	Refresh();
}

bool UInventoryShortcutWidget::ShouldRefreshFor(const FInventoryChangeSet& Changes) const
{
	const FInventoryItemHandle Item = GetSlotItem();
	return Item.IsSet() && Changes.Items.Contains(Item);
}

void UInventoryShortcutWidget::Refresh()
{
	const UInventoryShortcutComponent* Component = Shortcuts.Get();
	const int32 ShownSlot = GetSlotIndex();
	const FInventoryItemHandle Item = GetSlotItem();

	// The designer shows the slot as it was left there, but for its number, so slots placed by hand show which one they are.
	if (NumberText && (ShownSlot != INDEX_NONE || !IsDesignTime()))
	{
		NumberText->SetText(ShownSlot != INDEX_NONE ? FText::AsNumber(ShownSlot + 1) : FText::GetEmpty());
	}
	if (IsDesignTime())
	{
		return;
	}

	if (ItemWidget)
	{
		// Hidden, not collapsed, so it keeps its space while the slot is empty: one cell with Item Cell Size, or whatever a Size Box around it
		// gives it. It never takes clicks itself: an item widget would start dragging the item out of its real container.
		ItemWidget->SetItem(Item);
		if (ItemCellSize > 0.0f)
		{
			// Upright, however the item lies in its container.
			ItemWidget->SetCellLayout(ItemCellSize, ItemCellGap, /*bInRotated*/ false, MaxItemCells);
		}
		ItemWidget->SetVisibility(Item.IsSet() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}
	if (NameText)
	{
		const UInventorySubsystem* Inventory = UInventorySubsystem::Get(this);
		const UInventoryItemDefinition* Definition = Inventory ? Inventory->GetItemDefinition(Item) : nullptr;
		NameText->SetText(Definition ? Definition->DisplayName : EmptyText);
	}
	if (SlotNameText)
	{
		SlotNameText->SetText(Component ? Component->GetSlotDisplayName(ShownSlot) : FText::GetEmpty());
	}
	if (EmptyMarker)
	{
		EmptyMarker->SetVisibility(Item.IsSet() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
	if (FilledMarker)
	{
		FilledMarker->SetVisibility(Item.IsSet() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (KeyWidget)
	{
		KeyWidget->SetInputAction(Component && ShownSlot != INDEX_NONE ? Component->GetSlotInputAction(ShownSlot) : nullptr);
	}

	const bool bShouldSelect = Component && ShownSlot != INDEX_NONE && Component->GetSelectedSlot() == ShownSlot;
	if (SelectedMarker)
	{
		SelectedMarker->SetVisibility(bShouldSelect ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}

	// Stat widgets in the designer show the slot's item by themselves.
	UInventoryStatWidget::ShowItemIn(*this, Item);

	const bool bItemChanged = Item != ShownItem || !bShownOnce;
	ShownItem = Item;
	bShownOnce = true;

	// A lit slot lights the widget for what it holds now, such as after its item was taken off it.
	RefreshHighlight();

	NativeOnRefresh(Item);
	if (bItemChanged)
	{
		OnShortcutChanged(Item);
	}
	if (bShouldSelect != bShownSelected)
	{
		bShownSelected = bShouldSelect;
		OnSelectedChanged(bShouldSelect);
	}
}

void UInventoryShortcutWidget::SetHighlighted(bool bInHighlighted)
{
	if (bInHighlighted != bHighlighted)
	{
		bHighlighted = bInHighlighted;
		RefreshHighlight();
		OnHighlightChanged(bHighlighted);
	}
}

void UInventoryShortcutWidget::RefreshHighlight()
{
	// Hidden, not collapsed, so nothing moves, and neither takes the pointer. In the designer they stay as they were left.
	if (IsDesignTime())
	{
		return;
	}
	const InventoryWidgets::EInventoryShortcutHighlight Lit = InventoryWidgets::GetShortcutHighlight(bHighlighted, ShownItem.IsSet(), EmptyHighlight != nullptr);
	if (Highlight)
	{
		Highlight->SetVisibility(Lit == InventoryWidgets::EInventoryShortcutHighlight::Highlight ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}
	if (EmptyHighlight)
	{
		EmptyHighlight->SetVisibility(Lit == InventoryWidgets::EInventoryShortcutHighlight::EmptyHighlight ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}
}
