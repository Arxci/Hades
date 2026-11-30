#include "Widgets/InventoryCellWidget.h"

#include "Blueprint/WidgetTree.h"
#include "CommonInputSubsystem.h"
#include "CommonInputTypeEnum.h"
#include "Framework/Application/SlateApplication.h"
#include "Input/HittestGrid.h"
#include "Layout/Children.h"
#include "Layout/WidgetPath.h"
#include "Widgets/SWindow.h"

#if WITH_EDITOR
#include "Editor/WidgetCompilerLog.h"
#endif

#include "InventorySubsystem.h"
#include "InventoryUISubsystem.h"
#include "InventoryWidgetHelpers.h"
#include "ModularUIFocus.h"
#include "Widgets/InventoryGridWidget.h"
#include "Widgets/InventoryScreenWidget.h"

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
	 * or the window, with Escape. Null if the path has no window.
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

void UInventoryCellWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	OnHovered().AddUObject(this, &ThisClass::HandleHovered);
	OnUnhovered().AddUObject(this, &ThisClass::StopAiming);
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
		Interaction->OnTargetChanged.AddUniqueDynamic(this, &ThisClass::HandleTargetChanged);
		Interaction->OnHoveredItemChanged.AddUniqueDynamic(this, &ThisClass::HandleHoveredItemChanged);
		Interaction->OnFocusAimChanged.AddUObject(this, &ThisClass::HandleFocusAimChanged);
	}
	if (UCommonInputSubsystem* Input = UCommonInputSubsystem::Get(GetOwningLocalPlayer()))
	{
		Input->OnInputMethodChangedNative.AddUObject(this, &ThisClass::HandleCellInputMethodChanged);
	}
	RefreshFocusShown();
	ApplyCellStyle();
}

void UInventoryCellWidget::NativeDestruct()
{
	if (UInventoryUISubsystem* Interaction = GetInteraction())
	{
		Interaction->OnHeldItemChanged.RemoveDynamic(this, &ThisClass::HandleHeldItemChanged);
		Interaction->OnTargetChanged.RemoveDynamic(this, &ThisClass::HandleTargetChanged);
		Interaction->OnHoveredItemChanged.RemoveDynamic(this, &ThisClass::HandleHoveredItemChanged);
		Interaction->OnFocusAimChanged.RemoveAll(this);
	}
	if (UCommonInputSubsystem* Input = UCommonInputSubsystem::Get(GetOwningLocalPlayer()))
	{
		Input->OnInputMethodChangedNative.RemoveAll(this);
	}

	Super::NativeDestruct();
}

void UInventoryCellWidget::HandleHeldItemChanged()
{
	RefreshFocusShown();
	ApplyCellStyle();
}

void UInventoryCellWidget::HandleTargetChanged()
{
	RefreshFocusShown();
}

void UInventoryCellWidget::HandleHoveredItemChanged(FInventoryItemHandle Item)
{
	RefreshFocusShown();
}

void UInventoryCellWidget::HandleFocusAimChanged()
{
	RefreshFocusShown();
}

void UInventoryCellWidget::HandleCellInputMethodChanged(ECommonInputType InputType)
{
	RefreshFocusShown();
	ApplyCellStyle();
}

void UInventoryCellWidget::ApplyCellStyle()
{
	const UInventoryUISubsystem* Interaction = GetInteraction();
	const UCommonInputSubsystem* Input = UCommonInputSubsystem::Get(GetOwningLocalPlayer());
	const bool bMouse = Input && Input->GetCurrentInputType() == ECommonInputType::MouseAndKeyboard;

	TSubclassOf<UCommonButtonStyle> Wanted = IdleStyle;
	if (HoldingStyle && Interaction && Interaction->IsHolding())
	{
		Wanted = HoldingStyle;
	}
	else if (FocusStyle && bFocusShown)
	{
		Wanted = FocusStyle;
	}
	else if (MouseStyle && bMouse)
	{
		Wanted = MouseStyle;
	}

	const UCommonButtonStyle* Current = GetStyle();
	if (Wanted && (!Current || Current->GetClass() != Wanted))
	{
		SetStyle(Wanted);
	}
}

bool UInventoryCellWidget::IsAimedByFocus() const
{
	const UInventoryUISubsystem* Interaction = GetInteraction();
	return bHasFocus && Interaction && IsTargeted() && (InventoryWidgets::IsGamepadInUse(GetOwningLocalPlayer()) || Interaction->IsFocusAiming());
}

void UInventoryCellWidget::RefreshFocusShown()
{
	// Only the cell focus is on works anything out, so the rest of a grid costs nothing as the target and hover move.
	bool bNowShown = false;
	if (bHasFocus && IsAimedByFocus())
	{
		// Not while an item is held, as the placement preview shows where it goes, nor while another item is hovered, so one thing is lit at a time.
		const UInventoryUISubsystem* Interaction = GetInteraction();
		const UInventorySubsystem* Inventory = UInventorySubsystem::Get(this);
		const FInventoryItemHandle Hovered = Interaction->GetHoveredItem();
		const bool bOtherHovered = Hovered.IsSet() && Hovered != GetItem() && Inventory && Inventory->IsValidItem(Hovered);
		bNowShown = !Interaction->IsHolding() && !bOtherHovered;
	}

	if (bNowShown != bFocusShown)
	{
		bFocusShown = bNowShown;
		ApplyCellStyle();
		OnFocusShownChanged(bFocusShown);
	}
}

// Gamepads aim by focus. Hover alone isn't enough: an item drawn over a grid cell takes the cell's hover.
// With a mouse, focus still comes to a cell as a screen opens, a menu closes, or a menu keeps its focus, but the mouse does the aiming, unless
// focus aims and the mouse hasn't moved since: the keyboard aimed last, such as as a menu opened from the keyboard closes, or the screen
// aimed at where focus starts as it opened. Focus coming back aims again then.
void UInventoryCellWidget::NativeOnAddedToFocusPath(const FFocusEvent& InFocusEvent)
{
	Super::NativeOnAddedToFocusPath(InFocusEvent);
	bHasFocus = true;

	UInventoryUISubsystem* Interaction = GetInteraction();
	const bool bGamepad = InventoryWidgets::IsGamepadInUse(GetOwningLocalPlayer());
	if (!bGamepad && Interaction && InFocusEvent.GetCause() == EFocusCause::Navigation)
	{
		// First, so whatever the aim changes sees the keyboard aiming.
		Interaction->BeginFocusAim();
	}
	if (bGamepad || (Interaction && Interaction->IsFocusAiming()))
	{
		Aim(true);
	}
	RefreshFocusShown();
}

void UInventoryCellWidget::ShowFocusAim()
{
	UInventoryUISubsystem* Interaction = GetInteraction();
	if (!Interaction)
	{
		return;
	}
	if (!InventoryWidgets::IsGamepadInUse(GetOwningLocalPlayer()))
	{
		Interaction->BeginFocusAim();
	}
	Aim(true);
	RefreshFocusShown();
}

void UInventoryCellWidget::NativeOnRemovedFromFocusPath(const FFocusEvent& InFocusEvent)
{
	Super::NativeOnRemovedFromFocusPath(InFocusEvent);
	bHasFocus = false;
	StopAiming();
	RefreshFocusShown();
}

// Navigation: in a grid, an item bigger than one cell is one stop while nothing is held. From any of its cells, a press goes where Slate's own
// navigation would go from the item's far edge, in the row or column focus is in, so one press leaves the item. Arriving, Slate lands on the
// item's cell nearest where focus came from. Navigation set on the cell in the designer stands.
FNavigationReply UInventoryCellWidget::NativeOnNavigation(const FGeometry& MyGeometry, const FNavigationEvent& InNavigationEvent, const FNavigationReply& InDefaultReply)
{
	// The first press after the mouse may only show where focus is, as Modular UI's First Press Shows Focus says.
	if (UInventoryScreenWidget* Screen = ModularUI::FindEnclosing<UInventoryScreenWidget>(*this))
	{
		FNavigationReply ShowReply = InDefaultReply;
		if (Screen->ShowSelectionForFirstPress(this, ShowReply))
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
	const UInventoryGridWidget* Grid = ModularUI::FindEnclosing<UInventoryGridWidget>(*this);
	const FInventoryItemHandle CellItem = Grid && Grid->GetCellWidget(Placement.Cell) == this ? GetItem() : FInventoryItemHandle();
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

// The focused button takes Accept before any action binding sees the key, and keyboard focus doesn't follow the mouse. So with the
// mouse in use, Accept on a focused cell acts on what the mouse aims at, such as the hovered item, rather than on the cell. Keyboard
// navigation aims at the cell it focuses, so it still acts on that one.
FReply UInventoryCellWidget::NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const UCommonInputSubsystem* Input = UCommonInputSubsystem::Get(GetOwningLocalPlayer());
	UInventoryUISubsystem* Interaction = GetInteraction();
	const bool bMouse = Input && Input->GetCurrentInputType() == ECommonInputType::MouseAndKeyboard;
	if (bMouse && Interaction && FSlateApplication::Get().GetNavigationActionFromKey(InKeyEvent) == EUINavigationAction::Accept)
	{
		if (!InKeyEvent.IsRepeat())
		{
			Interaction->ActivateAimed();
		}
		return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(InGeometry, InKeyEvent);
}

void UInventoryCellWidget::HandleHovered()
{
	// After the keyboard aimed, the mouse takes over once it moves, not as the cell comes under a still cursor, such as as a menu over it closes.
	UInventoryUISubsystem* Interaction = GetInteraction();
	if (Interaction && Interaction->ShouldMouseWait())
	{
		return;
	}
	Aim(false);
}

void UInventoryCellWidget::Aim(bool bByFocus)
{
	UInventoryUISubsystem* Interaction = GetInteraction();
	if (!Interaction)
	{
		return;
	}

	Interaction->SetTarget(Container, Placement);
	const FInventoryItemHandle CellItem = GetItem();
	if (bByFocus || CellItem.IsSet() || !Interaction->GetStyle().bKeepLastHoveredItem)
	{
		Interaction->SetHoveredItem(CellItem);
	}
}

void UInventoryCellWidget::StopAiming()
{
	// A snapped held item stays on the last cells aimed at.
	const UInventoryUISubsystem* Interaction = GetInteraction();
	if (IsTargeted() && !(Interaction->GetStyle().bSnapHeldItem && Interaction->IsHolding()))
	{
		GetInteraction()->ClearTarget();
	}
}

void UInventoryCellWidget::HandleClicked()
{
	if (UInventoryUISubsystem* Interaction = GetInteraction())
	{
		// With the mouse in use, only the mouse clicks a cell, as Accept's key acts on what's aimed before the cell sees it: the mouse takes over.
		const UCommonInputSubsystem* Input = UCommonInputSubsystem::Get(GetOwningLocalPlayer());
		if (Input && Input->GetCurrentInputType() == ECommonInputType::MouseAndKeyboard)
		{
			Interaction->EndFocusAim();
		}
		Interaction->ActivatePlacement(Container, Placement);
	}
}

#undef LOCTEXT_NAMESPACE
