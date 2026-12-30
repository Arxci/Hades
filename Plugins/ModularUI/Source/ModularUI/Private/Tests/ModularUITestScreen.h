#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Input/HittestGrid.h"
#include "Rendering/DrawElements.h"
#include "Styling/WidgetStyle.h"
#include "Types/PaintArgs.h"
#include "Widgets/SVirtualWindow.h"


/**
 * A screen for tests to put a widget on, 400 x 300 pixels. It only draws when a test says so, and what it draws ticks as it would in the game.
 * Scale is how many pixels a unit of the layout has: below 1 as on a small screen.
 */
class FModularUITestScreen
{
public:
	explicit FModularUITestScreen(const TSharedRef<SWidget>& Content, float InScale = 1.0f)
		: Scale(InScale), Window(SNew(SVirtualWindow).Size(GetSize()))
	{
		Window->SetContent(Content);
	}

	/** The window, such as to register it with Slate for as long as a test gives focus to something on it. */
	TSharedRef<SWindow> GetWindow() const { return Window; }

	/** Draws the screen once, so many seconds after the last time. */
	void Draw(float Seconds)
	{
		Window->SlatePrepass(Scale);

		// The window's own grid of what can be hit, where Slate looks for what the arrow keys go to.
		const FVector2D Size = GetSize();
		FHittestGrid& HittestGrid = Window->GetHittestGrid();
		HittestGrid.SetHittestArea(FVector2D::ZeroVector, Size);
		HittestGrid.Clear();
		const FPaintArgs PaintArgs(nullptr, HittestGrid, FVector2D::ZeroVector, FPlatformTime::Seconds(), Seconds);
		FSlateWindowElementList Elements(Window);
		const FSlateRect ScreenRect(0.0f, 0.0f, static_cast<float>(Size.X), static_cast<float>(Size.Y));
		Window->Paint(PaintArgs, FGeometry::MakeRoot(Size / Scale, FSlateLayoutTransform(Scale)), ScreenRect, Elements, 0, FWidgetStyle(), true);

		Boxes.Reset();
		for (const FSlateBoxElement& Box : Elements.GetUncachedDrawElements().Get<static_cast<uint8>(EElementType::ET_Box)>())
		{
			const FSlateRect Rect = TransformRect(Box.GetRenderTransform(), FSlateRotatedRect(FSlateRect(FVector2f::ZeroVector, Box.GetLocalSize()))).ToBoundingRect();
			Boxes.Emplace(FMath::RoundToInt32(Rect.Left), FMath::RoundToInt32(Rect.Top), FMath::RoundToInt32(Rect.Right), FMath::RoundToInt32(Rect.Bottom));
		}
	}

	/** The boxes it drew last, such as those of images: the pixels each covers, in the order they were drawn. */
	const TArray<FIntRect>& GetBoxes() const { return Boxes; }

private:
	static FVector2D GetSize() { return FVector2D(400.0, 300.0); }

	float Scale = 1.0f;
	TArray<FIntRect> Boxes;
	TSharedRef<SVirtualWindow> Window;
};

#endif // WITH_DEV_AUTOMATION_TESTS
