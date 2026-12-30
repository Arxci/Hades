#pragma once

#include "CoreMinimal.h"

#include "Components/SlateWrapperTypes.h"

class SOverlay;
class SWidget;
class UUserWidget;


/**
 * What still shows of a widget that has closed, while its close plays. The widget is deactivated as its close starts, so what's under it has
 * the input at once, and this goes on drawing it where it was, out of the pointer's reach.
 *
 * A Common UI layer lets go of a widget as it's deactivated. The layer is an overlay, with a switcher in it that holds the layer's widgets, so
 * the widget goes into that same overlay, over whatever the layer shows now: still over the layers under it, and under those over it. A widget
 * that isn't let go of, such as one placed on another widget, or one on a layer with a transition of its own, stays where it is.
 *
 * Whatever the widget is drawn on holds on to it, never this, so a layer that goes, such as with its level, takes the widget with it.
 */
class FModularUIClosingPicture
{
public:
	/** Finds where Widget is drawn. Make it before the widget is deactivated, and hold on to it until Show. */
	explicit FModularUIClosingPicture(UUserWidget& InWidget);

	/** Goes on drawing the widget, now that it's deactivated. False with nothing to draw: it was hidden, or nothing it was drawn on is left. */
	bool Show();

	/** Stops drawing it, and gives the widget the visibility its deactivation left it with. Returns what was drawn, which nothing may hold on to now. */
	TSharedPtr<SWidget> Remove();

private:
	TWeakObjectPtr<UUserWidget> Widget;

	/** What draws the widget, held on to only until Show. */
	TSharedPtr<SWidget> HeldSlate;
	TWeakPtr<SWidget> Slate;

	/** The overlay of the layer the widget was on, if it was on one, and whether it's drawn there by this. */
	TWeakPtr<SOverlay> Layer;
	bool bOnLayer = false;

	bool bWasVisible = false;
	ESlateVisibility VisibilityAfter = ESlateVisibility::Collapsed;
};
