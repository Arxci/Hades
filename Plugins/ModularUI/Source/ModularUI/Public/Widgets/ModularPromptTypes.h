#pragma once

#include "CoreMinimal.h"

#include "Misc/Optional.h"

#include "ModularPromptTypes.generated.h"

class UCommonButtonBase;
class USlider;
class UTextBlock;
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


/** A question for the player: what it says, what it asks for, and what its answers are called. */
USTRUCT(BlueprintType)
struct MODULARUI_API FModularPromptRequest
{
	GENERATED_BODY()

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
 */
struct MODULARUI_API FModularPromptView
{
	TWeakObjectPtr<UTextBlock> TitleText;
	TWeakObjectPtr<UTextBlock> MessageText;
	TWeakObjectPtr<UCommonButtonBase> ConfirmButton;
	TWeakObjectPtr<UCommonButtonBase> CancelButton;
	TWeakObjectPtr<USlider> QuantitySlider;
	TWeakObjectPtr<UTextBlock> QuantityText;

	/** What Quantity Text says. {Count} is the count chosen, and {Max} the most there is to choose. */
	FText QuantityFormat = INVTEXT("{Count}");

	/** Shows the request in the widgets: the slider set to its range and starting count, and shown only for a count to choose. */
	void Show(const FModularPromptRequest& InRequest);

	/** Says the message and the count again, such as after the slider moved. */
	void Refresh() const;

	/** The count chosen: the slider's, or the request's starting count without one. 0 for a confirmation. */
	int32 GetCount() const;

	const FModularPromptRequest& GetRequest() const { return Request; }

private:
	/** Puts the request's label on an answer's button, or for an empty one, the button's own back, which Own Label keeps meanwhile. */
	static void ShowLabel(UCommonButtonBase* Button, const FText& Label, TOptional<FText>& OwnLabel);

	FModularPromptRequest Request;

	/** The buttons' own labels, while a request's are in their place. The same widgets show one question after another. */
	TOptional<FText> OwnConfirmLabel;
	TOptional<FText> OwnCancelLabel;

	/** The visibility of Message Text's own, while it's collapsed for a request without a message. */
	TOptional<ESlateVisibility> OwnMessageVisibility;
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

	/** The pointer is at Cursor Position, as it moved or pressed: once it's 2 pixels from where it was as the prompt opened, the wait is over. */
	void OnPointerAt(const FVector2D& CursorPosition);

	/** Whether mouse presses on the answers wait still. */
	bool IsWaiting() const { return bWaiting; }

private:
	FVector2D StartPosition = FVector2D::ZeroVector;
	bool bWaiting = false;
};
