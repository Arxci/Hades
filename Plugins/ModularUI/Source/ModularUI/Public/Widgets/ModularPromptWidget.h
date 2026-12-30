#pragma once

#include "CoreMinimal.h"

#include "ModularActivatableWidget.h"
#include "Widgets/ModularPromptTypes.h"

#include "ModularPromptWidget.generated.h"

class UCommonButtonBase;
class USlider;
class UTextBlock;


DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FModularPromptAnsweredSignature, bool, bConfirmed, int32, Count);


/** What a right-click does on a prompt dialog, on it or off it. */
UENUM(BlueprintType)
enum class EModularPromptRightClick : uint8
{
	/**
	 * Cancel while the project's Extra Back Keys have Right Mouse Button, as in games where the right mouse button means Back; otherwise
	 * Ignore, as desktop dialogs do.
	 */
	ProjectDefault,
	/** Answers no, as Back does, wherever the cursor is. */
	Cancel,
	/** Nothing. */
	Ignore
};


/**
 * A dialog that asks the player something: to confirm, or how many. Push it onto a layer, such as Modal, and give it a request with Set
 * Request, or use Show Modular Prompt from Blueprint, which does both and waits for the answer. Context menus whose Prompt Presentation is
 * Dialog push one for their entries' prompts.
 * Confirm Button answers yes with the count chosen, and Cancel Button, Back, the project's Extra Back Keys and a right-click, as Right Click
 * says, answer no. It closes once answered.
 * It behaves as the same question asked inline in a context menu: the arrow keys and Tab go round its answers (Navigation Edge Wrap), its
 * answers say nothing in Description Text, as the question is on screen, and action bars show Select beside Accept's key (Confirm Display
 * Name) and Back beside Back's (Is Back Action Displayed in Action Bar, under Back). Its answers take mouse presses only once the pointer
 * has moved 2 pixels after it opened, so the click that opened it, or a quick second one, never answers it unread; the keys and a gamepad
 * answer at once.
 * Give the root a full-screen, hit-testable backdrop, so nothing behind the dialog can be pressed while it's open, and lay the dialog
 * itself out in Prompt Panel, so a click off it can cancel it.
 */
UCLASS(Abstract, Blueprintable)
class MODULARUI_API UModularPromptWidget : public UModularActivatableWidget
{
	GENERATED_BODY()

public:
	UModularPromptWidget(const FObjectInitializer& ObjectInitializer);

	//~ Begin UObject Interface
	virtual void PostLoad() override;
	//~ End UObject Interface

	//~ Begin UModularActivatableWidget Interface
	virtual UWidget* FindFocusTarget() const override;
	//~ End UModularActivatableWidget Interface

	/** Shows the question. Call it before the dialog shows, such as from the push's initializer, or after to change it. */
	UFUNCTION(BlueprintCallable, Category = "Prompt")
	void SetRequest(const FModularPromptRequest& InRequest);

	/** Called once with the answer, as the dialog starts to close. For C++, along with On Answered. */
	void SetOnAnswered(TFunction<void(bool bConfirmed, int32 Count)>&& InOnAnswered);

	/** Answers yes, with the count chosen. */
	UFUNCTION(BlueprintCallable, Category = "Prompt")
	void Confirm();

	/** Answers no. */
	UFUNCTION(BlueprintCallable, Category = "Prompt")
	void Cancel();

	/** The count chosen so far: the slider's, or 0 for a confirmation. */
	UFUNCTION(BlueprintPure, Category = "Prompt")
	int32 GetChosenCount() const;

	UFUNCTION(BlueprintPure, Category = "Prompt")
	FModularPromptRequest GetRequest() const;

	/**
	 * What a right-click does for the question asked now, instead of Right Click, such as Cancel for a question a context menu asks whose own
	 * Right Click is Back, so the dialog answers it as the menu would. Forgotten as the dialog closes, as layers reuse dialogs.
	 */
	void SetRightClickForQuestion(EModularPromptRightClick InRightClick);

	/** The player answered, or the dialog closed some other way, which answers no. */
	UPROPERTY(BlueprintAssignable, Category = "Prompt")
	FModularPromptAnsweredSignature OnAnswered;

protected:
	//~ Begin UUserWidget Interface
	virtual void NativeOnInitialized() override;
	virtual void NativeDestruct() override;
	virtual FReply NativeOnPreviewMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDoubleClick(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	//~ End UUserWidget Interface

	//~ Begin UCommonActivatableWidget Interface
	virtual void NativeOnActivated() override;
	virtual void NativeOnDeactivated() override;
	virtual bool NativeOnHandleBackAction() override;
	//~ End UCommonActivatableWidget Interface

	//~ Begin UModularActivatableWidget Interface
	virtual FText GetDescriptionOf(const UWidget& Widget) const override;
	virtual bool KeepsPressFromContent(const FPointerEvent& MouseEvent) const override;
	//~ End UModularActivatableWidget Interface

	/** Set Request was called. Show anything else the request says here, such as a different look for a quantity. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Prompt")
	void OnRequestChanged(const FModularPromptRequest& Request);

	/** The dialog itself. A press off it is a press outside, which cancels with Click Outside Cancels. Without it, presses only reach buttons. */
	UPROPERTY(BlueprintReadOnly, Category = "Prompt", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> PromptPanel;

	/** The request's Title, collapsed while it's empty. */
	UPROPERTY(BlueprintReadOnly, Category = "Prompt", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TitleText;

	/** The request's Message, collapsed while it's empty. */
	UPROPERTY(BlueprintReadOnly, Category = "Prompt", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> PromptText;

	/** Answers yes. */
	UPROPERTY(BlueprintReadOnly, Category = "Prompt", meta = (BindWidgetOptional))
	TObjectPtr<UCommonButtonBase> ConfirmButton;

	/** Answers no. */
	UPROPERTY(BlueprintReadOnly, Category = "Prompt", meta = (BindWidgetOptional))
	TObjectPtr<UCommonButtonBase> CancelButton;

	/**
	 * Chooses how many, for a quantity. The keys and a gamepad start on it. A slider has Requires Controller Lock ticked by default, so they
	 * take hold of it with Accept before left and right change the count; untick it on the slider for left and right to change the count at
	 * once. Collapsed for a confirmation.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Prompt", meta = (BindWidgetOptional))
	TObjectPtr<USlider> QuantitySlider;

	/** The count chosen, in Quantity Format. Collapsed for a confirmation. */
	UPROPERTY(BlueprintReadOnly, Category = "Prompt", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> QuantityText;

	/** What Quantity Text says. {Count} is the count chosen, and {Max} the most there is to choose. */
	UPROPERTY(EditDefaultsOnly, Category = "Prompt")
	FText QuantityFormat = INVTEXT("{Count}");

	/**
	 * A confirmation starts on Cancel Button, so the quick answer is the safe one, such as before discarding, and with the mouse its answers
	 * take presses only once the pointer has moved since the dialog appeared. Off, it starts on Confirm Button.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Prompt")
	bool bConfirmStartsOnCancel = true;

	/**
	 * What a right-click does, on the dialog or off it: Cancel answers no, as Back does, for games whose right mouse button means Back, and
	 * Ignore does nothing. Project Default cancels while the project's Extra Back Keys have Right Mouse Button, and ignores it otherwise. A
	 * context menu whose Right Click is Back has its questions cancel on a right-click either way. During a drag and drop with the mouse, a
	 * right-click does what the project's Extra Back Keys say, not what this setting or a context menu's Right Click says.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Prompt")
	EModularPromptRightClick RightClick = EModularPromptRightClick::ProjectDefault;

	/** A left-click off Prompt Panel answers no. Other mouse buttons don't, unless they're among the project's Extra Back Keys. Off, the dialog has to be answered. */
	UPROPERTY(EditDefaultsOnly, Category = "Prompt")
	bool bClickOutsideCancels = false;

private:
	UFUNCTION()
	void HandleQuantityChanged(float Value);

	/** Whether a right-click answers no: Set Right Click For Question's, or else Right Click, with Project Default worked out from the project's Extra Back Keys. */
	bool DoesRightClickCancel() const;

	/** Whether a point in absolute (desktop) space is on Confirm Button or Cancel Button, while they're shown. */
	bool IsOnAnswer(const FVector2D& ScreenPosition) const;

	/** The answers wait for the pointer to move before they take mouse presses. */
	FModularPromptPressWait PressWait;

	/** What a right-click does for the question asked now, from Set Right Click For Question. Unset uses Right Click. */
	TOptional<EModularPromptRightClick> RightClickForQuestion;

#if WITH_EDITORONLY_DATA
	// Replaced by Right Click. Loaded only so PostLoad can carry a dialog's setting over.
	UPROPERTY()
	bool bRightClickCancels_DEPRECATED = true;
#endif

	void Answer(bool bConfirmed, bool bClose);

	FModularPromptView View;
	TFunction<void(bool, int32)> OnAnsweredNative;
	bool bAnswered = false;
};
