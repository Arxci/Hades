#include "Widgets/InventoryScreenWidget.h"

#include "Blueprint/WidgetTree.h"
#include "CommonAnimatedSwitcher.h"
#include "CommonInputSettings.h"
#include "CommonInputSubsystem.h"
#include "CommonInputTypeEnum.h"
#include "Components/TextBlock.h"
#include "CoreGlobals.h"
#include "Engine/LocalPlayer.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformTime.h"
#include "ICommonInputModule.h"
#include "Input/CommonUIInputTypes.h"
#include "Input/UIActionBinding.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Layout/WidgetPath.h"
#include "Runtime/Launch/Resources/Version.h"
#include "Slate/SObjectWidget.h"
#include "Sound/SoundBase.h"
#include "Widgets/CommonActivatableWidgetContainer.h"

#if WITH_EDITOR
#include "Editor/WidgetCompilerLog.h"
#endif

#include "Actions/InventoryItemAction.h"
#include "Data/InventoryItemDefinition.h"
#include "InputAction.h"
#include "InventorySubsystem.h"
#include "InventoryUISubsystem.h"
#include "InventoryWidgetHelpers.h"
#include "Layers/ModularUISubsystem.h"
#include "ModularInventory.h"
#include "ModularUICompile.h"
#include "ModularUICursorSubsystem.h"
#include "ModularUIFocus.h"
#include "ModularUIInput.h"
#include "ModularUISettings.h"
#include "Widgets/InventoryCellWidget.h"
#include "Widgets/InventoryGridWidget.h"
#include "Widgets/InventoryItemMenuWidget.h"
#include "Widgets/InventoryItemWidget.h"
#include "Widgets/InventoryListWidget.h"
#include "Widgets/InventoryShortcutButton.h"
#include "Widgets/InventorySlotWidget.h"
#include "Widgets/ModularPageSwitcher.h"
#include "Widgets/ModularTabListWidget.h"

#define LOCTEXT_NAMESPACE "InventoryScreenWidget"

namespace
{
	/** The widget showing the item among Parent's grids, lists and slots, and those of the user widgets among them, that Is Shown passes. */
	UInventoryItemWidget* FindItemWidgetIn(const UUserWidget& Parent, FInventoryItemHandle Item, TFunctionRef<bool(const UWidget&)> IsShown)
	{
		UInventoryItemWidget* Found = nullptr;
		if (!Parent.WidgetTree)
		{
			return nullptr;
		}

		Parent.WidgetTree->ForEachWidget([&Found, Item, &IsShown](UWidget* Widget)
		{
			if (Found)
			{
				return;
			}
			UInventoryItemWidget* Candidate = nullptr;
			if (const UInventoryGridWidget* Grid = Cast<UInventoryGridWidget>(Widget))
			{
				Candidate = Grid->GetItemWidget(Item);
			}
			else if (const UInventoryListWidget* List = Cast<UInventoryListWidget>(Widget))
			{
				Candidate = List->GetItemWidget(Item);
			}
			else if (const UInventorySlotWidget* SlotWidget = Cast<UInventorySlotWidget>(Widget))
			{
				Candidate = SlotWidget->GetItemWidget(Item);
			}
			else if (const UUserWidget* Group = Cast<UUserWidget>(Widget))
			{
				Candidate = FindItemWidgetIn(*Group, Item, IsShown);
			}
			Found = Candidate && IsShown(*Candidate) ? Candidate : nullptr;
		});
		return Found;
	}

	/** Every item widget among Parent's widgets and inside the user widgets among them, such as the items in its grids, lists and slots. */
	void ForEachItemWidgetIn(const UUserWidget& Parent, TFunctionRef<void(UInventoryItemWidget&)> Callback)
	{
		if (!Parent.WidgetTree)
		{
			return;
		}

		Parent.WidgetTree->ForEachWidget([&Callback](UWidget* Widget)
		{
			if (UInventoryItemWidget* ItemWidget = Cast<UInventoryItemWidget>(Widget))
			{
				Callback(*ItemWidget);
			}
			else if (const UUserWidget* Group = Cast<UUserWidget>(Widget))
			{
				ForEachItemWidgetIn(*Group, Callback);
			}
		});
	}

	/**
	 * Whether the item widget shows an item under the point, drawn now, where a press would reach it. Cached geometry is only a first
	 * check, as it's from the last time the widget was drawn: one on a page that's no longer shown keeps it. The path from the window
	 * only finds widgets drawn now, with where they are now, and through it, whether anything on the way lets presses through.
	 */
	bool IsPressableAt(const UInventoryItemWidget& ItemWidget, const FVector2D& ScreenPosition)
	{
		const TSharedPtr<SWidget> SlateWidget = ItemWidget.GetCachedWidget();
		if (!SlateWidget || ItemWidget.IsDragVisual() || !ItemWidget.GetItem().IsSet() || !ItemWidget.GetCachedGeometry().IsUnderLocation(ScreenPosition))
		{
			return false;
		}

		FWidgetPath Path;
		if (!FSlateApplication::Get().FindPathToWidget(SlateWidget.ToSharedRef(), Path) || Path.Widgets.Num() == 0)
		{
			return false;
		}
		const int32 Last = Path.Widgets.Num() - 1;
		if (!Path.Widgets[Last].Geometry.IsUnderLocation(ScreenPosition))
		{
			return false;
		}
		for (int32 Index = 0; Index < Last; ++Index)
		{
			if (!Path.Widgets[Index].Widget->GetVisibility().AreChildrenHitTestVisible())
			{
				return false;
			}
		}
		const EVisibility Visibility = SlateWidget->GetVisibility();
		return Visibility.IsHitTestVisible() || Visibility.AreChildrenHitTestVisible();
	}

	/** Every grid cell, list entry and slot among Parent's widgets and inside the user widgets among them. */
	void ForEachCellWidgetIn(const UUserWidget& Parent, TFunctionRef<void(UInventoryCellWidget&)> Callback)
	{
		if (!Parent.WidgetTree)
		{
			return;
		}

		Parent.WidgetTree->ForEachWidget([&Callback](UWidget* Widget)
		{
			if (UInventoryCellWidget* Cell = Cast<UInventoryCellWidget>(Widget))
			{
				Callback(*Cell);
			}
			else if (const UUserWidget* Group = Cast<UUserWidget>(Widget))
			{
				ForEachCellWidgetIn(*Group, Callback);
			}
		});
	}

	/** Whether Root is, or holds at any depth, a widget that shows a container's items: a grid, a list or a slot. */
	bool ShowsItems(UWidget& Root)
	{
		bool bFound = false;
		UWidgetTree::ForWidgetAndChildren(&Root, [&bFound](UWidget* Widget)
		{
			if (bFound || !Widget)
			{
				return;
			}
			if (Widget->IsA<UInventoryGridWidget>() || Widget->IsA<UInventoryListWidget>() || Widget->IsA<UInventorySlotWidget>())
			{
				bFound = true;
			}
			else if (const UUserWidget* Group = Cast<UUserWidget>(Widget))
			{
				UWidget* GroupRoot = Group->WidgetTree ? Group->WidgetTree->RootWidget.Get() : nullptr;
				bFound = GroupRoot && GroupRoot != Widget && ShowsItems(*GroupRoot);
			}
		});
		return bFound;
	}

	/** Common UI's Back: its Enhanced Input Back Action while Enhanced Input support is on and one is set, else its Default Back Action row. */
	FBindUIActionArgs MakeBackBindArgs(bool bShouldDisplayInActionBar, const FSimpleDelegate& OnExecuteAction)
	{
		if (const UInputAction* BackAction = ModularUI::IsEnhancedInputSupportEnabled() ? ICommonInputModule::GetSettings().GetEnhancedInputBackAction() : nullptr)
		{
			return FBindUIActionArgs(BackAction, bShouldDisplayInActionBar, OnExecuteAction);
		}
		return FBindUIActionArgs(ICommonInputModule::GetSettings().GetDefaultBackAction(), bShouldDisplayInActionBar, OnExecuteAction);
	}

	/**
	 * Whether the binding is of Common UI's Back: its Enhanced Input Back Action, by the input action, or its Default Back Action, by the data
	 * table row, the table and the row name. Not by the binding's action name: Common UI names a row's binding after its table and its row,
	 * Legacy_<table>_<row>, never the row's name alone.
	 */
	bool IsBackBinding(const FUIActionBindingHandle& Handle)
	{
		const TSharedPtr<FUIActionBinding> Binding = FUIActionBinding::FindBinding(Handle);
		if (!Binding)
		{
			return false;
		}
		const UInputAction* BackAction = ICommonInputModule::GetSettings().GetEnhancedInputBackAction();
		return (BackAction && Binding->InputAction.Get() == BackAction)
			|| InventoryWidgets::IsSameDataTableRow(Binding->LegacyActionTableRow, ICommonInputModule::GetSettings().GetDefaultBackAction());
	}

	/** The grid cell, list entry or slot for a spot in a container, among Parent's widgets, that Is Shown passes. */
	UInventoryCellWidget* FindCellWidgetIn(const UUserWidget& Parent, FInventoryContainerHandle Container, const FInventoryPlacement& Placement,
		TFunctionRef<bool(const UWidget&)> IsShown)
	{
		UInventoryCellWidget* Found = nullptr;
		if (!Parent.WidgetTree)
		{
			return nullptr;
		}

		Parent.WidgetTree->ForEachWidget([&Found, Container, &Placement, &IsShown](UWidget* Widget)
		{
			if (Found)
			{
				return;
			}
			UInventoryCellWidget* Candidate = nullptr;
			if (const UInventoryGridWidget* Grid = Cast<UInventoryGridWidget>(Widget))
			{
				Candidate = Grid->GetContainer() == Container ? Grid->GetCellWidget(Placement.Cell) : nullptr;
			}
			else if (const UInventoryListWidget* List = Cast<UInventoryListWidget>(Widget))
			{
				Candidate = List->GetContainer() == Container ? List->GetEntryWidget(Placement.Index) : nullptr;
			}
			else if (UInventoryCellWidget* Cell = Cast<UInventoryCellWidget>(Widget))
			{
				Candidate = Cell->GetContainer() == Container && Cell->GetPlacement() == Placement ? Cell : nullptr;
			}
			else if (const UUserWidget* Group = Cast<UUserWidget>(Widget))
			{
				Candidate = FindCellWidgetIn(*Group, Container, Placement, IsShown);
			}
			Found = Candidate && IsShown(*Candidate) ? Candidate : nullptr;
		});
		return Found;
	}
}

UInventoryScreenWidget::UInventoryScreenWidget(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	bIsBackHandler = true;
	InputConfig = EModularUIInputMode::Menu;
	GameMouseCaptureMode = EMouseCaptureMode::NoCapture;
}

void UInventoryScreenWidget::PostLoad()
{
	Super::PostLoad();

#if WITH_EDITORONLY_DATA
	// Screens saved before Input Config replaced Game Keeps Input.
	if (bGameKeepsInput_DEPRECATED)
	{
		InputConfig = EModularUIInputMode::GameAndMenu;
		GameMouseCaptureMode = EMouseCaptureMode::NoCapture;
		bGameKeepsInput_DEPRECATED = false;
	}

	// Screens saved before the description line replaced the action hint's Idle Hint.
	if (!IdleHint_DEPRECATED.IsEmpty())
	{
		if (DefaultDescription.IsEmpty())
		{
			DefaultDescription = IdleHint_DEPRECATED;
		}
		IdleHint_DEPRECATED = FText::GetEmpty();
	}

	// Swap Items and Swap Picks Up Other became Put On Another Item. A screen stores only what differs from its archetype, the class it was
	// saved against, which may have set them itself, so only a pair other than the archetype's is carried over, and a screen saved since keeps
	// its Put On Another Item. The pair is then set to the archetype's, as a screen saved since loads it. A screen Blueprint made from another
	// screen Blueprint is the exception: what it didn't save comes from that one, carried over or not, depending on which loaded first, so it
	// can come out wrong where either holds an old pair, and has to be checked by hand.
	const UInventoryScreenWidget* ScreenArchetype = Cast<UInventoryScreenWidget>(GetArchetype());
	const bool bArchetypeSwapItems = ScreenArchetype ? ScreenArchetype->InteractionStyle.bSwapItems_DEPRECATED : true;
	const bool bArchetypeSwapPicksUpOther = ScreenArchetype ? ScreenArchetype->InteractionStyle.bSwapPicksUpOther_DEPRECATED : false;
	InteractionStyle.PutOnAnotherItem = InventoryWidgets::GetPutOnAnotherItem(InteractionStyle.bSwapItems_DEPRECATED,
		InteractionStyle.bSwapPicksUpOther_DEPRECATED, bArchetypeSwapItems, bArchetypeSwapPicksUpOther, InteractionStyle.PutOnAnotherItem);
	InteractionStyle.bSwapItems_DEPRECATED = bArchetypeSwapItems;
	InteractionStyle.bSwapPicksUpOther_DEPRECATED = bArchetypeSwapPicksUpOther;

	// Keep Last Hovered Item became Always Show Highlight, one setting for every menu, so there's nothing to carry over: a screen that had it on
	// is named, once as its class loads, until it's saved again, which drops the old value.
	if (InteractionStyle.bKeepLastHoveredItem_DEPRECATED && HasAnyFlags(RF_ClassDefaultObject))
	{
		UE_LOG(LogInventory, Warning, TEXT("[Inventory UI] %s had Interaction Style's Keep Last Hovered Item on. It's gone: Always Show Highlight, in Project Settings > Plugins > Modular UI > Highlight, keeps the highlight on the last spot while the pointer crosses gaps and empty space, in every menu. Save the widget to stop this warning."),
			*GetPathNameSafe(GetClass()));
	}
#endif
}

void UInventoryScreenWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	if (TabList)
	{
		TabList->OnTabSelected.AddUniqueDynamic(this, &ThisClass::HandleTabSelected);
	}
}

void UInventoryScreenWidget::NativeDestruct()
{
	Super::NativeDestruct();

	// The screen's own Back binding, if it took Back over, goes with it, as Common UI's goes, and Common UI binds Back again as it's constructed.
	if (BackHandle.IsValid())
	{
		BackHandle.Unregister();
	}
	BackHandle = FUIActionBindingHandle();
	bBackNamedPutBack = false;
	bBackBindingRefused = false;
}

void UInventoryScreenWidget::RegisterConfirmAction()
{
	// Confirm is bound as the input method changes, by Refresh Actions.
}

#if WITH_EDITOR
void UInventoryScreenWidget::ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledWidgetTree(BlueprintWidgetTree, CompileLog);

	const bool bHasMainGrid = BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(UInventoryScreenWidget, MainGrid)) != nullptr;
	if (!bHasMainGrid && !GetClass()->IsFunctionImplementedInScript(GET_FUNCTION_NAME_CHECKED(UInventoryScreenWidget, BP_GetDesiredFocusTarget)))
	{
		// It still starts somewhere: the first cell of the page that opens.
		CompileLog.Note(LOCTEXT("NoFocusTarget", "No grid is named MainGrid and Get Desired Focus Target isn't implemented, so the highlight starts on the first grid cell, list entry or slot of the page that opens, in designer order. Name the main grid MainGrid to start on its first cell."));
	}

	// Only where the Blueprint has a designer of its own: one made from another screen's Blueprint shows that one's.
	const bool bHasItemMenuStack = BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(UInventoryScreenWidget, ItemMenuStack)) != nullptr;
	const bool bOpensItemMenus = ItemMenuClass || ModularUI::IsCalledInGraph(GetClass(), FindFunction(GET_FUNCTION_NAME_CHECKED(UInventoryScreenWidget, OpenItemMenu)));
	if (BlueprintWidgetTree.RootWidget && bOpensItemMenus && !ItemMenuLayer.IsValid() && !bHasItemMenuStack)
	{
		ModularUI::ReportMissing(*this, StaticClass(), LOCTEXT("NoPlaceForItemMenu", "The screen's item menu has nowhere to open, so an item that's asked for its menu does nothing. Set Item Menu Layer to a layer above the screen's own, such as UI.Layer.Modal, or add a Common Activatable Widget Stack that fills the screen, and name it ItemMenuStack."), CompileLog);
	}
}

void UInventoryScreenWidget::ValidateCompiledDefaults(IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledDefaults(CompileLog);

	// Each action shows in action bars by its input action's Description.
	struct FActionField
	{
		const UInputAction* InputAction;
		FText FieldName;
	};
	const FActionField ActionFields[] =
	{
		{ MoveInputAction, LOCTEXT("MoveField", "Move Input Action") },
		{ ItemMenuInputAction, LOCTEXT("ItemMenuField", "Item Menu Input Action") },
		{ RotateInputAction, LOCTEXT("RotateField", "Rotate Input Action") },
		{ SplitInputAction, LOCTEXT("SplitField", "Split Input Action") },
		{ TransferInputAction, LOCTEXT("TransferField", "Transfer Input Action") },
		{ TakeAllInputAction, LOCTEXT("TakeAllField", "Take All Input Action") },
		{ SortInputAction, LOCTEXT("SortField", "Sort Input Action") }
	};

	bool bAnyActionSet = false;
	for (const FActionField& Field : ActionFields)
	{
		if (!Field.InputAction)
		{
			continue;
		}
		bAnyActionSet = true;
		if (Field.InputAction->ActionDescription.IsEmpty())
		{
			CompileLog.Warning(FText::Format(LOCTEXT("NamelessAction", "{0}, {1}, has no Description, so action bars show it without a name."),
				Field.FieldName, FText::FromString(Field.InputAction->GetName())));
		}
	}
	if (bAnyActionSet && !ModularUI::IsEnhancedInputSupportEnabled())
	{
		CompileLog.Warning(LOCTEXT("ActionsIgnored", "The inventory actions do nothing while Common UI's Enable Enhanced Input Support is off, in Project Settings > Game > Common Input Settings."));
	}

	// A press set to Default Action runs the first of Default Actions that can run for the item, so without any it does nothing.
	const EInventoryItemPress Presses[] =
	{
		InteractionStyle.LeftClick, InteractionStyle.RightClick, InteractionStyle.Accept, InteractionStyle.DoubleClick, InteractionStyle.LongPress
	};
	bool bAnyDefaultActionPress = false;
	bool bAnyItemMenuPress = ItemMenuInputAction != nullptr;
	for (const EInventoryItemPress Press : Presses)
	{
		bAnyDefaultActionPress |= Press == EInventoryItemPress::DefaultAction;
		bAnyItemMenuPress |= Press == EInventoryItemPress::OpenItemMenu;
	}
	if (bAnyDefaultActionPress && (!DefaultActions || DefaultActions->Actions.IsEmpty()))
	{
		CompileLog.Warning(LOCTEXT("NoDefaultActions", "Interaction Style sets a press to Default Action, but Default Actions has no actions, so that press does nothing. Give Default Actions an action set, such as one with Use, then Equip, or set the press to something else."));
	}
	if (bAnyItemMenuPress && !ItemMenuClass && !GetClass()->IsFunctionImplementedInScript(GET_FUNCTION_NAME_CHECKED(UInventoryScreenWidget, OnItemMenuRequested)))
	{
		CompileLog.Note(LOCTEXT("NoItemMenuClass", "Item Menu Class is empty, and On Item Menu Requested isn't used, so a press or a key that asks for an item's menu does nothing. Set Item Menu Class to an item menu, or open a menu of your own in On Item Menu Requested."));
	}

	// The keys that order by tags order nothing without them.
	if (SortSettings.Keys.Contains(EInventorySortKey::TagValue) && !SortSettings.ValueTag.IsValid())
	{
		CompileLog.Note(LOCTEXT("SortWithoutValueTag", "Sort Settings orders by Tag Value, but Value Tag is empty, so that key orders nothing. Give Value Tag the tag value to order by, such as a price or a weight."));
	}
	const bool bAnyOrderTag = SortSettings.TagOrder.ContainsByPredicate([](const FGameplayTag& Tag) { return Tag.IsValid(); });
	if (SortSettings.Keys.Contains(EInventorySortKey::TagOrder) && !bAnyOrderTag)
	{
		CompileLog.Note(LOCTEXT("SortWithoutTagOrder", "Sort Settings orders by Tag Order, but Tag Order has no tags, so that key orders nothing. List the item tags in the order their items go, such as weapons, then ammo."));
	}

#if WITH_EDITORONLY_DATA
	if (InteractionStyle.bKeepLastHoveredItem_DEPRECATED)
	{
		CompileLog.Warning(LOCTEXT("KeepLastHoveredItemGone", "Interaction Style's Keep Last Hovered Item was on, and it's gone: Always Show Highlight, in Project Settings > Plugins > Modular UI > Highlight, decides it for every menu now. On, the highlight stays on the last spot while the pointer crosses gaps and empty space, and shows as the screen opens; off, nothing is highlighted while the pointer is over nothing. Save the widget to stop this warning."));
	}
#endif
}
#endif

UInventoryItemMenuWidget* UInventoryScreenWidget::OpenItemMenu(FInventoryItemHandle Item, TSubclassOf<UInventoryItemMenuWidget> MenuClass)
{
	return OpenItemMenuWith(Item, MenuClass, [](UInventoryItemMenuWidget&) {});
}

UInventoryItemMenuWidget* UInventoryScreenWidget::OpenItemMenuWith(FInventoryItemHandle Item, TSubclassOf<UInventoryItemMenuWidget> MenuClass, TFunctionRef<void(UInventoryItemMenuWidget&)> InitMenu)
{
	// The last menu, if its close still shows, such as the one whose action opens this one, goes at once, so two never show. First of all, as
	// an action it kept for once it had closed runs now, and may change what can open.
	FinishItemMenu();

	const UInventoryItemMenuWidget* MenuDefaults = MenuClass ? GetDefault<UInventoryItemMenuWidget>(MenuClass) : nullptr;
	if (!MenuDefaults || !Item.IsSet() || IsClosing() || !IsInventoryShown() || !MenuDefaults->CanOpenFor(MakeActionContext(Item)))
	{
		return nullptr;
	}

	UInventoryItemMenuWidget* Opened = PushItemMenu(MenuClass, [this, Item, &InitMenu](UInventoryItemMenuWidget& Menu)
	{
		InitMenu(Menu);
		Menu.SetScreen(this);
		Menu.SetItem(Item, FindItemWidget(Item));
	});
	if (Opened)
	{
		Opened->OnDeactivated().RemoveAll(this);
		Opened->OnDeactivated().AddUObject(this, &ThisClass::HandleItemMenuDeactivated, TWeakObjectPtr<UInventoryItemMenuWidget>(Opened));

		// The new menu has selected its item: a selection the last menu left waiting to be let go mustn't take it away once the highlight shows.
		SelectionToClear = FInventoryItemHandle();
	}
	OpenedMenu = Opened;
	return Opened;
}

void UInventoryScreenWidget::FinishItemMenu()
{
	// Its closing isn't the end of the menus, so focus doesn't come back for it.
	UInventoryItemMenuWidget* Closing = OpenedMenu.Get();
	if (Closing && Closing->IsClosing())
	{
		Closing->OnDeactivated().RemoveAll(this);
		Closing->CloseMenuNow();
	}
}

void UInventoryScreenWidget::HandleItemMenuDeactivated(TWeakObjectPtr<UInventoryItemMenuWidget> Menu)
{
	UInventoryItemMenuWidget* Closed = Menu.Get();
	if (Closed)
	{
		Closed->OnDeactivated().RemoveAll(this);
	}

	// The menu leaves letting its item go to the screen, which hears of it closing, unless the player is choosing another item for it.
	UInventoryUISubsystem* Interaction = GetInteraction();
	const FInventoryItemHandle ClosedItem = Closed ? Closed->GetItem() : FInventoryItemHandle();
	const bool bLetsItemGo = Interaction && ClosedItem.IsSet() && !Interaction->IsChoosingItem() && Interaction->GetSelectedItem() == ClosedItem;
	if (!Closed || Closed != OpenedMenu.Get() || !IsActivated())
	{
		if (bLetsItemGo)
		{
			Interaction->SetSelectedItem(FInventoryItemHandle());
		}
		return;
	}

	// Focus comes back to the menu's item, for every input, as the screen takes input again: to its cell, or to the cell aimed at last if the
	// item went (Get Focus Return Target). With the pointer, Always Show Highlight decides whether the highlight shows there. With either
	// setting, the cell or item under the still pointer then takes the highlight, without a sound, as Modular UI moves it to the still pointer.
	const bool bFocusReturnsToItem = Interaction && !Interaction->IsHolding() && IsInventoryShown();
	if (bFocusReturnsToItem)
	{
		ReturnItem = ClosedItem;
	}

	// Common UI gives focus back a frame later. Where the highlight shows as focus comes back, with Always Show Highlight on, while the player
	// steps, or while the pointer rests on the item, the item stays selected until then, so Highlight When Selected keeps it lit rather than it
	// going dark for a frame or two in between. Otherwise it's let go now.
	if (bLetsItemGo)
	{
		if (ShouldKeepSelectionOf(ClosedItem, bFocusReturnsToItem))
		{
			SelectionToClear = ClosedItem;
			WatchKeptSelection();
		}
		else
		{
			Interaction->SetSelectedItem(FInventoryItemHandle());
		}
	}
}

bool UInventoryScreenWidget::ShouldKeepSelectionOf(FInventoryItemHandle Item, bool bFocusReturnsToItem) const
{
	const UInventoryUISubsystem* Interaction = GetInteraction();
	const UModularUICursorSubsystem* CursorSubsystem = UModularUICursorSubsystem::Get(GetOwningLocalPlayer());
	if (!Interaction || !CursorSubsystem)
	{
		return false;
	}

	// The pointer rests on the item when the item widget drawn under it, where a press would reach it, shows the item.
	const TOptional<FVector2D> CursorPosition = CursorSubsystem->IsPointing() ? CursorSubsystem->GetCursorPosition() : TOptional<FVector2D>();
	const UInventoryItemWidget* UnderPointer = CursorPosition.IsSet() ? FindItemWidgetAt(CursorPosition.GetValue()) : nullptr;
	const bool bPointerRestsOnItem = UnderPointer && UnderPointer->GetItem() == Item;
	return InventoryWidgets::KeepsSelectionUntilHighlightShows(bFocusReturnsToItem, GetDefault<UModularUISettings>()->bAlwaysShowHighlight,
		CursorSubsystem->IsStepping(), bPointerRestsOnItem, Interaction->IsHoveredItemHighlighted());
}

void UInventoryScreenWidget::WatchKeptSelection()
{
	StopWatchingKeptSelection();

	// The highlight showing on a spot lets the kept selection go, as Handle Highlight Shown Changed hears. Should it never show, such as as the
	// pointer leaves the item before focus is back, nothing is about to light the item, so what keeps the selection is asked again each
	// frame, and the selection is let go once nothing does. From the core ticker, which runs while the game is paused too.
	KeptSelectionHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float)
	{
		const UInventoryUISubsystem* Interaction = GetInteraction();
		const bool bFocusReturnsToItem = Interaction && !Interaction->IsHolding() && IsInventoryShown();
		if (SelectionToClear.IsSet() && ShouldKeepSelectionOf(SelectionToClear, bFocusReturnsToItem))
		{
			return true;
		}

		// Cleared first, as letting the selection go can run Blueprint that opens a menu, which may keep a selection of its own.
		KeptSelectionHandle = FTSTicker::FDelegateHandle();
		LetKeptSelectionGo();
		return false;
	}));
}

void UInventoryScreenWidget::StopWatchingKeptSelection()
{
	if (KeptSelectionHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(KeptSelectionHandle);
	}
	KeptSelectionHandle = FTSTicker::FDelegateHandle();
}

void UInventoryScreenWidget::LetKeptSelectionGo()
{
	// Unless the player has chosen the item for something since.
	UInventoryUISubsystem* Interaction = GetInteraction();
	const FInventoryItemHandle Kept = SelectionToClear;
	SelectionToClear = FInventoryItemHandle();
	if (Interaction && Kept.IsSet() && !Interaction->IsChoosingItem() && Interaction->GetSelectedItem() == Kept)
	{
		Interaction->SetSelectedItem(FInventoryItemHandle());
	}
}

UInventoryItemMenuWidget* UInventoryScreenWidget::PushItemMenu(TSubclassOf<UInventoryItemMenuWidget> MenuClass, TFunctionRef<void(UInventoryItemMenuWidget&)> InitMenu)
{
	if (ItemMenuLayer.IsValid())
	{
		UModularUISubsystem* UI = UModularUISubsystem::Get(GetOwningLocalPlayer());
		if (UInventoryItemMenuWidget* Pushed = UI ? UI->PushWidgetToLayer<UInventoryItemMenuWidget>(ItemMenuLayer, MenuClass.Get(), InitMenu) : nullptr)
		{
			return Pushed;
		}
	}
	if (!ItemMenuStack)
	{
		UE_LOG(LogInventory, Warning, TEXT("[Inventory UI] %s: nowhere to open %s. Set Item Menu Layer to a Modular UI layer, or add a Common Activatable Widget Stack named ItemMenuStack."),
			*GetPathNameSafe(this), *GetNameSafe(MenuClass));
		return nullptr;
	}
	return ItemMenuStack->AddWidget<UInventoryItemMenuWidget>(MenuClass.Get(), InitMenu);
}

void UInventoryScreenWidget::SetInventoryShown(bool bShown)
{
	if (bShown == bInventoryShown)
	{
		return;
	}

	bInventoryShown = bShown;
	if (!IsActivated())
	{
		return;
	}

	UInventoryUISubsystem* Interaction = GetInteraction();
	if (Interaction && !bShown)
	{
		// Where the highlight is on the page left is kept, for when the page shows again. Nothing else carries over: what was held goes back,
		// with Put Back, as it does as the screen closes, and the hint goes with the items.
		KeepPageHighlight();
		Interaction->CancelHold();
		Interaction->ClearInteraction();
		ClearHighlightedDescription(this, /*bEvenIfKept*/ true);

		// Focus left on a cell of a page that isn't shown counts for nothing, so that cell stops showing the highlight.
		if (UInventoryCellWidget* Left = Cast<UInventoryCellWidget>(ModularUI::FindFocusedWidgetIn(*this, GetOwningLocalPlayer())))
		{
			Left->RefreshHighlight();
		}
	}
	if (bShown)
	{
		LoadPageHighlight(GetOpenPage());
	}
	RefreshActions();
	RefreshDescription();
	if (bShown)
	{
		ReturnToItems();
	}
}

bool UInventoryScreenWidget::IsCellShown(const UInventoryCellWidget& Cell) const
{
	return IsActivated() && bInventoryShown && IsOnOpenPage(Cell);
}

void UInventoryScreenWidget::ReturnToItems()
{
	// Once the items are drawn: a page just switched to may not be yet, however long its switcher takes, and a cell can't take focus until it
	// is. A tab list asks this screen where to focus a page showing the items too (Get Page Focus Target), so both give focus to the same cell.
	UWidget* Target = GetFocusReturnTarget();
	if (!Target)
	{
		return;
	}

	CallWhenDrawn(Target, [this](UWidget&)
	{
		if (!IsInventoryShown())
		{
			return;
		}

		// Worked out again now that it's drawn. The game puts the highlight there, so it plays no sound, and it shows while the player steps
		// with the keys or a gamepad, or with Always Show Highlight. A cell that kept focus while its page was away gets no focus event, so it's
		// told to show the highlight again.
		UWidget* ReturnTo = GetFocusReturnTarget();
		if (!ReturnTo)
		{
			return;
		}
		ReturnTo->SetFocus();
		if (UInventoryCellWidget* Cell = Cast<UInventoryCellWidget>(ReturnTo))
		{
			Cell->RestoreHighlight();
		}
	}, ModularUI::PageDrawnTimeout);
}

void UInventoryScreenWidget::KeepPageHighlight()
{
	// The spot the highlight is on, by the cell aimed at last: the item there, the one hovered, or else the empty spot.
	if (!ShownItemsPage.IsSet())
	{
		return;
	}
	const UInventoryUISubsystem* Interaction = GetInteraction();
	const UInventorySubsystem* Inventory = UInventorySubsystem::Get(this);
	const FInventoryItemHandle Hovered = Interaction ? Interaction->GetHoveredItem() : FInventoryItemHandle();
	FHighlightSpot& Kept = PageHighlights.FindOrAdd(ShownItemsPage.GetValue());
	Kept.Container = LastAimedContainer;
	Kept.Placement = LastAimedPlacement;
	Kept.Item = Inventory && Inventory->IsValidItem(Hovered) ? Hovered
		: Inventory && LastAimedContainer.IsSet() ? Inventory->GetItemAt(LastAimedContainer, LastAimedPlacement) : FInventoryItemHandle();
	ShownItemsPage.Reset();
}

void UInventoryScreenWidget::LoadPageHighlight(int32 PageIndex)
{
	// Back where the highlight was on the page: on its item, wherever it is now, or else on the spot.
	ShownItemsPage = PageIndex;
	const FHighlightSpot* Kept = PageHighlights.Find(PageIndex);
	LastAimedContainer = Kept ? Kept->Container : FInventoryContainerHandle();
	LastAimedPlacement = Kept ? Kept->Placement : FInventoryPlacement();
	ReturnItem = Kept ? Kept->Item : FInventoryItemHandle();
}

void UInventoryScreenWidget::ApplyHighlightStart()
{
	// As the screen opens, the highlight starts on the spot kept for the page that opens, as Start On Last Highlight says, while that spot is
	// still there on the page: its item wherever it is now, or the empty spot. Else on the first cell.
	LastAimedContainer = FInventoryContainerHandle();
	LastAimedPlacement = FInventoryPlacement();
	ReturnItem = FInventoryItemHandle();
	const UInventorySubsystem* Inventory = UInventorySubsystem::Get(this);
	const FHighlightSpot* Kept = ShownItemsPage.IsSet() ? PageHighlights.Find(ShownItemsPage.GetValue()) : nullptr;
	if (!Kept || !Inventory)
	{
		return;
	}

	const bool bLastWasItem = Kept->Item.IsSet();
	const bool bLastShown = bLastWasItem
		? Inventory->IsValidItem(Kept->Item) && FindShownCell(Inventory->GetItemContainer(Kept->Item), Inventory->GetItemPlacement(Kept->Item)) != nullptr
		: Kept->Container.IsSet() && FindShownCell(Kept->Container, Kept->Placement) != nullptr;
	switch (InventoryWidgets::GetHighlightStart(bStartOnLastHighlight, bLastWasItem, bLastShown))
	{
	case InventoryWidgets::EInventoryHighlightStart::LastItem:
		// By the cell it was highlighted by, while that's still one of its cells.
		ReturnItem = Kept->Item;
		LastAimedContainer = Kept->Container;
		LastAimedPlacement = Kept->Placement;
		break;
	case InventoryWidgets::EInventoryHighlightStart::LastSpot:
		LastAimedContainer = Kept->Container;
		LastAimedPlacement = Kept->Placement;
		break;
	case InventoryWidgets::EInventoryHighlightStart::FirstCell:
		break;
	}
}

// Pages
void UInventoryScreenWidget::OpenPage(int32 PageIndex)
{
	const bool bOpenedByTab = TabList && TabList->OpenTabAtIndex(PageIndex, /*bSuppressClickFeedback*/ true);
	if (!bOpenedByTab && Pages)
	{
		Pages->SetActiveWidgetIndex(PageIndex);
	}
	ShowItemsOfPage(GetOpenPage());
}

int32 UInventoryScreenWidget::GetOpenPage() const
{
	const int32 OpenTab = TabList ? TabList->GetOpenTabIndex() : INDEX_NONE;
	if (OpenTab != INDEX_NONE)
	{
		return OpenTab;
	}
	return Pages ? Pages->GetActiveWidgetIndex() : INDEX_NONE;
}

void UInventoryScreenWidget::SetStartPage(int32 PageIndex)
{
	if (IsActivated())
	{
		OpenPage(PageIndex == INDEX_NONE ? OpeningPage : PageIndex);
		return;
	}
	StartPage = PageIndex;
}

void UInventoryScreenWidget::SetStartTab(FName TabId)
{
	const int32 PageIndex = TabList ? TabList->GetTabIndexOf(TabId) : INDEX_NONE;
	if (PageIndex == INDEX_NONE)
	{
		UE_LOG(LogInventory, Warning, TEXT("[Inventory UI] %s: no tab %s in Tab List to open on."), *GetPathNameSafe(this), *TabId.ToString());
		return;
	}
	SetStartPage(PageIndex);
}

bool UInventoryScreenWidget::IsItemsPageOpen() const
{
	return DoesPageShowItems(GetOpenPage());
}

bool UInventoryScreenWidget::DoesPageShowItems(int32 PageIndex) const
{
	UWidget* Page = Pages && PageIndex != INDEX_NONE ? Pages->GetWidgetAtIndex(PageIndex) : nullptr;
	if (!Pages || PageIndex == INDEX_NONE)
	{
		return true;
	}
	return Page && ShowsItems(*Page);
}

void UInventoryScreenWidget::HandleTabSelected(FName TabId)
{
	// Left at once, so what was held is put back. Shown again once the page is drawn, as Return To Items waits for it.
	ShowItemsOfPage(TabList ? TabList->GetTabIndexOf(TabId) : INDEX_NONE);
}

void UInventoryScreenWidget::ShowItemsOfPage(int32 PageIndex)
{
	// Each page that shows items keeps its own highlight: going from one to another, the items are left, keeping where the highlight was on
	// the first, and shown again, where it was on the second.
	const bool bShowsItems = DoesPageShowItems(PageIndex);
	if (bShowsItems && bInventoryShown && IsActivated() && ShownItemsPage.IsSet() && ShownItemsPage.GetValue() != PageIndex)
	{
		SetInventoryShown(false);
	}
	SetInventoryShown(bShowsItems);
}

bool UInventoryScreenWidget::IsOnOpenPage(const UWidget& Widget) const
{
	// Outside Pages, a widget is always shown with the screen. Inside, only inside the page Pages shows.
	if (!Pages)
	{
		return true;
	}
	const UWidget* Current = &Widget;
	for (const UWidget* Enclosing = ModularUI::GetEnclosingWidget(*Current); Enclosing; Current = Enclosing, Enclosing = ModularUI::GetEnclosingWidget(*Current))
	{
		if (Enclosing == Pages.Get())
		{
			return Current == Pages->GetActiveWidget();
		}
	}
	return true;
}

UInventoryCellWidget* UInventoryScreenWidget::FindShownCell(FInventoryContainerHandle Container, const FInventoryPlacement& Placement) const
{
	if (!Container.IsSet())
	{
		return nullptr;
	}
	UInventoryCellWidget* Cell = FindCellWidgetIn(*this, Container, Placement, [this](const UWidget& Widget) { return IsOnOpenPage(Widget); });
	return Cell && Cell->IsVisible() && Cell->GetIsEnabled() ? Cell : nullptr;
}

UInventoryCellWidget* UInventoryScreenWidget::FindFirstCell() const
{
	// Main Grid's first cell, while it's on the page shown, else the first cell there that can take the highlight.
	UInventoryCellWidget* First = MainGrid && IsOnOpenPage(*MainGrid) ? MainGrid->GetCellWidget(FIntPoint::ZeroValue) : nullptr;
	if (First && First->IsVisible() && First->GetIsEnabled())
	{
		return First;
	}
	First = nullptr;
	ForEachCellWidgetIn(*this, [this, &First](UInventoryCellWidget& Cell)
	{
		if (!First && Cell.IsVisible() && Cell.GetIsEnabled() && IsOnOpenPage(Cell))
		{
			First = &Cell;
		}
	});
	return First;
}

void UInventoryScreenWidget::SetTransferContainer(FInventoryContainerHandle Container)
{
	TransferContainer = Container;

	UInventoryUISubsystem* Interaction = GetInteraction();
	if (Interaction && IsActivated())
	{
		Interaction->SetTransferContainer(Container);
		RefreshActions();
	}
}

UInventoryItemWidget* UInventoryScreenWidget::FindItemWidget(FInventoryItemHandle Item) const
{
	return Item.IsSet() ? FindItemWidgetIn(*this, Item, [this](const UWidget& Widget) { return IsOnOpenPage(Widget); }) : nullptr;
}

UInventoryItemWidget* UInventoryScreenWidget::FindItemWidgetAt(const FVector2D& ScreenPosition) const
{
	UInventoryItemWidget* Found = nullptr;
	ForEachItemWidgetIn(*this, [&Found, &ScreenPosition](UInventoryItemWidget& ItemWidget)
	{
		if (!Found && IsPressableAt(ItemWidget, ScreenPosition))
		{
			Found = &ItemWidget;
		}
	});
	return Found;
}

// Mouse: clicks and the wheel that nothing on the screen used come here. A press the screen answers keeps focus on the highlight, rather than
// Slate giving it to the game viewport.
FReply UInventoryScreenWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	return HandleHeldRightClick(InMouseEvent) ? KeepFocusThroughPress(FReply::Handled(), InMouseEvent) : Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

FReply UInventoryScreenWidget::NativeOnMouseButtonDoubleClick(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	// The second of two quick right-clicks comes as a double-click, and does what the first did.
	return HandleHeldRightClick(InMouseEvent) ? KeepFocusThroughPress(FReply::Handled(), InMouseEvent)
		: Super::NativeOnMouseButtonDoubleClick(InGeometry, InMouseEvent);
}

bool UInventoryScreenWidget::HandleHeldRightClick(const FPointerEvent& InMouseEvent)
{
	UInventoryUISubsystem* Interaction = GetInteraction();
	if (InMouseEvent.GetEffectingButton() != EKeys::RightMouseButton || !Interaction || !Interaction->IsHolding())
	{
		return false;
	}

	switch (Interaction->GetStyle().HeldRightClick)
	{
	case EInventoryHeldRightClick::PutBack:
		Interaction->CancelHold();
		return true;
	case EInventoryHeldRightClick::Rotate:
		Interaction->RotateHeld();
		return true;
	case EInventoryHeldRightClick::AsUsual:
		break;
	}
	return false;
}

// During a mouse drag, Slate passes no press to any widget, so Modular UI offers the press of another button here instead, and keeps its release
// from ending the drag. A right-click does what it would without the drag. The UI subsystem ends the drag at the end of the frame once nothing
// it carries is held: after Put Back, and with As Usual, after an item menu opens, as the menu puts the held item back, or after Pick Up puts
// the held item down. Rotate, a put-down that's refused and a quick slot emptied leave the drag going.
bool UInventoryScreenWidget::NativeOnPressDuringDrag(const FPointerEvent& Press)
{
	if (HandleHeldRightClick(Press) || RightClickUnderPointer(Press))
	{
		return true;
	}
	return Super::NativeOnPressDuringDrag(Press);
}

bool UInventoryScreenWidget::RightClickUnderPointer(const FPointerEvent& Press)
{
	const TSharedPtr<SWidget> Self = GetCachedWidget();
	if (Press.GetEffectingButton() != EKeys::RightMouseButton || !Self || !FSlateApplication::IsInitialized())
	{
		return false;
	}

	FSlateApplication& SlateApp = FSlateApplication::Get();
	const FWidgetPath Path = SlateApp.LocateWindowUnderMouse(FVector2D(Press.GetScreenSpacePosition()), SlateApp.GetInteractiveTopLevelWindows(),
		/*bIgnoreEnabledStatus*/ false, static_cast<int32>(Press.GetUserIndex()));
	if (!Path.ContainsWidget(Self.Get()))
	{
		return false;
	}

	// From the widget under the pointer out to the screen. A quick slot's own item widget takes no clicks, so it's never on the path.
	static const FName ObjectWidgetType(TEXT("SObjectWidget"));
	for (int32 Index = Path.Widgets.Num() - 1; Index >= 0; --Index)
	{
		const TSharedRef<SWidget>& SlateWidget = Path.Widgets[Index].Widget;
		if (&SlateWidget.Get() == Self.Get())
		{
			break;
		}
		UUserWidget* Widget = SlateWidget->GetType() == ObjectWidgetType ? StaticCastSharedRef<SObjectWidget>(SlateWidget)->GetWidgetObject() : nullptr;
		if (UInventoryShortcutButton* Shortcut = Cast<UInventoryShortcutButton>(Widget))
		{
			if (Shortcut->RightClick())
			{
				return true;
			}
		}
		else if (UInventoryItemWidget* ItemWidget = Cast<UInventoryItemWidget>(Widget))
		{
			// The screen may open a menu as the item asks for one, so nothing on the path is touched after.
			if (ItemWidget->RightClick(Press))
			{
				return true;
			}
		}
	}
	return false;
}

FReply UInventoryScreenWidget::NativeOnMouseWheel(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	UInventoryUISubsystem* Interaction = GetInteraction();
	if (Interaction && Interaction->IsHolding() && Interaction->GetStyle().bWheelRotatesHeld && InMouseEvent.GetWheelDelta() != 0.0f)
	{
		// A turn that can't happen answers once for the spot the held item is aimed at, not for every notch of the wheel.
		const FHighlightSpot Aimed = { Interaction->GetHeldItem(), Interaction->GetTargetContainer(), Interaction->GetTargetPlacement() };
		const bool bRefusedHere = WheelRefusal.IsSet() && WheelRefusal->Item == Aimed.Item && WheelRefusal->Container == Aimed.Container
			&& WheelRefusal->Placement == Aimed.Placement;
		if (Interaction->CanRotateHeld())
		{
			WheelRefusal.Reset();
			Interaction->RotateHeld();
		}
		else if (!bRefusedHere)
		{
			WheelRefusal = Aimed;
			Interaction->RotateHeld();
		}
		return FReply::Handled();
	}
	return Super::NativeOnMouseWheel(InGeometry, InMouseEvent);
}

void UInventoryScreenWidget::NativeOnActivated()
{
	Super::NativeOnActivated();

	if (UInventoryUISubsystem* Interaction = GetInteraction())
	{
		// The interaction is this screen's from here, whatever another screen, whose close may still show, had highlighted or chosen.
		Interaction->BeginInteraction(*this);
		PreviousStyle = Interaction->GetStyle();
		Interaction->SetStyle(InteractionStyle);
		Interaction->SetTransferContainer(TransferContainer);

		Interaction->OnItemMenuRequested.AddUniqueDynamic(this, &ThisClass::HandleItemMenuRequested);
		Interaction->OnDefaultActionRequested.AddUniqueDynamic(this, &ThisClass::HandleDefaultActionRequested);
		Interaction->OnHeldItemChanged.AddUniqueDynamic(this, &ThisClass::HandleInteractionChanged);
		Interaction->OnTargetChanged.AddUniqueDynamic(this, &ThisClass::HandleInteractionChanged);
		Interaction->OnHoveredItemChanged.AddUniqueDynamic(this, &ThisClass::HandleHoveredItemChanged);
		Interaction->OnSelectedItemChanged.AddUniqueDynamic(this, &ThisClass::HandleSelectedItemChanged);
		Interaction->OnHoldEvent.AddUniqueDynamic(this, &ThisClass::HandleHoldEvent);
		Interaction->OnHighlightMoved.AddUObject(this, &ThisClass::HandleHighlightMoved);
		Interaction->OnHoveredItemHighlightChanged.AddUObject(this, &ThisClass::HandleHighlightShownChanged);
	}
	if (UCommonInputSubsystem* Input = UCommonInputSubsystem::Get(GetOwningLocalPlayer()))
	{
		Input->OnInputMethodChangedNative.AddUObject(this, &ThisClass::HandleInputMethodChanged);
	}

	// The screen opens on Opening Page, whichever page it closed on, or on the page asked for. At once: the screen's own open brings it in.
	const int32 OpenOn = StartPage != INDEX_NONE ? StartPage : OpeningPage;
	StartPage = INDEX_NONE;
	if (Pages || TabList)
	{
		UModularPageSwitcher* PageSwitcher = Cast<UModularPageSwitcher>(Pages);
		const bool bPageTransitions = PageSwitcher && PageSwitcher->ArePageTransitionsEnabled();
		if (PageSwitcher)
		{
			PageSwitcher->SetPageTransitionsEnabled(false);
		}
		OpenPage(OpenOn);
		if (PageSwitcher)
		{
			PageSwitcher->SetPageTransitionsEnabled(bPageTransitions);
		}
	}
	// The highlight starts where Start On Last Highlight says, for every input. Common UI and Modular UI give it focus from Get Desired Focus
	// Target, and Return To Items does once it's drawn, should either have been sooner: the game puts it there, so it plays no sound, and it
	// shows at once while the player steps, and with Always Show Highlight for the mouse too.
	HighlightSpot = FHighlightSpot();
	bHighlightSpotShown = false;
	LastHeldStep = InventoryWidgets::FInventoryHeldStep();
	WheelRefusal.Reset();
	if (IsInventoryShown())
	{
		ShownItemsPage = GetOpenPage();
		ApplyHighlightStart();

		// Where the highlight starts is where it is, for its sounds, so the player's first move plays one only as it reaches another spot, while
		// the start shows the highlight. While it doesn't yet, such as for the mouse with Always Show Highlight off, the pointer moving onto it
		// plays one.
		if (const UInventoryCellWidget* Start = Cast<UInventoryCellWidget>(GetFocusReturnTarget()))
		{
			const UInventoryUISubsystem* Interaction = GetInteraction();
			HighlightSpot = { Start->GetItem(), Start->GetContainer(), Start->GetPlacement() };
			bHighlightSpotShown = Interaction && Interaction->IsHoveredItemHighlighted();
		}
		ReturnToItems();
	}
	RefreshActions();
	RefreshDescription();
}

void UInventoryScreenWidget::NativeOnDeactivated()
{
	// Closed at once, or covered: an action an item menu kept for once it had closed still belongs to this screen, so it runs before anything ends.
	FinishItemMenu();

	if (UInventoryUISubsystem* Interaction = GetInteraction())
	{
		Interaction->OnItemMenuRequested.RemoveDynamic(this, &ThisClass::HandleItemMenuRequested);
		Interaction->OnDefaultActionRequested.RemoveDynamic(this, &ThisClass::HandleDefaultActionRequested);
		Interaction->OnHeldItemChanged.RemoveDynamic(this, &ThisClass::HandleInteractionChanged);
		Interaction->OnTargetChanged.RemoveDynamic(this, &ThisClass::HandleInteractionChanged);
		Interaction->OnHoveredItemChanged.RemoveDynamic(this, &ThisClass::HandleHoveredItemChanged);
		Interaction->OnSelectedItemChanged.RemoveDynamic(this, &ThisClass::HandleSelectedItemChanged);
		Interaction->OnHoldEvent.RemoveDynamic(this, &ThisClass::HandleHoldEvent);
		Interaction->OnHighlightMoved.RemoveAll(this);
		Interaction->OnHoveredItemHighlightChanged.RemoveAll(this);

		// Where the highlight is, for Start On Last Highlight. Closed on another page, the items were left already, keeping the spot then.
		if (IsInventoryShown())
		{
			KeepPageHighlight();
		}

		// What's left to see of its close keeps the item the highlight was on, and what a details panel says of it, until that's over (Native On
		// Closed). Put aside under another widget, or closed at once, they go now.
		if (!IsClosing())
		{
			Interaction->EndInteraction(*this);
		}
		Interaction->SetStyle(PreviousStyle);
		Interaction->SetTransferContainer(FInventoryContainerHandle());
	}
	if (UCommonInputSubsystem* Input = UCommonInputSubsystem::Get(GetOwningLocalPlayer()))
	{
		Input->OnInputMethodChangedNative.RemoveAll(this);
	}

	// Common UI reuses closed screens, so a chest's container and the last cell aimed at mustn't carry over to the next opening, nor where the
	// highlight was on the pages, unless Start On Last Highlight starts there. Neither does what Description Text said, which the base forgets.
	// The item menu closes with the screen, which gives focus back to nothing.
	TransferContainer = FInventoryContainerHandle();
	LastAimedContainer = FInventoryContainerHandle();
	LastAimedPlacement = FInventoryPlacement();
	ReturnItem = FInventoryItemHandle();
	SelectionToClear = FInventoryItemHandle();
	StopWatchingKeptSelection();
	ShownItemsPage.Reset();
	if (!bStartOnLastHighlight)
	{
		PageHighlights.Reset();
	}
	if (UInventoryItemMenuWidget* Menu = OpenedMenu.Get())
	{
		Menu->OnDeactivated().RemoveAll(this);
	}
	OpenedMenu.Reset();

	Super::NativeOnDeactivated();
}

bool UInventoryScreenWidget::NativeOnHandleBackAction()
{
	UInventoryUISubsystem* Interaction = GetInteraction();
	if (Interaction && Interaction->IsChoosingItem())
	{
		Interaction->CancelChoosingItem();
		return true;
	}
	if (Interaction && Interaction->IsHolding())
	{
		Interaction->CancelHold();
		return true;
	}
	return Super::NativeOnHandleBackAction();
}

void UInventoryScreenWidget::NativeOnCloseStarted()
{
	Super::NativeOnCloseStarted();

	// Closing cancels a move: the held item goes back as the close starts, with Put Back, as Back would put it, so nothing follows the pointer
	// while the screen goes. Even one that an item menu only picks up once it has closed.
	FinishItemMenu();
	if (UInventoryUISubsystem* Interaction = GetInteraction())
	{
		Interaction->CancelHold();
	}
}

void UInventoryScreenWidget::NativeOnClosed()
{
	// Nothing of it shows any more, so its interaction goes, unless another screen has begun its own meanwhile.
	if (UInventoryUISubsystem* Interaction = GetInteraction())
	{
		Interaction->EndInteraction(*this);
	}

	Super::NativeOnClosed();
}

UWidget* UInventoryScreenWidget::FindFocusTarget() const
{
	// Pages without items start, and come back to where focus was on them, as any widget does.
	if (!IsInventoryShown())
	{
		return Super::FindFocusTarget();
	}

	// What the Blueprint says, then where the highlight is, or comes back to, so the focus Common UI gives as the screen opens or shows again,
	// and the focus Modular UI gives back, land on the same spot. The item to come back to decides here, not the widget that had focus last.
	if (UWidget* Target = GetBlueprintFocusTarget())
	{
		return Target;
	}
	return GetFocusReturnTarget();
}

UWidget* UInventoryScreenWidget::GetFocusReturnTarget() const
{
	// Pages without items keep where focus was on them, as any widget does.
	if (!IsInventoryShown())
	{
		return Super::GetFocusReturnTarget();
	}

	// While an item is held, where it's aimed: the held item, drawn where it would land, is the highlight.
	const UInventoryUISubsystem* Interaction = GetInteraction();
	if (Interaction && Interaction->IsHolding())
	{
		if (UInventoryCellWidget* Aimed = FindShownCell(Interaction->GetTargetContainer(), Interaction->GetTargetPlacement()))
		{
			return Aimed;
		}
	}

	// The item to come back to, such as the one whose menu just closed, else the item highlighted, by the cell of it aimed at last when that's
	// one of its cells, or else its first. Then the spot aimed at last, such as an empty cell, rather than the first cell.
	const UInventorySubsystem* Inventory = UInventorySubsystem::Get(this);
	UInventoryCellWidget* LastAimed = FindShownCell(LastAimedContainer, LastAimedPlacement);
	const FInventoryItemHandle Hovered = Interaction && !Interaction->IsHolding() ? Interaction->GetHoveredItem() : FInventoryItemHandle();
	for (const FInventoryItemHandle& Item : { ReturnItem, Hovered })
	{
		if (!Inventory || !Inventory->IsValidItem(Item))
		{
			continue;
		}
		if (LastAimed && LastAimed->GetItem() == Item)
		{
			return LastAimed;
		}
		if (UInventoryCellWidget* ItemCell = FindShownCell(Inventory->GetItemContainer(Item), Inventory->GetItemPlacement(Item)))
		{
			return ItemCell;
		}
	}
	return LastAimed ? LastAimed : FindFirstCell();
}

UWidget* UInventoryScreenWidget::GetPageFocusTarget(const UWidget& Page) const
{
	// A page showing the items comes back to where the highlight was on it.
	const bool bShownPage = !Pages || &Page == Pages->GetActiveWidget();
	return IsInventoryShown() && bShownPage ? GetFocusReturnTarget() : nullptr;
}

void UInventoryScreenWidget::AimAtStart()
{
	const UInventoryUISubsystem* Interaction = GetInteraction();
	if (Interaction && !Interaction->IsHolding() && IsActivated() && IsInventoryShown())
	{
		ReturnToItems();
	}
}

UInventoryUISubsystem* UInventoryScreenWidget::GetInteraction() const
{
	return UInventoryUISubsystem::Get(GetOwningLocalPlayer());
}

// Item menus
void UInventoryScreenWidget::HandleItemMenuRequested(FInventoryItemHandle Item)
{
	const UInventoryUISubsystem* Interaction = GetInteraction();
	if (Interaction && !Interaction->IsChoosingItem() && IsInventoryShown())
	{
		if (ItemMenuClass)
		{
			OpenItemMenu(Item, ItemMenuClass);
		}
		NativeOnItemMenuRequested(Item);
		OnItemMenuRequested(Item);
	}
}

// Actions
void UInventoryScreenWidget::RefreshActions()
{
	// Nothing on a closed screen works, whatever is bound, and what's left to see of its close keeps its action bar as it was.
	if (IsClosing())
	{
		return;
	}

	// By Item, each item action follows the item the highlight is on, or the one held. By Mode, what's bound changes only as the player starts or
	// stops holding or choosing an item, so action bars, which rebuild each time it changes, stay still as the highlight moves, and an action
	// pressed where it doesn't apply answers with Can't Place. By Target, no longer offered, is By Item.
	const UInventoryUISubsystem* Interaction = GetInteraction();
	const bool bUsable = Interaction && IsInventoryShown();
	const bool bHolding = bUsable && Interaction->IsHolding();
	const bool bBrowsing = bUsable && !bHolding && !Interaction->IsChoosingItem();
	const bool bFollowsAim = ActionAvailability != EInventoryActionAvailability::ByMode;
	const UInventorySubsystem* Inventory = UInventorySubsystem::Get(this);
	const FInventoryItemHandle Hovered = Interaction ? Interaction->GetHoveredItem() : FInventoryItemHandle();

	// Accept goes to the highlighted cell, the one with focus, with every input, so with a gamepad Confirm is only shown. With the mouse and
	// keyboard, Confirm also acts on the hovered item, the highlight's, should Accept reach the screen rather than a cell. Which of the two is
	// bound changes only with the input method. Neither while the items aren't shown, such as on a page without them. Both are Accept, which
	// Common UI binds once per widget, so the one that goes is unbound before the other is bound, as the input method changes.
	const UCommonInputSubsystem* Input = UCommonInputSubsystem::Get(GetOwningLocalPlayer());
	const bool bMouse = Input && Input->GetCurrentInputType() == ECommonInputType::MouseAndKeyboard;
	const bool bCanActivate = bUsable && (!bFollowsAim || Interaction->CanActivateAimed());
	if (bMouse)
	{
		SetConfirmShown(false);
		SetConfirmBound(bCanActivate);
	}
	else
	{
		SetConfirmBound(false);
		SetConfirmShown(bCanActivate);
	}

	// Whether Confirm shows in action bars: bound only to show it, or bound to act and shown, as it is with a Confirm Display Name.
	const TSharedPtr<FUIActionBinding> ConfirmBinding = ConfirmHandle.IsValid() ? FUIActionBinding::FindBinding(ConfirmHandle) : TSharedPtr<FUIActionBinding>();
	const bool bConfirmShown = ConfirmShownHandle.IsValid() || (ConfirmBinding.IsValid() && ConfirmBinding->bDisplayInActionBar);

	// While an item is held, Back puts it back, named for that in action bars.
	RefreshBackBinding(bHolding);

	// While an item is held, Move still puts it down, but action bars show it only while Confirm doesn't show, as both do the same.
	const bool bCanMove = bFollowsAim ? bUsable && Interaction->CanPickUpOrPlace() : bBrowsing || bHolding;
	SetActionBound(MoveHandle, MoveInputAction, bCanMove, FSimpleDelegate::CreateUObject(this, &ThisClass::HandleMoveAction), !(bHolding && bConfirmShown));

	const bool bCanOpenItemMenu = bBrowsing && (!bFollowsAim || (Inventory && Inventory->IsValidItem(Hovered)));
	SetActionBound(ItemMenuHandle, ItemMenuInputAction, bCanOpenItemMenu, FSimpleDelegate::CreateUObject(this, &ThisClass::HandleItemMenuAction));

	// By Item, while the held item is one that turns, wherever it's aimed, as a turn that can't happen there answers by itself; By Mode, for every
	// held item.
	const bool bCanRotate = bHolding && (!bFollowsAim || Interaction->CanEverRotateHeld());
	SetActionBound(RotateHandle, RotateInputAction, bCanRotate, FSimpleDelegate::CreateUObject(this, &ThisClass::HandleRotateAction));

	// Browsing, as Split While Browsing says for the input method in use, so on a gamepad it shows in action bars for players to find.
	const bool bCanSplitHeld = bHolding && (!bFollowsAim || Interaction->CanSplitHeld());
	const bool bCanSplitBrowsing = bBrowsing && CanSplitWhileBrowsing() && (!bFollowsAim || Interaction->CanSplitHovered());
	SetActionBound(SplitHandle, SplitInputAction, bCanSplitHeld || bCanSplitBrowsing, FSimpleDelegate::CreateUObject(this, &ThisClass::HandleSplitAction));

	// Taking everything and sorting end a move, so they're only for browsing, as a held item would be put back or dropped first.
	const bool bCanTransfer = bBrowsing && (bFollowsAim ? Interaction->CanTransferItem(Hovered) : TransferContainer.IsSet());
	SetActionBound(TransferHandle, TransferInputAction, bCanTransfer, FSimpleDelegate::CreateUObject(this, &ThisClass::HandleTransferAction));
	SetActionBound(TakeAllHandle, TakeAllInputAction, bBrowsing && Interaction->CanTakeAll(), FSimpleDelegate::CreateUObject(this, &ThisClass::HandleTakeAllAction));
	SetActionBound(SortHandle, SortInputAction, bBrowsing && GetSortContainer().IsSet(), FSimpleDelegate::CreateUObject(this, &ThisClass::HandleSortAction));

	// While an item is held, the tab keys turn it instead of changing pages, whichever item it is, so they never change pages mid-move. Next
	// Tab's key shows as Rotate while the held item can turn, unless Rotate Input Action's own prompt shows already.
	if (TabList)
	{
		const bool bTurnHeld = bTabKeysRotateHeldItem && bHolding;
		const bool bShowTabRotate = bTurnHeld && Interaction->CanEverRotateHeld() && !RotateHandle.IsValid();
		const FSimpleDelegate Rotate = FSimpleDelegate::CreateUObject(this, &ThisClass::HandleRotateAction);
		TabList->SetListeningForInput(!bTurnHeld);
		SetActionBound(PreviousTabRotateHandle, TabList->GetPreviousTabEnhancedInputAction(), bTurnHeld, Rotate, /*bShouldDisplayInActionBar*/ false);
		SetActionBound(NextTabRotateHandle, TabList->GetNextTabEnhancedInputAction(), bTurnHeld, Rotate, bShowTabRotate, LOCTEXT("TabKeysRotate", "Rotate"));
	}
}

void UInventoryScreenWidget::SetActionBound(FUIActionBindingHandle& Handle, const UInputAction* InputAction, bool bBound, const FSimpleDelegate& Handler,
	bool bShouldDisplayInActionBar, const FText& DisplayName)
{
	// A binding whose name, or whether it shows, should change is bound again rather than changed in place: an action bar that keeps the button
	// of an action it shows, as a Modular Bound Action Bar does, gives the button its binding again only for a new binding, so a name changed in
	// place wouldn't show there. A widget that shows every action it binds (Display In Action Bar) shows it either way.
	if (bBound && Handle.IsValid())
	{
		const TSharedPtr<FUIActionBinding> Binding = FUIActionBinding::FindBinding(Handle);
		const bool bShown = bShouldDisplayInActionBar || bDisplayInActionBar;
		const FText WantedName = !DisplayName.IsEmpty() ? DisplayName : InputAction ? InputAction->ActionDescription : FText::GetEmpty();
		const bool bNamed = WantedName.IsEmpty() || Handle.GetDisplayName().EqualTo(WantedName);
		if (!Binding || Binding->bDisplayInActionBar != bShown || !bNamed)
		{
			Handle.Unregister();
			Handle = FUIActionBindingHandle();
		}
	}

	if (bBound && !Handle.IsValid() && InputAction)
	{
		// Through Modular UI, so one with a Hold trigger holds, named as asked.
		Handle = ModularUI::RegisterInputAction([this, &DisplayName](const FBindUIActionArgs& Args)
		{
			FBindUIActionArgs NamedArgs = Args;
			if (!DisplayName.IsEmpty())
			{
				NamedArgs.OverrideDisplayName = DisplayName;
			}
			return RegisterUIActionBinding(NamedArgs);
		}, *this, InputAction, bShouldDisplayInActionBar, Handler);
	}
	else if (!bBound && Handle.IsValid())
	{
		Handle.Unregister();
		Handle = FUIActionBindingHandle();
	}
}

void UInventoryScreenWidget::RefreshBackBinding(bool bHolding)
{
	// Only a screen that handles Back has a Back binding to name, and while nothing names it, Common UI's own stays as Common UI made it.
	const bool bNamePutBack = bHolding && !PutBackDisplayName.IsEmpty();
	const bool bCommonUIBinding = !BackHandle.IsValid();
	if (!bIsBackHandler || bBackBindingRefused || (bCommonUIBinding && !bNamePutBack) || (!bCommonUIBinding && bBackNamedPutBack == bNamePutBack))
	{
		return;
	}

	// The first time, the binding Common UI made for Back goes, found among the screen's bindings by its Enhanced Input action or its data
	// table row; after, the screen's own.
	if (!bCommonUIBinding)
	{
		BackHandle.Unregister();
	}
	else
	{
		const TArray<FUIActionBindingHandle> ScreenBindings = GetActionBindings();
		for (FUIActionBindingHandle Handle : ScreenBindings)
		{
			if (Handle.IsValid() && IsBackBinding(Handle))
			{
				Handle.Unregister();
			}
		}
	}

	// Shown and named Put Back Display Name while an item is held. Otherwise as Common UI binds it: shown as Is Back Action Displayed In Action
	// Bar says, and named Override Back Action Display Name, or Back's own name while that's empty. Engines before 5.6 have no Override Back
	// Action Display Name, so Back keeps its own name there, as Common UI's binding does.
	FBindUIActionArgs BackArgs = MakeBackBindArgs(bNamePutBack || bIsBackActionDisplayedInActionBar, FSimpleDelegate::CreateUObject(this, &ThisClass::HandleBackBinding));
	if (bNamePutBack)
	{
		BackArgs.OverrideDisplayName = PutBackDisplayName;
	}
#if ENGINE_MAJOR_VERSION > 5 || (ENGINE_MAJOR_VERSION == 5 && ENGINE_MINOR_VERSION >= 6)
	else
	{
		BackArgs.OverrideDisplayName = OverrideBackActionDisplayName;
	}
#endif
	BackHandle = RegisterUIActionBinding(BackArgs);
	bBackNamedPutBack = bNamePutBack && BackHandle.IsValid();

	// Common UI refuses it only where it can't bind Back for the screen at all, so it made no Back binding of its own either: such as for a
	// screen without a player, or in a project whose Common UI Input Data has no Back it can bind. Back is left as it is then, and not tried
	// again until the screen is constructed again.
	bBackBindingRefused = !BackHandle.IsValid();
	if (bBackBindingRefused)
	{
		UE_LOG(LogInventory, Warning, TEXT("[Inventory UI] %s: Common UI didn't bind Back for the screen, so action bars don't show Put Back Display Name while an item is held. Common UI binds Back only for a screen with an owning player, and only with a Default Back Action that names a row of its table, or an Enhanced Input Back Action while Enhanced Input support is on, in Project Settings > Game > Common Input Settings > Input Data."),
			*GetPathNameSafe(this));
	}
}

void UInventoryScreenWidget::HandleBackBinding()
{
	NativeOnHandleBackAction();
}

void UInventoryScreenWidget::HandleInteractionChanged()
{
	// The highlight landed somewhere, so the item it was to come back to is done with. Focus comes back to the spot aimed at last that takes it:
	// a locked cell the held item is aimed at takes none, so focus would come back to the spot before it, never to the first cell.
	const UInventoryUISubsystem* Interaction = GetInteraction();
	if (Interaction && Interaction->GetTargetContainer().IsSet())
	{
		if (FindShownCell(Interaction->GetTargetContainer(), Interaction->GetTargetPlacement()))
		{
			LastAimedContainer = Interaction->GetTargetContainer();
			LastAimedPlacement = Interaction->GetTargetPlacement();
		}
		ReturnItem = FInventoryItemHandle();
	}

	// Move Held plays for each step of the held item to another landing or container, with any input, once a frame at most. Picking it up,
	// turning it and splitting it change the item, its count or its turn, so they're no step and play their own sounds. The held item going
	// with the highlight to the still pointer, as Modular UI moves the highlight there once a menu over the screen closes, is no step of the
	// player's, so it's silent.
	InventoryWidgets::FInventoryHeldStep Step;
	if (Interaction && Interaction->IsHolding())
	{
		Step.Item = Interaction->GetHeldItem();
		Step.Count = Interaction->GetHeldCount();
		Step.bRotated = Interaction->IsHeldRotated();
		Step.Container = Interaction->GetTargetContainer();
		Step.Landing = Interaction->GetLandingPlacement();
	}
	else
	{
		WheelRefusal.Reset();
	}

	// Another item held, or none, starts the pace over, so the next item's first step plays at once.
	if (Step.Item != LastHeldStep.Item)
	{
		LastMoveHeldTime.Reset();
	}
	const UModularUICursorSubsystem* CursorSubsystem = UModularUICursorSubsystem::Get(GetOwningLocalPlayer());
	const bool bStillPointer = CursorSubsystem && CursorSubsystem->IsMovingHighlightToStillPointer();
	if (InventoryWidgets::IsHeldItemStep(LastHeldStep, Step) && !bStillPointer && IsActivated() && !IsClosing() && IsInventoryShown())
	{
		// Each press of the keys plays it, as the system's key repeat paces a held key; Move Held Interval paces the mouse's and a gamepad's
		// steps, as a quick sweep or a diagonal steps faster than any press. The navigation input says which made the step, as Modular UI sets it
		// from each input event before any widget sees the event. Real time, as the game may be paused behind the screen.
		const double Now = FPlatformTime::Seconds();
		const bool bKeyPress = CursorSubsystem && CursorSubsystem->GetNavigationInput() == EModularNavigationInput::Keys;
		const bool bPlayedThisFrame = LastMoveHeldFrame.IsSet() && LastMoveHeldFrame.GetValue() == GFrameCounter;
		if (InventoryWidgets::IsMoveHeldSoundDue(Now, LastMoveHeldTime, Sounds.MoveHeldInterval, bKeyPress, bPlayedThisFrame))
		{
			PlayInventorySound(Sounds.MoveHeld);
			LastMoveHeldTime = Now;
			LastMoveHeldFrame = GFrameCounter;
		}
	}
	LastHeldStep = Step;

	RefreshActions();
	RefreshDescription();
}

void UInventoryScreenWidget::HandleSelectedItemChanged(FInventoryItemHandle Item)
{
	// Choosing an item for another selects the one it's for, so the hint follows the choosing too.
	RefreshDescription();
}

// Item actions
FInventoryItemActionContext UInventoryScreenWidget::MakeActionContext(FInventoryItemHandle Item) const
{
	FInventoryItemActionContext Context;
	Context.Item = Item;
	Context.Player = GetOwningPlayer();
	Context.Screen = const_cast<UInventoryScreenWidget*>(this);
	return Context;
}

bool UInventoryScreenWidget::RunAction(UInventoryItemAction* Action, FInventoryItemHandle Item, int32 Count)
{
	FInventoryItemActionContext Context = MakeActionContext(Item);
	Context.Count = Count;
	if (!Action || !Item.IsSet() || !Action->CanRunFor(Context))
	{
		return false;
	}
	Action->RunFor(Context);
	return true;
}

bool UInventoryScreenWidget::RunDefaultAction(FInventoryItemHandle Item)
{
	if (!DefaultActions || !Item.IsSet())
	{
		return false;
	}

	FInventoryItemActionContext Context = MakeActionContext(Item);
	for (UInventoryItemAction* Action : DefaultActions->Actions)
	{
		if (!Action || !Action->CanRunFor(Context))
		{
			continue;
		}

		// No prompt here, so a count is the one it would start at.
		int32 Min = 0;
		int32 Max = 0;
		int32 Count = 0;
		if (Action->Prompt == EInventoryActionPrompt::Quantity)
		{
			Action->GetQuantityRangeFor(Context, Min, Max, Count);
		}
		Context.Count = Count;
		Action->RunFor(Context);
		return true;
	}
	return false;
}

void UInventoryScreenWidget::HandleDefaultActionRequested(FInventoryItemHandle Item)
{
	const UInventoryUISubsystem* Interaction = GetInteraction();
	if (Interaction && !Interaction->IsChoosingItem() && IsInventoryShown())
	{
		RunDefaultAction(Item);
	}
}

// Description: what the highlighted option of an item menu open over the screen does comes first, as the menu says it here. Then what to do
// with the held item, or what to choose, then what a highlighted button does. Browsing the items says nothing: details panels show them.
FText UInventoryScreenWidget::GetHint() const
{
	const UInventoryUISubsystem* Interaction = GetInteraction();
	if (!Interaction || !IsInventoryShown())
	{
		return FText::GetEmpty();
	}

	if (Interaction->IsHolding())
	{
		if (Interaction->GetTargetAction() == EInventoryDropAction::Invalid)
		{
			if (const FText* Reason = InvalidHints.Find(Interaction->GetTargetError()))
			{
				return *Reason;
			}
			if (!InvalidHint.IsEmpty())
			{
				return InvalidHint;
			}
		}
		return MoveHint;
	}
	return Interaction->IsChoosingItem() ? ChooseHint : FText::GetEmpty();
}

void UInventoryScreenWidget::HandleHoveredItemChanged(FInventoryItemHandle Item)
{
	// By Item, the actions follow the item the highlight is on. Its sounds play as the highlight moves, and the cell it's on takes the
	// description line, saying nothing, so a button's isn't kept for it.
	RefreshActions();
}

void UInventoryScreenWidget::HandleHighlightMoved(FInventoryContainerHandle Container, const FInventoryPlacement& Placement, bool bByPlayer)
{
	// One sound per spot the player moves the highlight to: an item once, whichever of its cells, and an empty spot once, with "no item" read at
	// the spot itself, until the highlight goes out, such as as the pointer leaves for nothing with Always Show Highlight off, so coming back
	// sounds again. The game putting the highlight somewhere plays nothing, but that's where it is now.
	const UInventoryUISubsystem* Interaction = GetInteraction();
	const UInventorySubsystem* Inventory = UInventorySubsystem::Get(this);
	const FInventoryItemHandle Item = Inventory ? Inventory->GetItemAt(Container, Placement) : FInventoryItemHandle();
	const bool bSameSpot = InventoryWidgets::IsSameHighlightSpot(bHighlightSpotShown, HighlightSpot.Item, HighlightSpot.Container, HighlightSpot.Placement,
		Item, Container, Placement);
	const bool bHolding = Interaction && Interaction->IsHolding();
	const bool bPlayerMove = bByPlayer && IsActivated() && !IsClosing() && IsInventoryShown();
	switch (InventoryWidgets::GetHighlightSound(bPlayerMove, bHolding, bSameSpot, Item.IsSet()))
	{
	case InventoryWidgets::EInventoryHighlightSound::HoverItem:
		PlayInventorySound(Sounds.HoverItem);
		break;
	case InventoryWidgets::EInventoryHighlightSound::HoverEmptySpot:
		PlayInventorySound(Sounds.HoverEmptySpot);
		break;
	case InventoryWidgets::EInventoryHighlightSound::None:
		break;
	}
	HighlightSpot = { Item, Container, Placement };
	bHighlightSpotShown = true;
}

void UInventoryScreenWidget::HandleHighlightShownChanged()
{
	// No spot shows the highlight now, such as as the pointer left the item for nothing with Always Show Highlight off, or as a menu or another
	// button took it: the spot it was on is forgotten for its sounds, so the player bringing it back there hears it again. The spot showing it
	// again says where it is as it moves there.
	UInventoryUISubsystem* Interaction = GetInteraction();
	if (!Interaction)
	{
		return;
	}
	if (!Interaction->IsHoveredItemHighlighted())
	{
		bHighlightSpotShown = false;
		return;
	}

	// The highlight shows again after an item menu closed, so the menu's item, kept selected until now, is let go.
	LetKeptSelectionGo();
}

// Sounds
void UInventoryScreenWidget::HandleHoldEvent(EInventoryHoldEvent Event)
{
	// Taking part of a stack sounds as a split, however it was taken: Split While Browsing, a Shift+drag or an item menu's Split.
	const UInventoryUISubsystem* Interaction = GetInteraction();
	const bool bTookPart = Event == EInventoryHoldEvent::PickedUp && Interaction && Interaction->IsHoldingPartOfStack();
	switch (Event)
	{
	case EInventoryHoldEvent::PickedUp: PlayInventorySound(bTookPart && Sounds.Split ? Sounds.Split : Sounds.PickUp); break;
	case EInventoryHoldEvent::Placed:   PlayInventorySound(Sounds.PutDown); break;
	case EInventoryHoldEvent::Merged:   PlayInventorySound(Sounds.Merge ? Sounds.Merge : Sounds.PutDown); break;
	case EInventoryHoldEvent::Swapped:  PlayInventorySound(Sounds.Swap ? Sounds.Swap : Sounds.PutDown); break;
	case EInventoryHoldEvent::Refused:  PlayInventorySound(Sounds.CantPlace); break;
	case EInventoryHoldEvent::Rotated:  PlayInventorySound(Sounds.Rotate); break;
	case EInventoryHoldEvent::Split:    PlayInventorySound(Sounds.Split); break;
	case EInventoryHoldEvent::PutBack:  PlayInventorySound(Sounds.PutBack); break;
	}
}

void UInventoryScreenWidget::PlayInventorySound(USoundBase* Sound) const
{
	// A UI sound, so it plays while the game is paused behind the screen.
	if (Sound)
	{
		UGameplayStatics::PlaySound2D(this, Sound);
	}
}

void UInventoryScreenWidget::HandleInputMethodChanged(ECommonInputType InputType)
{
	RefreshActions();
}

// The highlight: the items follow Modular UI's highlight rule, so the grid cell, slot or list entry with focus is the highlight, and the pointer
// moves it there. A grid maps the pointer to its cells itself, as its items cover them and its gaps belong to them.
UWidget* UInventoryScreenWidget::FindPointerTarget(const FPointerEvent& MouseEvent) const
{
	// Found as Slate finds what's under the pointer, so nothing under a menu or dialog drawn over the items takes the highlight, and only what's
	// drawn now, on the page shown.
	const TSharedPtr<SWidget> Self = GetCachedWidget();
	if (!Self || !FSlateApplication::IsInitialized())
	{
		return nullptr;
	}
	FSlateApplication& SlateApp = FSlateApplication::Get();
	const FWidgetPath Path = SlateApp.LocateWindowUnderMouse(FVector2D(MouseEvent.GetScreenSpacePosition()), SlateApp.GetInteractiveTopLevelWindows(),
		/*bIgnoreEnabledStatus*/ false, static_cast<int32>(MouseEvent.GetUserIndex()));
	if (!Path.ContainsWidget(Self.Get()))
	{
		return nullptr;
	}

	// The nearest grid on the way down to what's under the pointer, its gaps included: the cell it says the pointer is on.
	static const FName ObjectWidgetType(TEXT("SObjectWidget"));
	for (int32 Index = Path.Widgets.Num() - 1; Index >= 0; --Index)
	{
		const TSharedRef<SWidget>& SlateWidget = Path.Widgets[Index].Widget;
		if (&SlateWidget.Get() == Self.Get())
		{
			break;
		}
		const UInventoryGridWidget* Grid = SlateWidget->GetType() == ObjectWidgetType
			? Cast<UInventoryGridWidget>(StaticCastSharedRef<SObjectWidget>(SlateWidget)->GetWidgetObject()) : nullptr;
		if (Grid)
		{
			UInventoryCellWidget* Cell = Grid->GetCellAt(FVector2D(MouseEvent.GetScreenSpacePosition()));
			return TakesHighlightFromPointer(Cell) ? Cell : nullptr;
		}
	}

	// Slots, list entries and any other button, as for any menu.
	UWidget* Target = Super::FindPointerTarget(MouseEvent);
	const UInventoryCellWidget* Cell = Cast<UInventoryCellWidget>(Target);
	return !Cell || TakesHighlightFromPointer(Cell) ? Target : nullptr;
}

bool UInventoryScreenWidget::TakesHighlightFromPointer(const UInventoryCellWidget* Cell) const
{
	// Never a locked cell, which acts as a gap does, as the keys pass over it. While an item is held, any spot, empty or not; while browsing, an
	// empty spot only with Pointer Highlights Empty Spots.
	const UInventoryUISubsystem* Interaction = GetInteraction();
	if (!Cell || !Interaction || !Cell->GetIsEnabled() || !Cell->IsVisible() || !IsCellShown(*Cell))
	{
		return false;
	}
	return Interaction->IsHolding() || Interaction->GetStyle().bPointerHighlightsEmptySpots || Cell->GetItem().IsSet();
}

UWidget* UInventoryScreenWidget::FindFirstPressTarget() const
{
	// While an item is held, the cell it's aimed at: the held item, drawn where it would land, is the highlight then.
	const UInventoryUISubsystem* Interaction = GetInteraction();
	if (Interaction && Interaction->IsHolding() && IsInventoryShown())
	{
		if (UInventoryCellWidget* Aimed = FindShownCell(Interaction->GetTargetContainer(), Interaction->GetTargetPlacement()))
		{
			return Aimed;
		}
	}
	return Super::FindFirstPressTarget();
}

bool UInventoryScreenWidget::IsHighlightShownOn(const UWidget& Widget) const
{
	// The held item drawn where it would land always shows the highlight, so a first press moves it. A grid cell under an item never sees the
	// pointer itself, so the grid says whether the pointer is on it.
	if (const UInventoryCellWidget* Cell = Cast<UInventoryCellWidget>(&Widget))
	{
		const UInventoryUISubsystem* Interaction = GetInteraction();
		return (Interaction && Interaction->IsHolding()) || GetDefault<UModularUISettings>()->bAlwaysShowHighlight || Cell->IsPointerOn();
	}
	return Super::IsHighlightShownOn(Widget);
}

void UInventoryScreenWidget::NativeOnNavigationInputChanged(EModularNavigationInput NavigationInput)
{
	Super::NativeOnNavigationInputChanged(NavigationInput);

	// Split While Browsing's Focused Stack works only while the player steps.
	RefreshActions();
}

void UInventoryScreenWidget::SetConfirmShown(bool bShown)
{
	if (bShown && !ConfirmShownHandle.IsValid() && HasConfirmAction())
	{
		// Not consuming it lets Accept reach the focused cell. Modular UI binds no hidden Accept for Is Taking Input on a widget with a Confirm
		// Display Name, so this one never meets it.
		FBindUIActionArgs ConfirmArgs = MakeConfirmBindArgs(true, FSimpleDelegate::CreateWeakLambda(this, [] {}));
		ConfirmArgs.bConsumeInput = false;
		ConfirmShownHandle = RegisterUIActionBinding(ConfirmArgs);
	}
	else if (!bShown && ConfirmShownHandle.IsValid())
	{
		ConfirmShownHandle.Unregister();
		ConfirmShownHandle = FUIActionBindingHandle();
	}
}

void UInventoryScreenWidget::SetConfirmBound(bool bBound)
{
	// A label never decides what works: Confirm Display Name only says whether action bars show it. Confirm is Accept, which Common UI binds
	// once per widget, so the hidden Accept Modular UI binds for Is Taking Input is let go of just before Confirm is bound, and bound again just
	// after Confirm goes, or when Common UI refuses Confirm.
	if (bBound && !ConfirmHandle.IsValid() && ModularUI::HasAcceptAction())
	{
		SetPresenceBindingBound(false);
		ConfirmHandle = RegisterUIActionBinding(MakeConfirmBindArgs(!ConfirmDisplayName.IsEmpty(), FSimpleDelegate::CreateUObject(this, &ThisClass::HandleConfirmAction)));
		if (!ConfirmHandle.IsValid())
		{
			SetPresenceBindingBound(true);
		}
	}
	else if (!bBound && ConfirmHandle.IsValid())
	{
		ConfirmHandle.Unregister();
		ConfirmHandle = FUIActionBindingHandle();
		SetPresenceBindingBound(true);
	}
}

void UInventoryScreenWidget::RefuseAction() const
{
	PlayInventorySound(Sounds.CantPlace);
}

bool UInventoryScreenWidget::PlaceDraggedItem()
{
	UInventoryUISubsystem* Interaction = GetInteraction();
	if (!Interaction || !Interaction->IsHeldByDrag())
	{
		return false;
	}

	// A drag sends no mouse moves, so the pointer couldn't move the highlight on the way. It moves now, as for letting go of the mouse button,
	// to the cell aimed at, before the hold ends there. A locked cell takes no focus: focus stays where it is, and the press there is refused.
	ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
	const TSharedPtr<FSlateUser> SlateUser = LocalPlayer && FSlateApplication::IsInitialized() ? LocalPlayer->GetSlateUser() : TSharedPtr<FSlateUser>();
	const UInventoryCellWidget* Aimed = FindShownCell(Interaction->GetTargetContainer(), Interaction->GetTargetPlacement());
	const TSharedPtr<SWidget> AimedWidget = Aimed ? Aimed->GetCachedWidget() : TSharedPtr<SWidget>();
	if (SlateUser && AimedWidget)
	{
		FSlateApplication::Get().SetUserFocus(static_cast<uint32>(SlateUser->GetUserIndex()), AimedWidget, EFocusCause::Mouse);
	}
	return Interaction->ActivateAimed();
}

void UInventoryScreenWidget::HandleConfirmAction()
{
	// It does what Accept on the highlighted cell does. By Mode binds it whatever is aimed at, and over an empty spot while nothing is held it
	// does nothing, as Accept on that cell does nothing. While a mouse drag holds an item, it puts the item down where the pointer aims.
	UInventoryUISubsystem* Interaction = GetInteraction();
	if (Interaction && Interaction->IsHeldByDrag())
	{
		PlaceDraggedItem();
		return;
	}
	if (Interaction && Interaction->CanActivateAimed())
	{
		Interaction->ActivateAimed();
	}
}

void UInventoryScreenWidget::HandleMoveAction()
{
	UInventoryUISubsystem* Interaction = GetInteraction();
	if (!Interaction)
	{
		return;
	}

	// Putting the held item down where it can't go answers by itself. Browsing, By Mode binds Move over anything, so it answers where there's
	// nothing it can pick up, such as an empty spot.
	if (!Interaction->CanPickUpOrPlace())
	{
		RefuseAction();
		return;
	}
	Interaction->PickUpOrPlace();
}

void UInventoryScreenWidget::HandleItemMenuAction()
{
	// Bound By Mode over empty spots too, so only an item asks for its menu, and an empty spot answers.
	UInventoryUISubsystem* Interaction = GetInteraction();
	const UInventorySubsystem* Inventory = UInventorySubsystem::Get(this);
	if (!Interaction || !Inventory)
	{
		return;
	}
	if (!Inventory->IsValidItem(Interaction->GetHoveredItem()))
	{
		RefuseAction();
		return;
	}
	Interaction->RequestItemMenu(Interaction->GetHoveredItem());
}

void UInventoryScreenWidget::HandleRotateAction()
{
	// A held item that can't turn there answers by itself, as By Mode binds Rotate for every held item.
	if (UInventoryUISubsystem* Interaction = GetInteraction())
	{
		Interaction->RotateHeld();
	}
}

void UInventoryScreenWidget::HandleSplitAction()
{
	UInventoryUISubsystem* Interaction = GetInteraction();
	if (!Interaction)
	{
		return;
	}

	// Bound By Mode for every held item, so one that can't split answers.
	if (Interaction->IsHolding())
	{
		if (!Interaction->CanSplitHeld())
		{
			RefuseAction();
			return;
		}
		Interaction->SplitHeld();
		return;
	}

	// The Split key may be the mouse's modifier, such as Shift for Shift + drag, while Split While Browsing doesn't pick up for the mouse: no
	// answer then. Bound By Mode whatever is highlighted, so a spot without a stack that can split answers. The stack is held by its highlighted
	// cell, which is aimed at: the one under the cursor while the player points, as a drag would hold it.
	if (!CanSplitWhileBrowsing())
	{
		return;
	}
	if (!Interaction->CanSplitHovered())
	{
		RefuseAction();
		return;
	}
	Interaction->SplitHovered();
}

bool UInventoryScreenWidget::CanSplitWhileBrowsing() const
{
	const UInventoryUISubsystem* Interaction = GetInteraction();
	const UModularUICursorSubsystem* CursorSubsystem = UModularUICursorSubsystem::Get(GetOwningLocalPlayer());
	switch (SplitWhileBrowsing)
	{
	case EInventorySplitWhileBrowsing::FocusedStack:
		// The highlighted stack while the player steps with the keys or a gamepad, not while the mouse uses the key as a modifier.
		return Interaction && CursorSubsystem && CursorSubsystem->IsStepping();
	case EInventorySplitWhileBrowsing::FocusedOrHoveredStack:
		return Interaction != nullptr;
	case EInventorySplitWhileBrowsing::Off:
		break;
	}
	return false;
}

void UInventoryScreenWidget::HandleTransferAction()
{
	// Bound By Mode while there's a transfer container, whatever is highlighted, so an empty spot, or an item that can't go across, answers.
	if (UInventoryUISubsystem* Interaction = GetInteraction())
	{
		if (!Interaction->TransferItem(Interaction->GetHoveredItem()))
		{
			RefuseAction();
		}
		RefreshActions();
	}
}

void UInventoryScreenWidget::HandleSortAction()
{
	SortItems();
	RefreshActions();
}

// Sorting
FInventoryContainerHandle UInventoryScreenWidget::GetSortContainer() const
{
	return MainGrid ? MainGrid->GetContainer() : FInventoryContainerHandle();
}

bool UInventoryScreenWidget::SortItems()
{
	UInventoryUISubsystem* Interaction = GetInteraction();
	UInventorySubsystem* Inventory = UInventorySubsystem::Get(this);
	const FInventoryContainerHandle Container = GetSortContainer();
	if (!Inventory || !Container.IsSet() || (Interaction && Interaction->IsChoosingItem()))
	{
		return false;
	}

	// The held item goes back first, so it's sorted with the rest.
	if (Interaction)
	{
		Interaction->CancelHold();
	}
	EInventoryError Error = EInventoryError::None;
	const bool bSorted = Inventory->SortContainerBy(Container, SortSettings, Error);
	NativeOnSorted(bSorted);
	OnSorted(bSorted);
	return bSorted;
}

void UInventoryScreenWidget::HandleTakeAllAction()
{
	if (UInventoryUISubsystem* Interaction = GetInteraction())
	{
		Interaction->TakeAll();
		RefreshActions();
	}
}

#undef LOCTEXT_NAMESPACE
