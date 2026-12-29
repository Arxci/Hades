#include "Widgets/ModularLine.h"

#define LOCTEXT_NAMESPACE "ModularLine"

namespace
{
	/** Leaves at least one pixel between two opposite edges of a line, Start and End, on the screen. Around Start and Around End are those of what it's in. */
	void KeepOnePixel(float& Start, float& End, float AroundStart, float AroundEnd)
	{
		// As Slate puts each of them on a pixel edge.
		const float PixelEdge = FMath::RoundToFloat(Start);
		if (End <= Start || FMath::RoundToFloat(End) != PixelEdge)
		{
			return;
		}

		constexpr float SamePlace = 0.01f;
		const bool bAtFarEdge = FMath::IsNearlyEqual(End, AroundEnd, SamePlace) && !FMath::IsNearlyEqual(Start, AroundStart, SamePlace);
		Start = bAtFarEdge ? PixelEdge - 1.0f : PixelEdge;
		End = Start + 1.0f;
	}
}

namespace ModularUI
{
	FGeometry GetLineGeometry(const FGeometry& Line, const FGeometry& Around)
	{
		float ScaleX = 0.0f;
		float ShearX = 0.0f;
		float ShearY = 0.0f;
		float ScaleY = 0.0f;
		Line.GetAccumulatedRenderTransform().GetMatrix().GetMatrix(ScaleX, ShearX, ShearY, ScaleY);
		if (ScaleX <= 0.0f || ScaleY <= 0.0f || !FMath::IsNearlyZero(ShearX) || !FMath::IsNearlyZero(ShearY))
		{
			return Line;
		}

		const FSlateRect LaidOut = Line.GetRenderBoundingRect();
		const FSlateRect Outer = Around.GetRenderBoundingRect();
		FSlateRect Drawn = LaidOut;
		KeepOnePixel(Drawn.Left, Drawn.Right, Outer.Left, Outer.Right);
		KeepOnePixel(Drawn.Top, Drawn.Bottom, Outer.Top, Outer.Bottom);
		if (Drawn == LaidOut)
		{
			return Line;
		}

		const FVector2f Size((Drawn.Right - Drawn.Left) / ScaleX, (Drawn.Bottom - Drawn.Top) / ScaleY);
		return Line.MakeChild(Size, FSlateLayoutTransform(FVector2f((Drawn.Left - LaidOut.Left) / ScaleX, (Drawn.Top - LaidOut.Top) / ScaleY)));
	}
}

// Slate
int32 SModularLine::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
	int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	// What it's in is painted before it, so its place is this frame's, too.
	const TSharedPtr<SWidget> Parent = GetParentWidget();
	const FGeometry& Around = Parent ? Parent->GetPaintSpaceGeometry() : AllottedGeometry;
	return SImage::OnPaint(Args, ModularUI::GetLineGeometry(AllottedGeometry, Around), MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
}


// UMG
#if WITH_EDITOR
const FText UModularLine::GetPaletteCategory()
{
	return LOCTEXT("PaletteCategory", "Modular UI");
}
#endif

TSharedRef<SWidget> UModularLine::RebuildWidget()
{
	MyImage = SNew(SModularLine).FlipForRightToLeftFlowDirection(ShouldFlipForRightToLeftFlowDirection());
	return MyImage.ToSharedRef();
}

#undef LOCTEXT_NAMESPACE
