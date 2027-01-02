#pragma once

#include "CoreMinimal.h"

#include "Misc/Optional.h"
#include "Templates/SubclassOf.h"

#include "ModularPromptTypes.generated.h"

class UCommonButtonBase;
class UPanelWidget;
class USlider;
class UTextBlock;
class UUserWidget;
class UWidget;
enum class ESlateVisibility : uint8;


/** What a prompt asks for. */
UENUM(BlueprintType)
enum class EModularPromptKind : uint8
{
	/** Yes or no, such as before discarding something. */
	Confirm,
	/** How many, such as how many to split off a stack, chosen with a slider. */
	Quantity
};


/** How a context menu's entries that ask to confirm do so. */
UENUM(BlueprintType)
enum class EModularConfirmStyle : uint8
{
	/** A yes-or-no prompt, as the menu's Prompt Presentation says. */
	Prompt,
	/**
	 * No question: the entry's button has to be held instead, through Common UI's Requires Hold, for the hold time of the button's Hold Data,
	 * or else the project's Default Hold Data. Letting go early does nothing.
	 */
	Hold
};


/** How one entry that asks to confirm does so. */
UENUM(BlueprintType)
enum class EModularEntryConfirmStyle : uint8
{
	/** As the menu's Confirm Style says. */
	MenuDefault,
	/** A yes-or-no prompt, whatever the menu's Confirm Style. */
	Prompt,
	/** By holding the entry's button, whatever the menu's Confirm Style. */
	Hold
};


namespace ModularUI
{
	/** How an entry confirms: its own Confirm Style, or the menu's when it's Menu Default. */
	MODULARUI_API EModularConfirmStyle ResolveConfirmStyle(EModularEntryConfirmStyle EntryStyle, EModularConfirmStyle MenuStyle);

	/** Whether an entry that asks Kind confirms by holding its button: a yes or no, whose confirm style is Hold. A count to choose always asks. */
	MODULARUI_API bool ConfirmsByHold(EModularPromptKind Kind, EModularEntryConfirmStyle EntryStyle, EModularConfirmStyle MenuStyle);
}


/** One of the answers a question lists. */
USTRUCT(BlueprintType)
struct MODULARUI_API FModularPromptAnswer
{
	GENERATED_BODY()

	/** Tells whoever asked which answer it was, such as SaveAndQuit, so each of a question's answers needs another. The player never sees it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prompt")
	FName Name;

	/** What its button says, such as "Save and quit", on buttons that are Modular Buttons. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prompt")
	FText Label;
};


/** A question for the player: what it says, what it asks for, and what its answers are called. */
USTRUCT(BlueprintType)
struct MODULARUI_API FModularPromptRequest
{
	GENERATED_BODY()

	/** What it asks: Confirm, a yes or no; or Quantity, a count, chosen with a slider. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prompt")
	EModularPromptKind Kind = EModularPromptKind::Confirm;

	/** A heading over the question, such as the name of the item it's about. Its widget collapses while it's empty. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prompt")
	FText Title;

	/**
	 * The question, such as "Discard the herb?". {Count} is the count chosen so far, and {Max} the most there is to choose. Its widget collapses
	 * while it's empty, such as for a question its Title asks.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prompt", meta = (MultiLine = true))
	FText Message;

	/** The confirm button's label for this question, on buttons that are Modular Buttons. Empty shows the button's own. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prompt")
	FText ConfirmLabel;

	/** The cancel button's label for this question, on buttons that are Modular Buttons. Empty shows the button's own. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prompt")
	FText CancelLabel;

	/**
	 * The question's own answers, for one that needs more than a yes and a no, such as Save and Quit, Quit and Cancel. Each gets a button, in
	 * this order, in the prompt's Answer Panel, and Confirm Button and Cancel Button make way for them. Empty asks with those two.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prompt", meta = (TitleProperty = "Name"))
	TArray<FModularPromptAnswer> Answers;

	/**
	 * The Name of the one of Answers that counts as Cancel: Back gives it, and the question starts on it, as Confirm Starts On Cancel says.
	 * None is the last one. Only set it for a question whose way out isn't its last answer.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prompt")
	FName CancelAnswer;

	/** The fewest the player can choose. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prompt", meta = (ClampMin = "0", EditCondition = "Kind == EModularPromptKind::Quantity", EditConditionHides))
	int32 MinCount = 1;

	/** The most the player can choose. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prompt", meta = (ClampMin = "0", EditCondition = "Kind == EModularPromptKind::Quantity", EditConditionHides))
	int32 MaxCount = 1;

	/** The count it starts at. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Prompt", meta = (ClampMin = "0", EditCondition = "Kind == EModularPromptKind::Quantity", EditConditionHides))
	int32 DefaultCount = 1;
};


/**
 * The named widgets a prompt is shown in, and the request they show: the question, its answers, and for counts, the slider and the count
 * chosen. Context menus' prompts and prompt widgets share it, so a prompt behaves the same wherever it's shown.
 * An answer goes by its place among the question's, which are the ones the request lists, or else a yes and a no. INDEX_NONE stands for none,
 * such as for a prompt that closed before the player answered.
 */
struct MODULARUI_API FModularPromptView
{
	/** The widget the prompt is on. The buttons it makes are the widget's too. */
	TWeakObjectPtr<UUserWidget> Owner;

	TWeakObjectPtr<UTextBlock> TitleText;
	TWeakObjectPtr<UTextBlock> MessageText;
	TWeakObjectPtr<UCommonButtonBase> ConfirmButton;
	TWeakObjectPtr<UCommonButtonBase> CancelButton;
	TWeakObjectPtr<UPanelWidget> AnswerPanel;
	TWeakObjectPtr<USlider> QuantitySlider;
	TWeakObjectPtr<UTextBlock> QuantityText;

	/** What it makes in Answer Panel for each answer a request lists. */
	TSubclassOf<UCommonButtonBase> AnswerButtonClass;

	/** Called as the player picks an answer on a button it made. */
	TFunction<void(int32 Answer)> OnAnswerPicked;

	/** What Quantity Text says. {Count} is the count chosen, and {Max} the most there is to choose. */
	FText QuantityFormat = INVTEXT("{Count}");

	/**
	 * Shows the request in the widgets: a button for each answer, and the slider set to its range and starting count, only for a count to
	 * choose. Whether it asks with other answers than before: the one that was lit is gone then, or its button stands for another.
	 */
	bool Show(const FModularPromptRequest& InRequest);

	/** Says the message and the count again, such as after the slider moved. */
	void Refresh() const;

	/** The count chosen: the slider's, or the request's starting count without one. 0 for a confirmation. */
	int32 GetCount() const;

	/** The answer that Confirm gives: the first but the one that counts as Cancel, or the only one. */
	int32 GetConfirmAnswer() const;

	/** The answer that counts as Cancel, which Back gives: the one the request names, or else the last. */
	int32 GetCancelAnswer() const { return CancelAnswer; }

	/** Whether whoever asked takes the answer for a yes: every one but the one that counts as Cancel, and a question's only one. */
	bool IsConfirmed(int32 Answer) const;

	/** What whoever asked knows the answer by: its Name in the request, or Confirm or Cancel for a request that lists none. */
	FName GetAnswerName(int32 Answer) const;

	/** The answer's button. Null when the prompt has none for it. */
	UCommonButtonBase* GetAnswerButton(int32 Answer) const;

	/** Whether the widget is an answer's button, for this question or another. */
	bool IsAnswerButton(const UWidget& Widget) const;

	/** Whether a point in absolute (desktop) space is on an answer's button that's shown. */
	bool IsOnAnswerButton(const FVector2D& ScreenPosition) const;

	const FModularPromptRequest& GetRequest() const { return Request; }

private:
	/** The answers a request asks with: those it lists, or else a yes and a no. */
	static TArray<FModularPromptAnswer> GetAnswers(const FModularPromptRequest& InRequest);

	/** Makes as many buttons in Answer Panel as it takes for the answers the request lists, and takes away those of the last question's it doesn't need. */
	void MakeAnswerButtons();

	/** Puts the request's label on an answer's button, or for an empty one, the button's own back, which Own Label keeps meanwhile. */
	static void ShowLabel(UCommonButtonBase* Button, const FText& Label, TOptional<FText>& OwnLabel);

	/** Collapses a widget, or puts the visibility its designer gave it back, which Own Visibility keeps meanwhile. */
	static void SetCollapsed(UWidget* Widget, bool bCollapsed, TOptional<ESlateVisibility>& OwnVisibility);

	FModularPromptRequest Request;
	TArray<FModularPromptAnswer> Answers = GetAnswers(FModularPromptRequest());
	int32 CancelAnswer = 1;

	/** The buttons made for the answers a request lists, in their order. */
	TArray<TWeakObjectPtr<UCommonButtonBase>> MadeButtons;

	/** The buttons' own labels, while a request's are in their place. The same widgets show one question after another. */
	TOptional<FText> OwnConfirmLabel;
	TOptional<FText> OwnCancelLabel;

	/** What's collapsed for a request that doesn't need it: its own visibility. */
	TOptional<ESlateVisibility> OwnMessageVisibility;
	TOptional<ESlateVisibility> OwnConfirmVisibility;
	TOptional<ESlateVisibility> OwnCancelVisibility;
};


/**
 * Keeps a prompt's answers from mouse presses until the pointer has moved 2 pixels from where it was as the prompt opened, so the click that
 * opened it, or a quick second one, never answers a question the player hasn't read. The keys, and a gamepad's Accept, answer at once.
 */
struct MODULARUI_API FModularPromptPressWait
{
	/** The prompt opened with the cursor at Cursor Position: mouse presses on its answers wait from now. */
	void Start(const FVector2D& CursorPosition);

	/** Mouse presses are taken from now on, such as as the prompt closes. */
	void Stop();

	/**
	 * The pointer is at Cursor Position, as it moved or pressed: once it's 2 pixels from where it was as the prompt opened, the wait is over.
	 * Not while it's still where the engine put it (bAsPlaced, the Modular UI Cursor Subsystem's Is Cursor As Placed), such as in the middle of
	 * the screen as the prompt opened from play.
	 */
	void OnPointerAt(const FVector2D& CursorPosition, bool bAsPlaced = false);

	/** Whether mouse presses on the answers wait still. */
	bool IsWaiting() const { return bWaiting; }

private:
	FVector2D StartPosition = FVector2D::ZeroVector;
	bool bWaiting = false;
};
