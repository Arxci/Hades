#pragma once

#include "CoreMinimal.h"

#include "Components/ContentWidget.h"
#include "Widgets/SCompoundWidget.h"

#include "ModularUITransition.h"

#include "ModularAutoHideBox.generated.h"

DECLARE_DELEGATE_OneParam(FOnModularAutoHideBoxTicked, float /*DeltaTime*/);


/** The Slate widget behind Modular Auto Hide Box: it draws its content or nothing, and tells how the time goes by while it's on the screen. */
class MODULARUI_API SModularAutoHideBox : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SModularAutoHideBox) {}
		SLATE_DEFAULT_SLOT(FArguments, Content)

		/** Called with the seconds since the last frame, in each frame that draws the box while Set Can Tick is on. */
		SLATE_EVENT(FOnModularAutoHideBoxTicked, OnTicked)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	void SetContent(const TSharedRef<SWidget>& InContent);

	/** Off, the content isn't drawn and takes no clicks. It keeps its place. */
	void SetDrawsContent(bool bInDrawsContent);

	//~ Begin SWidget Interface
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;
	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
		int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;
	//~ End SWidget Interface

private:
	FOnModularAutoHideBoxTicked OnTicked;
	bool bDrawsContent = true;
};


/**
 * Keeps what's inside it off the screen until something asks for it, shows it for a while, and hides it again, such as a health bar that only
 * shows as the player gets hurt, or an ammo counter that only shows around a fight.
 * While it's gone it draws nothing and takes no clicks, and it keeps its place, so nothing around it moves. What's inside doesn't tick then, so
 * call Show from somewhere else, or from an event.
 * Its time only runs while it's on the screen. So in a HUD that hides while a menu is open, it waits, and shows what the menu changed once play
 * carries on.
 * The designer always shows what's inside. The Render Opacity and Render Transform that the box has there are how it looks while it shows, so
 * leave them alone while the game runs.
 */
UCLASS(meta = (DisplayName = "Modular Auto Hide Box"))
class MODULARUI_API UModularAutoHideBox : public UContentWidget
{
	GENERATED_BODY()

public:
	UModularAutoHideBox(const FObjectInitializer& ObjectInitializer);

	/**
	 * Shows what's inside for Stay Time. While it shows already, only its time starts again. On its way out it turns round where it is. So
	 * however often it's called, it never blinks.
	 */
	UFUNCTION(BlueprintCallable, Category = "Auto Hide")
	void Show();

	/**
	 * Keeps what's inside shown for as long as this is on, such as while the player aims, or for a player who wants to see it all the time. Turned
	 * off, it stays for Stay Time once more.
	 */
	UFUNCTION(BlueprintCallable, Category = "Auto Hide")
	void SetKeepShown(bool bNewKeepShown);

	/**
	 * Hides what's inside before its time is over, and turns off Set Keep Shown. At Once leaves out the Hide Transition, such as when there's
	 * nothing left to show.
	 */
	UFUNCTION(BlueprintCallable, Category = "Auto Hide")
	void Hide(bool bAtOnce = false);

	/** Whether what's inside shows, or comes in, rather than being gone, or on its way out. */
	UFUNCTION(BlueprintPure, Category = "Auto Hide")
	bool IsShown() const { return bShown; }

	//~ Begin UVisual Interface
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
	//~ End UVisual Interface

#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
	virtual void ValidateCompiledDefaults(class IWidgetCompilerLog& CompileLog) const override;
#endif

	/** How what's inside comes in. Its Delay is left out when it turns round on its way out. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Auto Hide")
	FModularUITransition ShowTransition;

	/** How what's inside goes once its time is over. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Auto Hide")
	FModularUITransition HideTransition;

	/** Seconds that what's inside stays once it's all in. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Auto Hide", meta = (ClampMin = "0", Units = "s"))
	float StayTime = 3.0f;

protected:
	//~ Begin UWidget Interface
	virtual TSharedRef<SWidget> RebuildWidget() override;
	//~ End UWidget Interface

	//~ Begin UPanelWidget Interface
	virtual void OnSlotAdded(UPanelSlot* InSlot) override;
	virtual void OnSlotRemoved(UPanelSlot* InSlot) override;
	//~ End UPanelWidget Interface

private:
	void HandleTicked(float DeltaTime);
	void SetShown(bool bNewShown);

	/** Has the Slate widget draw what's inside while any of it shows, and tick while there's something left to do. The designer shows it all the time. */
	void UpdateBox();

	TSharedPtr<SModularAutoHideBox> MyBox;

	FModularUITransitionPlayer Player;

	/** The player has taken how the box looks in the designer. */
	bool bPlayerReady = false;

	bool bShown = false;
	bool bKeepShown = false;

	/** What's left of Stay Time, in seconds. It runs once all of it is in. */
	float StayLeft = 0.0f;
};
