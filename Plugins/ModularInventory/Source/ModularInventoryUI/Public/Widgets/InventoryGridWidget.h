#pragma once

#include "CoreMinimal.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/UserWidgetPool.h"
#include "GameplayTagContainer.h"

#include "InventoryTypes.h"
#include "InventoryUITypes.h"
#include "ModularUIFocus.h"

#include "InventoryGridWidget.generated.h"

class APawn;
class UBorder;
class UCanvasPanel;
class UInventoryCellWidget;
class UInventoryContainerLayout;
class UInventoryGridLinesWidget;
class UInventoryItemWidget;
class UInventoryUISubsystem;
class UWidgetAnimation;
struct FInventoryChangeSet;


/**
 * Shows a grid container: a focusable cell widget per cell, the items over them, and where the held item would land.
 * The pointer moves the highlight across the cells, as Modular UI's highlight rule says, and the grid says which cell it's on: each cell takes
 * half the gap around it, and the items over it, so the highlight moves on as the pointer crosses the middle of a gap, and an item covering
 * several cells is highlighted by the cell under the pointer, and stays lit as the pointer crosses its cells, which are one place for the
 * pointer. Gaps reach the grid through a layer it lays under the cells.
 * The held item goes with the cell it was picked up by on the cell under the cursor, or the focused cell, so it moves on as the cursor crosses
 * the middle of a gap too, and a click on a gap while an item is held is a click on the cell the gap belongs to. The pointer aims it at a
 * locked cell too, where it's refused, with its hint, and a press there keeps the highlight where it was. The arrow keys, a gamepad's D-pad
 * and its stick never step it onto a locked cell: each press moves it to the next spot that way where it's drawn somewhere new and covers no
 * locked cell, and Horizontal Navigation Edge and Vertical Navigation Edge act once no such spot is left in the grid that way.
 * It draws the held item on those cells, using Item Class, for every hold but a mouse drag without the inventory screen's Snap Held Item,
 * which a drag visual carries under the cursor instead (the Inventory UI Subsystem's Is Held Item Snapped). It stays drawn there while the
 * game's window isn't the active one.
 * With Interaction Style's Make Room, it draws the items in the held item's way where making room would move them, while the held item is aimed
 * here (the Inventory UI Subsystem's Get Target Moves), and their item widgets get On Moved Aside. Items glide to where they're drawn at Glide
 * Speed, whatever moved them.
 * The highlighted item is drawn above the others, so a glow around it can spill over its neighbours; items moved aside are drawn above them,
 * under Placement Preview and the held item.
 * It draws the rows the container has: its layout's Grid Size, and every row it has grown into, always whole. A grid that grows with
 * upgrades disables the cells of its last row that haven't been added yet: they draw with the cell style's Disabled brush, and the cell's
 * Locked Marker if it has one, and take no focus. A grid that grows to fit also draws a free row below its last, or as many as the held
 * item is tall, for the player to put items in.
 */
UCLASS(Abstract)
class MODULARINVENTORYUI_API UInventoryGridWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UInventoryGridWidget(const FObjectInitializer& ObjectInitializer);

	/** Shows a container yourself, such as a chest's or a backpack's, instead of finding Container Tag on the player. */
	UFUNCTION(BlueprintCallable, Category = "Inventory|Grid")
	void SetContainer(FInventoryContainerHandle InContainer);

	UFUNCTION(BlueprintPure, Category = "Inventory|Grid")
	FInventoryContainerHandle GetContainer() const { return Container; }

	/** For gamepad focus, such as a screen's desired focus target. */
	UFUNCTION(BlueprintPure, Category = "Inventory|Grid")
	UInventoryCellWidget* GetCellWidget(FIntPoint Cell) const;

	/** The widget showing the item, such as to open a menu beside it. Null when the item isn't in this grid. */
	UFUNCTION(BlueprintPure, Category = "Inventory|Grid")
	UInventoryItemWidget* GetItemWidget(FInventoryItemHandle Item) const;

	/**
	 * The cell at a point in absolute (desktop) space, such as the pointer's, each cell taking half the gap around it, whether an item covers it
	 * or not. Null outside the grid's cells.
	 */
	UInventoryCellWidget* GetCellAt(const FVector2D& ScreenPosition) const;

	/**
	 * Whether the pointer is on Cell, as the grid last saw the pointer move: on the cell, or the half of a gap that's the cell's, or on any cell
	 * of the item over the cell, as an item's cells are one place for the pointer, so the highlight stays on an item as the pointer crosses its
	 * cells. An empty cell only while the pointer is on it. For Modular UI's highlight rule while the player points.
	 */
	bool IsPointerOn(const UInventoryCellWidget& Cell) const;

#if WITH_EDITOR
	virtual void ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, class IWidgetCompilerLog& CompileLog) const override;
	virtual void ValidateCompiledDefaults(class IWidgetCompilerLog& CompileLog) const override;

	/**
	 * Sets what the grid draws at design time: Preview Grid Size, with no added cells, and Preview Items. A grid that's built already
	 * draws them at once; one that isn't draws them as it's built. For editor tools that show a grid the way the designer does, such as
	 * to preview an item on it. Nothing is drawn outside design time.
	 */
	void SetDesignerPreview(FIntPoint GridSize, const TArray<FInventoryItemPreview>& Items);
#endif

	/** The width and height of each cell, in pixels. */
	float GetCellSize() const { return CellSize; }

protected:
	//~ Begin UUserWidget Interface
	virtual void NativePreConstruct() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual void NativeOnMouseLeave(const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual bool NativeOnDragOver(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation) override;
	virtual void NativeOnDragLeave(const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation) override;
	virtual bool NativeOnDrop(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation) override;
	virtual FNavigationReply NativeOnNavigation(const FGeometry& MyGeometry, const FNavigationEvent& InNavigationEvent, const FNavigationReply& InDefaultReply) override;
	//~ End UUserWidget Interface

	/** The grid was rebuilt for a new or changed container. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Inventory|Grid")
	void OnContainerRefreshed();

	/** Style Placement Preview by what dropping the held item there would do. None while nothing is aimed at this grid. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Inventory|Grid")
	void OnPlacementPreviewChanged(EInventoryDropAction Action);

	/** Placement Preview appeared, as a held item was aimed at this grid, or went away. After On Placement Preview Changed. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Inventory|Grid")
	void OnPlacementPreviewShown(bool bShown);

	/** A container of the owning player's inventory component, such as Container.Inventory. Found on construct, and again when the player's pawn changes. */
	UPROPERTY(EditAnywhere, Category = "Inventory|Grid")
	FGameplayTag ContainerTag;

	/**
	 * The width and height of each cell, in pixels. The grid gives every cell this size itself, so the cell's and its style's Min Width and Min
	 * Height don't change it: those only apply to slots and list entries.
	 */
	UPROPERTY(EditAnywhere, Category = "Inventory|Grid", meta = (ClampMin = "1"))
	float CellSize = 64.0f;

	/**
	 * Space between neighbouring cells, in pixels. An item bigger than one cell covers the gaps between its cells, so it reads as one tile;
	 * its icon keeps the shape of its cells and is centered on it.
	 */
	UPROPERTY(EditAnywhere, Category = "Inventory|Grid", meta = (ClampMin = "0"))
	float CellGap = 0.0f;

	/**
	 * One per cell, under the items. Needed for the highlight, which is the cell with focus with every input, the mouse included; without it,
	 * nothing takes the highlight and only the items show, such as for a grid that only displays them: put Grid Canvas in a Size Box then.
	 */
	UPROPERTY(EditAnywhere, Category = "Inventory|Grid")
	TSubclassOf<UInventoryCellWidget> CellClass;

	/**
	 * One per item, drawn over its cells; also the held item drawn on the cells it would land on, and Preview Items in the designer. Without
	 * it, the grid draws no items.
	 */
	UPROPERTY(EditAnywhere, Category = "Inventory|Grid")
	TSubclassOf<UInventoryItemWidget> ItemClass;

	/**
	 * How fast things in this grid glide to new cells: Placement Preview, the held item drawn on the cells it would land on, items moved aside to
	 * make room for it with Interaction Style's Make Room, and items that move for any other reason, such as being put down, traded or sorted,
	 * for a step of the keys or a gamepad and a move of the pointer alike. They arrive in about 3 divided by Glide Speed seconds, at any frame
	 * rate: 20 takes about 0.15 s, and 50 about 0.06 s. 0 jumps.
	 */
	UPROPERTY(EditAnywhere, Category = "Inventory|Grid", meta = (ClampMin = "0", UIMax = "100"))
	float GlideSpeed = 0.0f;

	/**
	 * What Left and Right, on the arrow keys or a gamepad, do at the grid's left and right edges: Leave, the default, goes on to whatever is
	 * beside the grid, such as equipment slots; Wrap goes round to the other end of the row; Stop stays on the edge. As a screen's Navigation
	 * Edge does for the whole screen, under Modular UI > Navigation. While an item is held, Left and Right move it to the next spot that way
	 * where it's drawn somewhere new and covers no locked cell, and this acts once no such spot is left in the row: Leave goes on to what's
	 * beside the grid; Wrap goes round to the first such spot from the row's other end, or keeps the held item where it is if there's none;
	 * Stop keeps it where it is.
	 */
	UPROPERTY(EditAnywhere, Category = "Inventory|Grid|Navigation")
	EModularNavigationEdge HorizontalNavigationEdge = EModularNavigationEdge::Leave;

	/**
	 * What Up and Down, on the arrow keys or a gamepad, do at the grid's top and bottom: Leave, the default, goes on to whatever is above or
	 * below the grid; Wrap goes round to the other end of the column; Stop stays on the edge. Tab and Shift+Tab follow it too, at the grid's
	 * last and first cells: Wrap goes round to its other end, and Stop keeps them in the grid. While an item is held, Up and Down move it to
	 * the next spot that way where it's drawn somewhere new and covers no locked cell, and this acts once no such spot is left in the column:
	 * Leave goes on to what's above or below the grid; Wrap goes round to the first such spot from the column's other end, or keeps the held
	 * item where it is if there's none; Stop keeps it where it is.
	 */
	UPROPERTY(EditAnywhere, Category = "Inventory|Grid|Navigation")
	EModularNavigationEdge VerticalNavigationEdge = EModularNavigationEdge::Leave;

	/**
	 * Draws thin lines between the cells, sized to the grid as it grows. With a Cell Gap, they run along the middle of the gaps. They're drawn
	 * under the cells: with no Cell Gap, give the cells' Normal brush a see-through middle, or only the overhang shows.
	 */
	UPROPERTY(EditAnywhere, Category = "Inventory|Grid|Lines")
	bool bDrawGridLines = false;

	/** The lines' color, see-through by default so they stay faint. Shown while Draw Grid Lines is on. */
	UPROPERTY(EditAnywhere, Category = "Inventory|Grid|Lines", meta = (EditCondition = "bDrawGridLines", EditConditionHides))
	FLinearColor GridLineColor = FLinearColor(1.0f, 1.0f, 1.0f, 0.15f);

	/** How thick the lines are, in pixels. Shown while Draw Grid Lines is on. */
	UPROPERTY(EditAnywhere, Category = "Inventory|Grid|Lines", meta = (EditCondition = "bDrawGridLines", EditConditionHides, ClampMin = "0.5"))
	float GridLineThickness = 1.0f;

	/** How far the lines run past the grid's outer edges, in pixels. Shown while Draw Grid Lines is on. */
	UPROPERTY(EditAnywhere, Category = "Inventory|Grid|Lines", meta = (EditCondition = "bDrawGridLines", EditConditionHides, ClampMin = "0"))
	float GridLineOverhang = 0.0f;

#if WITH_EDITORONLY_DATA
	/** The grid drawn in the designer, with Cell Class, so you can see your cells and items while you design them. Never in game. 0 draws none. */
	UPROPERTY(EditAnywhere, Category = "Inventory|Grid|Designer Preview", meta = (ClampMin = "0"))
	FIntPoint PreviewGridSize = FIntPoint(4, 3);

	/**
	 * Cells added past Preview Grid Size in the designer, as capacity upgrades add them: a grid of 4 x 2 with 2 added cells draws a third
	 * row, its last two cells disabled. 0 draws Preview Grid Size alone.
	 */
	UPROPERTY(EditAnywhere, Category = "Inventory|Grid|Designer Preview", meta = (ClampMin = "0"))
	int32 PreviewAddedCells = 0;

	/** Items drawn on the designer's grid, with Item Class: each a definition, its cell, its count, and whether it's drawn highlighted. */
	UPROPERTY(EditAnywhere, Category = "Inventory|Grid|Designer Preview", meta = (TitleProperty = "Definition"))
	TArray<FInventoryItemPreview> PreviewItems;
#endif

	/** Holds the cells, the items and the preview, and sizes itself to them. */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Grid", meta = (BindWidget))
	TObjectPtr<UCanvasPanel> GridCanvas;

	/**
	 * Covers the cells the held item would take, under the held item when it's drawn. Place it directly inside Grid Canvas, as the grid moves
	 * and sizes it through its canvas slot: anywhere else, it stays where it's laid out. The grid shows and hides it itself, so it can be
	 * Collapsed in the designer.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Grid", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> PlacementPreview;

	/**
	 * Played on a loop while Placement Preview shows one of Preview Loop Actions, such as a pulse, and stopped otherwise, which puts back
	 * what it animated. Name an animation PlacementPreviewLoop to use one. Don't animate Placement Preview's Brush Color, which
	 * On Placement Preview Changed sets.
	 */
	UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
	TObjectPtr<UWidgetAnimation> PlacementPreviewLoop;

	/**
	 * What putting the held item down there would do, for Placement Preview Loop to play, such as only Merge, Swap and Invalid. None never
	 * plays it, as nothing is aimed at the grid then.
	 */
	UPROPERTY(EditAnywhere, Category = "Inventory|Grid|Placement Preview")
	TSet<EInventoryDropAction> PreviewLoopActions = { EInventoryDropAction::Place, EInventoryDropAction::Merge, EInventoryDropAction::Swap, EInventoryDropAction::Invalid };

	/** How Placement Preview Loop plays: Ping Pong plays it forward and back, such as for a pulse. */
	UPROPERTY(EditAnywhere, Category = "Inventory|Grid|Placement Preview")
	TEnumAsByte<EUMGSequencePlayMode::Type> PreviewLoopPlayMode = EUMGSequencePlayMode::Forward;

	/** How fast Placement Preview Loop plays: 1 plays it as it was made, 2 twice as fast. */
	UPROPERTY(EditAnywhere, Category = "Inventory|Grid|Placement Preview", meta = (ClampMin = "0.01"))
	float PreviewLoopSpeed = 1.0f;

	/**
	 * Starts Placement Preview Loop over each time what putting the held item down would do changes, such as from Swap to Invalid. Off, it
	 * carries on.
	 */
	UPROPERTY(EditAnywhere, Category = "Inventory|Grid|Placement Preview")
	bool bRestartPreviewLoopOnChange = false;

private:
	UFUNCTION()
	void HandleTargetChanged();

	UFUNCTION()
	void HandleHeldItemChanged();

	UFUNCTION()
	void HandleHighlightChanged(FInventoryItemHandle Item);

	UFUNCTION()
	void HandlePawnChanged(APawn* OldPawn, APawn* NewPawn);

	void HandleRegistryChanged(const FInventoryChangeSet& Changes);

	UInventoryUISubsystem* GetInteraction() const;
	bool IsDropOperation(const UDragDropOperation* Operation) const;

	/** The cell under a point on the screen, each cell taking half the gap around it: where the cursor aims the held item. */
	FInventoryPlacement GetDropPlacement(const FVector2D& ScreenPosition) const;

	/**
	 * The pointer is over the grid on Cell, or over none of it while unset. The cell it left, the cell it reached and the grid's cell with
	 * focus, which can be another cell of either one's item, show the highlight as the rule says again; bByPlayer when the player moved the
	 * pointer there.
	 */
	void SetPointedCell(const TOptional<FIntPoint>& Cell, bool bByPlayer);

	/** Has each cell show the highlight as the rule says again, such as after an item arrived on a cell or left it. */
	void RefreshCellHighlights();

	/** Lays the layer that brings the gaps to the grid under the cells, sized to them. */
	void RefreshHitLayer();

	/** Where a cell's top-left corner is in Grid Canvas: a cell and a gap from the one before it. */
	FVector2D GetCellPosition(const FIntPoint& Cell) const;

	/** How much room a block of cells takes, with the gaps between them but not around them. */
	FVector2D GetCellsExtent(const FIntPoint& NumCells) const;

	/** Like Create Widget, but in the designer it marks the widget as a designer one too, so it doesn't act as it would in game. */
	template <typename WidgetT>
	WidgetT* MakeChildWidget(TSubclassOf<WidgetT> Class);

#if WITH_EDITOR
	void RefreshDesignerPreview();
#endif

	void Refresh();
	void ClearCells();

	/** Builds a cell for each cell of Rows rows of the layout's columns, and disables those past Unlocked Cells; INDEX_NONE disables none. */
	void RebuildCells(const UInventoryContainerLayout* Layout, int32 Rows, int32 UnlockedCells);

	/**
	 * An item's widget, where it's drawn and where it's gliding to, in Grid Canvas. Kept by item, so a pooled widget never carries another item's
	 * glide.
	 */
	struct FItemEntry
	{
		TWeakObjectPtr<UInventoryItemWidget> Widget;
		FVector2D Drawn = FVector2D::ZeroVector;
		FVector2D Target = FVector2D::ZeroVector;

		/** Drawn at the spot making room for the held item moves it to, rather than on its own cells. */
		bool bMovedAside = false;

		/** That spot, while it's moved aside. */
		FInventoryPlacement MovedTo;
	};

	void RefreshItems();

	/**
	 * Works out where an item is drawn: where making room for the held item moves it in this grid, else on its own cells, and where it glides
	 * from; places its widget there, and tells it as it starts or stops being drawn aside. bNew for an item just given a widget.
	 */
	void UpdateItemEntry(FInventoryItemHandle Item, FItemEntry& Entry, bool bNew);

	/** Every item's spot again, such as for a new plan as the held item is aimed elsewhere, and the order they're drawn in. */
	void RefreshItemTargets();
	void RefreshItemOrder();
	void RefreshGridLines();
	void RefreshPreview();
	void RefreshPreviewLoop();
	void PlacePreview(const FVector2D& Position);

	FInventoryContainerHandle Container;
	FIntPoint BuiltGridSize = FIntPoint::ZeroValue;
	EInventoryDropAction PreviewAction = EInventoryDropAction::None;

	/** Where the preview is drawn, and where it's gliding to, in grid space. Unset while it's hidden. */
	TOptional<FVector2D> PreviewPosition;
	FVector2D PreviewTargetPosition = FVector2D::ZeroVector;

	/**
	 * Where the preview was drawn as it last hid, and the frame it hid on: shown again on that frame, such as for a target cleared and set again
	 * on the way from one spot to the next, it glides on from there.
	 */
	TOptional<FVector2D> HiddenPreviewPosition;
	uint64 PreviewHiddenFrame = 0;

	/** The cell the pointer is over, gaps and items included, while it's over the grid. */
	TOptional<FIntPoint> PointedCell;

	/** A left press on a gap while an item was held, to be a click on the gap's cell as it's let go. */
	bool bGapPressed = false;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UInventoryCellWidget>> Cells;

	/** Under the cells, drawing nothing, so the pointer over a gap between cells is over the grid. */
	UPROPERTY(Transient)
	TObjectPtr<UBorder> HitLayer;

	UPROPERTY(Transient)
	TObjectPtr<UInventoryItemWidget> HeldVisual;

	UPROPERTY(Transient)
	TObjectPtr<UInventoryGridLinesWidget> GridLines;

	TMap<FInventoryItemHandle, FItemEntry> ItemEntries;

	UPROPERTY(Transient)
	FUserWidgetPool ItemPool;

	FInventoryRegistryListener RegistryListener;

#if WITH_EDITORONLY_DATA
	/** Gives the designer's grid its size and locked cells, so its cells are built the way a real container's are. */
	UPROPERTY(Transient)
	TObjectPtr<UInventoryContainerLayout> PreviewLayout;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UInventoryItemWidget>> PreviewItemWidgets;
#endif
};
