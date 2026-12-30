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

	/**
	 * For a search that repeats Slate's own navigation from Start, a cell's widget: the path to it, in Out Path, and what bounds navigation from
	 * it, as Find Navigation Boundary In finds it, with its rule in Out Reply. The boundary is arranged in Out Path, so it lasts as long as Out
	 * Path does. Null when Slate should navigate by itself instead: Start isn't drawn in a window, or a widget around it sends the press
	 * somewhere of its own, set in the designer. Ask it inside a Scoped Navigation Probe.
	 */
	const FArrangedWidget* FindSearchBoundary(const TSharedRef<SWidget>& Start, const FNavigationEvent& Event, FWidgetPath& OutPath, FNavigationReply& OutReply)
	{
		OutReply = FNavigationReply::Escape();
		const FArrangedWidget* Boundary = FSlateApplication::Get().FindPathToWidget(Start, OutPath) && OutPath.Widgets.Num() > 0
			? FindNavigationBoundaryIn(OutPath, Event, OutReply) : nullptr;
		const EUINavigationRule Rule = OutReply.GetBoundaryRule();
		const bool bSearchable = Rule == EUINavigationRule::Escape || Rule == EUINavigationRule::Stop || Rule == EUINavigationRule::Wrap;
		return bSearchable ? Boundary : nullptr;
	}

	/** The direction opposite Direction: Down for Up, Right for Left, and the other way round. Invalid for any other, such as Next. */
	EUINavigation GetOppositeDirection(EUINavigation Direction)
	{
		switch (Direction)
		{
		case EUINavigation::Up: return EUINavigation::Down;
		case EUINavigation::Down: return EUINavigation::Up;
		case EUINavigation::Left: return EUINavigation::Right;
		case EUINavigation::Right: return EUINavigation::Left;
		default: return EUINavigation::Invalid;
		}
	}

	/** The most steps a wrap takes back across a boundary, in case a layout never ends one. */
	constexpr int32 MaxWrapSteps = 256;

	/**
	 * Slate's own search for the next widget that takes focus in Direction from the widget Path ends in, bounded by Boundary with Boundary
	 * Reply's rule, as Find Search Boundary found them. A search bounded by Stop or Wrap only lands on the bounding widget's own widgets, as
	 * Slate's does, never on one of another layer drawn over the same space. Wrap is searched as Stop, then, with nothing inside that way, as
	 * the farthest widget inside the other way, found a step at a time. Slate's own wrap starts again from the boundary's far side, where a
	 * widget the boundary is drawn in that takes focus, such as the game viewport, can come first and end it: only Slate's own navigation
	 * can have the search pass over those. Null when nothing that way takes focus, or Wrap only comes back to where it started.
	 */
	TSharedPtr<SWidget> FindNextFocusableFrom(const FWidgetPath& Path, EUINavigation Direction, const FNavigationReply& BoundaryReply, const FArrangedWidget& Boundary,
		uint32 UserIndex)
	{
		FHittestGrid& HittestGrid = Path.GetDeepestWindow()->GetHittestGrid();
		const TSharedRef<SWidget> Start = Path.Widgets.Last().Widget;
		const EUINavigationRule Rule = BoundaryReply.GetBoundaryRule();
		if (Rule != EUINavigationRule::Stop && Rule != EUINavigationRule::Wrap)
		{
			return HittestGrid.FindNextFocusableWidget(Path.Widgets.Last(), Direction, BoundaryReply, Boundary, static_cast<int32>(UserIndex));
		}

		const auto FindNextInside = [&HittestGrid, &Boundary, UserIndex](const FArrangedWidget& From, EUINavigation Toward)
		{
			TSharedPtr<SWidget> Next = HittestGrid.FindNextFocusableWidget(From, Toward, FNavigationReply::Stop(), Boundary, static_cast<int32>(UserIndex));
			if (Next.IsValid() && !IsInside(Next.ToSharedRef(), Boundary.Widget.Get()))
			{
				Next.Reset();
			}
			return Next;
		};
		const TSharedPtr<SWidget> Destination = FindNextInside(Path.Widgets.Last(), Direction);
		const EUINavigation Back = GetOppositeDirection(Direction);
		if (Destination.IsValid() || Rule != EUINavigationRule::Wrap || Back == EUINavigation::Invalid)
		{
			return Destination;
		}

		TSharedRef<SWidget> Farthest = Start;
		for (int32 Step = 0; Step < MaxWrapSteps; ++Step)
		{
			FWidgetPath StepPath;
			if (!FSlateApplication::Get().FindPathToWidget(Farthest, StepPath) || StepPath.Widgets.Num() == 0)
			{
				break;
			}
			const TSharedPtr<SWidget> Next = FindNextInside(StepPath.Widgets.Last(), Back);
			if (!Next.IsValid())
			{
				break;
			}
			Farthest = Next.ToSharedRef();
		}
		return &Farthest.Get() == &Start.Get() ? TSharedPtr<SWidget>() : TSharedPtr<SWidget>(Farthest);
	}

	/** The cell of Grid that Widget is drawn in, such as the button inside a cell that takes focus. Null for any other widget. */
	const UInventoryCellWidget* FindGridCellOf(const UInventoryGridWidget& Grid, const TSharedRef<SWidget>& Widget)
	{
		FWidgetPath Path;
		const UInventoryCellWidget* Cell = FSlateApplication::Get().FindPathToWidget(Widget, Path)
			? Cast<UInventoryCellWidget>(ModularUI::FindUserWidgetOnPath(Path, Grid)) : nullptr;
		return Cell && Grid.GetCellWidget(Cell->GetPlacement().Cell) == Cell ? Cell : nullptr;
	}

#if WITH_EDITOR
	// Helpers for the compile checks, which only the editor runs.

	/**
	 * Whether a button style's Normal Hovered looks different from its Normal Base, so a cell looks different with the pointer on it and off
	 * it. Never for a style with Single Material ticked: Common UI draws every state of it with its one material brush, so its Normal Base and
	 * Normal Hovered aren't used, and whatever changes its look under the pointer is the material's, or the cell's graph's, to say.
	 */
	bool HasHoverLook(UCommonButtonStyle& Look)
	{
		if (Look.bSingleMaterial)
		{
			return false;
		}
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

	// Common UI draws a style's Normal Hovered only while the pointer, or the cursor hidden on the highlight, is on the cell's own button, and its
	// Normal Base otherwise: in a grid cell's half of a gap, which the cell still counts as the pointer on it, and, with Always Show Highlight,
	// once the pointer leaves the cell with the highlight, which keeps it. So Highlight Style's Normal Base is what lights the highlight then.
	UCommonButtonStyle* HighlightLook = HighlightStyle ? Cast<UCommonButtonStyle>(HighlightStyle->GetDefaultObject()) : nullptr;
	if (!HighlightLook && GetDefault<UModularUISettings>()->bAlwaysShowHighlight)
	{
		CompileLog.Note(LOCTEXT("NoHighlightStyle", "Always Show Highlight is on (Project Settings > Plugins > Modular UI > Highlight), but Highlight Style is empty, so an empty grid cell, slot or list entry with the highlight looks lit only through Style's hovered look, while the pointer, or the cursor hidden on it while the keys or a gamepad step, is on it: once the pointer leaves it, such as off the grid, it keeps the highlight but looks like a cell without it. Give it a Highlight Style."));
	}
	if (HighlightLook && HasHoverLook(*HighlightLook))
	{
		CompileLog.Note(LOCTEXT("HighlightStyleHoverDiffers", "Highlight Style's Normal Hovered differs from its Normal Base, so a cell with the highlight looks one way while the pointer, or the cursor hidden on it while the keys or a gamepad step, is on it, and another while the pointer is in a grid cell's half of a gap, or, with Always Show Highlight on, anywhere else, such as off the grid. Give Normal Base and Normal Hovered the same lit look."));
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
	HighlightHold.End();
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
	// What was lit as its screen closed stays lit for as long as the close shows. And the cell says no more of where the highlight is, as another
	// screen may have it by then.
	if (ModularUI::FindClosingMenu(*this))
	{
		return;
	}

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

	// Focus back on a cell that kept it through its absence changes nothing: it shows the highlight still, so nothing plays.
	HighlightHold.End();
	bHasFocus = true;

	const EFocusCause Cause = InFocusEvent.GetCause();
	Aim();
	RefreshHighlight(Cause == EFocusCause::Mouse || Cause == EFocusCause::Navigation);
}

void UInventoryCellWidget::NativeOnRemovedFromFocusPath(const FFocusEvent& InFocusEvent)
{
	Super::NativeOnRemovedFromFocusPath(InFocusEvent);

	// The menu the cell is on is about to give focus back, as after a press on a tab or an entry of an action bar, which take no focus: the
	// cell goes on counting itself focused, so the highlight, the hovered item and the held item's aim stay as they are, until focus is back
	// on it, or the hold is let go, as focus goes somewhere else. Let go toward another cell of this cell's item, the item stays lit, as it
	// does when focus moves there directly.
	const bool bHeld = HighlightHold.BeginIfPrepared(*this, [this](const FWidgetPath* NewFocusPath)
	{
		bFocusStaysOnItem = NewFocusPath && DoesFocusStayOnItem(*NewFocusPath);
		LoseFocus();
		bFocusStaysOnItem = false;
	});
	if (!bHeld)
	{
		LoseFocus();
	}
}

void UInventoryCellWidget::LoseFocus()
{
	bHasFocus = false;
	StopAiming();
	RefreshHighlight();
}

// Slate records the new focus only after this, and the base tells the cell it left the focus path from inside it, so the new path says where
// focus goes as the cell leaves. To another cell of this cell's item in its grid, such as as the pointer crosses a big item's cells, this cell
// says nothing as it loses focus, and that cell says whether it shows the highlight as it takes it, so the item stays lit and its sound doesn't
// play again, with Always Show Highlight on or off: the pointer on one of an item's cells is on all of them, so this cell still showed the
// highlight as the grid saw the pointer reach that cell. To somewhere the menu the cell is on takes focus back from, such as the game viewport
// after a press on a tab, the cell keeps its focus meanwhile, as Highlight Hold decides here, before the base runs.
void UInventoryCellWidget::NativeOnFocusChanging(const FWeakWidgetPath& PreviousFocusPath, const FWidgetPath& NewWidgetPath, const FFocusEvent& InFocusEvent)
{
	bFocusStaysOnItem = DoesFocusStayOnItem(NewWidgetPath);
	HighlightHold.PrepareForFocusChange(*this, bHasFocus, NewWidgetPath, InFocusEvent);
	Super::NativeOnFocusChanging(PreviousFocusPath, NewWidgetPath, InFocusEvent);
	HighlightHold.ClearPrepared();
	bFocusStaysOnItem = false;
}

bool UInventoryCellWidget::DoesFocusStayOnItem(const FWidgetPath& NewFocusPath) const
{
	const UInventoryGridWidget* Grid = GetGrid();
	const UInventoryCellWidget* NextCell = Grid ? Cast<UInventoryCellWidget>(ModularUI::FindUserWidgetOnPath(NewFocusPath, *Grid)) : nullptr;
	return NextCell && NextCell != this && GetItem().IsSet() && NextCell->GetItem() == GetItem();
}

// Navigation: in a grid, an item bigger than one cell is one stop while nothing is held. From any of its cells, a press goes where Slate's own
// navigation would go from the item's far edge, in the row or column focus is in, so one press leaves the item. Arriving, Slate lands on the
// item's cell nearest where focus came from. While an item is held and aimed at the grid, an arrow key, the D-pad or the stick moves the held
// item instead, to the next spot that way where it's drawn somewhere new and covers no locked cell. Navigation set on the cell in the designer
// stands.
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

	FNavigationReply ItemReply = InDefaultReply;
	if (InDefaultReply.GetBoundaryRule() == EUINavigationRule::Escape && (StepHeldItem(InNavigationEvent, ItemReply) || NavigateOffItem(InNavigationEvent, ItemReply)))
	{
		return ItemReply;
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

	// Only a grid's cells, where an item covers several. While an item is held, every cell is a stop to aim it at, and in a grid Step Held Item
	// moves the held item itself, so this never applies.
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

	// What bounds the press from the far edge's cell, as Slate would bound it from there: a grid that wraps or stops, a menu that keeps focus
	// on it, or else the window, for the arrow keys, a gamepad's directions, Tab and Shift+Tab alike. A widget the cell is in that sends the
	// press somewhere of its own, set in the designer, is left to send it.
	FWidgetPath ExitPath;
	FNavigationReply BoundaryReply = FNavigationReply::Escape();
	const FArrangedWidget* Boundary = FindSearchBoundary(ExitSlate.ToSharedRef(), Event, ExitPath, BoundaryReply);
	if (!Boundary)
	{
		return false;
	}

	if (bDirectional)
	{
		// Slate's own search, from the far edge's cell. Nothing that way, and the press does nothing, rather than moving onto another of the
		// item's cells.
		const TSharedPtr<SWidget> Destination = FindNextFocusableFrom(ExitPath, Direction, BoundaryReply, *Boundary, UserIndex);
		OutReply = Destination.IsValid() ? FNavigationReply::Explicit(Destination) : FNavigationReply::Stop();
		return true;
	}

	// Tab and Shift+Tab go on in Slate's tab order from the item's last cell in the row, or its first, past the rest of its cells, with the
	// same boundary and rule Slate's own navigation would hand its tab order from that cell. So Tab leaves a big item for exactly where it
	// would go from a one-cell item at the same spot, and never past a grid or a menu that stops it.
	const TSharedPtr<SWidget> ExitFocusable = FindFocusableIn(ExitSlate.ToSharedRef());
	FWidgetPath FocusablePath;
	if (!ExitFocusable || !FSlateApplication::Get().FindPathToWidget(ExitFocusable.ToSharedRef(), FocusablePath) || FocusablePath.Widgets.Num() == 0)
	{
		return false;
	}
	const FWidgetPath NextPath = FWeakWidgetPath(FocusablePath).ToNextFocusedPath(Direction, BoundaryReply, *Boundary);
	if (NextPath.IsValid() && NextPath.Widgets.Num() > 0 && &NextPath.Widgets.Last().Widget.Get() != ExitFocusable.Get())
	{
		OutReply = FNavigationReply::Explicit(NextPath.Widgets.Last().Widget);
		return true;
	}

	// Nothing further in tab order inside a widget that stops it: the press does nothing, as an arrow key toward that edge does, rather than
	// moving onto another of the item's cells. Bounded any other way, Slate's own navigation answers.
	if (BoundaryReply.GetBoundaryRule() == EUINavigationRule::Stop)
	{
		OutReply = FNavigationReply::Stop();
		return true;
	}
	return false;
}

bool UInventoryCellWidget::StepHeldItem(const FNavigationEvent& Event, FNavigationReply& OutReply)
{
	const EUINavigation Direction = Event.GetNavigationType();
	const uint32 UserIndex = Event.GetUserIndex();
	const bool bDirectional = Direction == EUINavigation::Left || Direction == EUINavigation::Right || Direction == EUINavigation::Up || Direction == EUINavigation::Down;
	const UInventoryUISubsystem* Interaction = GetInteraction();
	const UInventorySubsystem* Inventory = UInventorySubsystem::Get(this);
	const UInventoryGridWidget* Grid = GetGrid();
	if (!bDirectional || !Interaction || !Interaction->IsHeldItemSnapped() || !Inventory || !Grid || !Container.IsSet() || Interaction->GetTargetContainer() != Container)
	{
		return false;
	}

	// The search starts from the cell the held item is aimed at, which the pointer may have moved it to, away from the cell with focus; or from
	// the cell with focus while it's aimed at no cell of the grid, such as by the pointer beyond its outer cells and the gaps around them.
	const UInventoryCellWidget* Aimed = Grid->GetCellWidget(Interaction->GetTargetPlacement().Cell);
	const UInventoryCellWidget* Start = Aimed ? Aimed : this;
	const TSharedPtr<SWidget> StartSlate = Start->GetCachedWidget();
	if (!StartSlate.IsValid())
	{
		return false;
	}

	const FIntPoint HeldSize = Interaction->GetHeldSize();
	TSharedPtr<SWidget> Found;
	FIntPoint StepCell = FIntPoint::ZeroValue;
	InventoryWidgets::EInventoryHeldItemStep Step = InventoryWidgets::EInventoryHeldItemStep::Stop;
	{
		// Only asks the widgets around the grid how they bound navigation, so the grid answers with its Navigation Edge, and leaves a first
		// press waiting to be answered as it is.
		const ModularUI::FScopedNavigationProbe Probe;

		// Bounded as Slate would bound it from the cell the search starts from: by a grid that wraps or stops, a menu that keeps focus on it,
		// or else the window. Every cell of the grid is inside the same widgets, so the same bounds hold from each. A widget around the grid
		// that sends the press somewhere of its own, set in the designer, is left to send it.
		FWidgetPath StartPath;
		FNavigationReply BoundaryReply = FNavigationReply::Escape();
		const FArrangedWidget* Boundary = FindSearchBoundary(StartSlate.ToSharedRef(), Event, StartPath, BoundaryReply);
		if (!Boundary)
		{
			return false;
		}

		// Slate's own search from a cell. The widget it found last, kept in Found, is the one the step goes to.
		const auto FindNext = [&](const FIntPoint& From, FIntPoint& OutFound) -> InventoryWidgets::EInventoryStepFind
		{
			const UInventoryCellWidget* FromCell = Grid->GetCellWidget(From);
			const TSharedPtr<SWidget> FromSlate = FromCell ? FromCell->GetCachedWidget() : TSharedPtr<SWidget>();
			FWidgetPath FromPath;
			const bool bDrawn = FromSlate.IsValid() && FSlateApplication::Get().FindPathToWidget(FromSlate.ToSharedRef(), FromPath) && FromPath.Widgets.Num() > 0;
			Found = bDrawn ? FindNextFocusableFrom(FromPath, Direction, BoundaryReply, *Boundary, UserIndex) : TSharedPtr<SWidget>();
			if (!Found.IsValid())
			{
				return InventoryWidgets::EInventoryStepFind::Nothing;
			}
			const UInventoryCellWidget* FoundCell = FindGridCellOf(*Grid, Found.ToSharedRef());
			if (!FoundCell)
			{
				return InventoryWidgets::EInventoryStepFind::OtherWidget;
			}
			OutFound = FoundCell->GetPlacement().Cell;
			return InventoryWidgets::EInventoryStepFind::Cell;
		};
		const auto GetLanding = [&](const FIntPoint& AimedCell)
		{
			return Interaction->GetLandingPlacementAt(Container, FInventoryPlacement::AtCell(AimedCell));
		};

		// Locked cells are the ones past the container's capacity, as the inventory says.
		const auto IsLandingUsable = [&](const FInventoryPlacement& Spot)
		{
			return InventoryWidgets::CoversOnlyUsableCells(Spot.Cell, HeldSize, [&](const FIntPoint& Covered)
			{
				return Inventory->IsPlacementUsable(Container, FInventoryPlacement::AtCell(Covered));
			});
		};
		Step = InventoryWidgets::FindHeldItemStep(Start->GetPlacement().Cell, Placement.Cell, Interaction->GetLandingPlacement(), FindNext, GetLanding,
			IsLandingUsable, StepCell);
	}

	// Back on the cell with focus, after the pointer aimed the held item elsewhere: Slate gives no focus to the cell that has it, so it aims
	// here itself, as focus arriving would.
	if (Step == InventoryWidgets::EInventoryHeldItemStep::AimFocusedCell)
	{
		Aim();
	}
	const bool bMovesFocus = Step == InventoryWidgets::EInventoryHeldItemStep::FocusCell || Step == InventoryWidgets::EInventoryHeldItemStep::Leave;
	OutReply = bMovesFocus && Found.IsValid() ? FNavigationReply::Explicit(Found) : FNavigationReply::Stop();
	return true;
}

// The pointer: a grid moves the highlight across its cells itself, through Modular UI, as its items cover its cells. A slot or list entry is
// under the pointer while it's hovered, as a button is. The hover is the player's as the player moves the mouse onto it, so a slot that kept
// focus as the pointer left it sounds again as the pointer comes back, with Always Show Highlight off. The moves Slate and Modular UI make
// where the cursor already is, such as as a menu over the screen closes, and the cursor a gamepad or the keys move, never are.
void UInventoryCellWidget::HandleHovered()
{
	if (!GetGrid())
	{
		const UModularUICursorSubsystem* CursorSubsystem = UModularUICursorSubsystem::Get(GetOwningLocalPlayer());
		RefreshHighlight(CursorSubsystem && CursorSubsystem->IsPlayerMovingPointer());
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
	// A click, or Accept: a click gives the cell focus first, so it's the highlight either way. Accept while a mouse drag holds an item, the
	// button still down, puts the item down where the pointer aims, as letting go there would, and the screen moves the highlight there.
	UInventoryUISubsystem* Interaction = GetInteraction();
	if (!Interaction)
	{
		return;
	}
	UInventoryScreenWidget* Screen = Interaction->IsHeldByDrag() ? ModularUI::FindEnclosing<UInventoryScreenWidget>(*this) : nullptr;
	if (Screen)
	{
		Screen->PlaceDraggedItem();
		return;
	}
	Interaction->ActivatePlacement(Container, Placement);
}

#undef LOCTEXT_NAMESPACE
