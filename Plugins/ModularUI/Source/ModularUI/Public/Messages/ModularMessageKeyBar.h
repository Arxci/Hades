#pragma once

#include "CoreMinimal.h"

#include "Components/Widget.h"

#include "Messages/ModularMessageTypes.h"

#include "ModularMessageKeyBar.generated.h"

class SHorizontalBox;
class UModularMessageKeyWidget;
enum class ECommonInputType : uint8;


/**
 * Keys side by side, each with what it does, such as the right mouse button and "Aim", then the left one and "Fire". Name one KeyBar in a
 * Modular Message Feed, or in its entry, and it shows each message's Input Keys. For each icon, it makes a Key Class, a widget you lay out
 * once. It shows the keys the player has bound, for the device in use, and follows as either changes. Keys without an icon in the platform's
 * Common Input controller data are left out, and it's collapsed while there's none to show.
 */
UCLASS(PrioritizeCategories = ("MessageKeys"), meta = (DisplayName = "Modular Message Key Bar"))
class MODULARUI_API UModularMessageKeyBar : public UWidget
{
	GENERATED_BODY()

public:
	UModularMessageKeyBar(const FObjectInitializer& ObjectInitializer);

	/** Shows these keys in this order. While the same keys show already, only their words change. */
	UFUNCTION(BlueprintCallable, Category = "Message Keys")
	void SetKeys(const TArray<FModularMessageKey>& InKeys);

	/** Plays each key's Show Animation, the first once Delay seconds have passed. Time stands still while the keys aren't drawn. */
	UFUNCTION(BlueprintCallable, Category = "Message Keys")
	void PlayShow(float Delay = 0.0f);

	//~ Begin UWidget Interface
	virtual void SynchronizeProperties() override;
#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
	virtual void ValidateCompiledDefaults(class IWidgetCompilerLog& CompileLog) const override;
#endif
	//~ End UWidget Interface

	//~ Begin UVisual Interface
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
	//~ End UVisual Interface

protected:
	//~ Begin UWidget Interface
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void OnWidgetRebuilt() override;
	//~ End UWidget Interface

	/** Made for each key's icon: a Widget Blueprint with the parent class Modular Message Key. */
	UPROPERTY(EditAnywhere, Category = "Message Keys")
	TSubclassOf<UModularMessageKeyWidget> KeyClass;

	/** How long after one key's Show Animation starts the next one's does, so they play one after the other. 0 plays them all at once. */
	UPROPERTY(EditAnywhere, Category = "Message Keys", meta = (ClampMin = "0", Units = "s"))
	float TimeBetweenKeys = 0.3f;

private:
	UFUNCTION()
	void HandleControlMappingsRebuilt();

	void HandleInputMethodChanged(ECommonInputType InputType);
	void StopListening();

	/** Shows what the player's keys are now. */
	void Refresh();

	/** A new Key Class for each of Icons, in place of those there. */
	void MakeKeyWidgets();
	UModularMessageKeyWidget* AddKeyWidget();
	void AddToBox(UModularMessageKeyWidget& KeyWidget);
	void ClearKeyWidgets();

#if WITH_EDITOR
	void RefreshDesignerPreview();
#endif

	UPROPERTY(Transient)
	TArray<FModularMessageKey> Keys;

	/** What shows, and the widget that shows each. */
	TArray<ModularUI::FMessageKeyIcon> Icons;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UModularMessageKeyWidget>> KeyWidgets;

	TSharedPtr<SHorizontalBox> MyBox;
};
