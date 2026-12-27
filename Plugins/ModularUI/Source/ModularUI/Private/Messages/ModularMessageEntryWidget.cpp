#include "Messages/ModularMessageEntryWidget.h"

#include "Animation/WidgetAnimation.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"

#if WITH_EDITOR
#include "Editor/WidgetCompilerLog.h"
#endif

#include "Messages/ModularMessageKeyBar.h"
#include "Widgets/ModularWipeBox.h"

#define LOCTEXT_NAMESPACE "ModularMessageEntryWidget"

UModularMessageEntryWidget::UModularMessageEntryWidget(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	// Comes up a little as it fades in, and fades out where it is.
	ShowTransition.Duration = 0.15f;
	ShowTransition.SlideDistance = 12.0f;
	ShowTransition.SlideFrom = EModularUISlide::FromBelow;
	HideTransition.Duration = 0.25f;
	HideTransition.bSlide = false;
}

void UModularMessageEntryWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	Display.TitleText = TitleText;
	Display.MessageText = MessageText;
	Display.SetIconImage(IconImage);
	Display.CountText = CountText;
	Display.KeyBar = KeyBar;
	Display.CountFormat = CountFormat;
	Display.bHideCountOfOne = bHideCountOfOne;
	Display.bKeepIconShape = bKeepIconShape;
	Motion.Init(*this, *this, ShowAnimation, HideAnimation, TitleWipe, KeyBar);
}

#if WITH_EDITOR
void UModularMessageEntryWidget::ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledWidgetTree(BlueprintWidgetTree, CompileLog);

	// Only where the Blueprint has a designer of its own: one made from another entry's Blueprint shows that one's, checked as it compiled.
	if (!BlueprintWidgetTree.RootWidget)
	{
		return;
	}

	const UImage* Icon = Cast<UImage>(BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(UModularMessageEntryWidget, IconImage)));
	if (bKeepIconShape && !Icon)
	{
		CompileLog.Warning(LOCTEXT("KeepIconShapeWithoutIcon", "Keep Icon Shape is on, and the designer has no Image named IconImage, so no icon shows to keep its shape. Name the icon's Image IconImage, or untick Keep Icon Shape."));
	}
	else if (bKeepIconShape && (Icon->GetBrush().ImageSize.X <= 0.0f || Icon->GetBrush().ImageSize.Y <= 0.0f))
	{
		CompileLog.Warning(LOCTEXT("KeepIconShapeWithoutSize", "Keep Icon Shape is on, and IconImage's Image Size is 0, so icons have no room to fit inside. Give IconImage's Brush the Image Size icons fit inside, such as 60 by 30."));
	}

	if (bHideCountOfOne && !BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(UModularMessageEntryWidget, CountText)))
	{
		CompileLog.Warning(LOCTEXT("HideCountOfOneWithoutCount", "Hide Count Of One is on, and the designer has no Text Block named CountText, so no count shows at all. Name the count's Text Block CountText, or untick Hide Count Of One."));
	}
}
#endif

void UModularMessageEntryWidget::NativeDestruct()
{
	Motion.Stop();
	Display.CancelLoad();

	Super::NativeDestruct();
}

void UModularMessageEntryWidget::SetMessage(const FModularMessage& InMessage, bool bMerged)
{
	Message = InMessage;
	Display.Show(Message);
	OnMessageChanged(Message, bMerged);
}

void UModularMessageEntryWidget::PlayShow(FTSTicker& Ticker)
{
	Motion.PlayShow(ShowTransition, Ticker);
}

void UModularMessageEntryWidget::PlayHide(TFunction<void()>&& OnHidden)
{
	Motion.PlayHide(bHideReversesShow, HideTransition, MoveTemp(OnHidden));
}

#undef LOCTEXT_NAMESPACE
