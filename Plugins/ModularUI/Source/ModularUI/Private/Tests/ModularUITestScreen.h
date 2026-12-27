#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Input/HittestGrid.h"
#include "Rendering/DrawElements.h"
#include "Styling/WidgetStyle.h"
#include "Types/PaintArgs.h"
#include "Widgets/SVirtualWindow.h"


/** A screen for tests to put a widget on. It only draws when a test says so, and what it draws ticks as it would in the game. */
class FModularUITestScreen
{
public:
	explicit FModularUITestScreen(const TSharedRef<SWidget>& Content)
		: Window(SNew(SVirtualWindow).Size(GetSize()))
	{
		Window->SetContent(Content);
	}

	/** Draws the screen once, so many seconds after the last time. */
	void Draw(float Seconds) const
	{
		Window->SlatePrepass(1.0f);

		const FVector2D Size = GetSize();
		FHittestGrid HittestGrid;
		HittestGrid.SetHittestArea(FVector2D::ZeroVector, Size);
		const FPaintArgs PaintArgs(nullptr, HittestGrid, FVector2D::ZeroVector, FPlatformTime::Seconds(), Seconds);
		FSlateWindowElementList Elements(Window);
		const FSlateRect ScreenRect(0.0f, 0.0f, static_cast<float>(Size.X), static_cast<float>(Size.Y));
		Window->Paint(PaintArgs, FGeometry::MakeRoot(Size, FSlateLayoutTransform(1.0f)), ScreenRect, Elements, 0, FWidgetStyle(), true);
	}

private:
	static FVector2D GetSize() { return FVector2D(400.0, 300.0); }

	TSharedRef<SVirtualWindow> Window;
};

#endif // WITH_DEV_AUTOMATION_TESTS
