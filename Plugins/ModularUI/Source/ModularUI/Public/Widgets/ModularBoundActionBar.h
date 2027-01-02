#pragma once

#include "CoreMinimal.h"

#include "Components/DynamicEntryBoxBase.h"
#include "Input/UIActionBindingHandle.h"
#include "InputCoreTypes.h"
#include "UObject/ObjectKey.h"

#include "ModularBoundActionBar.generated.h"

class UCommonActivatableWidget;
class UCommonButtonBase;
class UCommonUIActionRouterBase;
class UUserWidget;
enum class ECommonInputType : uint8;


/** One button a Modular Bound Action Bar draws in the designer: the name and the key it shows there. Never used while the game runs. */
USTRUCT()
struct FModularBoundActionPreviewEntry
{
	GENERATED_BODY()

	/** The name the button shows, such as Back. Empty leaves the name as the button's own designer has it. */
	UPROPERTY(EditAnywhere, Category = "Action Bar")
	FString Label;

	/**
	 * The key whose icon the button shows, such as Escape, or Gamepad Face Button Right, from the platform's Common Input controller data.
	 * None leaves the key as the button's own designer has it.
	 */
	UPROPERTY(EditAnywhere, Category = "Action Bar")
	FKey Key;
};


/**
 * The actions the player can press now, each a button of Action Button Class with its key and name, as Common UI's Common Bound Action Bar
 * shows them: what's bound by the screens and menus taking input, and shown in action bars. Use it in place of a Common Bound Action Bar,
 * with the same Action Button Class.
 * It only changes what changed. A Common Bound Action Bar makes every button again whenever any binding changes, even one it doesn't show,
 * which shows as a flicker, such as when a menu opens over a screen. Here an action still shown keeps its button and its place, so a menu
 * whose Back and Confirm are bound as the screen's were changes nothing on screen, and an action that comes or goes leaves the rest alone.
 * A change waits until the bindings have settled for Settle Time, so the states Common UI passes through as menus open and close never show.
 * Two things never wait. A bar built with its screen shows that screen's own actions from the first frame it's drawn in: Common UI only
 * routes a screen's input once the screen is activated and has been drawn, so until it lists the screen's actions itself, the bar reads
 * them from the screen and the widgets in its designer. And as the input device changes, the bar changes in the same call as the key
 * icons, so an action without a key on the new device goes with its icon, and what the change makes screens bind anew shows in that frame.
 * On a Modular Activatable Widget that has closed, it keeps the actions it showed for as long as the close still shows.
 * Actions keep the order they were shown in; new ones go after them, earlier only for a lower Nav Bar Priority, as Common UI sorts them.
 * Its buttons never take gamepad focus: a gamepad presses the key a button shows. With Clickable Buttons off, they don't take the mouse
 * either.
 */
UCLASS(PrioritizeCategories = ("ActionBar"), meta = (DisplayName = "Modular Bound Action Bar"))
class MODULARUI_API UModularBoundActionBar : public UDynamicEntryBoxBase
{
	GENERATED_BODY()

public:
	UModularBoundActionBar(const FObjectInitializer& ObjectInitializer);

	/** Works out again what it shows, at once, without waiting for the bindings to settle. */
	UFUNCTION(BlueprintCallable, Category = "Action Bar")
	void RefreshActions();

	/** The actions shown, in order. */
	const TArray<FUIActionBindingHandle>& GetShownActions() const { return ShownHandles; }

	//~ Begin UObject Interface
	virtual void PostLoad() override;
	//~ End UObject Interface

	//~ Begin UVisual Interface
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
	//~ End UVisual Interface

#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
	virtual void ValidateCompiledDefaults(class IWidgetCompilerLog& CompileLog) const override;
#endif

protected:
	//~ Begin UWidget Interface
	virtual void OnWidgetRebuilt() override;
	virtual void SynchronizeProperties() override;
	//~ End UWidget Interface

	/** What it shows changed, once the buttons are updated, such as to fade the bar in when it had nothing. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Action Bar")
	void OnActionsChanged(int32 NumShown);

	/** Made for each action shown: a Common UI button that shows a bound action, such as a Common Bound Action Button. */
	UPROPERTY(EditAnywhere, Category = "Action Bar", meta = (MustImplement = "/Script/CommonUI.CommonBoundActionButtonInterface"))
	TSubclassOf<UCommonButtonBase> ActionButtonClass;

	/** An action bound more than once shows once, such as Back bound by a screen and a menu over it. As Common UI does. */
	UPROPERTY(EditAnywhere, Category = "Action Bar")
	bool bIgnoreDuplicateActions = true;

	/**
	 * A click or tap on a button does its action, as Common UI's own action bar does, which suits menus played with the mouse. Off, the
	 * buttons only show each action's key and name, as console games show them: the mouse goes through them to whatever is under them, and
	 * they never light up under it. A hold action's button never takes clicks either way, as only its key can hold it.
	 */
	UPROPERTY(EditAnywhere, Category = "Action Bar")
	bool bClickableButtons = true;

	/**
	 * How long, in seconds of real time, what's bound must stay the same before the bar shows it, so it skips what Common UI passes through
	 * for a frame or two as menus open and close. 0 shows each change on the next frame. While changes keep coming, each sooner than this
	 * after the last, the bar shows what's bound twice this long after the first of them. It never delays the bar's first buttons as its
	 * screen opens, nor a change of input device.
	 */
	UPROPERTY(EditAnywhere, Category = "Action Bar", meta = (ClampMin = "0", UIMax = "0.25", Units = "s"))
	float SettleTime = 0.05f;

#if WITH_EDITORONLY_DATA
	/**
	 * The buttons drawn in the designer, one for each entry, to see the bar laid out with names and keys of real lengths. Each shows its
	 * Label in the button's text named Text_ActionName and its Key's icon in the button's key widget named InputActionWidget, as a Common
	 * Bound Action Button names them. An entry left empty shows the button as its own designer has it. Never used while the game runs.
	 */
	UPROPERTY(EditAnywhere, Category = "Action Bar", meta = (TitleProperty = "Label"))
	TArray<FModularBoundActionPreviewEntry> DesignerPreviewEntries;
#endif

private:
	/**
	 * What tells an action apart from others: its input action, or for a data table row, the row's name. Kept apart from how Common UI names
	 * bindings, so two input actions never count as one.
	 */
	struct FActionKey
	{
		FObjectKey InputAction;
		FName RowName;

		bool operator==(const FActionKey& Other) const { return InputAction == Other.InputAction && RowName == Other.RowName; }
		friend uint32 GetTypeHash(const FActionKey& ActionKey) { return HashCombine(GetTypeHash(ActionKey.InputAction), GetTypeHash(ActionKey.RowName)); }
	};

	/** One action shown: the binding it shows, what tells it apart from other actions, and its button. */
	struct FShownAction
	{
		FUIActionBindingHandle Handle;
		FActionKey Key;
		TWeakObjectPtr<UUserWidget> Button;
	};

	/** One action to show: its binding, what tells it apart, how Common UI would sort it, and where it showed before, or INDEX_NONE. */
	struct FWantedAction
	{
		FUIActionBindingHandle Handle;
		FActionKey Key;
		int32 Priority = 0;
		int32 ShownIndex = INDEX_NONE;
	};

	void Listen();
	void StopListening();

	void HandleBoundActionsUpdated();
	void HandleInputMethodChanged(ECommonInputType InputType);

	UFUNCTION()
	void HandleControlMappingsRebuilt();

	/**
	 * Before Slate lays each frame out: shows what's queued once it has settled, and, while the bar waits for Common UI to route its
	 * screen's input, the screen's own actions, read again.
	 */
	void HandleSlatePreTick(float DeltaTime);

	/** Something bound changed: the bar updates once it has settled, as Has Action Bar Settled decides. */
	void QueueRefresh();
	void CancelQueuedRefresh();

	/** Works out again what it shows, at once. Input Type is the input in use, or null to ask Common Input. */
	void RefreshActionsFor(const ECommonInputType* InputType);

	/** Starts showing the actions of the screen the bar is on, until Common UI lists them itself. */
	void AwaitScreen();

	/**
	 * Whether the bar still waits for Common UI to route Screen's input, as Should Action Bar Await Screen decides, from the actions Screen
	 * binds and those Common UI lists now. Stops waiting once it doesn't.
	 */
	bool IsAwaitingScreen(const UCommonActivatableWidget& Screen, const TArray<FUIActionBindingHandle>& ScreenBindings, const TArray<FUIActionBindingHandle>& ActiveBindings);

	/**
	 * What to show now, in order: bindings shown in action bars that have a key for the input in use, each action once. Those Common UI
	 * lists, or while the bar waits for its screen, the screen's own. Input Type is the input in use, or null to ask Common Input.
	 */
	TArray<FWantedAction> GatherWantedActions(const ECommonInputType* InputType);

	/** Those of Bindings to show for the input in use, in the order to show them. */
	TArray<FWantedAction> MakeWantedActions(const TArray<FUIActionBindingHandle>& Bindings, ECommonInputType InputType) const;

	/** Shows Wanted, keeping the buttons of actions still shown where the order allows. */
	void ShowActions(const TArray<FWantedAction>& Wanted);

	UUserWidget* MakeButton(const FUIActionBindingHandle& Handle);
	void RemoveButton(const FShownAction& Shown);
	void ResetButtons();

	/** Lets the button take the mouse only while Clickable Buttons is on and its action isn't a hold, and never gamepad focus. */
	void ApplyButtonInput(UUserWidget& Button, const FUIActionBindingHandle& Handle) const;

#if WITH_EDITOR
	void RefreshDesignerPreview();
#endif

	TArray<FShownAction> Shown;
	TArray<FUIActionBindingHandle> ShownHandles;

	TWeakObjectPtr<UCommonUIActionRouterBase> ListenedRouter;
	FDelegateHandle BoundActionsHandle;
	FDelegateHandle InputMethodHandle;
	FDelegateHandle PreTickHandle;

	/** What's bound changed, and the bar hasn't shown it yet. */
	bool bRefreshQueued = false;

	/** The queued refresh runs before the next frame is drawn, without waiting to settle: it came in the frame the input device changed in. */
	bool bRefreshBeforeDraw = false;

	/** The bar is changing its buttons, so a refresh asked for meanwhile, such as by Blueprint run from On Actions Changed, waits its turn. */
	bool bShowingActions = false;

	/** When the first and the last change the queued refresh waits on came, in platform seconds. */
	double FirstChangeTime = 0.0;
	double LastChangeTime = 0.0;

	/** The frame the input device last changed in, by the engine's frame counter. */
	uint64 DeviceChangeFrame = MAX_uint64;

	/**
	 * The screen the bar is on, while the bar shows its actions itself, waiting for Common UI to route its input: the outermost activatable
	 * widget the bar is drawn in. Null once Common UI lists the screen's actions, and for a bar outside any activatable widget.
	 */
	TWeakObjectPtr<UCommonActivatableWidget> AwaitedScreen;

	/** When the bar started waiting for the screen, and when it first saw the screen activated, or 0, in platform seconds. */
	double AwaitStartTime = 0.0;
	double ScreenActivatedTime = 0.0;

#if WITH_EDITORONLY_DATA
	/** The name and the key a preview button showed as it was made, which it shows again for an entry left empty. */
	struct FPreviewButtonDefaults
	{
		FText Label;
		FKey Key;
	};

	/** What each preview button showed as it was made. The bar reuses its buttons from one preview to the next. */
	TMap<TWeakObjectPtr<UUserWidget>, FPreviewButtonDefaults> PreviewButtonDefaults;

	// The count that came before Designer Preview Entries. Loaded only so PostLoad can give a bar saved with a count of its own that many
	// entries. INDEX_NONE when the bar was saved without one.
	UPROPERTY()
	int32 NumDesignerPreviewEntries_DEPRECATED = INDEX_NONE;
#endif
};
