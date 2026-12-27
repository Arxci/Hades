#include "Widgets/ModularWipeBox.h"

#include "Components/PanelSlot.h"
#include "Layout/FlowDirection.h"
#include "Rendering/DrawElements.h"
#include "Widgets/SNullWidget.h"

#define LOCTEXT_NAMESPACE "ModularWipeBox"

// Slate
void SModularWipeBox::Construct(const FArguments& InArgs)
{
	SetCanTick(false);

	ChildSlot
	[
		InArgs._Content.Widget
	];
}

void SModularWipeBox::SetContent(const TSharedRef<SWidget>& InContent)
{
	ChildSlot
	[
		InContent
	];
}

void SModularWipeBox::SetShownWidth(float InShownWidth)
{
	if (ShownWidth != InShownWidth)
	{
		ShownWidth = InShownWidth;
		Invalidate(EInvalidateWidgetReason::Paint);
	}
}

float SModularWipeBox::GetContentWidth() const
{
	return static_cast<float>(ChildSlot.GetWidget()->GetDesiredSize().X);
}

int32 SModularWipeBox::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
	int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const FVector2f Size = AllottedGeometry.GetLocalSize();
	if (ShownWidth < 0.0f || ShownWidth >= Size.X)
	{
		return SCompoundWidget::OnPaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	}
	if (ShownWidth <= 0.0f)
	{
		return LayerId;
	}

	// Cut across only: the shown part is as tall again above and below the box, for text that reaches past it.
	const float Left = GSlateFlowDirection == EFlowDirection::RightToLeft ? Size.X - ShownWidth : 0.0f;
	const FGeometry ShownPart = AllottedGeometry.MakeChild(FVector2f(ShownWidth, Size.Y * 3.0f), FSlateLayoutTransform(FVector2f(Left, -Size.Y)));

	OutDrawElements.PushClip(FSlateClippingZone(ShownPart));
	const int32 MaxLayerId = SCompoundWidget::OnPaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
	OutDrawElements.PopClip();
	return MaxLayerId;
}


// UMG
UModularWipeBox::UModularWipeBox(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);
}

void UModularWipeBox::WipeIn(float Delay)
{
	// In real time, so it runs while the game is paused.
	WipeIn(Delay, FTSTicker::GetCoreTicker());
}

void UModularWipeBox::WipeIn(float Delay, FTSTicker& Ticker)
{
	if (ShownWidth < 0.0f)
	{
		return;
	}

	WaitLeft = FMath::Max(0.0f, Delay);

	// Measured now, so a wipe that starts as the content changes goes as far as the new content.
	ForceLayoutPrepass();

	if (!TickerHandle.IsValid())
	{
		TickerHandle = Ticker.AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float DeltaTime)
		{
			return TickWipe(DeltaTime);
		}));
	}
}

bool UModularWipeBox::TickWipe(float DeltaTime)
{
	if (WaitLeft > 0.0f)
	{
		WaitLeft -= DeltaTime;
		if (WaitLeft > 0.0f)
		{
			return true;
		}
		DeltaTime = -WaitLeft;
		WaitLeft = 0.0f;
	}

	ShownWidth = FMath::Max(ShownWidth, 0.0f) + WipeSpeed * DeltaTime;

	// Done once all of it shows, or at once with nothing drawing it.
	if (!MyWipeBox || ShownWidth >= MyWipeBox->GetContentWidth())
	{
		TickerHandle = FTSTicker::FDelegateHandle();
		ShownWidth = -1.0f;
		if (MyWipeBox)
		{
			MyWipeBox->SetShownWidth(ShownWidth);
		}
		return false;
	}

	MyWipeBox->SetShownWidth(ShownWidth);
	return true;
}

void UModularWipeBox::SetShownWidth(float InShownWidth)
{
	StopWipe();
	ShownWidth = InShownWidth < 0.0f ? -1.0f : InShownWidth;
	if (MyWipeBox)
	{
		MyWipeBox->SetShownWidth(ShownWidth);
	}
}

void UModularWipeBox::ShowAll()
{
	SetShownWidth(-1.0f);
}

void UModularWipeBox::SetWipeSpeed(float InWipeSpeed)
{
	WipeSpeed = FMath::Max(1.0f, InWipeSpeed);
}

void UModularWipeBox::StopWipe()
{
	if (TickerHandle.IsValid())
	{
		FTSTicker::RemoveTicker(TickerHandle);
		TickerHandle = FTSTicker::FDelegateHandle();
	}
	WaitLeft = 0.0f;
}

#if WITH_EDITOR
const FText UModularWipeBox::GetPaletteCategory()
{
	return LOCTEXT("PaletteCategory", "Modular UI");
}
#endif

TSharedRef<SWidget> UModularWipeBox::RebuildWidget()
{
	MyWipeBox = SNew(SModularWipeBox);

	if (GetChildrenCount() > 0)
	{
		const UPanelSlot* ContentSlot = GetContentSlot();
		MyWipeBox->SetContent(ContentSlot && ContentSlot->Content ? ContentSlot->Content->TakeWidget() : SNullWidget::NullWidget);
	}

	return MyWipeBox.ToSharedRef();
}

void UModularWipeBox::SynchronizeProperties()
{
	Super::SynchronizeProperties();

	if (MyWipeBox)
	{
		MyWipeBox->SetShownWidth(ShownWidth);
	}
}

void UModularWipeBox::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);

	MyWipeBox.Reset();
}

void UModularWipeBox::BeginDestroy()
{
	StopWipe();

	Super::BeginDestroy();
}

void UModularWipeBox::OnSlotAdded(UPanelSlot* InSlot)
{
	if (MyWipeBox)
	{
		MyWipeBox->SetContent(InSlot->Content ? InSlot->Content->TakeWidget() : SNullWidget::NullWidget);
	}
}

void UModularWipeBox::OnSlotRemoved(UPanelSlot* InSlot)
{
	if (MyWipeBox)
	{
		MyWipeBox->SetContent(SNullWidget::NullWidget);
	}
}

#undef LOCTEXT_NAMESPACE
