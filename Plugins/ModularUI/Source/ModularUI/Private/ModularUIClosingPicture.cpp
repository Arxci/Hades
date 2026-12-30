#include "ModularUIClosingPicture.h"

#include "Blueprint/UserWidget.h"
#include "Widgets/SOverlay.h"

namespace
{
	/** Whether a closed widget is still drawn straight on the layer. What the layer shows itself is in its switcher. */
	bool HasPictures(SOverlay& Layer)
	{
		static const FName ObjectWidgetType(TEXT("SObjectWidget"));
		const FChildren* Children = Layer.GetChildren();
		for (int32 Index = 0; Index < Children->Num(); ++Index)
		{
			if (Children->GetChildAt(Index)->GetType() == ObjectWidgetType)
			{
				return true;
			}
		}
		return false;
	}
}

FModularUIClosingPicture::FModularUIClosingPicture(UUserWidget& InWidget)
	: Widget(&InWidget), HeldSlate(InWidget.GetCachedWidget()), Slate(HeldSlate), bWasVisible(InWidget.IsVisible())
{
	// Common UI keeps the overlay to itself, so it's known by what it holds: the layer's own switcher.
	static const FName SwitcherType(TEXT("SCommonAnimatedSwitcher"));
	static const FName OverlayType(TEXT("SOverlay"));
	const TSharedPtr<SWidget> Switcher = HeldSlate ? HeldSlate->GetParentWidget() : TSharedPtr<SWidget>();
	const TSharedPtr<SWidget> Overlay = Switcher && Switcher->GetType() == SwitcherType ? Switcher->GetParentWidget() : TSharedPtr<SWidget>();
	if (Overlay && Overlay->GetType() == OverlayType)
	{
		Layer = StaticCastSharedPtr<SOverlay>(Overlay);
	}
}

bool FModularUIClosingPicture::Show()
{
	const TSharedPtr<SWidget> Drawn = MoveTemp(HeldSlate);
	HeldSlate.Reset();
	UUserWidget* Closed = Widget.Get();
	if (!Drawn || !Closed || !bWasVisible)
	{
		return false;
	}

	if (!Drawn->GetParentWidget())
	{
		const TSharedPtr<SOverlay> Overlay = Layer.Pin();
		if (!Overlay)
		{
			return false;
		}
		Overlay->AddSlot()[Drawn.ToSharedRef()];
		bOnLayer = true;

		// A layer with nothing left to show is collapsed. It shows again for this alone, without taking the pointer from what's under it, as its
		// empty switcher would.
		if (Overlay->GetVisibility() == EVisibility::Collapsed)
		{
			Overlay->SetVisibility(EVisibility::HitTestInvisible);
		}
	}

	VisibilityAfter = Closed->GetVisibility();
	Closed->SetVisibility(ESlateVisibility::HitTestInvisible);
	return true;
}

TSharedPtr<SWidget> FModularUIClosingPicture::Remove()
{
	const TSharedPtr<SWidget> Drawn = Slate.Pin();
	const TSharedPtr<SOverlay> Overlay = Layer.Pin();
	if (bOnLayer && Drawn && Overlay)
	{
		Overlay->RemoveSlot(Drawn.ToSharedRef());

		// Collapsed again, as the layer left it. A layer that opened a widget meanwhile made itself visible for it.
		if (Overlay->GetVisibility() == EVisibility::HitTestInvisible && !HasPictures(*Overlay))
		{
			Overlay->SetVisibility(EVisibility::Collapsed);
		}
	}
	bOnLayer = false;

	// Unless something else changed it meanwhile.
	UUserWidget* Closed = Widget.Get();
	if (Closed && Closed->GetVisibility() == ESlateVisibility::HitTestInvisible)
	{
		Closed->SetVisibility(VisibilityAfter);
	}
	return Drawn;
}
