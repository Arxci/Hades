#pragma once

#include "CoreMinimal.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Image.h"
#include "Engine/AssetManager.h"
#include "Engine/DataTable.h"
#include "Engine/StreamableManager.h"
#include "Engine/Texture2D.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Pawn.h"
#include "Types/SlateEnums.h"

#if WITH_EDITOR
#include "Editor/WidgetCompilerLog.h"
#endif

#include "Data/InventoryItemCosmetics.h"
#include "Data/InventoryItemDefinition.h"
#include "InventoryComponent.h"
#include "InventoryUITypes.h"
#include "ModularInventory.h"
#include "ModularUICompile.h"

namespace InventoryWidgets
{
	inline void CancelLoad(TSharedPtr<FStreamableHandle>& LoadHandle)
	{
		if (LoadHandle.IsValid() && LoadHandle->IsLoadingInProgress())
		{
			LoadHandle->CancelHandle();
		}
		LoadHandle.Reset();
	}

	/**
	 * Puts the definition's icon in Image, loading it first if needed. Hidden while loading, collapsed when there is none.
	 * The image takes the texture's size, so icons keep their shape; a Scale Box fits them to a slot.
	 */
	inline void ShowIcon(UImage* Image, const UInventoryItemDefinition* Definition, TSharedPtr<FStreamableHandle>& LoadHandle)
	{
		CancelLoad(LoadHandle);
		if (!Image)
		{
			return;
		}

		const UInventoryItemCosmetics* Cosmetics = Definition ? Definition->Cosmetics.Get() : nullptr;
		const TSoftObjectPtr<UTexture2D> IconAsset = Cosmetics ? Cosmetics->Icon : TSoftObjectPtr<UTexture2D>();
		if (IconAsset.IsNull())
		{
			Image->SetVisibility(ESlateVisibility::Collapsed);
			return;
		}

		if (UTexture2D* Loaded = IconAsset.Get())
		{
			Image->SetBrushFromTexture(Loaded, /*bMatchSize*/ true);
			Image->SetVisibility(ESlateVisibility::HitTestInvisible);
			return;
		}

		Image->SetVisibility(ESlateVisibility::Hidden);
		const TWeakObjectPtr<UImage> WeakImage = Image;
		LoadHandle = UAssetManager::GetStreamableManager().RequestAsyncLoad(IconAsset.ToSoftObjectPath(), FStreamableDelegate::CreateLambda([WeakImage, IconAsset]()
		{
			if (UImage* LoadedInto = WeakImage.Get())
			{
				LoadedInto->SetBrushFromTexture(IconAsset.Get(), /*bMatchSize*/ true);
				LoadedInto->SetVisibility(ESlateVisibility::HitTestInvisible);
			}
		}));
	}

	/** The container with Tag on the pawn's inventory component, for a widget that binds itself, and shows nothing without one. */
	inline FInventoryContainerHandle FindPawnContainer(const UUserWidget& Widget, const APawn* Pawn, const FGameplayTag& Tag)
	{
		const UInventoryComponent* Inventory = Tag.IsValid() ? UInventoryComponent::FindInventoryComponent(Pawn) : nullptr;
		const FInventoryContainerHandle Container = Inventory ? Inventory->GetContainer(Tag) : FInventoryContainerHandle();

		// The component makes its containers as it begins play, so until then it's no mistake.
		if (Inventory && !Container.IsSet() && Inventory->HasBegunPlay())
		{
			UE_LOG(LogInventory, Warning, TEXT("[Inventory UI] %s shows nothing, as %s has no container tagged %s. Set its Container Tag to one of the Inventory Component's Containers."),
				*GetPathNameSafe(&Widget), *GetNameSafe(Pawn), *Tag.ToString());
		}
		return Container;
	}

	inline FInventoryContainerHandle FindPlayerContainer(const UUserWidget& Widget, const FGameplayTag& Tag)
	{
		return FindPawnContainer(Widget, Widget.GetOwningPlayerPawn(), Tag);
	}

	/** The color of the first entry whose tag is among the item's tags, or null. */
	inline const FLinearColor* FindTagColor(const TArray<FInventoryTagColor>& TagColors, const FGameplayTagContainer& ItemTags)
	{
		const FInventoryTagColor* Found = TagColors.FindByPredicate([&ItemTags](const FInventoryTagColor& Entry) { return ItemTags.HasTag(Entry.Tag); });
		return Found ? &Found->Color : nullptr;
	}

	/**
	 * The cell of a grid at a point in the grid's own space, from its top-left corner, for cells Cell Size wide and Cell Gap apart: each cell
	 * takes half the gap around it, so the cell changes in the middle of a gap. Points before the first cell or past the last give cells outside
	 * the grid, such as -1, for the caller to leave out. Cell Size must be above 0.
	 */
	inline FIntPoint GetCellAt(const FVector2D& LocalPosition, float CellSize, float CellGap)
	{
		// Cells are a cell and a gap apart. Shifted by half a gap, each cell starts in the middle of the gap before it.
		const double HalfGap = CellGap * 0.5;
		const FVector2D InCells = (LocalPosition + FVector2D(HalfGap, HalfGap)) / double(CellSize + CellGap);
		return FIntPoint(FMath::FloorToInt32(InCells.X), FMath::FloorToInt32(InCells.Y));
	}

	/**
	 * Where something drawn at Drawn is after gliding toward Target for Delta Time seconds at Speed, such as a grid's Glide Speed: the same share
	 * of the way each second at any frame rate, 1 - e^(-Speed x time), as Modular UI's Ease Toward, so it covers 95% of the way in about
	 * 3 / Speed seconds. Never past Target, and exactly on it once within a tenth of a pixel, so its edges round to the same pixels as the cells'
	 * edges do. A Speed of 0 or less arrives at once.
	 */
	inline FVector2D GlideToward(const FVector2D& Drawn, const FVector2D& Target, float DeltaTime, float Speed)
	{
		if (Speed <= 0.0f)
		{
			return Target;
		}
		const double Alpha = 1.0 - FMath::Exp(-double(Speed) * FMath::Max(double(DeltaTime), 0.0));
		const FVector2D Glided = Drawn + (Target - Drawn) * Alpha;
		return Glided.Equals(Target, 0.1) ? Target : Glided;
	}

	/** Which of its looks a grid cell, slot or list entry takes. See Get Cell Look. */
	enum class EInventoryCellLook : uint8
	{
		/** Style: the look of a cell that isn't the highlight. */
		Base,
		/** Highlight Style: the look of the one cell showing the highlight. */
		Highlight,
		/** Holding Style: every cell's look while an item is held. */
		Holding
	};

	/**
	 * The look a cell takes: Holding Style while an item is held, as the held item, drawn where it would land, is the highlight then; else
	 * Highlight Style while the cell is highlighted; else Style. A look that isn't set falls back to Style.
	 */
	inline EInventoryCellLook GetCellLook(bool bHolding, bool bHighlighted, bool bHasHoldingStyle, bool bHasHighlightStyle)
	{
		if (bHolding)
		{
			return bHasHoldingStyle ? EInventoryCellLook::Holding : EInventoryCellLook::Base;
		}
		return bHighlighted && bHasHighlightStyle ? EInventoryCellLook::Highlight : EInventoryCellLook::Base;
	}

	/**
	 * Whether a cell is highlighted, in Highlight Style's look: it shows the highlight, as Modular UI's highlight rule says, nothing is held, and
	 * it isn't a grid cell under an item, whose own Highlight shows the highlight in the item's shape instead. A slot or list entry is
	 * highlighted with its item or without one.
	 */
	inline bool IsCellHighlighted(bool bShowsHighlight, bool bHolding, bool bGridCellUnderItem)
	{
		return bShowsHighlight && !bHolding && !bGridCellUnderItem;
	}

	/** Which of an inventory screen's highlight sounds plays as the highlight moves. See Get Highlight Sound. */
	enum class EInventoryHighlightSound : uint8
	{
		None,
		/** The screen's Hover Item. */
		HoverItem,
		/** The screen's Hover Empty Spot. */
		HoverEmptySpot
	};

	/**
	 * The sound the highlight moving to a spot plays: Hover Item onto an item, Hover Empty Spot onto an empty grid cell, slot or list entry,
	 * read at the spot it moved to. Only when the player moved it, the pointer moving onto the spot, a click or a step, and only to a new spot,
	 * bSameSpot false, as Is Same Highlight Spot says: an item counts once, whichever of its cells the highlight crosses, until the highlight
	 * goes out. Nothing when the game puts it there, such as as a screen opens, and nothing while an item is held, as the held item drawn where
	 * it would land is the highlight then.
	 */
	inline EInventoryHighlightSound GetHighlightSound(bool bByPlayer, bool bHolding, bool bSameSpot, bool bHasItem)
	{
		if (!bByPlayer || bHolding || bSameSpot)
		{
			return EInventoryHighlightSound::None;
		}
		return bHasItem ? EInventoryHighlightSound::HoverItem : EInventoryHighlightSound::HoverEmptySpot;
	}

	/**
	 * Whether the highlight moving to a spot stays on the spot it was last on, for its sound: the same item, whichever of its cells, or the
	 * same empty spot, the same container and placement with no item there, read at the spot itself. Never once the highlight went out since,
	 * bLastShown false, such as as the pointer left the item for nothing with Always Show Highlight off, or as a menu or another button took
	 * the highlight: the player bringing it back to the same spot hears it again.
	 */
	inline bool IsSameHighlightSpot(bool bLastShown, const FInventoryItemHandle& LastItem, const FInventoryContainerHandle& LastContainer,
		const FInventoryPlacement& LastPlacement, const FInventoryItemHandle& Item, const FInventoryContainerHandle& Container,
		const FInventoryPlacement& Placement)
	{
		if (!bLastShown)
		{
			return false;
		}
		return Item.IsSet() ? Item == LastItem : !LastItem.IsSet() && Container == LastContainer && Placement == LastPlacement;
	}

	/**
	 * Whether the pointer is on a grid's cell at Cell, as the grid last saw it: Pointed is the cell under the pointer, half of each gap
	 * around it included, unset while the pointer is on none of the grid's cells. On the cell under it, and on every other cell under the same
	 * item, as an item's cells are one place for the pointer, so the highlight stays on an item as the pointer crosses its cells. Pointed Item
	 * and Cell Item are the items over the two cells, unset over an empty one: an empty cell is only ever pointed at itself.
	 */
	inline bool IsPointerOnGridCell(const TOptional<FIntPoint>& Pointed, const FIntPoint& Cell, const FInventoryItemHandle& PointedItem,
		const FInventoryItemHandle& CellItem)
	{
		return Pointed.IsSet() && (Pointed.GetValue() == Cell || (PointedItem.IsSet() && PointedItem == CellItem));
	}

	/** Where the highlight starts as an inventory screen opens. See Get Highlight Start. */
	enum class EInventoryHighlightStart : uint8
	{
		/** On the item highlighted when the screen last closed, wherever it is now. */
		LastItem,
		/** On the empty spot highlighted when the screen last closed. */
		LastSpot,
		/** On Main Grid's first cell, or else the first cell of the page that opens. */
		FirstCell
	};

	/**
	 * Where the highlight starts as an inventory screen opens, as Start On Last Highlight says: on the spot highlighted when the screen last
	 * closed, while it's still there on the page that opens, the item wherever it is now, or else the empty spot; otherwise on the first cell.
	 * bLastShown says whether that item or spot is there now, enabled, on the page that opens: an item that went, such as one used up, or one
	 * now on another page, starts on the first cell, and so does a screen that kept nothing.
	 */
	inline EInventoryHighlightStart GetHighlightStart(bool bStartOnLastHighlight, bool bLastWasItem, bool bLastShown)
	{
		if (!bStartOnLastHighlight || !bLastShown)
		{
			return EInventoryHighlightStart::FirstCell;
		}
		return bLastWasItem ? EInventoryHighlightStart::LastItem : EInventoryHighlightStart::LastSpot;
	}

	/**
	 * Gives Widget focus as the mouse does, such as the cell a dragged item was let go over, so the highlight is where the player put it. A drag
	 * and drop sends no mouse moves, so the pointer moving the highlight, as Modular UI's highlight rule says, can't do it then.
	 */
	inline void FocusByPointer(UWidget& Widget, const FPointerEvent& PointerEvent)
	{
		const TSharedPtr<SWidget> SlateWidget = Widget.GetCachedWidget();
		if (SlateWidget && FSlateApplication::IsInitialized())
		{
			FSlateApplication::Get().SetUserFocus(PointerEvent.GetUserIndex(), SlateWidget, EFocusCause::Mouse);
		}
	}

	/**
	 * The cell of an item, at Origin, its top-left cell, and Size cells big, that navigation in Direction leaves it from: its far edge that way,
	 * in From's row for Left, Right, Next and Previous, and in From's column for Up and Down. Next goes on from the item's last cell in the row,
	 * as Right does, and Previous from its first, as Left does. From for any other direction.
	 */
	inline FIntPoint GetItemExitCell(const FIntPoint& From, const FIntPoint& Origin, const FIntPoint& Size, EUINavigation Direction)
	{
		const FIntPoint Last = Origin + Size.ComponentMax(FIntPoint(1, 1)) - FIntPoint(1, 1);
		switch (Direction)
		{
		case EUINavigation::Left:
		case EUINavigation::Previous:
			return FIntPoint(Origin.X, From.Y);
		case EUINavigation::Right:
		case EUINavigation::Next:
			return FIntPoint(Last.X, From.Y);
		case EUINavigation::Up:
			return FIntPoint(From.X, Origin.Y);
		case EUINavigation::Down:
			return FIntPoint(From.X, Last.Y);
		default:
			return From;
		}
	}

	/**
	 * The top-left cell a held item Held Size cells big, held by its Grab Cell, lands on in a grid when aimed at Aimed, before any snap onto an
	 * item of its size: its grab cell on Aimed, moved in from the edges so the whole item is inside Usable Size, the grid's columns and its rows
	 * down to the last with an unlocked cell. Along a side the item is longer than Usable Size, it starts at the grid's first cell that way.
	 */
	inline FIntPoint GetHeldItemLandingCell(const FIntPoint& Aimed, const FIntPoint& GrabCell, const FIntPoint& HeldSize, const FIntPoint& UsableSize)
	{
		const FIntPoint LastCell = (UsableSize - HeldSize).ComponentMax(FIntPoint::ZeroValue);
		return (Aimed - GrabCell).ComponentMax(FIntPoint::ZeroValue).ComponentMin(LastCell);
	}

	/**
	 * Whether a held item Held Size cells big, with its top-left on Landing, covers only cells that Is Cell Usable says it may cover, such as a
	 * grid's unlocked cells.
	 */
	inline bool CoversOnlyUsableCells(const FIntPoint& Landing, const FIntPoint& HeldSize, TFunctionRef<bool(const FIntPoint&)> IsCellUsable)
	{
		for (int32 Y = 0; Y < HeldSize.Y; ++Y)
		{
			for (int32 X = 0; X < HeldSize.X; ++X)
			{
				if (!IsCellUsable(Landing + FIntPoint(X, Y)))
				{
					return false;
				}
			}
		}
		return true;
	}

	/** What Slate's own navigation finds that way from a grid cell, for a step of the held item. See Find Held Item Step. */
	enum class EInventoryStepFind : uint8
	{
		/** Nothing takes focus that way, such as past an edge that stops. */
		Nothing,
		/** One of the grid's cells. */
		Cell,
		/** A widget that isn't one of the grid's cells, such as a slot beside the grid, past an edge that lets focus leave. */
		OtherWidget
	};

	/** What a step of the held item in a grid comes to. See Find Held Item Step. */
	enum class EInventoryHeldItemStep : uint8
	{
		/** Nothing moves: no spot is left for the held item that way, and the edge keeps focus where it is. */
		Stop,
		/** Focus goes to the cell found, which aims the held item at itself. */
		FocusCell,
		/** The cell found has focus already, so the held item is aimed there directly, and focus stays. */
		AimFocusedCell,
		/** Focus goes to the widget found, which isn't one of the grid's cells, such as a slot beside the grid. */
		Leave
	};

	/**
	 * A step of the held item in a grid with the arrow keys or a gamepad, as the grid's cells work it out: Slate's own navigation, repeated from
	 * Start, the cell the held item is aimed at, past each cell aimed at which the held item would still land on Landing, where it lands now, or
	 * would cover a cell it can't, such as a locked one, and never twice past the same cell. So every press moves the held item, or does what
	 * the edge says where no spot is left in the grid that way: Slate's search bounds itself as the grid's and the screen's edges say.
	 * Find Next is Slate's search that way from the cell it's given, which puts the cell it found, if it found one, in its second argument; Get
	 * Landing, where the held item lands aimed at a cell; Is Landing Usable, whether it may cover every cell of a landing. Focused is the cell
	 * with focus. Out Cell is the cell the step goes to, for Focus Cell and Aim Focused Cell.
	 */
	inline EInventoryHeldItemStep FindHeldItemStep(const FIntPoint& Start, const FIntPoint& Focused, const FInventoryPlacement& Landing,
		TFunctionRef<EInventoryStepFind(const FIntPoint&, FIntPoint&)> FindNext, TFunctionRef<FInventoryPlacement(const FIntPoint&)> GetLanding,
		TFunctionRef<bool(const FInventoryPlacement&)> IsLandingUsable, FIntPoint& OutCell)
	{
		TArray<FIntPoint, TInlineAllocator<16>> Passed;
		Passed.Add(Start);
		FIntPoint From = Start;
		for (;;)
		{
			FIntPoint Found = FIntPoint::ZeroValue;
			const EInventoryStepFind Search = FindNext(From, Found);
			if (Search == EInventoryStepFind::Nothing)
			{
				return EInventoryHeldItemStep::Stop;
			}
			if (Search == EInventoryStepFind::OtherWidget)
			{
				return EInventoryHeldItemStep::Leave;
			}

			// A cell passed already: the search came round, as an edge that wraps sends it, with no other spot for the held item that way.
			if (Passed.Contains(Found))
			{
				return EInventoryHeldItemStep::Stop;
			}
			Passed.Add(Found);

			const FInventoryPlacement FoundLanding = GetLanding(Found);
			if (FoundLanding != Landing && IsLandingUsable(FoundLanding))
			{
				OutCell = Found;
				return Found == Focused ? EInventoryHeldItemStep::AimFocusedCell : EInventoryHeldItemStep::FocusCell;
			}
			From = Found;
		}
	}

	/**
	 * How many of a stack of Item Count its own spot shows while Held Count of it is held: what's left there while part of it is held, and the
	 * whole stack while all of it, or none of it, is.
	 */
	inline int32 GetCountLeftInSpot(int32 ItemCount, int32 HeldCount)
	{
		return HeldCount > 0 && HeldCount < ItemCount ? ItemCount - HeldCount : ItemCount;
	}

	/**
	 * What a left press on an item does: the style's Accept while a gamepad is in use, as Common UI turns a gamepad's Accept into a left press
	 * at the focused cell, which reaches the item drawn over it; Left Click otherwise.
	 */
	inline EInventoryItemPress GetLeftPress(const FInventoryInteractionStyle& Style, bool bGamepad)
	{
		return bGamepad ? Style.Accept : Style.LeftClick;
	}

	/**
	 * Put On Another Item for an Interaction Style saved with the two settings it replaced, given the pair as the archetype has it: the class the
	 * screen was saved against, whose values a saved screen only stores where it differs. A pair other than the archetype's was set by the
	 * designer: Swap Items off is Refuse, whatever Swap Picks Up Other says; on with Swap Picks Up Other is Pick Up Other; and on alone is Trade
	 * Places. The archetype's own pair leaves Current as it is: the designer never changed it, or saved the screen since, which drops the pair.
	 */
	inline EInventoryPutOnItem GetPutOnAnotherItem(bool bSwapItems, bool bSwapPicksUpOther, bool bArchetypeSwapItems, bool bArchetypeSwapPicksUpOther,
		EInventoryPutOnItem Current)
	{
		if (bSwapItems == bArchetypeSwapItems && bSwapPicksUpOther == bArchetypeSwapPicksUpOther)
		{
			return Current;
		}
		if (!bSwapItems)
		{
			return EInventoryPutOnItem::Refuse;
		}
		return bSwapPicksUpOther ? EInventoryPutOnItem::PickUpOther : EInventoryPutOnItem::TradePlaces;
	}

	/**
	 * Whether After is the held item moving on from Before, for the Move Held sound: the same item, count and turn, aimed at another landing or
	 * another container. Not a pick-up, a turn, a split or a put-down, which change the item, its count or its turn, and not an aim lost, with
	 * nothing aimed at after.
	 */
	inline bool IsHeldItemStep(const FInventoryHeldStep& Before, const FInventoryHeldStep& After)
	{
		return After.Item.IsSet() && After.Container.IsSet() && Before.Item == After.Item && Before.Count == After.Count
			&& Before.bRotated == After.bRotated && (Before.Container != After.Container || Before.Landing != After.Landing);
	}

	/**
	 * Whether a step of the held item plays Move Held, as Move Held Interval says, at Now, in seconds, Move Held having last played at Last
	 * Played, unset while it hasn't played for the item held now. Never while it played this frame already, bPlayedThisFrame, so steps in one
	 * frame play it once. Otherwise at once for a press of the keys, bKeyPress, as the system's key repeat paces a held key, and for the item's
	 * first step; and for a step with the mouse or a gamepad, once Interval has passed since it last played. A Now before Last Played, as a
	 * clock set back gives, plays it, rather than keeping the sound silent until the clock catches up.
	 */
	inline bool IsMoveHeldSoundDue(double Now, const TOptional<double>& LastPlayed, float Interval, bool bKeyPress, bool bPlayedThisFrame)
	{
		if (bPlayedThisFrame)
		{
			return false;
		}
		if (bKeyPress || !LastPlayed.IsSet())
		{
			return true;
		}
		const double Since = Now - LastPlayed.GetValue();
		return Since < 0.0 || Since >= double(Interval);
	}

	/** What a mouse drag of the held item that no inventory widget took ends in. See Get Drag Cancel. */
	enum class EInventoryDragCancel : uint8
	{
		/** The held item goes back where it was, with Put Back. */
		PutBack,
		/** The held item goes down where it's drawn, at the spot it was aimed at last, or back where it was, with Put Back, if it can't go there. */
		PutDownWhereDrawn,
		/** Let go outside every inventory widget: On Dropped Outside fires, then the held item goes back where it was, with Put Back. */
		DroppedOutside
	};

	/**
	 * What a mouse drag of the held item ends in when no inventory widget took it, as its Drag Cancelled runs. bDropRefused: an inventory widget
	 * it was let go over refused it and said so once already. bReleased: the mouse button was let go, rather than Slate ending the drag with the
	 * button still down, such as for Escape. bGameWindowActive: the game's window stayed the active one, unlike for Alt+Tab mid-drag. Each of
	 * those three puts the held item back. Otherwise, with Snap Held Item, it goes down where it's drawn, the spot it was aimed at last; without,
	 * it's let go outside the inventory while nothing aims it, or goes back while something still does, such as a slot the keys stepped to.
	 */
	inline EInventoryDragCancel GetDragCancel(bool bDropRefused, bool bReleased, bool bGameWindowActive, bool bSnapHeldItem, bool bAimed)
	{
		if (bDropRefused || !bReleased || !bGameWindowActive)
		{
			return EInventoryDragCancel::PutBack;
		}
		if (bSnapHeldItem && bAimed)
		{
			return EInventoryDragCancel::PutDownWhereDrawn;
		}
		return bAimed ? EInventoryDragCancel::PutBack : EInventoryDragCancel::DroppedOutside;
	}

	/**
	 * Where a drag visual hangs from the cursor, as UMG's drag Offset with its pivot at the top-left: a fraction of the visual's size, toward its
	 * top-left, that puts the middle of Grab Cell, the held item's cell it's held by, under the cursor. For a held item Held Size cells big, laid
	 * out on cells Cell Size wide and Cell Gap apart. Ask again after a turn, as the held item's size and the cell it's held by turn with it.
	 */
	inline FVector2D GetGrabOffset(const FIntPoint& GrabCell, const FIntPoint& HeldSize, float CellSize, float CellGap)
	{
		const double Pitch = double(CellSize) + double(CellGap);
		const FVector2D Size = FVector2D(HeldSize.ComponentMax(FIntPoint(1, 1))) * Pitch - FVector2D(CellGap);
		const FVector2D Grabbed = FVector2D(GrabCell.ComponentMax(FIntPoint::ZeroValue)) * Pitch + FVector2D(CellSize * 0.5);
		if (Size.X <= 0.0 || Size.Y <= 0.0)
		{
			return FVector2D::ZeroVector;
		}
		return -(Grabbed / Size).ClampAxes(0.0, 1.0);
	}

	/**
	 * Whether Row and Other point at the same row of the same data table, such as an action binding's row and Common UI's Default Back Action,
	 * compared by the table and the row name. A handle without a table or a row name points at no row, so it matches nothing, not even another
	 * such handle.
	 */
	inline bool IsSameDataTableRow(const FDataTableRowHandle& Row, const FDataTableRowHandle& Other)
	{
		return Row.DataTable != nullptr && !Row.RowName.IsNone() && Row.DataTable == Other.DataTable && Row.RowName == Other.RowName;
	}

	/**
	 * Whether a right-click on a quick slot empties it: only with Right Click Clears on and an item in the slot, bHasItem, so a right-click on
	 * an empty slot goes on, such as to Back. While an item is held, bHolding, only with Held Right Click's As Usual: Put Back and Rotate answer
	 * a right-click anywhere on an inventory screen, a quick slot included, during a mouse drag too, so the slot leaves it to the screen.
	 */
	inline bool DoesShortcutRightClickClear(bool bRightClickClears, bool bHasItem, bool bHolding, EInventoryHeldRightClick HeldRightClick)
	{
		return bRightClickClears && bHasItem && (!bHolding || HeldRightClick == EInventoryHeldRightClick::AsUsual);
	}

	/**
	 * Whether the item whose item menu closed stays selected until the highlight shows again, rather than being let go of at once: while focus
	 * comes back to it, bFocusReturnsToItem, coming back shows the highlight there, and the highlight doesn't show already,
	 * bHighlightShownNow. Coming back shows it with Always Show Highlight on, while the player steps with the keys or a gamepad, and while
	 * the player points and the pointer rests on the item, bPointerRestsOnItem, as the still pointer then takes the highlight there. The item
	 * then stays lit, by its selection and then by the highlight, rather than going dark for the frame or two before focus is back. Asked
	 * again each frame while the selection is kept: once it answers no, such as as the pointer leaves the item, nothing is about to light
	 * the item, and the selection is let go.
	 */
	inline bool KeepsSelectionUntilHighlightShows(bool bFocusReturnsToItem, bool bAlwaysShowHighlight, bool bStepping, bool bPointerRestsOnItem, bool bHighlightShownNow)
	{
		return bFocusReturnsToItem && !bHighlightShownNow && (bAlwaysShowHighlight || bStepping || bPointerRestsOnItem);
	}

	/**
	 * Whether a press on a spot while an item is held puts the item down at the hold's target rather than on the spot pressed: while the held
	 * item is drawn at the target, bSnapped, and there's a target, bHasTarget; and always during a mouse drag, bHeldByDrag. A press during a
	 * drag can only be Accept on the spot with focus, as Slate passes no click then, so the item goes where the drag aims, as letting go there
	 * would, with or without Snap Held Item; with nothing aimed at, the press is refused.
	 */
	inline bool PressPlacesAtTarget(bool bSnapped, bool bHasTarget, bool bHeldByDrag)
	{
		return bHeldByDrag || (bSnapped && bHasTarget);
	}

	/** How an item widget laid out on cells is sized. See Get Item Cell Layout. */
	struct FItemCellLayout
	{
		/** The widget's size: the cells it covers and the gaps between them, turned with the item. */
		FVector2D Area = FVector2D::ZeroVector;

		/** The icon's size before it's turned: the shape of the item's cells, so it's never stretched. */
		FVector2D IconSize = FVector2D::ZeroVector;
	};

	/**
	 * How an item Item Cells big, before any turn, is laid out on cells Cell Size wide and Cell Gap apart. The widget covers the item's cells,
	 * turned with bRotated, and the gaps between them; the icon has the shape of the item's cells without the gaps, as in a grid. Max Cells
	 * caps the cells covered each way, 0 for no limit that way, such as 2 x 1 for a slot that shows any item in at most two cells side by side:
	 * an icon bigger than the cells covered is scaled down to fit them, keeping its shape, and never scaled up. No item, Item Cells below
	 * 1 x 1, is one cell. With no cap, the layout is the item's own cells, whatever its size.
	 */
	inline FItemCellLayout GetItemCellLayout(const FIntPoint& ItemCells, const FIntPoint& MaxCells, float CellSize, float CellGap, bool bRotated)
	{
		const FIntPoint Cells = ItemCells.ComponentMax(FIntPoint(1, 1));
		const FIntPoint Turned = bRotated ? FIntPoint(Cells.Y, Cells.X) : Cells;
		const FIntPoint Covered(MaxCells.X > 0 ? FMath::Min(Turned.X, MaxCells.X) : Turned.X, MaxCells.Y > 0 ? FMath::Min(Turned.Y, MaxCells.Y) : Turned.Y);

		FItemCellLayout Layout;
		Layout.Area = FVector2D(Covered) * double(CellSize) + FVector2D(Covered - FIntPoint(1, 1)) * double(FMath::Max(0.0f, CellGap));

		// At its own size the icon always fits the item's own cells, so only a cap ever scales it.
		const FVector2D OwnSize = FVector2D(Cells) * double(CellSize);
		const FVector2D TurnedOwnSize = bRotated ? FVector2D(OwnSize.Y, OwnSize.X) : OwnSize;
		double Scale = 1.0;
		if (TurnedOwnSize.X > 0.0 && TurnedOwnSize.Y > 0.0)
		{
			Scale = FMath::Min(1.0, FMath::Min(Layout.Area.X / TurnedOwnSize.X, Layout.Area.Y / TurnedOwnSize.Y));
		}
		Layout.IconSize = OwnSize * Scale;
		return Layout;
	}

	/** What picking a slot of a shortcut menu does for the menu's item. See Get Shortcut Pick. */
	enum class EInventoryShortcutPick : uint8
	{
		/** The item goes on the slot, which is empty. */
		Assign,
		/** The item is on that slot already, and comes off it. */
		Clear,
		/** The item and the slot's item trade slots. */
		Swap,
		/** The item goes on the slot, and the item that was there is left without one. */
		Replace
	};

	/**
	 * What picking a slot of a shortcut menu does, so the menu's description and the pick itself always agree: Clear for the slot the item is
	 * on, Item Slot; else Swap while the menu trades on a taken slot, bSwapsTakenSlot, and the Inventory Shortcut Component says the two items
	 * would trade, bWouldSwap; else Replace for a slot that holds another item, bSlotTaken; else Assign.
	 */
	inline EInventoryShortcutPick GetShortcutPick(int32 PickedSlot, int32 ItemSlot, bool bSlotTaken, bool bSwapsTakenSlot, bool bWouldSwap)
	{
		if (PickedSlot != INDEX_NONE && PickedSlot == ItemSlot)
		{
			return EInventoryShortcutPick::Clear;
		}
		if (bSwapsTakenSlot && bWouldSwap)
		{
			return EInventoryShortcutPick::Swap;
		}
		return bSlotTaken ? EInventoryShortcutPick::Replace : EInventoryShortcutPick::Assign;
	}

	/** Which widget shows that a shortcut slot is lit. See Get Shortcut Highlight. */
	enum class EInventoryShortcutHighlight : uint8
	{
		/** Neither: the slot isn't lit. */
		None,
		/** The widget named Highlight. */
		Highlight,
		/** The widget named EmptyHighlight. */
		EmptyHighlight
	};

	/**
	 * Which widget shows that a shortcut slot is lit, so the widget that shows the slot and the checks made as its Blueprint compiles always
	 * agree: neither while it isn't, bHighlighted; Empty Highlight while it's empty, not bSlotFilled, and its designer has one,
	 * bHasEmptyHighlight; else Highlight. So without an Empty Highlight, Highlight lights a filled and an empty slot alike, and with both, the
	 * two never light at once.
	 */
	inline EInventoryShortcutHighlight GetShortcutHighlight(bool bHighlighted, bool bSlotFilled, bool bHasEmptyHighlight)
	{
		if (!bHighlighted)
		{
			return EInventoryShortcutHighlight::None;
		}
		return !bSlotFilled && bHasEmptyHighlight ? EInventoryShortcutHighlight::EmptyHighlight : EInventoryShortcutHighlight::Highlight;
	}

#if WITH_EDITOR
	/**
	 * Whether the widget named Inner is inside the one named Outer in a Widget Blueprint's designer, for the checks made as it compiles. False
	 * while the designer lacks either.
	 */
	inline bool IsPlacedInside(const UWidgetTree& BlueprintWidgetTree, FName Inner, FName Outer)
	{
		UWidget* InnerWidget = BlueprintWidgetTree.FindWidget(Inner);
		UWidget* OuterWidget = BlueprintWidgetTree.FindWidget(Outer);
		return InnerWidget && OuterWidget && InnerWidget->IsChildOf(OuterWidget);
	}

	/**
	 * Says, as the Blueprint that Widget, a grid, a list or a slot, is placed in compiles, that it has no Container Tag, so it shows nothing until
	 * it's given a container. Silent where a graph of that Blueprint, or of Widget's own, calls one of SetContainerFunctions, or a game's own C++
	 * class has the widget as a part. Only a note for a variable, which another Blueprint can give one, and for a widget made from a game's own C++
	 * class, which may find one itself. PluginClass is the class of Widget's that's asking.
	 */
	inline void ReportNoContainer(const UUserWidget& Widget, const UClass* PluginClass, const FGameplayTag& ContainerTag, TConstArrayView<FName> SetContainerFunctions, IWidgetCompilerLog& CompileLog)
	{
		const UClass* PlacedIn = CompileLog.GetContextClass();
		const bool bPlaced = PlacedIn && !Widget.HasAnyFlags(RF_ClassDefaultObject);
		const bool bGivenInGraph = bPlaced && SetContainerFunctions.ContainsByPredicate([&Widget, PlacedIn](const FName Function)
		{
			const UFunction* SetContainer = Widget.FindFunction(Function);
			return ModularUI::IsCalledInGraph(PlacedIn, SetContainer) || ModularUI::IsCalledInGraph(Widget.GetClass(), SetContainer);
		});
		if (ContainerTag.IsValid() || !bPlaced || bGivenInGraph)
		{
			return;
		}

		const FProperty* Part = FindFProperty<FObjectPropertyBase>(PlacedIn, Widget.GetFName());
		const UClass* PartOf = Part ? Part->GetOwnerClass() : nullptr;
		const bool bPartOfPlugin = PartOf && PartOf->GetPackage() == PluginClass->GetPackage();
		const FText Message = FText::Format(NSLOCTEXT("InventoryWidgets", "NoContainerTag", "{0} has no Container Tag, so it shows nothing. Set it to one of the containers of the player's Inventory Component, such as Container.Inventory. To show another container, such as a chest's, call Set Container on it."),
			FText::FromString(Widget.GetName()));
		if (!PartOf || bPartOfPlugin)
		{
			ModularUI::ReportMissing(Widget, PluginClass, Message, CompileLog);
		}
		else if (!PartOf->HasAnyClassFlags(CLASS_Native))
		{
			CompileLog.Note(Message);
		}
	}

	/**
	 * Warns, as the Blueprint of a widget that shows a slot compiles, of a Filled Marker, an Empty Marker or an Item Widget placed where it
	 * can't do its work. Filled Marker is collapsed whenever there's no item and Empty Marker whenever there is one, so one placed inside the
	 * other never shows, an Item Widget inside Empty Marker never shows its item, and one inside Filled Marker no longer keeps its space while
	 * there's no item. The three names are the widget's own, the same on every widget that has them.
	 */
	inline void WarnOfSlotMarkerPlacement(const UWidgetTree& BlueprintWidgetTree, IWidgetCompilerLog& CompileLog, FName FilledMarkerName, FName EmptyMarkerName, FName ItemWidgetName)
	{
		if (IsPlacedInside(BlueprintWidgetTree, FilledMarkerName, EmptyMarkerName))
		{
			CompileLog.Warning(NSLOCTEXT("InventorySlotMarkers", "FilledInsideEmpty", "FilledMarker is inside EmptyMarker in the designer. EmptyMarker is collapsed whenever there's an item, the only time FilledMarker shows, so FilledMarker never shows. Place the two side by side."));
		}
		if (IsPlacedInside(BlueprintWidgetTree, EmptyMarkerName, FilledMarkerName))
		{
			CompileLog.Warning(NSLOCTEXT("InventorySlotMarkers", "EmptyInsideFilled", "EmptyMarker is inside FilledMarker in the designer. FilledMarker is collapsed whenever there's no item, the only time EmptyMarker shows, so EmptyMarker never shows. Place the two side by side."));
		}
		if (IsPlacedInside(BlueprintWidgetTree, ItemWidgetName, EmptyMarkerName))
		{
			CompileLog.Warning(NSLOCTEXT("InventorySlotMarkers", "ItemInsideEmpty", "ItemWidget is inside EmptyMarker in the designer, which is collapsed whenever there's an item, so the item never shows. Move ItemWidget out of EmptyMarker."));
		}
		if (IsPlacedInside(BlueprintWidgetTree, ItemWidgetName, FilledMarkerName))
		{
			CompileLog.Warning(NSLOCTEXT("InventorySlotMarkers", "ItemInsideFilled", "ItemWidget is inside FilledMarker in the designer, which is collapsed whenever there's no item, so ItemWidget no longer keeps its space then, and whatever it gives its size to can shrink. Move ItemWidget out of FilledMarker: it's hidden while there's no item anyway."));
		}
	}
#endif
}
