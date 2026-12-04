#pragma once

#include "CoreMinimal.h"

#include "Blueprint/UserWidget.h"
#include "Components/Image.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "Engine/Texture2D.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Pawn.h"
#include "Types/SlateEnums.h"

#include "Data/InventoryItemCosmetics.h"
#include "Data/InventoryItemDefinition.h"
#include "InventoryComponent.h"
#include "InventoryUITypes.h"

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

	/** The container with Tag on the pawn's inventory component, for widgets that bind themselves. */
	inline FInventoryContainerHandle FindPawnContainer(const APawn* Pawn, const FGameplayTag& Tag)
	{
		const UInventoryComponent* Inventory = UInventoryComponent::FindInventoryComponent(Pawn);
		return Inventory && Tag.IsValid() ? Inventory->GetContainer(Tag) : FInventoryContainerHandle();
	}

	inline FInventoryContainerHandle FindPlayerContainer(const UUserWidget& Widget, const FGameplayTag& Tag)
	{
		return FindPawnContainer(Widget.GetOwningPlayerPawn(), Tag);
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
	 * read at the spot it moved to. Only when the player moved it, the pointer moving onto the spot, a click or a step, and only to a new spot:
	 * an item counts once, whichever of its cells the highlight crosses. Nothing when the game puts it there, such as as a screen opens, and
	 * nothing while an item is held, as the held item drawn where it would land is the highlight then.
	 */
	inline EInventoryHighlightSound GetHighlightSound(bool bByPlayer, bool bHolding, bool bSameSpot, bool bHasItem)
	{
		if (!bByPlayer || bHolding || bSameSpot)
		{
			return EInventoryHighlightSound::None;
		}
		return bHasItem ? EInventoryHighlightSound::HoverItem : EInventoryHighlightSound::HoverEmptySpot;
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
	 * The Value Displays entry that carries over an item widget's Count Format and Hide Count Of One, saved from before Count Text followed
	 * Value Displays: a Stack Count display in Count Text, its Format the old one with {Count} given as {Value}, hiding a count of one as the
	 * old setting did. Unset while both are as they were by default, {Count} and off, as Count Text shows a stack's count that way with no
	 * setup, and while a display names Count Text already, as the two did nothing then.
	 */
	inline TOptional<FInventoryValueDisplay> MakeCountDisplay(const FString& CountFormat, bool bHideCountOfOne, bool bDisplaysNameCountText)
	{
		const bool bDefaultFormat = CountFormat.Equals(TEXT("{Count}"), ESearchCase::CaseSensitive);
		if (bDisplaysNameCountText || (bDefaultFormat && !bHideCountOfOne))
		{
			return TOptional<FInventoryValueDisplay>();
		}

		// A format left as it was keeps the display's own, {Value}.
		FInventoryValueDisplay Display;
		Display.Source = EInventoryValueSource::StackCount;
		Display.TextWidget = TEXT("CountText");
		if (!bDefaultFormat)
		{
			Display.Format = FText::FromString(CountFormat.Replace(TEXT("{Count}"), TEXT("{Value}"), ESearchCase::IgnoreCase));
		}
		Display.bHideSingle = bHideCountOfOne;
		return TOptional<FInventoryValueDisplay>(Display);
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
}
