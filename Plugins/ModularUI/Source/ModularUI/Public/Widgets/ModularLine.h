#pragma once

#include "CoreMinimal.h"

#include "Components/Image.h"
#include "Layout/Geometry.h"
#include "Widgets/Images/SImage.h"

#include "ModularLine.generated.h"


namespace ModularUI
{
	/**
	 * Where a line is drawn. That's where it was laid out, unless Slate would put two opposite edges of it on the same pixel edge, so that nothing
	 * of it is left. Then it gets the pixel after that edge. At the far edge of Around, the widget it's in, it gets the one before, so it stays
	 * inside. A line that's turned stays as it is. Both geometries are the ones they're painted with.
	 */
	MODULARUI_API FGeometry GetLineGeometry(const FGeometry& Line, const FGeometry& Around);
}


/** The Slate widget behind Modular Line: an SImage that's never thinner than one pixel on the screen. */
class MODULARUI_API SModularLine : public SImage
{
public:
	//~ Begin SWidget Interface
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
		int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	//~ End SWidget Interface
};


/**
 * An Image for a thin line, such as the edge of a panel or the rule under its title, that a small screen never loses. There, the layout is scaled
 * down, so a line of one unit is thinner than a pixel, and an Image of it is gone wherever it falls between two pixels: of a panel's four edges,
 * one or two are missing. A Modular Line is always at least one pixel thick. Where an Image has a pixel, it looks the same. At the right and the
 * bottom edge of the panel it's placed in, it stays inside, so lines along all four edges meet in the corners. It has no settings of its own.
 */
UCLASS(meta = (DisplayName = "Modular Line"))
class MODULARUI_API UModularLine : public UImage
{
	GENERATED_BODY()

public:
#if WITH_EDITOR
	//~ Begin UWidget Interface
	virtual const FText GetPaletteCategory() override;
	//~ End UWidget Interface
#endif

protected:
	//~ Begin UWidget Interface
	virtual TSharedRef<SWidget> RebuildWidget() override;
	//~ End UWidget Interface
};
