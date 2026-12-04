#include "Widgets/InventoryCellWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Engine/DataTable.h"
#include "Framework/Application/SlateApplication.h"
#include "Input/HittestGrid.h"
#include "Layout/Children.h"
#include "Layout/WidgetPath.h"
#include "Sound/SlateSound.h"
#include "UObject/UnrealType.h"
#include "Widgets/SWindow.h"

#if WITH_EDITOR
#include "Editor/WidgetCompilerLog.h"
#endif

#include "InventorySubsystem.h"
#include "InventoryUISubsystem.h"
#include "InventoryWidgetHelpers.h"
#include "ModularActivatableWidget.h"
#include "ModularInventory.h"
#include "ModularUICursorSubsystem.h"
#include "ModularUIFocus.h"
#include "ModularUISettings.h"
#include "Widgets/InventoryGridWidget.h"
#include "Widgets/InventoryScreenWidget.h"
#include "Widgets/InventorySlotWidget.h"

#define LOCTEXT_NAMESPACE "InventoryCellWidget"

namespace
{
	/** The deepest widget in Root's Slate tree that takes keyboard focus, such as the button inside a Common UI button. */
	TSharedPtr<SWidget> FindFocusableIn(const TSharedRef<SWidget>& Root)
	{
		FChildren* Children = Root->GetChildren();
		for (int32 Index = 0; Children && Index < Children->Num(); ++Index)
		{
			if (const TSharedPtr<SWidget> Found = FindFocusableIn(Children->GetChildAt(Index)))
			{
				return Found;
			}
		}
		return Root->SupportsKeyboardFocus() ? TSharedPtr<SWidget>(Root) : TSharedPtr<SWidget>();
	}

	/**
	 * What bounds navigation from the widget the path ends in, found as Slate finds it: the first widget on the way up from it, itself left
	 * out, whose navigation for the press isn't Escape, such as a grid that wraps or a menu that keeps focus on it, with its rule in Out Reply;
	 * or the window, with Escape. Null if the path has no window. Ask it inside a Scoped Navigation Probe, so the widgets asked only say how
	 * they bound navigation.
	 */
	const FArrangedWidget* FindNavigationBoundaryIn(const FWidgetPath& Path, const FNavigationEvent& Event, FNavigationReply& OutReply)
	{
		const TSharedRef<SWindow> Window = Path.GetDeepestWindow();
		for (int32 Index = Path.Widgets.Num() - 2; Index >= 0; --Index)
		{
			const FArrangedWidget& Arranged = Path.Widgets[Index];
			if (!Arranged.Widget->IsEnabled())
			{
				continue;
			}
			const FNavigationReply Reply = Arranged.Widget->OnNavigation(Arranged.Geometry, Event);
			if (Reply.GetBoundaryRule() != EUINavigationRule::Escape || &Arranged.Widget.Get() == &Window.Get())
			{
				OutReply = Reply;
				return &Arranged;
			}
		}
		return nullptr;
	}

	/** Whether Widget is drawn inside Container, at any depth. */
	bool IsInside(const TSharedRef<SWidget>& Widget, const SWidget& Container)
	{
		FWidgetPath Path;
		return FSlateApplication::Get().FindPathToWidget(Widget, Path) && Path.ContainsWidget(&Container);
	}

	/** The window the path ends in, as arranged in the path: what Slate's own navigation is bounded by when nothing sets a rule. */
	const FArrangedWidget* FindDeepestWindowIn(const FWidgetPath& Path)
	{
		const TSharedRef<SWindow> Window = Path.GetDeepestWindow();
		for (int32 Index = Path.Widgets.Num() - 1; Index >= 0; --Index)
		{
			if (&Path.Widgets[Index].Widget.Get() == &Window.Get())
			{
				return &Path.Widgets[Index];
			}
		}
		return nullptr;
	}

#if WITH_EDITOR
	// Helpers for the compile checks, which only the editor runs.

	/** Whether a button style's Normal Hovered looks different from its Normal Base, so a cell under a still pointer looks lit. */
	bool HasHoverLook(UCommonButtonStyle& Look)
	{
		FSlateBrush BaseBrush;
		FSlateBrush HoveredBrush;
		Look.GetNormalBaseBrush(BaseBrush);
		Look.GetNormalHoveredBrush(HoveredBrush);
		return !(BaseBrush == HoveredBrush);
	}

	/**
	 * A Common UI button setting, read by its name, as Common UI keeps some of them without a getter. bIfNotFound when no setting has that name,
	 * such as in an engine version that renamed it: the value that makes a compile check reading it say nothing rather than something wrong.
	 */
	bool ReadButtonSetting(const UCommonButtonBase& Button, const TCHAR* Name, bool bIfNotFound)
	{
		const FBoolProperty* Setting = FindFProperty<FBoolProperty>(UCommonButtonBase::StaticClass(), Name);
		return Setting ? Setting->GetPropertyValue_InContainer(&Button) : bIfNotFound;
	}

	/**
	 * Whether the button has a Triggering Input Action, a row or an Enhanced Input action, read by name as Read Button Setting reads the
	 * button's settings.
	 */
	bool HasTriggeringInputAction(const UCommonButtonBase& Button)
	{
		const FStructProperty* RowSetting = FindFProperty<FStructProperty>(UCommonButtonBase::StaticClass(), TEXT("TriggeringInputAction"));
		if (RowSetting && RowSetting->Struct == FDataTableRowHandle::StaticStruct() && !RowSetting->ContainerPtrToValuePtr<FDataTableRowHandle>(&Button)->IsNull())
		{
			return true;
		}
		const FObjectPropertyBase* ActionSetting = FindFProperty<FObjectPropertyBase>(UCommonButtonBase::StaticClass(), TEXT("TriggeringEnhancedInputAction"));
		return ActionSetting && ActionSetting->GetObjectPropertyValue_InContainer(&Button) != nullptr;
	}
#endif
}

void UInventoryCellWidget::PostLoad()
{
	Super::PostLoad();

#if WITH_EDITORONLY_DATA
	// Mouse Style is gone, and its value with it as the cell is next saved: a cell that had one is named, once as its class loads, until then.
	if (MouseStyle_DEPRECATED && HasAnyFlags(RF_ClassDefaultObject))
	{
		UE_LOG(LogInventory, Warning, TEXT("[Inventory UI] %s has a Mouse Style, which is gone: the pointer moves the highlight now, so no cell has a look of its own under the pointer. Put the look of a cell that isn't the highlight in Style, with its Normal Hovered the same as its Normal Base, and the lit look in Highlight Style. Save the widget to stop this warning."),
			*GetPathNameSafe(GetClass()));
	}
#endif
}

#if WITH_EDITOR
void UInventoryCellWidget::ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledWidgetTree(BlueprintWidgetTree, CompileLog);

	if (!BlueprintWidgetTree.RootWidget)
	{
		CompileLog.Warning(LOCTEXT("EmptyCell", "Give the cell a root widget, such as an empty Overlay: Common UI only builds a button around designer content, so an empty cell draws nothing and can't be clicked."));
	}
}

void UInventoryCellWidget::ValidateCompiledDefaults(IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledDefaults(CompileLog);

	// Style is the look every cell goes back to. A Blueprint that's only a base for other cells, or one made from a game's own cell class, which
	// may set it in C++, gets a note rather than a warning.
	UCommonButtonStyle* BaseLook = GetStyle();
	if (!BaseLook)
	{
		const UClass* NativeParent = GetParentNativeClass(GetClass());
		const bool bPluginCell = NativeParent == UInventoryCellWidget::StaticClass() || NativeParent == UInventorySlotWidget::StaticClass();
		const FText Message = LOCTEXT("NoStyle", "Style is empty, so the cell has no look of its own to go back to, and keeps whichever of Highlight Style and Holding Style it showed last. Give it a Style: the look of a cell that isn't the highlight.");
		if (bPluginCell && !GetClass()->HasAnyClassFlags(CLASS_Abstract))
		{
			CompileLog.Warning(Message);
		}
		else
		{
			CompileLog.Note(Message);
		}
	}

	// Highlight Style shows the highlight, so a hover look in Style lights a cell under a still pointer that isn't the highlight, beside the
	// one that is. Holding Style is every cell's look while an item is held, when the held item is the highlight.
	if (BaseLook && HighlightStyle && HasHoverLook(*BaseLook))
	{
		CompileLog.Note(LOCTEXT("StyleHoverLights", "Style's Normal Hovered differs from its Normal Base, so a cell under a still pointer looks lit without being the highlight, beside the cell Highlight Style lights. Set Style's Normal Hovered to its Normal Base, and leave the lit look to Highlight Style."));
	}
	UCommonButtonStyle* HoldingLook = HoldingStyle ? Cast<UCommonButtonStyle>(HoldingStyle->GetDefaultObject()) : nullptr;
	if (HoldingLook && HasHoverLook(*HoldingLook))
	{
		CompileLog.Note(LOCTEXT("HoldingStyleHoverLights", "Holding Style's Normal Hovered differs from its Normal Base, so while an item is held, the cell under the pointer looks lit beside the held item, which is the highlight then. Set Holding Style's Normal Hovered to its Normal Base."));
	}

	// Common UI button settings that break a cell. Some have no getter, so they're read by name; one not found says nothing.
	if (ReadButtonSetting(*this, TEXT("bSelectable"), false))
	{
		CompileLog.Warning(LOCTEXT("CellSelectable", "Selectable is ticked, so Common UI draws a clicked or focused cell selected, and a selected cell takes no clicks unless Interactable When Selected is ticked too. Untick it: a cell shows the highlight with Highlight Style, and its item widget shows the item acted on."));
	}
	if (ReadButtonSetting(*this, TEXT("bLocked"), false))
	{
		CompileLog.Warning(LOCTEXT("CellLocked", "Locked is ticked, so Common UI stops the cell's clicks, and no item can be put down on it with a click or Accept. Untick it: grids and slot widgets lock the cells past their container's capacity themselves."));
	}
	if (!ReadButtonSetting(*this, TEXT("bIsFocusable"), true))
	{
		CompileLog.Warning(LOCTEXT("CellNotFocusable", "Is Focusable is unticked, so the keys and a gamepad can't reach the cell, and the pointer can't give it the highlight, which is focus. Tick it."));
	}

	// Requires Hold has a getter, called through the cell itself, as Common UI's getters aren't all const.
	if (const_cast<UInventoryCellWidget*>(this)->GetRequiresHold())
	{
		CompileLog.Warning(LOCTEXT("CellRequiresHold", "Requires Hold is ticked, so a press on the cell waits for a hold while a press on an item over it doesn't, and moving items should never need a hold. Untick it."));
	}
	if (HasTriggeringInputAction(*this))
	{
		CompileLog.Warning(LOCTEXT("CellTriggeringAction", "The cell has a Triggering Input Action, so one key presses every cell at once. Clear it: Accept presses the highlighted cell."));
	}

	// Common UI plays a style's Hovered sound each time the cursor enters the cell, the cursor hidden on the highlight included, while the
	// screen plays its own as the highlight moves.
	UCommonButtonStyle* HighlightLook = HighlightStyle ? Cast<UCommonButtonStyle>(HighlightStyle->GetDefaultObject()) : nullptr;
	for (const UCommonButtonStyle* Look : { static_cast<const UCommonButtonStyle*>(BaseLook), static_cast<const UCommonButtonStyle*>(HighlightLook), static_cast<const UCommonButtonStyle*>(HoldingLook) })
	{
		if (Look && Look->HoveredSlateSound.GetResourceObject() != nullptr)
		{
			CompileLog.Note(LOCTEXT("CellHoveredSound", "Style, Highlight Style or Holding Style has a Hovered sound, which Common UI plays each time the cursor enters a cell, the cursor hidden on the highlight included, beside the inventory screen's own. Move it to the screen's Sounds: Hover Item and Hover Empty Spot play once each time the player moves the highlight."));
			break;
		}
	}

#if WITH_EDITORONLY_DATA
	if (MouseStyle_DEPRECATED)
	{
		CompileLog.Warning(LOCTEXT("MouseStyleGone", "Mouse Style is set, and it's gone: the pointer moves the highlight now, so no cell has a look of its own under the pointer. Put the look of a cell that isn't the highlight in Style, with its Normal Hovered the same as its Normal Base, and the lit look in Highlight Style. Its value is dropped as the widget is saved."));
	}
#endif
}
#endif

void UInventoryCellWidget::SetPlacement(FInventoryContainerHandle InContainer, const FInventoryPlacement& InPlacement)
{
	Container = InContainer;
	Placement = InPlacement;
}

FInventoryItemHandle UInventoryCellWidget::GetItem() const
{
	const UInventorySubsystem* Inventory = UInventorySubsystem::Get(this);
	return Inventory ? Inventory->GetItemAt(Container, Placement) : FInventoryItemHandle();
}

void UInventoryCellWidget::SetLocked(bool bInLocked)
{
	// Disabled: the style's Disabled brush, no clicks or hover, and gamepad navigation passes over it.
	if (bInLocked != bLocked)
	{
		bLocked = bInLocked;
		SetIsEnabled(!bLocked);
		RefreshLockedMarker();
		OnCellLockedChanged(bLocked);
	}
}

void UInventoryCellWidget::RefreshLockedMarker()
{
	if (LockedMarker)
	{
		LockedMarker->SetVisibility(bLocked ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
}

UInventoryUISubsystem* UInventoryCellWidget::GetInteraction() const
{
	return UInventoryUISubsystem::Get(GetOwningLocalPlayer());
}

bool UInventoryCellWidget::IsTargeted() const
{
	const UInventoryUISubsystem* Interaction = GetInteraction();
	return Interaction && Container.IsSet() && Interaction->GetTargetContainer() == Container && Interaction->GetTargetPlacement() == Placement;
}

const UInventoryGridWidget* UInventoryCellWidget::GetGrid() const
{
	const UInventoryGridWidget* Grid = ModularUI::FindEnclosing<UInventoryGridWidget>(*this);
	return Grid && Grid->GetCellWidget(Placement.Cell) == this ? Grid : nullptr;
}

bool UInventoryCellWidget::IsShownToPlayer() const
{
	const UInventoryScreenWidget* Screen = ModularUI::FindEnclosing<UInventoryScreenWidget>(*this);
	return !Screen || Screen->IsCellShown(*this);
}

void UInventoryCellWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	OnHovered().AddUObject(this, &ThisClass::HandleHovered);
	OnUnhovered().AddUObject(this, &ThisClass::HandleUnhovered);
	OnClicked().AddUObject(this, &ThisClass::HandleClicked);
	IdleStyle = GetStyle() ? GetStyle()->GetClass() : nullptr;

	// Hidden until the cell is locked, however the designer left it.
	RefreshLockedMarker();
}

void UInventoryCellWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (UInventoryUISubsystem* Interaction = GetInteraction())
	{
		Interaction->OnHeldItemChanged.AddUniqueDynamic(this, &ThisClass::HandleHeldItemChanged);
	}

	// The highlight follows the player stepping or pointing, such as the first arrow key after the mouse showing it, and goes while another
	// window has the keyboard.
	if (UModularUICursorSubsystem* CursorSubsystem = !IsDesignTime() ? UModularUICursorSubsystem::Get(GetOwningLocalPlayer()) : nullptr)
	{
		NavigationInputHandle = CursorSubsystem->OnNavigationInputChangedNative.AddUObject(this, &ThisClass::HandleNavigationInputChanged);
		GameWindowHandle = CursorSubsystem->OnGameWindowActiveChangedNative.AddUObject(this, &ThisClass::HandleGameWindowActiveChanged);
		WatchedCursor = CursorSubsystem;
	}
	RefreshHighlight();
}

void UInventoryCellWidget::NativeDestruct()
{
	if (UInventoryUISubsystem* Interaction = GetInteraction())
	{
		Interaction->OnHeldItemChanged.RemoveDynamic(this, &ThisClass::HandleHeldItemChanged);
		Interaction->ReportHighlightLeft(*this);
	}
	if (UModularUICursorSubsystem* CursorSubsystem = WatchedCursor.Get())
	{
		CursorSubsystem->OnNavigationInputChangedNative.Remove(NavigationInputHandle);
		CursorSubsystem->OnGameWindowActiveChangedNative.Remove(GameWindowHandle);
	}
	NavigationInputHandle.Reset();
	GameWindowHandle.Reset();
	WatchedCursor.Reset();

	// Off screen, it has no focus; the next construct starts from there.
	bHasFocus = false;
	bShowsHighlight = false;
	bHighlighted = false;

	Super::NativeDestruct();
}

void UInventoryCellWidget::HandleHeldItemChanged()
{
	RefreshHighlight();
}

void UInventoryCellWidget::HandleNavigationInputChanged(EModularNavigationInput NavigationInput)
{
	RefreshHighlight();
}

void UInventoryCellWidget::HandleGameWindowActiveChanged(bool bActive)
{
	RefreshHighlight();
}

void UInventoryCellWidget::ApplyCellStyle()
{
	const UInventoryUISubsystem* Interaction = GetInteraction();
	const bool bHolding = Interaction && Interaction->IsHolding();

	TSubclassOf<UCommonButtonStyle> Wanted = IdleStyle;
	switch (InventoryWidgets::GetCellLook(bHolding, bHighlighted, HoldingStyle.Get() != nullptr, HighlightStyle.Get() != nullptr))
	{
	case InventoryWidgets::EInventoryCellLook::Holding:
		Wanted = HoldingStyle;
		break;
	case InventoryWidgets::EInventoryCellLook::Highlight:
		Wanted = HighlightStyle;
		break;
	case InventoryWidgets::EInventoryCellLook::Base:
		break;
	}

	const UCommonButtonStyle* Current = GetStyle();
	if (Wanted && (!Current || Current->GetClass() != Wanted))
	{
		SetStyle(Wanted);
	}
}

bool UInventoryCellWidget::IsPointerOn() const
{
	// A grid's items cover its cells, and the gaps between them belong to the cells beside them, so the grid says which cell the pointer is on.
	// A slot or list entry is on while it's hovered, its item included.
	if (const UInventoryGridWidget* Grid = GetGrid())
	{
		return Grid->IsPointerOn(*this);
	}
	return IsHovered();
}

bool UInventoryCellWidget::IsAimedByFocus() const
{
	const UModularUICursorSubsystem* CursorSubsystem = UModularUICursorSubsystem::Get(GetOwningLocalPlayer());
	return bHasFocus && IsTargeted() && CursorSubsystem && CursorSubsystem->IsStepping();
}

// Highlight: the cell with focus shows the highlight while the player steps to it, points at it, or with Always Show Highlight, whatever put
// focus there, and while it does, its item is the hovered item. Slate tells a widget of a focus change before it records it, so the cell goes by
// its own focus events. Only the cell focus is on works anything out, so the rest of a grid costs nothing as the pointer and the input change.
void UInventoryCellWidget::RefreshHighlight(bool bByPlayer)
{
	UInventoryUISubsystem* Interaction = GetInteraction();
	const bool bHolding = Interaction && Interaction->IsHolding();
	const bool bAlwaysShowHighlight = GetDefault<UModularUISettings>()->bAlwaysShowHighlight;
	const bool bFocusedHere = bHasFocus && !IsDesignTime() && IsShownToPlayer();

	// Focus counts only while the game's window is the active one: with the keyboard in another window, nothing shows the highlight. While an
	// item is held, the held item, drawn where it would land, is the highlight.
	bool bNowShows = false;
	if (bFocusedHere && !bHolding)
	{
		ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
		const UModularUICursorSubsystem* CursorSubsystem = UModularUICursorSubsystem::Get(LocalPlayer);
		bNowShows = CursorSubsystem && ModularUI::ShouldShowHighlight(ModularUI::IsGameWindowActive(LocalPlayer), CursorSubsystem->IsStepping(), IsPointerOn(),
			bAlwaysShowHighlight);
	}
	const bool bWasShowing = bShowsHighlight;
	bShowsHighlight = bNowShows;

	// The highlighted spot's item is the hovered item, for details panels and the screen's actions. With Always Show Highlight off, nothing is
	// while the spot with focus doesn't show the highlight, such as while the pointer is over nothing: off means off everywhere at once.
	if (Interaction && bFocusedHere && !bHolding)
	{
		if (bShowsHighlight)
		{
			Interaction->SetHoveredItem(GetItem());
		}
		else if (!bAlwaysShowHighlight)
		{
			Interaction->SetHoveredItem(FInventoryItemHandle());
		}
	}

	// The hovered item's own widget shows the hover only while the highlight is on its spot: the hovered item can stay while the highlight is
	// somewhere else, such as on the item's menu, or while keyboard focus is outside the game, and the hover doesn't light it then. Said after
	// the hovered item is set, so the item the highlight leaves never lights again for a moment. Focus moving on to another cell of this cell's
	// item, such as as the pointer crosses a big item's cells, leaves it to that cell.
	if (Interaction)
	{
		if (bFocusedHere)
		{
			Interaction->ReportHighlightShown(*this, bShowsHighlight);
		}
		else if (!bFocusStaysOnItem)
		{
			Interaction->ReportHighlightLeft(*this);
		}
	}

	if (bShowsHighlight != bWasShowing)
	{
		// The cell says nothing in Description Text, so the line goes back to the screen's own, rather than keeping a button's, such as a tab's.
		if (UModularActivatableWidget* Owner = ModularUI::FindDescriptionOwner(*this))
		{
			if (bShowsHighlight)
			{
				Owner->HighlightForDescription(this);
			}
			else
			{
				Owner->UnhighlightForDescription(this);
			}
		}
		if (bShowsHighlight && Interaction)
		{
			Interaction->ReportHighlightMoved(Container, Placement, bByPlayer);
		}
	}

	// A grid cell under an item leaves the highlight's look to the item, in the item's shape.
	const bool bGridCellUnderItem = GetGrid() && GetItem().IsSet();
	const bool bNowHighlighted = InventoryWidgets::IsCellHighlighted(bShowsHighlight, bHolding, bGridCellUnderItem);
	const bool bHighlightChanged = bNowHighlighted != bHighlighted;
	bHighlighted = bNowHighlighted;
	ApplyCellStyle();
	if (bHighlightChanged)
	{
		OnHighlightChanged(bHighlighted);
	}
}

void UInventoryCellWidget::RestoreHighlight()
{
	if (bHasFocus)
	{
		Aim();
		RefreshHighlight();
	}
}

// Focus is where the highlight is, so the held item is aimed here, and what's here is acted on. The player put it here by moving the pointer
// onto it, clicking it or stepping to it; anything else is the game placing it, such as as a screen opens, which plays no sound.
void UInventoryCellWidget::NativeOnAddedToFocusPath(const FFocusEvent& InFocusEvent)
{
	Super::NativeOnAddedToFocusPath(InFocusEvent);
	bHasFocus = true;

	const EFocusCause Cause = InFocusEvent.GetCause();
	Aim();
	RefreshHighlight(Cause == EFocusCause::Mouse || Cause == EFocusCause::Navigation);
}

void UInventoryCellWidget::NativeOnRemovedFromFocusPath(const FFocusEvent& InFocusEvent)
{
	Super::NativeOnRemovedFromFocusPath(InFocusEvent);
	bHasFocus = false;
	StopAiming();
	RefreshHighlight();
}

// Slate records the new focus only after this, so the new path says where focus goes. To another cell of this cell's item in its grid, such
// as as the pointer crosses a big item's cells, this cell says nothing as it loses focus, and that cell says whether it shows the highlight as
// it takes it, so with Always Show Highlight on, the item stays lit. With it off, the grid refreshed this cell already as the pointer left it,
// so the hovered item clears and comes back within that one mouse move.
void UInventoryCellWidget::NativeOnFocusChanging(const FWeakWidgetPath& PreviousFocusPath, const FWidgetPath& NewWidgetPath, const FFocusEvent& InFocusEvent)
{
	const UInventoryGridWidget* Grid = GetGrid();
	const UInventoryCellWidget* NextCell = Grid ? Cast<UInventoryCellWidget>(ModularUI::FindUserWidgetOnPath(NewWidgetPath, *Grid)) : nullptr;
	bFocusStaysOnItem = NextCell && NextCell != this && GetItem().IsSet() && NextCell->GetItem() == GetItem();
	Super::NativeOnFocusChanging(PreviousFocusPath, NewWidgetPath, InFocusEvent);
	bFocusStaysOnItem = false;
}

// Navigation: in a grid, an item bigger than one cell is one stop while nothing is held. From any of its cells, a press goes where Slate's own
// navigation would go from the item's far edge, in the row or column focus is in, so one press leaves the item. Arriving, Slate lands on the
// item's cell nearest where focus came from. Navigation set on the cell in the designer stands.
FNavigationReply UInventoryCellWidget::NativeOnNavigation(const FGeometry& MyGeometry, const FNavigationEvent& InNavigationEvent, const FNavigationReply& InDefaultReply)
{
	// The first press after the mouse may only show the highlight, as Modular UI's First Press Shows Highlight says, where the inventory screen
	// says it is, or the menu the cell is on.
	UModularActivatableWidget* Menu = ModularUI::FindEnclosing<UInventoryScreenWidget>(*this);
	if (!Menu)
	{
		Menu = ModularUI::FindEnclosing<UModularActivatableWidget>(*this);
	}
	if (Menu)
	{
		FNavigationReply ShowReply = InDefaultReply;
		if (Menu->ShowHighlightForFirstPress(this, ShowReply))
		{
			return ShowReply;
		}
	}

	FNavigationReply OffItem = InDefaultReply;
	if (InDefaultReply.GetBoundaryRule() == EUINavigationRule::Escape && NavigateOffItem(InNavigationEvent, OffItem))
	{
		return OffItem;
	}
	return Super::NativeOnNavigation(MyGeometry, InNavigationEvent, InDefaultReply);
}

bool UInventoryCellWidget::NavigateOffItem(const FNavigationEvent& Event, FNavigationReply& OutReply) const
{
	const EUINavigation Direction = Event.GetNavigationType();
	const uint32 UserIndex = Event.GetUserIndex();
	const bool bDirectional = Direction == EUINavigation::Left || Direction == EUINavigation::Right || Direction == EUINavigation::Up || Direction == EUINavigation::Down;
	const bool bTab = Direction == EUINavigation::Next || Direction == EUINavigation::Previous;
	const UInventoryUISubsystem* Interaction = GetInteraction();
	const UInventorySubsystem* Inventory = UInventorySubsystem::Get(this);
	if ((!bDirectional && !bTab) || !Interaction || Interaction->IsHolding() || !Inventory)
	{
		return false;
	}

	// Only a grid's cells, where an item covers several. While an item is held, each press moves it one cell, so this never applies.
	const UInventoryGridWidget* Grid = GetGrid();
	const FInventoryItemHandle CellItem = Grid ? GetItem() : FInventoryItemHandle();
	if (!CellItem.IsSet())
	{
		return false;
	}

	// Already at the item's far edge, Slate's own navigation leaves it.
	const FIntPoint ExitCell = InventoryWidgets::GetItemExitCell(Placement.Cell, Inventory->GetItemPlacement(CellItem).Cell, Inventory->GetItemSize(CellItem), Direction);
	const UInventoryCellWidget* ExitWidget = ExitCell != Placement.Cell ? Grid->GetCellWidget(ExitCell) : nullptr;
	const TSharedPtr<SWidget> ExitSlate = ExitWidget ? ExitWidget->GetCachedWidget() : TSharedPtr<SWidget>();
	if (!ExitSlate.IsValid())
	{
		return false;
	}

	// Only asks the widgets around the item how they bound navigation, so a menu it's on answers with its Navigation Edge, and leaves a first
	// press waiting to be answered as it is.
	const ModularUI::FScopedNavigationProbe Probe;

	if (bDirectional)
	{
		// Slate's own search, from the far edge's cell, bounded as Slate would bound it from there: by a grid that wraps or stops, a menu that
		// keeps focus on it, or else the window. Nothing that way, and the press does nothing, rather than moving onto another of the item's
		// cells. A widget the cell is in that sends the press somewhere of its own, set in the designer, is left to send it.
		FWidgetPath ExitPath;
		FNavigationReply BoundaryReply = FNavigationReply::Escape();
		const FArrangedWidget* Boundary = FSlateApplication::Get().FindPathToWidget(ExitSlate.ToSharedRef(), ExitPath) && ExitPath.Widgets.Num() > 0
			? FindNavigationBoundaryIn(ExitPath, Event, BoundaryReply) : nullptr;
		const EUINavigationRule Rule = BoundaryReply.GetBoundaryRule();
		if (!Boundary || (Rule != EUINavigationRule::Escape && Rule != EUINavigationRule::Stop && Rule != EUINavigationRule::Wrap))
		{
			return false;
		}
		TSharedPtr<SWidget> Destination = ExitPath.GetDeepestWindow()->GetHittestGrid().FindNextFocusableWidget(ExitPath.Widgets.Last(), Direction,
			BoundaryReply, *Boundary, static_cast<int32>(UserIndex));

		// A search bounded by Stop or Wrap only lands on the bounding widget's own widgets, as Slate's does, never on one of another layer drawn
		// over the same space.
		const bool bBounded = Rule == EUINavigationRule::Stop || Rule == EUINavigationRule::Wrap;
		if (Destination.IsValid() && bBounded && !IsInside(Destination.ToSharedRef(), Boundary->Widget.Get()))
		{
			Destination.Reset();
		}
		OutReply = Destination.IsValid() ? FNavigationReply::Explicit(Destination) : FNavigationReply::Stop();
		return true;
	}

	// Tab and Shift+Tab go on in Slate's tab order from the item's last cell in the row, or its first, past the rest of its cells.
	const TSharedPtr<SWidget> ExitFocusable = FindFocusableIn(ExitSlate.ToSharedRef());
	FWidgetPath FocusablePath;
	const FArrangedWidget* Window = ExitFocusable && FSlateApplication::Get().FindPathToWidget(ExitFocusable.ToSharedRef(), FocusablePath) ? FindDeepestWindowIn(FocusablePath) : nullptr;
	if (!Window)
	{
		return false;
	}
	const FWidgetPath NextPath = FWeakWidgetPath(FocusablePath).ToNextFocusedPath(Direction, FNavigationReply::Escape(), *Window);
	if (!NextPath.IsValid() || NextPath.Widgets.Num() == 0 || &NextPath.Widgets.Last().Widget.Get() == ExitFocusable.Get())
	{
		return false;
	}
	OutReply = FNavigationReply::Explicit(NextPath.Widgets.Last().Widget);
	return true;
}

// The pointer: a grid moves the highlight across its cells itself, through Modular UI, as its items cover its cells. A slot or list entry is
// under the pointer while it's hovered, as a button is.
void UInventoryCellWidget::HandleHovered()
{
	if (!GetGrid())
	{
		RefreshHighlight();
	}
}

void UInventoryCellWidget::HandleUnhovered()
{
	if (GetGrid())
	{
		return;
	}
	RefreshHighlight();

	// A held item that isn't snapped, a mouse drag's without Snap Held Item, stops being aimed here as the pointer leaves, as it's drawn under the
	// cursor instead. Not for the cursor Modular UI hides on the highlight, which the keys and a gamepad aim with.
	const UInventoryUISubsystem* Interaction = GetInteraction();
	const UModularUICursorSubsystem* CursorSubsystem = UModularUICursorSubsystem::Get(GetOwningLocalPlayer());
	if (Interaction && Interaction->IsHolding() && !Interaction->IsHeldItemSnapped() && CursorSubsystem && CursorSubsystem->IsPointing())
	{
		StopAiming();
	}
}

void UInventoryCellWidget::Aim()
{
	UInventoryUISubsystem* Interaction = GetInteraction();
	if (Interaction && IsShownToPlayer())
	{
		Interaction->SetTarget(Container, Placement);
	}
}

void UInventoryCellWidget::StopAiming()
{
	// A held item drawn where it would land, every hold but a mouse drag's without Snap Held Item, stays on the last cells aimed at as focus
	// leaves, so it glides on from them to the next cell, and stays drawn while another window takes the keyboard.
	UInventoryUISubsystem* Interaction = GetInteraction();
	if (Interaction && IsTargeted() && !Interaction->IsHeldItemSnapped())
	{
		Interaction->ClearTarget();
	}
}

void UInventoryCellWidget::HandleClicked()
{
	// A click, or Accept: a click gives the cell focus first, so it's the highlight either way.
	if (UInventoryUISubsystem* Interaction = GetInteraction())
	{
		Interaction->ActivatePlacement(Container, Placement);
	}
}

#undef LOCTEXT_NAMESPACE
