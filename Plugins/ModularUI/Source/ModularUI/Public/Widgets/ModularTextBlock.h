#pragma once

#include "CoreMinimal.h"

#include "CommonTextBlock.h"

#include "ModularTextBlock.generated.h"


/**
 * A Common Text as large as the player wants it: it shows its words as many times as large as the player's Text Scale says, which a game's own
 * setting for the size of texts sets on the Modular UI Text Subsystem. Set it up like any Common Text. It has no settings of its own, and its
 * Style and its Font keep the size they're made with, which is the one the designer shows. Give a box around it a least size, such as a Size
 * Box's Min Desired Height, rather than a fixed one, so there's room for larger words.
 */
UCLASS(meta = (DisplayName = "Modular Text"))
class MODULARUI_API UModularTextBlock : public UCommonTextBlock
{
	GENERATED_BODY()

public:
	//~ Begin UVisual Interface
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
	//~ End UVisual Interface

#if WITH_EDITOR
	//~ Begin UWidget Interface
	virtual const FText GetPaletteCategory() override;
	//~ End UWidget Interface
#endif

protected:
	//~ Begin UWidget Interface
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void SynchronizeProperties() override;
	//~ End UWidget Interface

	//~ Begin UTextBlock Interface
	virtual void OnFontChanged() override;
	//~ End UTextBlock Interface

private:
	UFUNCTION()
	void HandleTextScaleChanged(float TextScale);

	/** Makes the words as large as the player wants them. Slate has just been given the font as it's set. */
	void ApplyTextScale() const;
};
