#include "Widgets/InventoryShortcutMenuWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/PanelWidget.h"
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
#include "Widgets/InventoryShortcutWidget.h"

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
bool UInventoryShortcutMenuEntry::HasHighlightWidget(const UWidgetTree& BlueprintWidgetTree) const
{
	// The shortcut widget lights up with the entry, so a light in its designer counts as well.
	const UInventoryShortcutWidget* Placed = Cast<UInventoryShortcutWidget>(BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(UInventoryShortcutMenuEntry, ShortcutWidget)));
	return Super::HasHighlightWidget(BlueprintWidgetTree) || (Placed && Placed->ShowsHighlight());
}
#endif

void UInventoryShortcutMenuEntry::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	// Before the shortcut widget is constructed, so it never shows a slot of its own first.
	if (ShortcutWidget)
	{
		ShortcutWidget->bInMenuEntry = true;
	}
}

void UInventoryShortcutMenuEntry::NativePreConstruct()
{
	Super::NativePreConstruct();

	// In the designer too, so entries placed by hand show which slot they are.
	if (ShortcutWidget && IsDesignTime())
	{
		ShortcutWidget->SetSlotIndex(SlotIndex);
	}
}

void UInventoryShortcutMenuEntry::SetShortcutSlot(UInventoryShortcutComponent* Shortcuts, int32 InSlotIndex)
{
	SlotIndex = InSlotIndex;
	if (ShortcutWidget)
	{
		ShortcutWidget->ShowSlotOnce(Shortcuts, SlotIndex);
	}
	OnShortcutSlotShown(SlotIndex, Shortcuts ? Shortcuts->GetSlotItem(SlotIndex) : FInventoryItemHandle());
}

const UInputAction* UInventoryShortcutMenuEntry::GetShownSlotAction() const
{
	return ShortcutWidget ? ShortcutWidget->GetShownInputAction() : nullptr;
}

void UInventoryShortcutMenuEntry::NativeOnHighlightChanged(bool bIsHighlighted)
{
	Super::NativeOnHighlightChanged(bIsHighlighted);

	if (ShortcutWidget)
	{
		ShortcutWidget->SetHighlighted(bIsHighlighted);
	}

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
	UInventoryShortcutComponent* Shortcuts = GetShortcuts();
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

UWidget* UInventoryShortcutMenuWidget::FindFocusTarget() const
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
	return Super::FindFocusTarget();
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
