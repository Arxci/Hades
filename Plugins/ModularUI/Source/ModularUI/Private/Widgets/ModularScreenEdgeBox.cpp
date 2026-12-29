#include "Widgets/ModularScreenEdgeBox.h"

#include "Components/PanelSlot.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Layout/ArrangedChildren.h"
#include "Slate/SGameLayerManager.h"
#include "Types/PaintArgs.h"
#include "Widgets/SNullWidget.h"

#define LOCTEXT_NAMESPACE "ModularScreenEdgeBox"

namespace ModularUI
{
	FMargin GetReachToScreenEdges(const FGeometry& Box, const FGeometry& Screen)
	{
		const FSlateRenderTransform& FromBox = Box.GetAccumulatedRenderTransform();
		const FVector2f ScreenSize = Screen.GetLocalSize();
		if (ScreenSize.X <= 0.0f || ScreenSize.Y <= 0.0f || FMath::IsNearlyZero(FromBox.GetMatrix().Determinant()))
		{
			return FMargin();
		}

		// The screen as the box sees it.
		const FSlateRect Seen = TransformRect(Inverse(FromBox), FSlateRotatedRect(Screen.GetRenderBoundingRect())).ToBoundingRect();
		const FVector2f BoxSize = Box.GetLocalSize();
		return FMargin(FMath::Max(0.0f, -Seen.Left), FMath::Max(0.0f, -Seen.Top), FMath::Max(0.0f, Seen.Right - BoxSize.X), FMath::Max(0.0f, Seen.Bottom - BoxSize.Y));
	}
}

// Slate
void SModularScreenEdgeBox::Construct(const FArguments& InArgs)
{
	SetCanTick(false);

	Screen = InArgs._Screen;
	ChildSlot
	[
		InArgs._Content.Widget
	];
}

void SModularScreenEdgeBox::SetContent(const TSharedRef<SWidget>& InContent)
{
	ChildSlot
	[
		InContent
	];
}

void SModularScreenEdgeBox::SetEdges(bool bInLeft, bool bInTop, bool bInRight, bool bInBottom)
{
	bLeft = bInLeft;
	bTop = bInTop;
	bRight = bInRight;
	bBottom = bInBottom;
	Invalidate(EInvalidateWidgetReason::Layout);
}

int32 SModularScreenEdgeBox::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
	int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	// The screen is known in desktop space, and the box is drawn in the window's.
	FGeometry DesktopGeometry = AllottedGeometry;
	DesktopGeometry.AppendTransform(FSlateLayoutTransform(Args.GetWindowToDesktopTransform()));
	const FMargin All = ModularUI::GetReachToScreenEdges(DesktopGeometry, Screen.Get(FGeometry()));
	Reach = FMargin(bLeft ? All.Left : 0.0f, bTop ? All.Top : 0.0f, bRight ? All.Right : 0.0f, bBottom ? All.Bottom : 0.0f);

	return SCompoundWidget::OnPaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
}

void SModularScreenEdgeBox::OnArrangeChildren(const FGeometry& AllottedGeometry, FArrangedChildren& ArrangedChildren) const
{
	const TSharedRef<SWidget>& Content = ChildSlot.GetWidget();
	const EVisibility ContentVisibility = Content->GetVisibility();
	if (ArrangedChildren.Accepts(ContentVisibility))
	{
		const FVector2f Size = AllottedGeometry.GetLocalSize() + FVector2f(Reach.Left + Reach.Right, Reach.Top + Reach.Bottom);
		ArrangedChildren.AddWidget(ContentVisibility, AllottedGeometry.MakeChild(Content, Size, FSlateLayoutTransform(FVector2f(-Reach.Left, -Reach.Top))));
	}
}


// UMG
UModularScreenEdgeBox::UModularScreenEdgeBox(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);
}

FGeometry UModularScreenEdgeBox::GetScreen() const
{
	ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
	const TSharedPtr<IGameLayerManager> Layers = LocalPlayer && LocalPlayer->ViewportClient ? LocalPlayer->ViewportClient->GetGameLayerManager() : TSharedPtr<IGameLayerManager>();
	if (!Layers)
	{
		return FGeometry();
	}

	// Nothing is on the player's own part of the window while every widget was added to the viewport instead.
	const FGeometry PlayerScreen = Layers->GetPlayerWidgetHostGeometry(LocalPlayer);
	return PlayerScreen.GetLocalSize().IsZero() ? Layers->GetViewportWidgetHostGeometry() : PlayerScreen;
}

#if WITH_EDITOR
const FText UModularScreenEdgeBox::GetPaletteCategory()
{
	return LOCTEXT("PaletteCategory", "Modular UI");
}
#endif

TSharedRef<SWidget> UModularScreenEdgeBox::RebuildWidget()
{
	MyEdgeBox = SNew(SModularScreenEdgeBox).Screen_UObject(this, &ThisClass::GetScreen);

	if (GetChildrenCount() > 0)
	{
		const UPanelSlot* ContentSlot = GetContentSlot();
		MyEdgeBox->SetContent(ContentSlot && ContentSlot->Content ? ContentSlot->Content->TakeWidget() : SNullWidget::NullWidget);
	}

	return MyEdgeBox.ToSharedRef();
}

void UModularScreenEdgeBox::SynchronizeProperties()
{
	Super::SynchronizeProperties();

	if (MyEdgeBox)
	{
		MyEdgeBox->SetEdges(bReachLeft, bReachTop, bReachRight, bReachBottom);
	}
}

void UModularScreenEdgeBox::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);

	MyEdgeBox.Reset();
}

void UModularScreenEdgeBox::OnSlotAdded(UPanelSlot* InSlot)
{
	if (MyEdgeBox)
	{
		MyEdgeBox->SetContent(InSlot->Content ? InSlot->Content->TakeWidget() : SNullWidget::NullWidget);
	}
}

void UModularScreenEdgeBox::OnSlotRemoved(UPanelSlot* InSlot)
{
	if (MyEdgeBox)
	{
		MyEdgeBox->SetContent(SNullWidget::NullWidget);
	}
}

#undef LOCTEXT_NAMESPACE
