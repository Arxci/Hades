#pragma once

#include "CoreMinimal.h"

#include "Components/ContentWidget.h"
#include "Layout/Geometry.h"
#include "Layout/Margin.h"
#include "Misc/Attribute.h"
#include "Widgets/SCompoundWidget.h"

#include "ModularScreenEdgeBox.generated.h"


namespace ModularUI
{
	/**
	 * How far a screen reaches past a box on each side, in the box's own units, with both geometries in the same space: 0 on a side where the box
	 * reaches the screen's edge or past it. 0 all round for a screen without a size, and for a box scaled to nothing.
	 */
	MODULARUI_API FMargin GetReachToScreenEdges(const FGeometry& Box, const FGeometry& Screen);
}


/** The Slate widget behind Modular Screen Edge Box: draws its content as far as the edges of Screen, and keeps its own place and size. */
class MODULARUI_API SModularScreenEdgeBox : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SModularScreenEdgeBox) {}
		SLATE_DEFAULT_SLOT(FArguments, Content)

		/** The whole screen, in desktop space, asked for each time the box is drawn. Without a size, the content is drawn as big as the box. */
		SLATE_ATTRIBUTE(FGeometry, Screen)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	void SetContent(const TSharedRef<SWidget>& InContent);

	/** Which of the screen's edges the content reaches. All four to begin with. */
	void SetEdges(bool bInLeft, bool bInTop, bool bInRight, bool bInBottom);

	//~ Begin SWidget Interface
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
		int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	virtual void OnArrangeChildren(const FGeometry& AllottedGeometry, FArrangedChildren& ArrangedChildren) const override;
	//~ End SWidget Interface

private:
	TAttribute<FGeometry> Screen;
	bool bLeft = true;
	bool bTop = true;
	bool bRight = true;
	bool bBottom = true;

	/** How far past the box the content is drawn, as last worked out. */
	mutable FMargin Reach;
};


/**
 * Draws its content as far as the edges of the player's whole screen, although the layout the box is in ends before them, such as one kept to 16:9
 * on a wider or a taller screen, or inside a safe zone. For what's meant to cover the screen: a menu's dimmed background, so the game never shows
 * undimmed beside it, or the strip behind an action bar. The box keeps its own place and size, so nothing around it moves, and the content takes
 * clicks wherever it's drawn. Each edge can be turned off, such as the top for a strip along the bottom, which then keeps its height.
 * It's worked out as the box is drawn, so it holds in the same frame as the window changes size, or as the layout slides in. A widget around the box
 * whose Clipping cuts off what's past its bounds cuts off the content too. The designer has no player, so there the content is as big as the box.
 */
UCLASS(PrioritizeCategories = ("ScreenEdges"), meta = (DisplayName = "Modular Screen Edge Box"))
class MODULARUI_API UModularScreenEdgeBox : public UContentWidget
{
	GENERATED_BODY()

public:
	UModularScreenEdgeBox(const FObjectInitializer& ObjectInitializer);

	//~ Begin UWidget Interface
	virtual void SynchronizeProperties() override;
	//~ End UWidget Interface

	//~ Begin UVisual Interface
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
	//~ End UVisual Interface

#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
#endif

protected:
	//~ Begin UWidget Interface
	virtual TSharedRef<SWidget> RebuildWidget() override;
	//~ End UWidget Interface

	//~ Begin UPanelWidget Interface
	virtual void OnSlotAdded(UPanelSlot* InSlot) override;
	virtual void OnSlotRemoved(UPanelSlot* InSlot) override;
	//~ End UPanelWidget Interface

	/** The content reaches the left edge of the player's screen. Off, it ends where the box does. */
	UPROPERTY(EditAnywhere, Category = "Screen Edges", meta = (DisplayName = "Left"))
	bool bReachLeft = true;

	/** The content reaches the top edge of the player's screen. Off, it ends where the box does. */
	UPROPERTY(EditAnywhere, Category = "Screen Edges", meta = (DisplayName = "Top"))
	bool bReachTop = true;

	/** The content reaches the right edge of the player's screen. Off, it ends where the box does. */
	UPROPERTY(EditAnywhere, Category = "Screen Edges", meta = (DisplayName = "Right"))
	bool bReachRight = true;

	/** The content reaches the bottom edge of the player's screen. Off, it ends where the box does. */
	UPROPERTY(EditAnywhere, Category = "Screen Edges", meta = (DisplayName = "Bottom"))
	bool bReachBottom = true;

private:
	/** The part of the game's window the box's player has, or all of it for a box that isn't on a player's own part. No size in the designer. */
	FGeometry GetScreen() const;

	TSharedPtr<SModularScreenEdgeBox> MyEdgeBox;
};
