#include "Widgets/InventoryShortcutMenuWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Input/CommonUIInputTypes.h"
#include "Input/UIActionBinding.h"

#if WITH_EDITOR
#include "Editor/WidgetCompilerLog.h"
#endif

#include "Data/InventoryItemDefinition.h"
#include "InputAction.h"
#include "InventorySubsystem.h"
#include "InventoryWidgetHelpers.h"
#include "ModularUICursorSubsystem.h"
#include "ModularUIInput.h"
#include "Shortcuts/InventoryShortcutComponent.h"
#include "Widgets/InventoryItemWidget.h"
#include "Widgets/InventoryStatWidget.h"

namespace
{
	/** What picking a slot does for a shortcut menu's item, for the description line and the pick itself. */
	InventoryWidgets::EInventoryShortcutPick GetShortcutMenuPick(const UInventoryShortcutComponent& Shortcuts, int32 SlotIndex, FInventoryItemHandle Item,
		EInventoryShortcutTakenSlot TakenSlot)
	{
		// Asked of the slot itself first, as before there was a trade to weigh.
		const FInventoryItemHandle SlotItem = Shortcuts.GetSlotItem(SlotIndex);
		const int32 ItemSlot = SlotItem == Item ? SlotIndex : Shortcuts.FindSlotOfItem(Item);
		return InventoryWidgets::GetShortcutPick(SlotIndex, ItemSlot, SlotItem.IsSet(), TakenSlot == EInventoryShortcutTakenSlot::Swap, Shortcuts.WouldSwapItem(SlotIndex, Item));
	}
}

// Entry
#if WITH_EDITOR
void UInventoryShortcutMenuEntry::ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledWidgetTree(BlueprintWidgetTree, CompileLog);

	// Only where the Blueprint has a designer of its own: one made from another entry's Blueprint shows that one's designer, which was checked
	// as it compiled.
	if (!BlueprintWidgetTree.RootWidget)
	{
		return;
	}

	// Item Cell Size lays Item Widget out, so without one it would do nothing, without a word.
	const UWidget* ItemWidgetInDesigner = BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(UInventoryShortcutMenuEntry, ItemWidget));
	if (ItemCellSize > 0.0f && !(ItemWidgetInDesigner && ItemWidgetInDesigner->IsA<UInventoryItemWidget>()))
	{
		CompileLog.Warning(NSLOCTEXT("InventoryShortcutMenuEntry", "CellSizeWithoutItemWidget", "Item Cell Size is set, but the designer has no Inventory Item Widget named ItemWidget to lay out on cells, so it does nothing. Add one, or set Item Cell Size to 0."));
	}

	// A marker placed inside the other one never shows, without a word.
	const FName FilledMarkerName = GET_MEMBER_NAME_CHECKED(UInventoryShortcutMenuEntry, FilledMarker);
	const FName EmptyMarkerName = GET_MEMBER_NAME_CHECKED(UInventoryShortcutMenuEntry, EmptyMarker);
	InventoryWidgets::WarnOfSlotMarkerPlacement(BlueprintWidgetTree, CompileLog, FilledMarkerName, EmptyMarkerName, GET_MEMBER_NAME_CHECKED(UInventoryShortcutMenuEntry, ItemWidget));

	// While the entry is the highlight, an empty slot lights Empty Highlight, or Highlight without one, and a filled slot lights Highlight.
	// Either one placed inside what's collapsed or hidden just then never shows, and the entry can look unlit.
	const FName HighlightName = GET_MEMBER_NAME_CHECKED(UInventoryShortcutMenuEntry, Highlight);
	const FName EmptyHighlightName = GET_MEMBER_NAME_CHECKED(UInventoryShortcutMenuEntry, EmptyHighlight);
	const bool bHasEmptyHighlight = BlueprintWidgetTree.FindWidget(EmptyHighlightName) != nullptr;
	const bool bEmptySlotLightsEmptyHighlight = InventoryWidgets::GetShortcutEntryHighlight(/*bHighlighted*/ true, /*bSlotFilled*/ false, bHasEmptyHighlight)
		== InventoryWidgets::EInventoryShortcutEntryHighlight::EmptyHighlight;
	if (bEmptySlotLightsEmptyHighlight && InventoryWidgets::IsPlacedInside(BlueprintWidgetTree, EmptyHighlightName, FilledMarkerName))
	{
		CompileLog.Warning(NSLOCTEXT("InventoryShortcutMenuEntry", "EmptyHighlightInFilledMarker", "EmptyHighlight is inside FilledMarker in the designer, which is collapsed while the slot is empty, the only time EmptyHighlight shows, so it never shows, and an empty entry that's the highlight can look unlit. Move EmptyHighlight out of FilledMarker."));
	}
	if (!bEmptySlotLightsEmptyHighlight && InventoryWidgets::IsPlacedInside(BlueprintWidgetTree, HighlightName, FilledMarkerName))
	{
		CompileLog.Warning(NSLOCTEXT("InventoryShortcutMenuEntry", "HighlightInFilledMarker", "Highlight is inside FilledMarker in the designer, which is collapsed while the slot is empty, so an empty entry that's the highlight doesn't show it, and can look unlit. Move Highlight out of FilledMarker, or name a widget EmptyHighlight for the lit look of an empty slot."));
	}
	if (InventoryWidgets::IsPlacedInside(BlueprintWidgetTree, HighlightName, EmptyMarkerName))
	{
		CompileLog.Warning(NSLOCTEXT("InventoryShortcutMenuEntry", "HighlightInEmptyMarker", "Highlight is inside EmptyMarker in the designer, which is collapsed while the slot holds an item, so a filled entry that's the highlight doesn't show it, and can look unlit. Move Highlight out of EmptyMarker. For a lit look of an empty slot alone, name a widget EmptyHighlight."));
	}
	if (InventoryWidgets::IsPlacedInside(BlueprintWidgetTree, EmptyHighlightName, HighlightName) || InventoryWidgets::IsPlacedInside(BlueprintWidgetTree, HighlightName, EmptyHighlightName))
	{
		CompileLog.Warning(NSLOCTEXT("InventoryShortcutMenuEntry", "HighlightsNested", "One of Highlight and EmptyHighlight is inside the other in the designer. Only one of the two shows at a time, so the inner one never shows: the outer one is hidden whenever it would. Place the two side by side."));
	}

	// A stat widget placed in the designer shows a stat of the slot's item by itself, so one that could show nothing is named here.
	UInventoryStatWidget::ValidatePlacedStatWidgets(BlueprintWidgetTree, CompileLog);
}
#endif

void UInventoryShortcutMenuEntry::NativePreConstruct()
{
	Super::NativePreConstruct();

	// Shown in the designer too, so entries placed by hand show which slot they are.
	if (NumberText)
	{
		NumberText->SetText(FText::AsNumber(SlotIndex + 1));
	}
}

void UInventoryShortcutMenuEntry::NativeConstruct()
{
	Super::NativeConstruct();

	// Each time, as the base does for Highlight, so an Empty Highlight left showing in the designer starts hidden.
	RefreshEmptyHighlight();
}

void UInventoryShortcutMenuEntry::SetShortcutSlot(const UInventoryShortcutComponent* Shortcuts, int32 InSlotIndex)
{
	SlotIndex = InSlotIndex;
	const FInventoryItemHandle SlotItem = Shortcuts ? Shortcuts->GetSlotItem(SlotIndex) : FInventoryItemHandle();

	if (NumberText)
	{
		NumberText->SetText(FText::AsNumber(SlotIndex + 1));
	}
	if (SlotNameText)
	{
		SlotNameText->SetText(Shortcuts ? Shortcuts->GetSlotDisplayName(SlotIndex) : FText::GetEmpty());
	}
	// The slot's key shows in Modular Button's Key Widget, which asks Get Key Widget Input Action.
	SlotInputAction = Shortcuts ? Shortcuts->GetSlotInputAction(SlotIndex) : nullptr;
	RefreshKeyWidget();
	if (ItemWidget)
	{
		ItemWidget->SetItem(SlotItem);
		if (ItemCellSize > 0.0f)
		{
			// Upright, however the item lies in its container.
			ItemWidget->SetCellLayout(ItemCellSize, ItemCellGap, /*bInRotated*/ false, MaxItemCells);
		}
		ItemWidget->SetVisibility(SlotItem.IsSet() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}
	if (NameText)
	{
		const UInventorySubsystem* Inventory = UInventorySubsystem::Get(this);
		const UInventoryItemDefinition* Definition = Inventory ? Inventory->GetItemDefinition(SlotItem) : nullptr;
		NameText->SetText(Definition ? Definition->DisplayName : EmptyText);
	}
	if (EmptyMarker)
	{
		EmptyMarker->SetVisibility(SlotItem.IsSet() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
	if (FilledMarker)
	{
		FilledMarker->SetVisibility(SlotItem.IsSet() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}

	// An entry that's the highlight lights the widget for what its slot holds now, such as after the item was taken off it.
	bSlotFilled = SlotItem.IsSet();
	RefreshHighlightWidget();
	RefreshEmptyHighlight();

	// Stat widgets in the designer show the slot's item by themselves.
	UInventoryStatWidget::ShowItemIn(*this, SlotItem);
	OnShortcutSlotShown(SlotIndex, SlotItem);
}

const UInputAction* UInventoryShortcutMenuEntry::GetKeyWidgetInputAction() const
{
	return SlotInputAction;
}

const UInputAction* UInventoryShortcutMenuEntry::GetShownSlotAction() const
{
	return KeyWidget ? SlotInputAction.Get() : nullptr;
}

bool UInventoryShortcutMenuEntry::ShouldShowHighlightWidget() const
{
	return InventoryWidgets::GetShortcutEntryHighlight(IsHighlighted(), bSlotFilled, EmptyHighlight != nullptr) == InventoryWidgets::EInventoryShortcutEntryHighlight::Highlight;
}

void UInventoryShortcutMenuEntry::RefreshEmptyHighlight()
{
	// Hidden, not collapsed, so nothing moves, as Highlight is. It never takes the pointer from the entry. In the designer it stays as it was
	// left.
	if (EmptyHighlight && !IsDesignTime())
	{
		const bool bShown = InventoryWidgets::GetShortcutEntryHighlight(IsHighlighted(), bSlotFilled, /*bHasEmptyHighlight*/ true) == InventoryWidgets::EInventoryShortcutEntryHighlight::EmptyHighlight;
		EmptyHighlight->SetVisibility(bShown ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}
}

void UInventoryShortcutMenuEntry::NativeOnHighlightChanged(bool bIsHighlighted)
{
	Super::NativeOnHighlightChanged(bIsHighlighted);

	RefreshEmptyHighlight();

	// A Canvas Panel draws its children in ZOrder, so one more puts the highlighted entry over the entries beside it, and a look that reaches
	// past it, such as a glow, isn't covered by them. Other panels draw their children in the designer's order, whatever is asked of them.
	UCanvasPanelSlot* CanvasSlot = Cast<UCanvasPanelSlot>(Slot);
	if (CanvasSlot && bIsHighlighted != bDrawnOnTop)
	{
		bDrawnOnTop = bIsHighlighted;
		CanvasSlot->SetZOrder(CanvasSlot->GetZOrder() + (bIsHighlighted ? 1 : -1));
	}
}

// Menu
#if WITH_EDITOR
void UInventoryShortcutMenuWidget::ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledWidgetTree(BlueprintWidgetTree, CompileLog);

	// Only where the Blueprint has a designer of its own: one made from another menu's Blueprint shows that one's designer, which was checked
	// as it compiled.
	UWidget* Root = BlueprintWidgetTree.RootWidget.Get();
	if (!Root)
	{
		return;
	}

	// The entries placed in the designer, as the menu finds them: anywhere but inside Entry Panel, which is emptied as the menu opens.
	UWidget* EntryPanelInDesigner = BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(UInventoryShortcutMenuWidget, EntryPanel));
	const bool bHasEntryPanel = EntryPanelInDesigner && EntryPanelInDesigner->IsA<UPanelWidget>();
	TArray<UInventoryShortcutMenuEntry*> Placed;
	const auto AddIfPlaced = [&Placed, EntryPanelInDesigner, bHasEntryPanel](UWidget* Widget)
	{
		UInventoryShortcutMenuEntry* Entry = Cast<UInventoryShortcutMenuEntry>(Widget);
		if (Entry && !(bHasEntryPanel && Entry->IsChildOf(EntryPanelInDesigner)))
		{
			Placed.Add(Entry);
		}
	};
	AddIfPlaced(Root);
	UWidgetTree::ForWidgetAndChildren(Root, [&AddIfPlaced](UWidget* Widget)
	{
		AddIfPlaced(Widget);
	});

	// The slots show one of two ways. Both at once, each slot shows twice, or the class does nothing; neither, no slot shows at all.
	if (!Placed.IsEmpty() && SlotEntryClass)
	{
		CompileLog.Warning(bHasEntryPanel
			? NSLOCTEXT("InventoryShortcutMenuWidget", "PlacedEntriesAndClass", "Entries placed in the designer and a Slot Entry Class don't go together: the menu also makes an entry for each slot in Entry Panel, so every slot would show twice. Clear Slot Entry Class to keep the placed entries, or remove them to list the slots in Entry Panel.")
			: NSLOCTEXT("InventoryShortcutMenuWidget", "PlacedEntriesAndUnusedClass", "Entries placed in the designer and a Slot Entry Class don't go together: Slot Entry Class makes entries for a panel named EntryPanel, which this menu doesn't have, so it does nothing here. Clear Slot Entry Class."));
	}
	else if (Placed.IsEmpty() && SlotEntryClass && !bHasEntryPanel)
	{
		CompileLog.Warning(NSLOCTEXT("InventoryShortcutMenuWidget", "ClassWithoutEntryPanel", "Slot Entry Class is set, but the designer has no panel named EntryPanel to make the entries in, so the menu shows no slots. Name a panel EntryPanel, such as a Vertical Box, or place an entry for each slot in the designer and clear Slot Entry Class."));
	}
	else if (Placed.IsEmpty() && !SlotEntryClass)
	{
		CompileLog.Warning(NSLOCTEXT("InventoryShortcutMenuWidget", "NoEntries", "The menu shows no slots: it has no Slot Entry Class to make an entry for each slot in a panel named EntryPanel, and no entries placed in the designer. Do one or the other."));
	}

	// Two placed entries with one Slot Index show the same slot twice, and leave another without an entry.
	TSet<int32> SeenSlots;
	TSet<int32> Reported;
	for (const UInventoryShortcutMenuEntry* Entry : Placed)
	{
		bool bSeen = false;
		SeenSlots.Add(Entry->GetSlotIndex(), &bSeen);
		if (bSeen && !Reported.Contains(Entry->GetSlotIndex()))
		{
			Reported.Add(Entry->GetSlotIndex());
			CompileLog.Warning(FText::Format(NSLOCTEXT("InventoryShortcutMenuWidget", "SameSlotIndex", "More than one entry placed in the designer has Slot Index {0}, so that slot shows more than once. Give each placed entry its own Slot Index, 0 being the first slot."),
				FText::AsNumber(Entry->GetSlotIndex())));
		}
	}

	// Only the buttons inside Menu Panel are the menu's entries, so one placed outside it is never the menu's highlighted entry.
	UWidget* MenuPanelInDesigner = BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(UInventoryShortcutMenuWidget, MenuPanel));
	for (UInventoryShortcutMenuEntry* Entry : Placed)
	{
		if (MenuPanelInDesigner && !Entry->IsChildOf(MenuPanelInDesigner))
		{
			CompileLog.Warning(FText::Format(NSLOCTEXT("InventoryShortcutMenuWidget", "EntryOutsideMenuPanel", "{0} is placed outside Menu Panel, so the menu doesn't count it as one of its entries: Description Text says nothing while it's highlighted. Move it inside Menu Panel."),
				FText::FromName(Entry->GetFName())));
		}
	}
}
#endif

bool UInventoryShortcutMenuWidget::CanOpenFor(const FInventoryItemActionContext& Context) const
{
	// Asked of the class defaults, so the player comes from the context.
	const APawn* Pawn = Context.Player ? Context.Player->GetPawn() : nullptr;
	const UInventoryShortcutComponent* Shortcuts = UInventoryShortcutComponent::FindShortcutComponent(Pawn);
	if (Shortcuts && (Shortcuts->CanAssign(Context.Item) || Shortcuts->FindSlotOfItem(Context.Item) != INDEX_NONE))
	{
		return true;
	}

	TArray<UInventoryItemAction*> Gathered;
	GatherActions(Gathered);
	return !Gathered.IsEmpty() && Super::CanOpenFor(Context);
}

UInventoryShortcutComponent* UInventoryShortcutMenuWidget::GetShortcuts() const
{
	return UInventoryShortcutComponent::FindShortcutComponent(GetOwningPlayerPawn());
}

void UInventoryShortcutMenuWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	// Entries placed in the designer keep their slot, so they're found and bound once. Those in Entry Panel are made on each opening.
	if (WidgetTree)
	{
		WidgetTree->ForEachWidget([this](UWidget* Widget)
		{
			UInventoryShortcutMenuEntry* Entry = Cast<UInventoryShortcutMenuEntry>(Widget);
			if (Entry && !(EntryPanel && Entry->IsChildOf(EntryPanel.Get())))
			{
				const TWeakObjectPtr<UInventoryShortcutMenuEntry> WeakEntry = Entry;
				Entry->OnClicked().AddWeakLambda(this, [this, WeakEntry]()
				{
					HandleEntryClicked(WeakEntry.Get());
				});
				PlacedEntries.Add(Entry);
			}
		});
	}
}

void UInventoryShortcutMenuWidget::NativeOnActivated()
{
	Super::NativeOnActivated();

	// Once the menu has bound its own keys, which come first where a slot has the same one, as Common UI asks in the order they were bound.
	BindSlotKeys();
}

void UInventoryShortcutMenuWidget::NativeOnItemChanged()
{
	Super::NativeOnItemChanged();

	RefreshEntries();
}

void UInventoryShortcutMenuWidget::RefreshEntries()
{
	const UInventoryShortcutComponent* Shortcuts = GetShortcuts();
	const int32 NumSlots = Shortcuts ? Shortcuts->GetNumSlots() : 0;
	SlotEntries = PlacedEntries;

	// Placed entries for slots the player doesn't have are hidden, not collapsed, so a layout such as a wheel keeps its shape.
	for (UInventoryShortcutMenuEntry* Entry : PlacedEntries)
	{
		const bool bHasSlot = Entry->GetSlotIndex() < NumSlots;
		Entry->SetVisibility(bHasSlot ? ESlateVisibility::Visible : ESlateVisibility::Hidden);
		if (bHasSlot)
		{
			Entry->SetShortcutSlot(Shortcuts, Entry->GetSlotIndex());
		}
	}

	// The stack reuses menus, so the entries in Entry Panel are made again each time.
	if (EntryPanel)
	{
		EntryPanel->ClearChildren();
		for (int32 NewSlot = 0; SlotEntryClass && NewSlot < NumSlots; ++NewSlot)
		{
			UInventoryShortcutMenuEntry* Entry = CreateWidget<UInventoryShortcutMenuEntry>(this, SlotEntryClass);
			EntryPanel->AddChild(Entry);
			Entry->SetShortcutSlot(Shortcuts, NewSlot);
			const TWeakObjectPtr<UInventoryShortcutMenuEntry> WeakEntry = Entry;
			Entry->OnClicked().AddWeakLambda(this, [this, WeakEntry]()
			{
				HandleEntryClicked(WeakEntry.Get());
			});
			SlotEntries.Add(Entry);
		}
	}

	if (IsActivated())
	{
		BindSlotKeys();
	}
}

void UInventoryShortcutMenuWidget::BindSlotKeys()
{
	for (FUIActionBindingHandle& Handle : SlotKeyHandles)
	{
		Handle.Unregister();
	}
	SlotKeyHandles.Reset();
	if (!ModularUI::IsEnhancedInputSupportEnabled())
	{
		return;
	}

	for (const UInventoryShortcutMenuEntry* Entry : SlotEntries)
	{
		const UInputAction* SlotAction = Entry ? Entry->GetShownSlotAction() : nullptr;
		if (!SlotAction)
		{
			continue;
		}

		// A widget binds an input action once, and one the menu uses itself, such as for Back, keeps what it does.
		const bool bBound = GetActionBindings().ContainsByPredicate([SlotAction](const FUIActionBindingHandle& Handle)
		{
			const TSharedPtr<FUIActionBinding> Binding = FUIActionBinding::FindBinding(Handle);
			return Binding && Binding->InputAction.Get() == SlotAction;
		});
		if (!bBound)
		{
			SlotKeyHandles.Add(RegisterUIActionBinding(ModularUI::MakeBindArgs(SlotAction, /*bShouldDisplayInActionBar*/ false,
				FSimpleDelegate::CreateUObject(this, &ThisClass::HandleSlotKey, Entry->GetSlotIndex()))));
		}
	}
}

void UInventoryShortcutMenuWidget::HandleSlotKey(int32 SlotIndex)
{
	UModularUICursorSubsystem* CursorSubsystem = UModularUICursorSubsystem::Get(GetOwningLocalPlayer());
	if (CursorSubsystem && !IsClosing() && !IsPrompting())
	{
		CursorSubsystem->StepTo(GetSlotEntry(SlotIndex));
	}
}

UWidget* UInventoryShortcutMenuWidget::NativeGetDesiredFocusTarget() const
{
	// Until the player moves the highlight, and unless a prompt asks or Blueprint says otherwise: the slot the item is on, or the first.
	UCommonButtonBase* Highlighted = GetHighlightedEntry();
	const bool bHighlightUsable = Highlighted && IsEntry(Highlighted) && Highlighted->IsVisible() && Highlighted->GetIsEnabled();
	const bool bBlueprintTarget = GetClass()->IsFunctionImplementedInScript(GET_FUNCTION_NAME_CHECKED(UInventoryShortcutMenuWidget, BP_GetDesiredFocusTarget));
	if (!bHighlightUsable && !bBlueprintTarget && !IsPrompting())
	{
		const UInventoryShortcutComponent* Shortcuts = GetShortcuts();
		const int32 CurrentSlot = Shortcuts ? Shortcuts->FindSlotOfItem(GetItem()) : INDEX_NONE;
		if (UInventoryShortcutMenuEntry* Current = GetSlotEntry(CurrentSlot))
		{
			return Current;
		}
		for (int32 SlotIndex = 0; Shortcuts && SlotIndex < Shortcuts->GetNumSlots(); ++SlotIndex)
		{
			if (UInventoryShortcutMenuEntry* First = GetSlotEntry(SlotIndex))
			{
				return First;
			}
		}
	}
	return Super::NativeGetDesiredFocusTarget();
}

UInventoryShortcutMenuEntry* UInventoryShortcutMenuWidget::GetSlotEntry(int32 SlotIndex) const
{
	if (SlotIndex == INDEX_NONE)
	{
		return nullptr;
	}
	for (UInventoryShortcutMenuEntry* Entry : SlotEntries)
	{
		if (Entry && Entry->GetSlotIndex() == SlotIndex && Entry->IsVisible())
		{
			return Entry;
		}
	}
	return nullptr;
}

FText UInventoryShortcutMenuWidget::GetEntryDescription(UCommonButtonBase* Entry) const
{
	const UInventoryShortcutMenuEntry* SlotEntry = Cast<UInventoryShortcutMenuEntry>(Entry);
	if (!SlotEntry)
	{
		return Super::GetEntryDescription(Entry);
	}

	// What picking the slot would do now, as Handle Entry Clicked decides it.
	const UInventoryShortcutComponent* Shortcuts = GetShortcuts();
	const FInventoryItemHandle MenuItem = GetItem();
	const int32 SlotIndex = SlotEntry->GetSlotIndex();
	const FText* Hint = &AssignHint;
	if (Shortcuts && MenuItem.IsSet())
	{
		switch (GetShortcutMenuPick(*Shortcuts, SlotIndex, MenuItem, TakenSlot))
		{
		case InventoryWidgets::EInventoryShortcutPick::Clear:
			Hint = &ClearHint;
			break;
		case InventoryWidgets::EInventoryShortcutPick::Swap:
			Hint = SwapHint.IsEmpty() ? &AssignHint : &SwapHint;
			break;
		case InventoryWidgets::EInventoryShortcutPick::Replace:
			Hint = ReplaceHint.IsEmpty() ? &AssignHint : &ReplaceHint;
			break;
		case InventoryWidgets::EInventoryShortcutPick::Assign:
			break;
		}
	}

	const UInventorySubsystem* Inventory = UInventorySubsystem::Get(this);
	const UInventoryItemDefinition* Definition = Shortcuts && Inventory ? Inventory->GetItemDefinition(Shortcuts->GetSlotItem(SlotIndex)) : nullptr;
	return FText::FormatNamed(*Hint, TEXT("Item"), Definition ? Definition->DisplayName : FText::GetEmpty());
}

void UInventoryShortcutMenuWidget::HandleEntryClicked(UInventoryShortcutMenuEntry* Entry)
{
	UInventoryShortcutComponent* Shortcuts = GetShortcuts();
	if (!Entry || !Shortcuts || IsClosing() || IsPrompting())
	{
		return;
	}

	// The slot it's on already takes it off. Any other puts it there, moving it from wherever it was; an item on that slot is left on none, or
	// with Taken Slot on Swap, takes the slot the menu's item came from.
	const int32 SlotIndex = Entry->GetSlotIndex();
	const FInventoryItemHandle MenuItem = GetItem();
	bool bPicked = false;
	switch (GetShortcutMenuPick(*Shortcuts, SlotIndex, MenuItem, TakenSlot))
	{
	case InventoryWidgets::EInventoryShortcutPick::Clear:
		Shortcuts->ClearSlot(SlotIndex);
		bPicked = true;
		break;
	case InventoryWidgets::EInventoryShortcutPick::Swap:
		bPicked = Shortcuts->AssignOrSwapItem(SlotIndex, MenuItem);
		break;
	default:
		bPicked = Shortcuts->AssignItem(SlotIndex, MenuItem);
		break;
	}
	if (!bPicked)
	{
		if (!RefusedHint.IsEmpty())
		{
			DescribeHighlightedEntry(RefusedHint);
		}
		OnAssignRefused(SlotIndex, MenuItem);
		return;
	}

	if (bCloseOnPick)
	{
		CloseMenu();
		return;
	}

	// Open still: the slots as they are now, with the one picked still highlighted.
	RefreshEntries();
	if (UInventoryShortcutMenuEntry* Picked = GetSlotEntry(SlotIndex))
	{
		ClearHighlight();
		HighlightEntry(Picked, /*bFocus*/ false);
	}
	FocusDesiredTarget();
}
