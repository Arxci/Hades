#include "Widgets/ModularTextBlock.h"

#include "Widgets/Text/STextBlock.h"

#include "ModularUITextSubsystem.h"

#define LOCTEXT_NAMESPACE "ModularTextBlock"

#if WITH_EDITOR
const FText UModularTextBlock::GetPaletteCategory()
{
	return LOCTEXT("PaletteCategory", "Modular UI");
}
#endif

TSharedRef<SWidget> UModularTextBlock::RebuildWidget()
{
	if (UModularUITextSubsystem* Texts = UModularUITextSubsystem::Get(GetOwningLocalPlayer()))
	{
		Texts->OnTextScaleChanged.AddUniqueDynamic(this, &ThisClass::HandleTextScaleChanged);
	}
	return Super::RebuildWidget();
}

void UModularTextBlock::ReleaseSlateResources(bool bReleaseChildren)
{
	if (UModularUITextSubsystem* Texts = UModularUITextSubsystem::Get(GetOwningLocalPlayer()))
	{
		Texts->OnTextScaleChanged.RemoveDynamic(this, &ThisClass::HandleTextScaleChanged);
	}

	Super::ReleaseSlateResources(bReleaseChildren);
}

void UModularTextBlock::SynchronizeProperties()
{
	Super::SynchronizeProperties();
	ApplyTextScale();
}

void UModularTextBlock::OnFontChanged()
{
	Super::OnFontChanged();
	ApplyTextScale();
}

void UModularTextBlock::HandleTextScaleChanged(float TextScale)
{
	// Only the font: Synchronize Properties would take back a color given since, as it sets everything its Style has.
	SetFont(GetFont());
}

void UModularTextBlock::ApplyTextScale() const
{
	const UModularUITextSubsystem* Texts = MyTextBlock ? UModularUITextSubsystem::Get(GetOwningLocalPlayer()) : nullptr;
	if (Texts && Texts->GetTextScale() != 1.0f)
	{
		// The font Slate has now, not the one that's set, as Common Text has already put its size for phones into it.
		FSlateFontInfo Scaled = MyTextBlock->GetFont();
		Scaled.Size *= Texts->GetTextScale();
		MyTextBlock->SetFont(Scaled);
	}
}

#undef LOCTEXT_NAMESPACE
