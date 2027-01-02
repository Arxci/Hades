#pragma once

#include "CoreMinimal.h"

#include "Components/ContentWidget.h"
#include "Containers/Ticker.h"
#include "Widgets/SCompoundWidget.h"

#include "ModularWipeBox.generated.h"


/**
 * The Slate widget behind Modular Wipe Box: draws only Shown Width of its content, from its leading edge, the left, or the right in a
 * right-to-left language, with a hard edge.
 */
class MODULARUI_API SModularWipeBox : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SModularWipeBox) {}
		SLATE_DEFAULT_SLOT(FArguments, Content)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	void SetContent(const TSharedRef<SWidget>& InContent);

	/** In the box's own units, from its leading edge. 0 draws none of the content; below 0, all of it. */
	void SetShownWidth(float InShownWidth);

	/** How wide the content wants to be, as last measured. */
	float GetContentWidth() const;

	//~ Begin SWidget Interface
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
		int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	//~ End SWidget Interface

private:
	float ShownWidth = -1.0f;
};


/**
 * Shows its content from its leading edge to Shown Width, with a hard edge, such as a name that wipes in letter by letter rather than
 * fading. Wipe In runs it from where it is to all of the content at Wipe Speed, in real time, so it runs while the game is paused. It never
 * changes the content's size or place, only how much of it is drawn.
 */
UCLASS(PrioritizeCategories = ("Wipe"), meta = (DisplayName = "Modular Wipe Box"))
class MODULARUI_API UModularWipeBox : public UContentWidget
{
	GENERATED_BODY()

public:
	UModularWipeBox(const FObjectInitializer& ObjectInitializer);

	/** Wipes from how much shows now to all of the content, at Wipe Speed, after Delay seconds. Set Shown Width to 0 first to start from nothing. */
	UFUNCTION(BlueprintCallable, Category = "Wipe")
	void WipeIn(float Delay = 0.0f);

	/** The same, moved on by Ticker rather than in real time, such as one that stands still while the wipe's owner is hidden. */
	void WipeIn(float Delay, FTSTicker& Ticker);

	/** Shows this much of the content, in its own units from its leading edge, and stops a wipe. 0 shows none of it; below 0, all of it. */
	UFUNCTION(BlueprintCallable, Category = "Wipe")
	void SetShownWidth(float InShownWidth);

	/** Below 0 while all of it shows. */
	UFUNCTION(BlueprintPure, Category = "Wipe")
	float GetShownWidth() const { return ShownWidth; }

	/** Shows all of the content at once, and stops a wipe. */
	UFUNCTION(BlueprintCallable, Category = "Wipe")
	void ShowAll();

	UFUNCTION(BlueprintPure, Category = "Wipe")
	bool IsWiping() const { return TickerHandle.IsValid(); }

	/** How fast Wipe In goes, in the box's own units per second, as its size is. A wipe under way goes on at the new speed. */
	UFUNCTION(BlueprintCallable, Category = "Wipe")
	void SetWipeSpeed(float InWipeSpeed);

	UFUNCTION(BlueprintPure, Category = "Wipe")
	float GetWipeSpeed() const { return WipeSpeed; }

	//~ Begin UWidget Interface
	virtual void SynchronizeProperties() override;
	//~ End UWidget Interface

	//~ Begin UVisual Interface
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
	//~ End UVisual Interface

	//~ Begin UObject Interface
	virtual void BeginDestroy() override;
	//~ End UObject Interface

#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
#endif

protected:
	//~ Begin UWidget Interface
	virtual TSharedRef<SWidget> RebuildWidget() override;
	//~ End UWidget Interface

	//~ Begin UPanelWidget Interface
	virtual void OnSlotAdded(UPanelSlot* InSlot) override;
	virtual void OnSlotRemoved(UPanelSlot* InSlot) override;
	//~ End UPanelWidget Interface

	/** How much of the content shows, in the box's own units from its leading edge. Below 0 shows all of it. */
	UPROPERTY(EditAnywhere, Category = "Wipe", meta = (UIMin = "-1"))
	float ShownWidth = -1.0f;

	/** How fast Wipe In goes, in the box's own units per second, as its size is: pixels at a DPI scale of 1. */
	UPROPERTY(EditAnywhere, Category = "Wipe", meta = (ClampMin = "1"))
	float WipeSpeed = 600.0f;

private:
	bool TickWipe(float DeltaTime);
	void StopWipe();

	TSharedPtr<SModularWipeBox> MyWipeBox;
	FTSTicker::FDelegateHandle TickerHandle;

	/** Seconds left before a wipe starts. */
	float WaitLeft = 0.0f;
};
