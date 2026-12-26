#include "Widgets/ModularAutoHideBox.h"

#include "Components/PanelSlot.h"
#include "Widgets/SNullWidget.h"

#if WITH_EDITOR
#include "Editor/WidgetCompilerLog.h"
#endif

#define LOCTEXT_NAMESPACE "ModularAutoHideBox"

// Slate
void SModularAutoHideBox::Construct(const FArguments& InArgs)
{
	SetCanTick(false);
	OnTicked = InArgs._OnTicked;

	ChildSlot
	[
		InArgs._Content.Widget
	];
}

void SModularAutoHideBox::SetContent(const TSharedRef<SWidget>& InContent)
{
	ChildSlot
	[
		InContent
	];
}

void SModularAutoHideBox::SetDrawsContent(bool bInDrawsContent)
{
	if (bDrawsContent != bInDrawsContent)
	{
		bDrawsContent = bInDrawsContent;
		Invalidate(EInvalidateWidgetReason::Paint);
	}
}

void SModularAutoHideBox::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);

	OnTicked.ExecuteIfBound(InDeltaTime);
}

int32 SModularAutoHideBox::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
	int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	return bDrawsContent ? SCompoundWidget::OnPaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled) : LayerId;
}


// UMG
UModularAutoHideBox::UModularAutoHideBox(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);

	ShowTransition.Duration = 0.15f;
	ShowTransition.bSlide = false;
	HideTransition.Duration = 0.25f;
	HideTransition.bSlide = false;
}

void UModularAutoHideBox::Show()
{
	StayLeft = StayTime;
	SetShown(true);
}

void UModularAutoHideBox::SetKeepShown(bool bNewKeepShown)
{
	if (bKeepShown != bNewKeepShown)
	{
		bKeepShown = bNewKeepShown;
		Show();
	}
}

void UModularAutoHideBox::Hide(bool bAtOnce)
{
	bKeepShown = false;
	SetShown(false);
	if (bAtOnce)
	{
		Player.Finish();
		UpdateBox();
	}
}

void UModularAutoHideBox::SetShown(bool bNewShown)
{
	if (bShown != bNewShown)
	{
		bShown = bNewShown;
		if (MyBox && bShown)
		{
			Player.PlayIn(ShowTransition, /*bFromHere*/ true);
		}
		else if (MyBox)
		{
			Player.PlayOut(HideTransition);
		}
	}
	UpdateBox();
}

void UModularAutoHideBox::HandleTicked(float DeltaTime)
{
	if (Player.IsPlaying())
	{
		Player.Advance(DeltaTime);
	}
	else if (bShown && !bKeepShown)
	{
		StayLeft -= DeltaTime;
		if (StayLeft <= 0.0f)
		{
			SetShown(false);
		}
	}
	UpdateBox();
}

void UModularAutoHideBox::UpdateBox()
{
	if (MyBox && !IsDesignTime())
	{
		MyBox->SetDrawsContent(bShown || Player.IsPlaying());
		MyBox->SetCanTick(Player.IsPlaying() || (bShown && !bKeepShown));
	}
}

#if WITH_EDITOR
const FText UModularAutoHideBox::GetPaletteCategory()
{
	return LOCTEXT("PaletteCategory", "Modular UI");
}

void UModularAutoHideBox::ValidateCompiledDefaults(IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledDefaults(CompileLog);

	if (GetRenderOpacity() <= 0.0f)
	{
		CompileLog.Warning(FText::Format(LOCTEXT("NeverSeen", "{0} has a Render Opacity of 0, so what's inside it never shows. Set it to 1. The box hides what's inside by itself."), FText::FromName(GetFName())));
	}
}
#endif

TSharedRef<SWidget> UModularAutoHideBox::RebuildWidget()
{
	const TSharedRef<SModularAutoHideBox> Built = SNew(SModularAutoHideBox)
		.OnTicked(BIND_UOBJECT_DELEGATE(FOnModularAutoHideBoxTicked, HandleTicked));

	const UPanelSlot* ContentSlot = GetContentSlot();
	Built->SetContent(ContentSlot && ContentSlot->Content ? ContentSlot->Content->TakeWidget() : SNullWidget::NullWidget);
	MyBox = Built;

	if (!IsDesignTime())
	{
		if (!bPlayerReady)
		{
			bPlayerReady = true;
			Player.Init(this, this);
		}

		// Put on the screen, it starts gone, and comes in for whatever asked for it before.
		Player.PlayOut(HideTransition);
		Player.Finish();
		if (bShown)
		{
			Player.PlayIn(ShowTransition);
		}
		UpdateBox();
	}
	return Built;
}

void UModularAutoHideBox::ReleaseSlateResources(bool bReleaseChildren)
{
	Super::ReleaseSlateResources(bReleaseChildren);

	MyBox.Reset();
}

void UModularAutoHideBox::OnSlotAdded(UPanelSlot* InSlot)
{
	if (MyBox)
	{
		MyBox->SetContent(InSlot->Content ? InSlot->Content->TakeWidget() : SNullWidget::NullWidget);
	}
}

void UModularAutoHideBox::OnSlotRemoved(UPanelSlot* InSlot)
{
	if (MyBox)
	{
		MyBox->SetContent(SNullWidget::NullWidget);
	}
}

#undef LOCTEXT_NAMESPACE
