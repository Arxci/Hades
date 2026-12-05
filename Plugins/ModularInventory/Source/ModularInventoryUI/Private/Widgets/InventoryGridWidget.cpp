#include "Widgets/InventoryGridWidget.h"

#include "Animation/WidgetAnimation.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "CoreGlobals.h"
#include "Engine/LocalPlayer.h"
#include "Framework/Application/SlateUser.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Styling/SlateBrush.h"

#include "Data/InventoryContainerLayout.h"
#include "InventorySubsystem.h"
#include "InventoryUISubsystem.h"
#include "InventoryWidgetHelpers.h"
#include "ModularInventory.h"
#include "ModularUICursorSubsystem.h"
#include "Widgets/InventoryCellWidget.h"
#include "Widgets/InventoryDragDropOperation.h"
#include "Widgets/InventoryGridLinesWidget.h"
#include "Widgets/InventoryItemWidget.h"

#if WITH_EDITOR
#include "Editor/WidgetCompilerLog.h"
#endif

namespace
{
	// Bottom to top. The highlighted item goes above the others, so a glow around it isn't covered. Items moved aside to make room for the held
	// item go above the held item's own spot, which they may move into, and under Placement Preview and the held item, as they glide out from
	// under them. The layer under the cells draws nothing and the lines take no pointer, so neither covers the other.
	constexpr int32 HitLayerZOrder = 0;
	constexpr int32 LinesZOrder = 0;
	constexpr int32 CellZOrder = 1;
	constexpr int32 ItemZOrder = 2;
	constexpr int32 HighlightedItemZOrder = 3;
	constexpr int32 MovedAsideZOrder = 4;
	constexpr int32 PreviewZOrder = 5;
	constexpr int32 HeldZOrder = 6;
}

UInventoryGridWidget::UInventoryGridWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
	, ItemPool(*this)
{
}

#if WITH_EDITOR
void UInventoryGridWidget::ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledWidgetTree(BlueprintWidgetTree, CompileLog);

	// The grid moves and sizes Placement Preview through its slot in Grid Canvas: anywhere else, it stays where it's laid out.
	const UWidget* Preview = BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(UInventoryGridWidget, PlacementPreview));
	const UWidget* Canvas = BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(UInventoryGridWidget, GridCanvas));
	if (Preview && Canvas && Preview->GetParent() != Canvas)
	{
		CompileLog.Warning(NSLOCTEXT("InventoryGridWidget", "PreviewOutsideCanvas", "Placement Preview isn't directly inside Grid Canvas, so the grid can't move or size it: it stays where it's laid out, instead of covering the cells the held item would take. Move it into Grid Canvas."));
	}
}

void UInventoryGridWidget::ValidateCompiledDefaults(IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledDefaults(CompileLog);

	// A grid that only displays items may leave its cells out, as Cell Class says, so an empty one is a note.
	if (!CellClass)
	{
		CompileLog.Note(NSLOCTEXT("InventoryGridWidget", "NoCellClass", "Cell Class is empty, so the grid has no cells: nothing in it takes the highlight, and the keys, a gamepad and the pointer can't reach its spots, so only its items show. Set a Cell Class, unless the grid only displays items; then put Grid Canvas in a Size Box."));
	}

	// Without Item Class, no item shows. A Blueprint that's only a base for other grids, or one made from a game's own grid class, which may
	// set it in C++, gets a note rather than a warning.
	if (!ItemClass)
	{
		const UClass* NativeParent = GetParentNativeClass(GetClass());
		const FText Message = NSLOCTEXT("InventoryGridWidget", "NoItemClass", "Item Class is empty, so the grid draws no items, and no held item on the cells it would land on. Set an item widget class.");
		if (NativeParent == UInventoryGridWidget::StaticClass() && !GetClass()->HasAnyClassFlags(CLASS_Abstract))
		{
			CompileLog.Warning(Message);
		}
		else
		{
			CompileLog.Note(Message);
		}
	}
}
#endif

template <typename WidgetT>
WidgetT* UInventoryGridWidget::MakeChildWidget(TSubclassOf<WidgetT> Class)
{
	WidgetT* Widget = CreateWidget<WidgetT>(this, Class);
#if WITH_EDITOR
	if (Widget && IsDesignTime())
	{
		Widget->SetDesignerFlags(GetDesignerFlags());
	}
#endif
	return Widget;
}

void UInventoryGridWidget::NativePreConstruct()
{
	Super::NativePreConstruct();

#if WITH_EDITOR
	if (IsDesignTime())
	{
		RefreshDesignerPreview();
	}
#endif
}

#if WITH_EDITOR
void UInventoryGridWidget::SetDesignerPreview(FIntPoint GridSize, const TArray<FInventoryItemPreview>& Items)
{
	PreviewGridSize = GridSize;
	PreviewAddedCells = 0;
	PreviewItems = Items;

	// Until the grid is built there's nothing to draw on, and building it draws them.
	if (IsDesignTime() && GetCachedWidget().IsValid())
	{
		RefreshDesignerPreview();
	}
}

void UInventoryGridWidget::RefreshDesignerPreview()
{
	if (!GridCanvas)
	{
		return;
	}

	if (!PreviewLayout)
	{
		PreviewLayout = NewObject<UInventoryContainerLayout>(this, NAME_None, RF_Transient);
	}
	// A grid that grows with upgrades, given the preview's added cells, so the designer shows a grown row with its disabled cells.
	PreviewLayout->Type = EInventoryContainerType::Grid;
	PreviewLayout->GridSize = PreviewGridSize.ComponentMax(FIntPoint::ZeroValue);
	PreviewLayout->GridGrowth = EInventoryGridGrowth::WithUpgrades;
	PreviewLayout->MaxRows = 0;

	// Built afresh each time, as the designer runs this again whenever the widget changes.
	ClearCells();
	const bool bHasPreviewGrid = PreviewGridSize.X > 0 && PreviewGridSize.Y > 0;
	const int32 PreviewCapacity = PreviewLayout->GetCellCount() + FMath::Max(0, PreviewAddedCells);
	RebuildCells(bHasPreviewGrid ? PreviewLayout.Get() : nullptr, bHasPreviewGrid ? PreviewLayout->GetGridRowsAtCapacity(PreviewCapacity) : 0, PreviewCapacity);

	for (UInventoryItemWidget* ItemWidget : PreviewItemWidgets)
	{
		if (ItemWidget)
		{
			ItemWidget->RemoveFromParent();
		}
	}
	PreviewItemWidgets.Reset();

	for (const FInventoryItemPreview& Entry : PreviewItems)
	{
		const UInventoryItemDefinition* Definition = Entry.Definition;
		UInventoryItemWidget* ItemWidget = Definition && ItemClass ? MakeChildWidget<UInventoryItemWidget>(ItemClass) : nullptr;
		if (!ItemWidget)
		{
			continue;
		}

		UCanvasPanelSlot* ItemSlot = GridCanvas->AddChildToCanvas(ItemWidget);
		ItemSlot->SetPosition(GetCellPosition(Entry.Cell));
		ItemSlot->SetSize(GetCellsExtent(Definition->GetSize(Entry.bRotated)));
		ItemSlot->SetZOrder(Entry.bHighlighted ? HighlightedItemZOrder : ItemZOrder);
		ItemWidget->ShowPreview(Entry, CellSize, CellGap);
		PreviewItemWidgets.Add(ItemWidget);
	}
}
#endif

void UInventoryGridWidget::NativeConstruct()
{
	Super::NativeConstruct();

	RegistryListener.Bind(this, FOnInventoryRegistryChanged::FDelegate::CreateUObject(this, &ThisClass::HandleRegistryChanged));
	if (UInventoryUISubsystem* Interaction = GetInteraction())
	{
		Interaction->OnTargetChanged.AddUniqueDynamic(this, &ThisClass::HandleTargetChanged);
		Interaction->OnHeldItemChanged.AddUniqueDynamic(this, &ThisClass::HandleHeldItemChanged);
		Interaction->OnHoveredItemChanged.AddUniqueDynamic(this, &ThisClass::HandleHighlightChanged);
		Interaction->OnSelectedItemChanged.AddUniqueDynamic(this, &ThisClass::HandleHighlightChanged);
	}

	if (UCanvasPanelSlot* PreviewSlot = PlacementPreview ? Cast<UCanvasPanelSlot>(PlacementPreview->Slot) : nullptr)
	{
		PreviewSlot->SetZOrder(PreviewZOrder);
	}

	if (ContainerTag.IsValid())
	{
		if (APlayerController* Player = GetOwningPlayer())
		{
			Player->OnPossessedPawnChanged.AddUniqueDynamic(this, &ThisClass::HandlePawnChanged);
		}
		Container = InventoryWidgets::FindPlayerContainer(*this, ContainerTag);
	}
	Refresh();

	// Shown again, every item starts where it's drawn now, rather than gliding on from where it was as the grid was last shown.
	for (TPair<FInventoryItemHandle, FItemEntry>& Pair : ItemEntries)
	{
		FItemEntry& Entry = Pair.Value;
		Entry.Drawn = Entry.Target;
		UInventoryItemWidget* ItemWidget = Entry.Widget.Get();
		if (UCanvasPanelSlot* ItemSlot = ItemWidget ? Cast<UCanvasPanelSlot>(ItemWidget->Slot) : nullptr)
		{
			ItemSlot->SetPosition(Entry.Drawn);
		}
	}
}

void UInventoryGridWidget::NativeDestruct()
{
	RegistryListener.Unbind();
	if (APlayerController* Player = GetOwningPlayer())
	{
		Player->OnPossessedPawnChanged.RemoveDynamic(this, &ThisClass::HandlePawnChanged);
	}
	if (UInventoryUISubsystem* Interaction = GetInteraction())
	{
		Interaction->OnTargetChanged.RemoveDynamic(this, &ThisClass::HandleTargetChanged);
		Interaction->OnHeldItemChanged.RemoveDynamic(this, &ThisClass::HandleHeldItemChanged);
		Interaction->OnHoveredItemChanged.RemoveDynamic(this, &ThisClass::HandleHighlightChanged);
		Interaction->OnSelectedItemChanged.RemoveDynamic(this, &ThisClass::HandleHighlightChanged);
	}

	// Off screen, the pointer is on none of it, so a screen opened again doesn't count it on the cell it was on as the screen closed.
	PointedCell.Reset();
	bGapPressed = false;

	Super::NativeDestruct();
}

void UInventoryGridWidget::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);

	ItemPool.ReleaseAllSlateResources();
}

void UInventoryGridWidget::SetContainer(FInventoryContainerHandle InContainer)
{
	Container = InContainer;
	Refresh();
}

void UInventoryGridWidget::HandlePawnChanged(APawn* OldPawn, APawn* NewPawn)
{
	SetContainer(InventoryWidgets::FindPawnContainer(NewPawn, ContainerTag));
}

UInventoryCellWidget* UInventoryGridWidget::GetCellWidget(FIntPoint Cell) const
{
	const bool bInside = Cell.X >= 0 && Cell.Y >= 0 && Cell.X < BuiltGridSize.X && Cell.Y < BuiltGridSize.Y;
	const int32 CellIndex = Cell.Y * BuiltGridSize.X + Cell.X;
	return bInside && Cells.IsValidIndex(CellIndex) ? Cells[CellIndex].Get() : nullptr;
}

UInventoryItemWidget* UInventoryGridWidget::GetItemWidget(FInventoryItemHandle Item) const
{
	const FItemEntry* Entry = ItemEntries.Find(Item);
	return Entry ? Entry->Widget.Get() : nullptr;
}

UInventoryCellWidget* UInventoryGridWidget::GetCellAt(const FVector2D& ScreenPosition) const
{
	return GridCanvas ? GetCellWidget(GetDropPlacement(ScreenPosition).Cell) : nullptr;
}

bool UInventoryGridWidget::IsPointerOn(const UInventoryCellWidget& Cell) const
{
	// An item's cells are one place for the pointer: on one of them, it's on all of them, so the highlight stays on the item as the pointer
	// crosses its cells, whichever of them has focus. An empty cell is only ever pointed at itself.
	const UInventoryCellWidget* Pointed = PointedCell.IsSet() ? GetCellWidget(PointedCell.GetValue()) : nullptr;
	if (!Pointed || GetCellWidget(Cell.GetPlacement().Cell) != &Cell)
	{
		return false;
	}
	return InventoryWidgets::IsPointerOnGridCell(PointedCell, Cell.GetPlacement().Cell, Pointed->GetItem(), Cell.GetItem());
}

UInventoryUISubsystem* UInventoryGridWidget::GetInteraction() const
{
	return UInventoryUISubsystem::Get(GetOwningLocalPlayer());
}

// Layout
FVector2D UInventoryGridWidget::GetCellPosition(const FIntPoint& Cell) const
{
	return FVector2D(Cell) * (CellSize + CellGap);
}

FVector2D UInventoryGridWidget::GetCellsExtent(const FIntPoint& NumCells) const
{
	const FVector2D Count(NumCells.ComponentMax(FIntPoint::ZeroValue));
	return (Count * (CellSize + CellGap) - FVector2D(CellGap)).ComponentMax(FVector2D::ZeroVector);
}

// Building
void UInventoryGridWidget::Refresh()
{
	const UInventorySubsystem* Inventory = UInventorySubsystem::Get(this);
	const UInventoryContainerLayout* Layout = Inventory ? Inventory->GetContainerLayout(Container) : nullptr;
	const bool bIsGrid = Layout && Layout->Type == EInventoryContainerType::Grid;

	// The rows the container has now, with a free row below them for a grid that grows to fit, and its capacity, the count of usable
	// cells, deciding which are disabled.
	int32 Rows = 0;
	if (bIsGrid)
	{
		const UInventoryUISubsystem* Interaction = GetInteraction();
		Rows = Interaction ? Interaction->GetGridRowsShown(Container) : Inventory->GetGridRows(Container);
	}
	RebuildCells(bIsGrid ? Layout : nullptr, Rows, bIsGrid ? Inventory->GetCapacity(Container) : 0);
	RefreshItems();
	RefreshPreview();

	// An item arriving on a cell or leaving it changes whether the cell shows the highlight itself, or its item does.
	RefreshCellHighlights();
	OnContainerRefreshed();
}

void UInventoryGridWidget::RefreshCellHighlights()
{
	// Only the cell focus is on works anything out, so this costs little.
	for (UInventoryCellWidget* Cell : Cells)
	{
		if (Cell)
		{
			Cell->RefreshHighlight();
		}
	}
}

void UInventoryGridWidget::ClearCells()
{
	for (UInventoryCellWidget* Cell : Cells)
	{
		if (Cell)
		{
			Cell->RemoveFromParent();
		}
	}
	Cells.Reset();
	BuiltGridSize = FIntPoint::ZeroValue;
}

void UInventoryGridWidget::RebuildCells(const UInventoryContainerLayout* Layout, int32 Rows, int32 UnlockedCells)
{
	// Whole rows of the layout's columns.
	const FIntPoint GridSize = Layout ? FIntPoint(FMath::Max(0, Layout->GridSize.X), FMath::Max(0, Rows)) : FIntPoint::ZeroValue;

	if (GridSize != BuiltGridSize)
	{
		ClearCells();
		BuiltGridSize = GridSize;

		for (int32 Y = 0; CellClass && Y < GridSize.Y; ++Y)
		{
			for (int32 X = 0; X < GridSize.X; ++X)
			{
				UInventoryCellWidget* Cell = MakeChildWidget<UInventoryCellWidget>(CellClass);
				UCanvasPanelSlot* CellSlot = GridCanvas->AddChildToCanvas(Cell);
				CellSlot->SetPosition(GetCellPosition(FIntPoint(X, Y)));
				CellSlot->SetSize(FVector2D(CellSize));
				CellSlot->SetZOrder(CellZOrder);
				Cells.Add(Cell);
			}
		}

		// Common UI only builds a button around designer content.
		if (!Cells.IsEmpty() && !Cells[0]->GetRootWidget())
		{
			UE_LOG(LogInventory, Warning, TEXT("[Inventory UI] %s: %s has nothing in its designer, so its cells draw nothing and can't be clicked. Give it any root widget, such as an empty Overlay."),
				*GetPathNameSafe(this), *GetNameSafe(CellClass));
		}
	}

	// The same cells serve whichever container of this size is shown, and its capacity, counted row by row from the top left, decides
	// which are disabled. Without a limit, none are.
	for (int32 Index = 0; Index < Cells.Num(); ++Index)
	{
		const FIntPoint Cell(Index % GridSize.X, Index / GridSize.X);
		Cells[Index]->SetPlacement(Container, FInventoryPlacement::AtCell(Cell));
		Cells[Index]->SetLocked(Layout && UnlockedCells != INDEX_NONE && Index >= UnlockedCells);
	}
	RefreshGridLines();
	RefreshHitLayer();
}

void UInventoryGridWidget::RefreshHitLayer()
{
	// Only for the pointer, so never in the designer.
	if (!GridCanvas || IsDesignTime())
	{
		return;
	}

	// Under the cells, sized to them and their gaps like the lines, so it never changes the grid's size: the pointer over a gap is over the
	// grid, which gives it to the cell beside it. It draws nothing.
	if (!HitLayer)
	{
		HitLayer = WidgetTree ? WidgetTree->ConstructWidget<UBorder>() : nullptr;
		if (!HitLayer)
		{
			return;
		}
		HitLayer->SetBrush(FSlateNoResource());
		HitLayer->SetVisibility(ESlateVisibility::Visible);
		GridCanvas->AddChildToCanvas(HitLayer)->SetZOrder(HitLayerZOrder);
	}
	if (UCanvasPanelSlot* LayerSlot = Cast<UCanvasPanelSlot>(HitLayer->Slot))
	{
		LayerSlot->SetPosition(FVector2D::ZeroVector);
		LayerSlot->SetSize(GetCellsExtent(BuiltGridSize));
	}
}

void UInventoryGridWidget::RefreshGridLines()
{
	if (!bDrawGridLines)
	{
		if (GridLines)
		{
			GridLines->RemoveFromParent();
			GridLines = nullptr;
		}
		return;
	}

	if (!GridLines)
	{
		GridLines = MakeChildWidget<UInventoryGridLinesWidget>(UInventoryGridLinesWidget::StaticClass());
		if (!GridLines)
		{
			return;
		}
		GridLines->SetVisibility(ESlateVisibility::HitTestInvisible);
		GridCanvas->AddChildToCanvas(GridLines)->SetZOrder(LinesZOrder);
	}

	// Sized to the cells, like them, so it never changes the grid's size; the overhang and the outer half gaps are drawn past its edges.
	GridLines->SetLineStyle(GridLineColor, GridLineThickness, GridLineOverhang);
	GridLines->SetGrid(BuiltGridSize, CellSize, CellGap);
	if (UCanvasPanelSlot* LinesSlot = Cast<UCanvasPanelSlot>(GridLines->Slot))
	{
		LinesSlot->SetPosition(FVector2D::ZeroVector);
		LinesSlot->SetSize(GetCellsExtent(BuiltGridSize));
	}
}

void UInventoryGridWidget::RefreshItems()
{
	const UInventorySubsystem* Inventory = UInventorySubsystem::Get(this);
	const FInventoryContainerRecord* Record = Inventory ? Inventory->GetRegistry().FindContainer(Container) : nullptr;
	const bool bIsGrid = Record && Record->Layout->Type == EInventoryContainerType::Grid;

	// Copied: item widgets run Blueprint events, which could change the inventory under this loop.
	const TArray<FInventoryItemHandle> ContainerItems = bIsGrid && ItemClass ? Record->Items : TArray<FInventoryItemHandle>();

	for (const FInventoryItemHandle& Item : ContainerItems)
	{
		// An item new to the grid takes a widget from the pool. Its entry is looked up again after each call into the widget, as what that runs
		// in Blueprint, from its construction on, may refresh the grid.
		const FItemEntry* Found = ItemEntries.Find(Item);
		UInventoryItemWidget* ItemWidget = Found ? Found->Widget.Get() : nullptr;
		const bool bNew = !ItemWidget;
		if (bNew)
		{
			ItemWidget = ItemPool.GetOrCreateInstance<UInventoryItemWidget>(ItemClass);
			GridCanvas->AddChildToCanvas(ItemWidget)->SetZOrder(ItemZOrder);
			// User widgets ignore the mouse by default, and items are dragged and right-clicked.
			ItemWidget->SetVisibility(ESlateVisibility::Visible);
			FItemEntry& NewEntry = ItemEntries.FindOrAdd(Item);
			NewEntry = FItemEntry();
			NewEntry.Widget = ItemWidget;
		}

		ItemWidget->SetItem(Item);
		ItemWidget->SetCellLayout(CellSize, CellGap, Inventory->GetItemPlacement(Item).bRotated);
		if (FItemEntry* Entry = ItemEntries.Find(Item))
		{
			UpdateItemEntry(Item, *Entry, bNew);
		}
	}

	for (auto It = ItemEntries.CreateIterator(); It; ++It)
	{
		if (!ContainerItems.Contains(It.Key()))
		{
			if (UInventoryItemWidget* ItemWidget = It.Value().Widget.Get())
			{
				ItemWidget->RemoveFromParent();
				ItemPool.Release(ItemWidget);
			}
			It.RemoveCurrent();
		}
	}
	RefreshItemOrder();
}

void UInventoryGridWidget::UpdateItemEntry(FInventoryItemHandle Item, FItemEntry& Entry, bool bNew)
{
	const UInventorySubsystem* Inventory = UInventorySubsystem::Get(this);
	UInventoryItemWidget* ItemWidget = Entry.Widget.Get();
	if (!Inventory || !ItemWidget)
	{
		return;
	}

	// Drawn where making room for the held item moves it in this grid, while the held item is aimed, else on its own cells.
	const UInventoryUISubsystem* Interaction = GetInteraction();
	FInventoryItemMove PlannedMove;
	const bool bMovedAside = Interaction && Interaction->FindTargetMove(Item, PlannedMove) && PlannedMove.Container == Container;
	const FInventoryPlacement Drawn = bMovedAside ? PlannedMove.Placement : Inventory->GetItemPlacement(Item);
	const FVector2D OldTarget = Entry.Target;
	Entry.Target = GetCellPosition(Drawn.Cell);

	// Where it glides from. The held item just put down here, as its own cells change while it's still held, or the part of it put down under a
	// new handle, or the held item traded into this grid, carries on from where the held item was drawn. Another item new to the grid starts
	// where it is, and any other glides on from where it's drawn now.
	const bool bHeldItemLanded = Interaction && Item == Interaction->GetHeldItem() && Entry.Target != OldTarget;
	if (PreviewPosition.IsSet() && Entry.Target == PreviewTargetPosition && (bNew || bHeldItemLanded))
	{
		Entry.Drawn = PreviewPosition.GetValue();
	}
	else if (bNew || GlideSpeed <= 0.0f)
	{
		Entry.Drawn = Entry.Target;
	}

	// Items moved aside never turn, so its size is its own.
	if (UCanvasPanelSlot* ItemSlot = Cast<UCanvasPanelSlot>(ItemWidget->Slot))
	{
		ItemSlot->SetPosition(Entry.Drawn);
		ItemSlot->SetSize(GetCellsExtent(Inventory->GetItemSize(Item)));
	}

	// Told as it starts being drawn aside, moves on to another such spot, and comes back home or its spot becomes its own, as the plan is put
	// down. Last, as it runs Blueprint events, which may refresh the grid. The widget's own state counts, as a pooled widget may come back for
	// the same item.
	const bool bSpotChanged = bMovedAside && Drawn != Entry.MovedTo;
	Entry.bMovedAside = bMovedAside;
	Entry.MovedTo = bMovedAside ? Drawn : FInventoryPlacement();
	if (bMovedAside != ItemWidget->IsMovedAside() || bSpotChanged)
	{
		ItemWidget->SetMovedAside(bMovedAside);
	}
}

void UInventoryGridWidget::RefreshItemTargets()
{
	// By item, looked up each time, as telling an item widget runs Blueprint events, which may refresh the grid.
	TArray<FInventoryItemHandle> Items;
	ItemEntries.GetKeys(Items);
	for (const FInventoryItemHandle& Item : Items)
	{
		if (FItemEntry* Entry = ItemEntries.Find(Item))
		{
			UpdateItemEntry(Item, *Entry, false);
		}
	}
	RefreshItemOrder();
}

void UInventoryGridWidget::RefreshItemOrder()
{
	const UInventoryUISubsystem* Interaction = GetInteraction();
	const FInventoryItemHandle Hovered = Interaction ? Interaction->GetHoveredItem() : FInventoryItemHandle();
	const FInventoryItemHandle Selected = Interaction ? Interaction->GetSelectedItem() : FInventoryItemHandle();

	for (const TPair<FInventoryItemHandle, FItemEntry>& Pair : ItemEntries)
	{
		const FItemEntry& Entry = Pair.Value;
		UInventoryItemWidget* ItemWidget = Entry.Widget.Get();
		UCanvasPanelSlot* ItemSlot = ItemWidget ? Cast<UCanvasPanelSlot>(ItemWidget->Slot) : nullptr;
		if (!ItemSlot)
		{
			continue;
		}

		const bool bHighlighted = Pair.Key.IsSet() && (Pair.Key == Hovered || Pair.Key == Selected);
		const int32 ZOrder = Entry.bMovedAside ? MovedAsideZOrder : bHighlighted ? HighlightedItemZOrder : ItemZOrder;
		if (ItemSlot->GetZOrder() != ZOrder)
		{
			ItemSlot->SetZOrder(ZOrder);
		}
	}
}

void UInventoryGridWidget::HandleHighlightChanged(FInventoryItemHandle Item)
{
	RefreshItemOrder();
}

// Preview
void UInventoryGridWidget::RefreshPreview()
{
	const UInventoryUISubsystem* Interaction = GetInteraction();
	const bool bAimedHere = Interaction && Interaction->IsHolding() && Container.IsSet() && Interaction->GetTargetContainer() == Container;

	// Clipped to the grid: anything hanging off the edge would grow the canvas and shift the layout mid-drag.
	const FIntPoint LandingCell = bAimedHere ? Interaction->GetLandingPlacement().Cell : FIntPoint::ZeroValue;
	const FIntPoint Start = LandingCell.ComponentMax(FIntPoint::ZeroValue).ComponentMin(BuiltGridSize);
	const FIntPoint End = bAimedHere ? (LandingCell + Interaction->GetHeldSize()).ComponentMin(BuiltGridSize).ComponentMax(Start) : Start;

	// Every hold but a mouse drag without Snap Held Item, which a drag visual carries under the cursor.
	const bool bShowHeld = bAimedHere && Interaction->IsHeldItemSnapped() && ItemClass;
	if (bShowHeld && !HeldVisual)
	{
		HeldVisual = CreateWidget<UInventoryItemWidget>(this, ItemClass);
		GridCanvas->AddChildToCanvas(HeldVisual)->SetZOrder(HeldZOrder);
	}
	if (PlacementPreview)
	{
		PlacementPreview->SetVisibility(bAimedHere ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (HeldVisual && bShowHeld)
	{
		HeldVisual->ShowHeldItem(CellSize, CellGap);
	}
	else if (HeldVisual)
	{
		HeldVisual->HideHeldItem();
	}

	// Sizes change at once. Positions glide there in Native Tick, except when the preview first shows.
	for (UWidget* Widget : { PlacementPreview.Get(), Cast<UWidget>(HeldVisual.Get()) })
	{
		if (UCanvasPanelSlot* PreviewSlot = Widget && bAimedHere ? Cast<UCanvasPanelSlot>(Widget->Slot) : nullptr)
		{
			PreviewSlot->SetSize(GetCellsExtent(End - Start));
		}
	}
	PreviewTargetPosition = GetCellPosition(Start);
	if (!bAimedHere)
	{
		// Where it was drawn is kept for the rest of the frame, so a target cleared and set again on the way from one spot to the next glides on
		// from there, rather than the preview appearing at the next spot.
		if (PreviewPosition.IsSet())
		{
			HiddenPreviewPosition = PreviewPosition;
			PreviewHiddenFrame = GFrameCounter;
		}
		PreviewPosition.Reset();
	}
	else if (!PreviewPosition.IsSet() || GlideSpeed <= 0.0f)
	{
		const bool bGlidesOn = GlideSpeed > 0.0f && HiddenPreviewPosition.IsSet() && PreviewHiddenFrame == GFrameCounter;
		PreviewPosition = bGlidesOn ? HiddenPreviewPosition.GetValue() : PreviewTargetPosition;
		HiddenPreviewPosition.Reset();
		PlacePreview(PreviewPosition.GetValue());
	}

	const EInventoryDropAction Action = bAimedHere ? Interaction->GetTargetAction() : EInventoryDropAction::None;
	if (Action != PreviewAction)
	{
		const bool bWasShown = PreviewAction != EInventoryDropAction::None;
		const bool bShown = Action != EInventoryDropAction::None;
		PreviewAction = Action;
		RefreshPreviewLoop();
		OnPlacementPreviewChanged(Action);
		if (bShown != bWasShown)
		{
			OnPlacementPreviewShown(bShown);
		}
	}
}

void UInventoryGridWidget::RefreshPreviewLoop()
{
	if (!PlacementPreviewLoop)
	{
		return;
	}

	// None is nothing aimed at the grid, with Placement Preview hidden, whatever Preview Loop Actions holds.
	if (PreviewAction == EInventoryDropAction::None || !PreviewLoopActions.Contains(PreviewAction))
	{
		StopAnimation(PlacementPreviewLoop);
	}
	else if (bRestartPreviewLoopOnChange || !IsAnimationPlaying(PlacementPreviewLoop))
	{
		// No end to the loops, and what it animates goes back as it was when it stops.
		PlayAnimation(PlacementPreviewLoop, 0.0f, 0, PreviewLoopPlayMode, PreviewLoopSpeed, true);
	}
}

void UInventoryGridWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// The same share of the way each second at any frame rate, never past it, and landing on it exactly, so its edges round to the same pixels
	// as the cells' edges do.
	if (PreviewPosition.IsSet() && PreviewPosition.GetValue() != PreviewTargetPosition)
	{
		PreviewPosition = InventoryWidgets::GlideToward(PreviewPosition.GetValue(), PreviewTargetPosition, InDeltaTime, GlideSpeed);
		PlacePreview(PreviewPosition.GetValue());
	}

	// Every item still on its way to where it's drawn: moved aside, back home, or to a spot of its own, at the same speed as the held item.
	for (TPair<FInventoryItemHandle, FItemEntry>& Pair : ItemEntries)
	{
		FItemEntry& Entry = Pair.Value;
		if (Entry.Drawn == Entry.Target)
		{
			continue;
		}
		Entry.Drawn = InventoryWidgets::GlideToward(Entry.Drawn, Entry.Target, InDeltaTime, GlideSpeed);
		UInventoryItemWidget* ItemWidget = Entry.Widget.Get();
		if (UCanvasPanelSlot* ItemSlot = ItemWidget ? Cast<UCanvasPanelSlot>(ItemWidget->Slot) : nullptr)
		{
			ItemSlot->SetPosition(Entry.Drawn);
		}
	}
}

void UInventoryGridWidget::PlacePreview(const FVector2D& Position)
{
	for (UWidget* Widget : { PlacementPreview.Get(), Cast<UWidget>(HeldVisual.Get()) })
	{
		if (UCanvasPanelSlot* PreviewSlot = Widget ? Cast<UCanvasPanelSlot>(Widget->Slot) : nullptr)
		{
			PreviewSlot->SetPosition(Position);
		}
	}
}

void UInventoryGridWidget::HandleTargetChanged()
{
	// The preview first, so the held item put down starts where it was drawn. A plan emptied and filled again changes only where items are
	// going, so nothing jumps.
	RefreshPreview();
	RefreshItemTargets();
}

void UInventoryGridWidget::HandleHeldItemChanged()
{
	// A grid that grows to fit draws as many free rows as the held item is tall, so picking one up or turning it can change its rows.
	const UInventorySubsystem* Inventory = UInventorySubsystem::Get(this);
	const UInventoryContainerLayout* Layout = Inventory ? Inventory->GetContainerLayout(Container) : nullptr;
	if (Layout && Layout->Type == EInventoryContainerType::Grid && Layout->GridGrowth == EInventoryGridGrowth::ToFitItems)
	{
		Refresh();
		return;
	}
	RefreshPreview();
}

void UInventoryGridWidget::HandleRegistryChanged(const FInventoryChangeSet& Changes)
{
	if (Changes.Containers.Contains(Container))
	{
		Refresh();
	}
}

// Mouse: the pointer is over the grid whenever it's over a cell, an item or a gap, as the layer under the cells takes the gaps. Cells under items
// never see the pointer, so the grid says which cell it's on, each taking half the gap around it, and the inventory screen gives that cell the
// highlight as the pointer moves onto it (its Find Pointer Target).
FReply UInventoryGridWidget::NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	const UModularUICursorSubsystem* CursorSubsystem = UModularUICursorSubsystem::Get(GetOwningLocalPlayer());
	const bool bPlayerPoints = CursorSubsystem && CursorSubsystem->IsPointing() && CursorSubsystem->IsOwnInput(InMouseEvent);
	const bool bMoved = !FVector2D(InMouseEvent.GetCursorDelta()).IsNearlyZero();
	const UInventoryCellWidget* Cell = GetCellAt(InMouseEvent.GetScreenSpacePosition());
	SetPointedCell(Cell ? TOptional<FIntPoint>(Cell->GetPlacement().Cell) : TOptional<FIntPoint>(), bPlayerPoints && bMoved);

	// While an item is held, the pointer aims it at the cell under it, empty, locked or not, as the player moves it, a mouse button held or not,
	// and as Modular UI moves the highlight to the still pointer once a menu over the screen closes: the held item is the highlight then.
	// Content appearing or moving under a still pointer, and the moves Slate makes where the cursor already is, never aim it, as they never
	// move the highlight. The keys and a gamepad aim with focus, and the cursor Modular UI hides on the highlight moving with it is never the
	// player pointing.
	UInventoryUISubsystem* Interaction = GetInteraction();
	const bool bStillPointer = CursorSubsystem && CursorSubsystem->IsMovingHighlightToStillPointer();
	if (Interaction && Interaction->IsHolding() && Container.IsSet() && bPlayerPoints && (bMoved || bStillPointer))
	{
		Interaction->SetTarget(Container, GetDropPlacement(InMouseEvent.GetScreenSpacePosition()));
	}
	return Super::NativeOnMouseMove(InGeometry, InMouseEvent);
}

void UInventoryGridWidget::NativeOnMouseLeave(const FPointerEvent& InMouseEvent)
{
	Super::NativeOnMouseLeave(InMouseEvent);
	SetPointedCell(TOptional<FIntPoint>(), /*bByPlayer*/ false);
	bGapPressed = false;

	// A held item that isn't snapped stops being aimed here as the pointer leaves, as it's drawn under the cursor instead. Every other hold
	// keeps its aim, so it stays drawn here, such as while another window takes the pointer.
	UInventoryUISubsystem* Interaction = GetInteraction();
	const UModularUICursorSubsystem* CursorSubsystem = UModularUICursorSubsystem::Get(GetOwningLocalPlayer());
	const bool bAimedHere = Interaction && Interaction->IsHolding() && Container.IsSet() && Interaction->GetTargetContainer() == Container;
	if (bAimedHere && !Interaction->IsHeldItemSnapped() && CursorSubsystem && CursorSubsystem->IsPointing())
	{
		Interaction->ClearTarget();
	}
}

void UInventoryGridWidget::SetPointedCell(const TOptional<FIntPoint>& Cell, bool bByPlayer)
{
	if (Cell == PointedCell)
	{
		return;
	}

	// Only the cell focus is on shows the highlight, so this costs nothing for the rest. The pointer is on every cell of an item at once, so
	// the cell with focus can be another cell of the item the pointer left or reached, such as after the pointer crossed a cell that takes no
	// focus, or content moved under a still pointer: it's asked again too.
	UInventoryCellWidget* Left = PointedCell.IsSet() ? GetCellWidget(PointedCell.GetValue()) : nullptr;
	PointedCell = Cell;
	UInventoryCellWidget* Reached = Cell.IsSet() ? GetCellWidget(Cell.GetValue()) : nullptr;
	UInventoryCellWidget* Focused = Cast<UInventoryCellWidget>(ModularUI::FindFocusedWidgetIn(*this, GetOwningLocalPlayer()));
	if (Left)
	{
		Left->RefreshHighlight(bByPlayer);
	}
	if (Reached)
	{
		Reached->RefreshHighlight(bByPlayer);
	}
	if (Focused && Focused != Left && Focused != Reached && GetCellWidget(Focused->GetPlacement().Cell) == Focused)
	{
		Focused->RefreshHighlight(bByPlayer);
	}
}

// A left press that reaches the grid itself is on a gap, or on the held item drawn over a gap, which takes no presses. While an item is held,
// it's a press on the cell the gap belongs to, as the pointer aims there: let go on the grid, it puts the item down, as a click on a cell does.
FReply UInventoryGridWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	const UInventoryUISubsystem* Interaction = GetInteraction();
	bGapPressed = Interaction && Interaction->IsHolding() && Container.IsSet() && InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton;
	if (!bGapPressed)
	{
		return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
	}

	// A press on a cell gives it focus, so the highlight is where the player pressed, and so does a press on the half of a gap that's the cell's,
	// rather than focus going to whatever around the grid takes it.
	UInventoryCellWidget* Pressed = GetCellAt(InMouseEvent.GetScreenSpacePosition());
	if (Pressed && Pressed->GetIsEnabled())
	{
		return FReply::Handled().SetUserFocus(Pressed->TakeWidget(), EFocusCause::Mouse);
	}

	// A locked cell takes no focus, and the held item stays aimed at it: let go, the press there is refused, with its hint. Focus stays where it
	// is, as any widget taking it would aim the held item there instead, such as the screen giving it to its first cell.
	ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
	const TSharedPtr<FSlateUser> SlateUser = LocalPlayer ? LocalPlayer->GetSlateUser() : TSharedPtr<FSlateUser>();
	const TSharedPtr<SWidget> Focused = SlateUser ? SlateUser->GetFocusedWidget() : TSharedPtr<SWidget>();
	return Focused ? FReply::Handled().SetUserFocus(Focused.ToSharedRef(), EFocusCause::Mouse) : FReply::Handled();
}

FReply UInventoryGridWidget::NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (!bGapPressed || InMouseEvent.GetEffectingButton() != EKeys::LeftMouseButton)
	{
		return Super::NativeOnMouseButtonUp(InGeometry, InMouseEvent);
	}

	bGapPressed = false;
	UInventoryUISubsystem* Interaction = GetInteraction();
	if (Interaction && Interaction->IsHolding())
	{
		Interaction->PressPlacement(Container, GetDropPlacement(InMouseEvent.GetScreenSpacePosition()), Interaction->GetStyle().LeftClick);
	}
	return FReply::Handled();
}

// Navigation: Slate asks each widget from the focused one outward, so this is reached for every press from one of the grid's cells that the cell
// doesn't answer itself, whether or not it would leave the grid. Horizontal Navigation Edge, for Left and Right, and Vertical Navigation Edge,
// for Up, Down, Tab and Shift+Tab, make the grid the edge of Slate's search with Stop or Wrap, so only a press that would leave the grid changes;
// a press that finds another of its cells moves there either way. While an item is held, a cell asks it too, as it searches on past the spots
// where the held item would be drawn where it is or cover a locked cell, so the edge acts once no other spot is left that way.
FNavigationReply UInventoryGridWidget::NativeOnNavigation(const FGeometry& MyGeometry, const FNavigationEvent& InNavigationEvent, const FNavigationReply& InDefaultReply)
{
	const FNavigationReply Reply = Super::NativeOnNavigation(MyGeometry, InNavigationEvent, InDefaultReply);
	const EUINavigation Direction = InNavigationEvent.GetNavigationType();
	const bool bHorizontal = Direction == EUINavigation::Left || Direction == EUINavigation::Right;
	return ModularUI::MakeEdgeReply(bHorizontal ? HorizontalNavigationEdge : VerticalNavigationEdge, Direction, Reply);
}

bool UInventoryGridWidget::IsDropOperation(const UDragDropOperation* Operation) const
{
	return Operation && Operation->IsA<UInventoryDragDropOperation>() && Container.IsSet() && GetInteraction();
}

FInventoryPlacement UInventoryGridWidget::GetDropPlacement(const FVector2D& ScreenPosition) const
{
	const FVector2D Local = GridCanvas->GetCachedGeometry().AbsoluteToLocal(ScreenPosition);
	return FInventoryPlacement::AtCell(InventoryWidgets::GetCellAt(Local, CellSize, CellGap));
}

bool UInventoryGridWidget::NativeOnDragOver(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation)
{
	if (!IsDropOperation(InOperation))
	{
		return Super::NativeOnDragOver(InGeometry, InDragDropEvent, InOperation);
	}

	const FInventoryPlacement Aimed = GetDropPlacement(InDragDropEvent.GetScreenSpacePosition());
	SetPointedCell(GetCellWidget(Aimed.Cell) ? TOptional<FIntPoint>(Aimed.Cell) : TOptional<FIntPoint>(), /*bByPlayer*/ false);
	GetInteraction()->SetTarget(Container, Aimed);
	return true;
}

void UInventoryGridWidget::NativeOnDragLeave(const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation)
{
	Super::NativeOnDragLeave(InDragDropEvent, InOperation);
	SetPointedCell(TOptional<FIntPoint>(), /*bByPlayer*/ false);

	// A drag without Snap Held Item stops being aimed here as it leaves, as it's drawn under the cursor.
	UInventoryUISubsystem* Interaction = GetInteraction();
	if (Interaction && Interaction->IsHolding() && !Interaction->IsHeldItemSnapped() && Interaction->GetTargetContainer() == Container)
	{
		Interaction->ClearTarget();
	}
}

bool UInventoryGridWidget::NativeOnDrop(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation)
{
	if (!IsDropOperation(InOperation))
	{
		return Super::NativeOnDrop(InGeometry, InDragDropEvent, InOperation);
	}

	// The highlight is where the player let go, which a drag, sending no mouse moves, couldn't move it to on the way. First, so the item put
	// down there takes the highlight as the hold ends.
	const FInventoryPlacement Dropped = GetDropPlacement(InDragDropEvent.GetScreenSpacePosition());
	UInventoryCellWidget* DroppedOn = GetCellWidget(Dropped.Cell);
	if (DroppedOn && DroppedOn->GetIsEnabled())
	{
		InventoryWidgets::FocusByPointer(*DroppedOn, InDragDropEvent);
	}

	// Refused, it says so once here, and the drag puts the held item back rather than trying again.
	UInventoryUISubsystem* Interaction = GetInteraction();
	const bool bPlaced = Interaction->PlaceHeld(Container, Dropped);
	if (!bPlaced && Interaction->IsHolding())
	{
		CastChecked<UInventoryDragDropOperation>(InOperation)->MarkDropRefused();
	}
	return bPlaced;
}
