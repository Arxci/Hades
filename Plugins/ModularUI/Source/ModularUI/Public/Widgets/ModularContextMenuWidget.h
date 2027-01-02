#pragma once

#include "CoreMinimal.h"

#include "Containers/Ticker.h"
#include "GameplayTagContainer.h"

#include "ModularActivatableWidget.h"
#include "Widgets/ModularPromptTypes.h"

#include "ModularContextMenuWidget.generated.h"

class UCommonButtonBase;
class UModularPromptWidget;
class UPanelWidget;
class USlider;
class UTextBlock;
class UTexture2D;


/** Where a context menu opens. Each but As Designed then moves in as far as it takes to stay on screen. */
UENUM(BlueprintType)
enum class EModularMenuPlacement : uint8
{
	/**
	 * Beside its anchor, on the side toward the middle of the screen: level with the anchor's top in the upper half, and with its bottom in
	 * the lower half.
	 */
	TowardCenter,
	/** On its anchor's right, level with its top. It goes to the left where only that side has room. */
	Right,
	/** On its anchor's left, level with its top. It goes to the right where only that side has room. */
	Left,
	/**
	 * Wherever Menu Panel is in the designer, such as the middle of the screen for a modal picker over a dim backdrop. The anchor is only
	 * what it opened for.
	 */
	AsDesigned,
	/**
	 * At the cursor, down and to the right of it as desktop context menus open, or up or to the left where only that side has room, while the
	 * player points with the mouse. While the keys or a gamepad step, it opens as Toward Center does, beside the focused widget when it's given
	 * no anchor.
	 */
	AtCursor
};


/** What a click off a context menu does, with any mouse button but the right, whose clicks Right Click decides. */
UENUM(BlueprintType)
enum class EModularMenuOutsideClick : uint8
{
	/** Closes the menu, and the click goes no further, so a stray click only closes it. */
	Close,
	/**
	 * Closes the menu and goes on to whatever is under it, as if the menu weren't open, so the player carries on at once, such as dragging
	 * another item. Only where the menu knows how to reach what's under it, such as the items under an item menu; elsewhere it only closes
	 * the menu.
	 */
	PassThrough,
	/** Nothing: the menu stays open until the player picks an entry or goes Back, as in a menu that must be answered. */
	Block
};


/** What a right-click does while a context menu is open, on it or off it. */
UENUM(BlueprintType)
enum class EModularMenuRightClick : uint8
{
	/**
	 * Back while the project's Extra Back Keys have Right Mouse Button, as in games where the right mouse button means Back; otherwise Pass
	 * Through, as desktop context menus do.
	 */
	ProjectDefault,
	/**
	 * Back, wherever the cursor is: an open prompt is answered with no, or else the menu closes, a step at a time as Back goes. For games
	 * where the right mouse button means Back, as the gamepad's Back button does on consoles.
	 */
	Back,
	/**
	 * As desktop context menus do: a right-click off the menu closes it and goes on to whatever is under it, as Outside Click's Pass Through
	 * does, so right-clicking another item opens that one's menu in its place. A right-click on the menu does nothing.
	 */
	PassThrough,
	/** Nothing, on the menu or off it. */
	Ignore
};


/** Where a context menu asks its question when an entry needs an answer first, such as to confirm or how many. */
UENUM(BlueprintType)
enum class EModularPromptPresentation : uint8
{
	/**
	 * In Prompt Panel, in place of the entries: the menu becomes the question and goes back to its entries after. As compact as it gets,
	 * and the player's eyes stay where they were. Lay Prompt Panel out inside Menu Panel.
	 */
	Inline,
	/**
	 * In Prompt Panel wherever it's laid out, such as the middle of the screen, over the menu, which stays where it is with its entries
	 * disabled. Prompt Backdrop, such as a dim full-screen image, shows behind the question.
	 */
	Overlay,
	/** In a Prompt Class dialog of its own, pushed onto Prompt Layer, so one dialog serves every menu, as a game's confirmation dialog. */
	Dialog
};


/** An entry a context menu makes for itself, such as from Blueprint for a menu built as it opens. */
USTRUCT(BlueprintType)
struct MODULARUI_API FModularMenuEntry
{
	GENERATED_BODY()

	/** What On Entry Chosen tells the entry apart by. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Menu Entry")
	FName Id;

	/** The entry's label, on entry buttons that are Modular Buttons. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Menu Entry")
	FText Label;

	/** What it does, shown in Description Text while it's highlighted. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Menu Entry", meta = (MultiLine = true))
	FText Description;

	/** On entry buttons that are Modular Buttons. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Menu Entry")
	TObjectPtr<UTexture2D> Icon;

	/** Off, it's listed disabled. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Menu Entry")
	bool bEnabled = true;

	/** Asks Prompt first, and the entry is only chosen with a yes, with the count chosen. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Menu Entry")
	bool bAskFirst = false;

	/** The question asked before the entry is chosen, with Ask First. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Menu Entry", meta = (EditCondition = "bAskFirst", EditConditionHides))
	FModularPromptRequest Prompt;

	/**
	 * How it confirms, when Prompt is a yes or no: as the menu's Confirm Style says, with the prompt, or by holding its button instead. A count
	 * to choose, or a list of answers, always asks with the prompt.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Menu Entry", meta = (EditCondition = "bAskFirst", EditConditionHides))
	EModularEntryConfirmStyle ConfirmStyle = EModularEntryConfirmStyle::MenuDefault;

	/** The menu stays open once it's chosen. Off, choosing it closes the menu. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Menu Entry")
	bool bKeepsMenuOpen = false;
};


DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FModularMenuEntryChosenSignature, FName, EntryId, int32, Count, FName, Answer);


/**
 * A small menu opened beside something, such as Use, Equip and Drop beside an item, or Set Waypoint beside a map marker: push it onto a
 * layer, give it an anchor, and it places itself beside it, staying on screen. One entry is highlighted at a time, the one with focus: the
 * first as it opens, then whichever the pointer moved onto or the keys or a gamepad stepped to last. Entries that are Modular Buttons show it
 * with their Highlight Style. What it does, from Get Entry Description, shows in the menu's Description Text, and with Show Description On
 * Screen, along the bottom of the screen it opened from, as console menus say it. With Always Show Highlight off (Project Settings > Plugins >
 * Modular UI > Highlight), while the player points at nothing, no entry shows the highlight, and both lines clear.
 * Entries are the buttons in Menu Panel: placed in the designer, whose On Clicked you bind, or made with Add Entry, which On Entry Chosen
 * reports. An entry can ask first, to confirm, how many, or which of the answers its prompt lists, inline in place of the entries, over the
 * menu, or in a dialog of its own. Or it can confirm by being held instead, as Confirm Style says.
 * Back closes it, as do the presses off it that Outside Click and Right Click say. It comes in with Open Transition, out of whatever it
 * opened beside, and plays OpenAnimation and CloseAnimation too.
 * Give the root a full-screen, hit-testable border, which can be a dim backdrop for a modal menu, so presses off the menu reach it and
 * nothing behind it can be hovered while it's open. Put Menu Panel in a Canvas Panel filling the screen, with Size To Content ticked.
 */
UCLASS(Abstract, Blueprintable)
class MODULARUI_API UModularContextMenuWidget : public UModularActivatableWidget
{
	GENERATED_BODY()

public:
	UModularContextMenuWidget(const FObjectInitializer& ObjectInitializer);

	//~ Begin UObject Interface
	virtual void PostLoad() override;
	//~ End UObject Interface

	//~ Begin UModularActivatableWidget Interface
	virtual UWidget* FindFocusTarget() const override;
	//~ End UModularActivatableWidget Interface

#if WITH_EDITOR
	virtual void ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, class IWidgetCompilerLog& CompileLog) const override;
	virtual void ValidateCompiledDefaults(class IWidgetCompilerLog& CompileLog) const override;
#endif

	// Anchor
	/**
	 * Opens the menu beside Anchor Widget, as Placement says. Call it as the menu is pushed, before it shows, or later to move it. Without
	 * an anchor, it opens beside the focused widget while the keys or a gamepad step, or at the cursor while the player points with the mouse.
	 * A widget that's still on its way then, such as with a screen that slides in, takes the menu along until it stands still.
	 */
	UFUNCTION(BlueprintCallable, Category = "Context Menu|Anchor")
	void SetAnchorWidget(UWidget* InAnchorWidget);

	/** Opens the menu beside a box on the screen, in absolute (desktop) space, such as a mouse event's Screen Space Position and no size. */
	UFUNCTION(BlueprintCallable, Category = "Context Menu|Anchor")
	void SetAnchorBox(FVector2D AbsolutePosition, FVector2D AbsoluteSize);

	/** Opens the menu beside the widget focused now while the keys or a gamepad step, or at the cursor while the player points with the mouse. */
	UFUNCTION(BlueprintCallable, Category = "Context Menu|Anchor")
	void SetAnchorToFocusOrCursor();

	/** The widget the menu opened beside, if it was given one. */
	UFUNCTION(BlueprintPure, Category = "Context Menu|Anchor")
	UWidget* GetAnchorWidget() const { return AnchorWidget.Get(); }

	/**
	 * The screen whose Description Text says what the highlighted entry does, with Show Description On Screen. Without one, it's the screen
	 * the menu opened from: the nearest Modular Activatable Widget with a description line around its Anchor Widget. Call it as the menu is
	 * pushed, for a menu anchored to a box or the cursor. Forgotten as the menu closes.
	 */
	UFUNCTION(BlueprintCallable, Category = "Context Menu|Description")
	void SetDescriptionScreen(UModularActivatableWidget* Screen);

	// Entries
	/**
	 * Makes an Entry Button Class button in Entry Panel for the entry, after any there already, and returns it. On Entry Chosen reports it
	 * once picked. Its label and icon show on buttons that are Modular Buttons.
	 */
	UFUNCTION(BlueprintCallable, Category = "Context Menu|Entries")
	UCommonButtonBase* AddEntry(const FModularMenuEntry& Entry);

	/** Removes every entry Add Entry made. Buttons placed in the designer stay. */
	UFUNCTION(BlueprintCallable, Category = "Context Menu|Entries")
	void ClearEntries();

	/**
	 * The entry highlighted now, the one with focus: the first as the menu opens, then whichever the pointer moved onto or focus reached last.
	 * The prompt's buttons included. With Always Show Highlight off, it's kept while the pointer is over nothing, without showing.
	 */
	UFUNCTION(BlueprintPure, Category = "Context Menu|Entries")
	UCommonButtonBase* GetHighlightedEntry() const { return HighlightedEntry.Get(); }

	/** Highlights an entry, and with Focus, gives it focus, so Accept picks it. Anything but an entry leaves the highlight where it was. */
	UFUNCTION(BlueprintCallable, Category = "Context Menu|Entries")
	void SetHighlightedEntry(UCommonButtonBase* Entry, bool bFocus = true);

	// Closing
	/** Closes the menu, with its close transition and Close Animation. Use it instead of Deactivate Widget so they play. */
	UFUNCTION(BlueprintCallable, Category = "Context Menu")
	void CloseMenu();

	/** Closes the menu at once, or cuts a close short, such as when another menu replaces it. */
	UFUNCTION(BlueprintCallable, Category = "Context Menu")
	void CloseMenuNow();

	// Prompt
	/**
	 * Asks Request, as Prompt Presentation says, then calls On Answered once with the answer: yes with the count chosen, or no, and the
	 * answer's name, as On Prompt Answered says. Without anywhere to ask, it answers yes at once, with the count the prompt would start at.
	 */
	void ShowPrompt(const FModularPromptRequest& Request, TFunction<void(bool bConfirmed, int32 Count, FName Answer)>&& OnAnswered);

	/** Asks Request, as Prompt Presentation says. On Prompt Answered says the answer. */
	UFUNCTION(BlueprintCallable, Category = "Context Menu|Prompt", meta = (DisplayName = "Show Prompt"))
	void K2_ShowPrompt(const FModularPromptRequest& Request);

	/** A prompt is waiting for an answer. */
	UFUNCTION(BlueprintPure, Category = "Context Menu|Prompt")
	bool IsPrompting() const { return bPrompting; }

	/** Answers the open prompt with no, or with its only answer, which is a yes, and goes back to the entries. */
	UFUNCTION(BlueprintCallable, Category = "Context Menu|Prompt")
	void CancelPrompt();

	/** What a right-click does on this menu: Right Click, with Project Default worked out from the project's Extra Back Keys. */
	UFUNCTION(BlueprintPure, Category = "Context Menu")
	EModularMenuRightClick GetEffectiveRightClick() const;

	/**
	 * An entry Add Entry made was picked, after its prompt was answered yes, with the count chosen, or 0. Answer is the name of the answer the
	 * player picked, for a prompt that lists its Answers.
	 */
	UPROPERTY(BlueprintAssignable, Category = "Context Menu|Entries")
	FModularMenuEntryChosenSignature OnEntryChosen;

protected:
	//~ Begin UUserWidget Interface
	virtual void NativeOnInitialized() override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDoubleClick(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual void NativeOnFocusChanging(const FWeakWidgetPath& PreviousFocusPath, const FWidgetPath& NewWidgetPath, const FFocusEvent& InFocusEvent) override;
	//~ End UUserWidget Interface

	//~ Begin UCommonActivatableWidget Interface
	virtual void NativeOnActivated() override;
	virtual void NativeOnDeactivated() override;
	virtual bool NativeOnHandleBackAction() override;
	//~ End UCommonActivatableWidget Interface

	//~ Begin UModularActivatableWidget Interface
	virtual void NativeOnCloseStarted() override;
	virtual void NativeOnClosed() override;
	virtual void RegisterConfirmAction() override;
	virtual void AddRevealParts(FModularUIReveal& InReveal) override;
	virtual FText GetDescriptionOf(const UWidget& Widget) const override;
	virtual void NativeOnNavigationInputChanged(EModularNavigationInput NavigationInput) override;
	virtual void NativeOnGameWindowActiveChanged(bool bActive) override;
	virtual bool KeepsPressFromContent(const FPointerEvent& MouseEvent) const override;
	//~ End UModularActivatableWidget Interface

	/**
	 * The screen whose Description Text says what the highlighted entry does, with Show Description On Screen: the one Set Description
	 * Screen gave, or else the one the menu opened from, around its anchor. Override it to find another, such as the screen an item menu
	 * is for. Null says it only in the menu's own Description Text.
	 */
	virtual UModularActivatableWidget* FindDescriptionScreen() const;

	/**
	 * A press off the menu that should pass through, as Outside Click or Right Click say: reach whatever is under it and return true with
	 * the reply. Close the menu with Close Menu Now as the press reaches it, at once, or once it's known what the press becomes, such as a
	 * click or a drag. False, the default, closes the menu as Close does.
	 */
	virtual bool PassPressThrough(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent, FReply& OutReply);

	/** Whether a point in absolute (desktop) space is on the menu: on Menu Panel, or on Prompt Panel while a prompt shows in it. */
	bool IsOnMenu(const FVector2D& ScreenPosition) const;

	/** What an entry does, for Description Text while it's highlighted. An Add Entry entry's Description by default. */
	virtual FText GetEntryDescription(UCommonButtonBase* Entry) const;

	/** The entry showing the highlight changed, before On Entry Highlighted, for C++ subclasses. Null while none shows. */
	virtual void NativeOnEntryHighlighted(UCommonButtonBase* Entry, const FText& Description) {}

	/** The widget holding the entries: collapsed while an inline prompt asks, and disabled while an overlay prompt does. Entry Panel by default. */
	virtual UWidget* GetEntriesWidget() const;

	/** Where the menu opens beside, in absolute (desktop) space: the anchor's box, or the box it was given. */
	FBox2D GetAnchorBox() const { return AnchorBox; }

	/**
	 * Places the menu beside its anchor, measured with the entries it shows now, such as after they changed. Again from the core ticker, at
	 * the end of the engine frame, once the frame is drawn, as a menu placed before it's first drawn can't know its canvas yet; placed while
	 * the core ticker runs, it's placed again later in that same pass. And from there each frame for as long as an anchor widget that was on
	 * its way as the menu opened still moves. Nothing before the menu shows, as that places it.
	 */
	void PlaceMenu();

	/** Gives Find Focus Target focus once it's drawn, such as once entries that just showed are laid out. */
	void FocusDesiredTarget();

	/**
	 * Highlights an entry, and with bFocus, focuses it too, also when it's already highlighted and focus left the menu. Anything but an entry
	 * leaves the highlight where it was.
	 */
	void HighlightEntry(UCommonButtonBase* Entry, bool bFocus);

	/** Forgets the highlighted entry, so the next one highlighted is described afresh, such as the same entry after a prompt. */
	void ClearHighlight();

	/**
	 * Says Description for the highlighted entry, such as why it can't be picked, until another entry is highlighted: in Description Text,
	 * and with Show Description On Screen, on the screen's too.
	 */
	void DescribeHighlightedEntry(const FText& Description);

	/** Whether the button is an entry: one of Menu Panel's buttons, or the prompt's. */
	bool IsEntry(UCommonButtonBase* Button) const;

	/** Whether the button is one of the prompt's, such as Confirm Button. */
	bool IsPromptButton(UCommonButtonBase* Button) const;

	/**
	 * Makes an entry confirm by holding its button, through Common UI's Requires Hold, or puts back the Requires Hold the button had before the
	 * menu first changed it, and returns whether the entry now confirms by holding. A button without a hold time, from its own Hold Data or the
	 * project's Default Hold Data, could never be pressed while it requires a hold: it keeps the Requires Hold it had, false is returned so the
	 * entry asks with its prompt instead, and the log says why. Call it each time the entries are listed, such as from Add Entry.
	 */
	bool SetEntryConfirmsByHold(UCommonButtonBase& Entry, bool bConfirmsByHold);

	/** Where the cursor is, in absolute (desktop) space, while the mouse is in use. Unset on a gamepad, where the cursor is hidden. */
	TOptional<FVector2D> GetCursorPosition() const;

	/** Where the cursor is, in absolute (desktop) space, while the player points with it: unset while the keys or a gamepad step. */
	TOptional<FVector2D> GetPointerPosition() const;

	/**
	 * The entry showing the highlight changed. Show anything else about it here. Description is what Description Text says. With Always Show
	 * Highlight off, Entry is None while the player points at nothing, as no entry shows the highlight then: clear what you show with it.
	 */
	UFUNCTION(BlueprintImplementableEvent, Category = "Context Menu")
	void OnEntryHighlighted(UCommonButtonBase* Entry, const FText& Description);

	/**
	 * The prompt Show Prompt asked was answered: yes with the count chosen, or no. Answer is the name of the answer picked, for a request that
	 * lists its Answers: each is a yes but the one that counts as Cancel.
	 */
	UFUNCTION(BlueprintImplementableEvent, Category = "Context Menu|Prompt")
	void OnPromptAnswered(bool bConfirmed, int32 Count, FName Answer);

	// Layout
	/**
	 * The menu itself. Put it in a Canvas Panel that fills the screen, with Size To Content ticked, so it can be moved beside its anchor. As
	 * the menu opens, its first visible button is highlighted and takes focus, unless Get Desired Focus Target is implemented.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Context Menu", meta = (BindWidget))
	TObjectPtr<UWidget> MenuPanel;

	/**
	 * Everything the menu draws, its background and its entries, as one widget inside Menu Panel, such as a Border holding them. Only needed
	 * for Slide From Behind Anchor: Menu Panel stays where the menu ends up and clips it, while it slides out from behind the anchor, so give
	 * Menu Panel no background or padding of its own.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Context Menu", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> MenuContent;

	/**
	 * Clips Menu Content in Menu Panel's place, for Slide From Behind Anchor: a widget inside Menu Panel, filling it, with Menu Content inside
	 * it, such as a Size Box around Menu Content. Only needed to draw something past the menu's edge, such as a shadow under it, which Menu
	 * Panel would cut off: put that in Menu Panel beside Menu Clip, where it shows whole and fades in with the menu where the menu ends up.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Context Menu", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> MenuClip;

	/** Where the menu opens. As Designed keeps it where it's laid out, such as centered for a modal picker. */
	UPROPERTY(EditDefaultsOnly, Category = "Context Menu|Placement")
	EModularMenuPlacement Placement = EModularMenuPlacement::TowardCenter;

	/** Space between the anchor, or the cursor, and the menu, in pixels. Not used As Designed. */
	UPROPERTY(EditDefaultsOnly, Category = "Context Menu|Placement", meta = (ClampMin = "0", EditCondition = "Placement != EModularMenuPlacement::AsDesigned", EditConditionHides))
	float MenuGap = 0.0f;

	/** Space kept between the menu and each edge of the screen, in pixels. Not used As Designed. */
	UPROPERTY(EditDefaultsOnly, Category = "Context Menu|Placement", meta = (EditCondition = "Placement != EModularMenuPlacement::AsDesigned", EditConditionHides))
	FMargin ScreenPadding;

	// Dismissing
	/**
	 * What a click off the menu does, with any mouse button but the right: Close only closes it, Pass Through closes it and goes on to what's
	 * under it, and Block keeps it open until an entry is picked or Back.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Context Menu|Dismissing")
	EModularMenuOutsideClick OutsideClick = EModularMenuOutsideClick::Close;

	/**
	 * What a right-click does, on the menu or off it: Back goes back a step, wherever the cursor is, as in games whose right mouse button means
	 * Back; Pass Through does as desktop menus do, closing it and reaching what's under a right-click off it; Ignore does nothing. Project
	 * Default is Back while the project's Extra Back Keys have Right Mouse Button, and Pass Through otherwise. During a drag and drop with the
	 * mouse, a right-click does what the project's Extra Back Keys say, not what this setting says.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Context Menu|Dismissing")
	EModularMenuRightClick RightClick = EModularMenuRightClick::ProjectDefault;

	// Description
	/**
	 * What the highlighted entry does, such as "Use the item.", shows in the Description Text of the screen the menu opened from too, along
	 * the bottom of the screen as console menus say it, until the menu starts to close. The menu's own Description Text, if it has one,
	 * says it either way. Off, only the menu's own says it.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Modular UI|Description")
	bool bShowDescriptionOnScreen = true;

	// Entries
	/** Holds the entries Add Entry makes, after any placed in it, such as a Vertical Box. */
	UPROPERTY(BlueprintReadOnly, Category = "Context Menu|Entries", meta = (BindWidgetOptional))
	TObjectPtr<UPanelWidget> EntryPanel;

	/** What Add Entry makes. A Modular Button shows the entry's label and icon. */
	UPROPERTY(EditDefaultsOnly, Category = "Context Menu|Entries")
	TSubclassOf<UCommonButtonBase> EntryButtonClass;

	// Prompt
	/**
	 * Where an entry's question goes: Inline in place of the entries, Overlay over the menu wherever Prompt Panel is laid out, or a Dialog of
	 * its own on Prompt Layer.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Context Menu|Prompt")
	EModularPromptPresentation PromptPresentation = EModularPromptPresentation::Inline;

	/**
	 * Shown while a prompt asks, Inline or Overlay. Put Prompt Text, Confirm Button and Cancel Button inside it, for counts, Quantity Slider
	 * and Quantity Text, and for prompts that list their answers, Answer Panel. Back, or Cancel Button, goes back to the entries.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Context Menu|Prompt", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> PromptPanel;

	/** Shown behind an Overlay prompt, such as a dim full-screen image above Menu Panel, so the menu can't be pressed meanwhile. */
	UPROPERTY(BlueprintReadOnly, Category = "Context Menu|Prompt", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> PromptBackdrop;

	/** The request's Title, such as the item the question is about. Collapsed while it's empty. */
	UPROPERTY(BlueprintReadOnly, Category = "Context Menu|Prompt", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> PromptTitleText;

	/** The request's Message, the question. Collapsed while it's empty. */
	UPROPERTY(BlueprintReadOnly, Category = "Context Menu|Prompt", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> PromptText;

	/** Answers yes. Needed for Inline and Overlay prompts. */
	UPROPERTY(BlueprintReadOnly, Category = "Context Menu|Prompt", meta = (BindWidgetOptional))
	TObjectPtr<UCommonButtonBase> ConfirmButton;

	/** Answers no, and goes back to the entries, highlighting the one that asked. A confirmation can start on it, as Confirm Starts On Cancel says. */
	UPROPERTY(BlueprintReadOnly, Category = "Context Menu|Prompt", meta = (BindWidgetOptional))
	TObjectPtr<UCommonButtonBase> CancelButton;

	/**
	 * Where the answers a prompt lists get their buttons, inside Prompt Panel, such as a Vertical Box. Best put Confirm Button and Cancel Button
	 * in it too: they make way for those. Without it, such a prompt only asks with these two.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Context Menu|Prompt", meta = (BindWidgetOptional))
	TObjectPtr<UPanelWidget> AnswerPanel;

	/**
	 * The button each answer that a prompt lists gets in Answer Panel. A Modular Button shows the answer's Label. Hidden while prompts ask in a
	 * Prompt Class dialog, which has its own.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Context Menu|Prompt", meta = (EditCondition = "PromptPresentation != EModularPromptPresentation::Dialog || PromptClass == nullptr", EditConditionHides))
	TSubclassOf<UCommonButtonBase> AnswerButtonClass;

	/**
	 * Chooses how many, for prompts that ask. The keys and a gamepad start on it. A slider has Requires Controller Lock ticked by default, so
	 * they take hold of it with Accept before left and right change the count; untick it on the slider for left and right to change the count
	 * at once.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Context Menu|Prompt", meta = (BindWidgetOptional))
	TObjectPtr<USlider> QuantitySlider;

	/** The count chosen, in Quantity Format. */
	UPROPERTY(BlueprintReadOnly, Category = "Context Menu|Prompt", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> QuantityText;

	/**
	 * What Quantity Text says. {Count} is the count chosen, and {Max} the most there is to choose. Hidden while prompts ask in a Prompt Class
	 * dialog, which says it as its own Quantity Format does.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Context Menu|Prompt", meta = (EditCondition = "PromptPresentation != EModularPromptPresentation::Dialog || PromptClass == nullptr", EditConditionHides))
	FText QuantityFormat = INVTEXT("{Count}");

	/**
	 * A confirmation starts highlighted on Cancel Button, or on the one of its Answers that counts as Cancel, so the quick answer is the safe
	 * one, such as before discarding. Off, it starts on the prompt's first button, as the menu starts on its first entry. A count to choose
	 * starts on Quantity Slider either way. Hidden while prompts ask in a Prompt Class dialog, which starts as its own Confirm Starts On Cancel
	 * says.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Context Menu|Prompt", meta = (EditCondition = "PromptPresentation != EModularPromptPresentation::Dialog || PromptClass == nullptr", EditConditionHides))
	bool bConfirmStartsOnCancel = true;

	/**
	 * How entries that ask to confirm do so, unless an entry says otherwise: Prompt asks yes or no, and Hold has the player hold the entry's
	 * button instead, with no question, through Common UI's Requires Hold. A count to choose, or a list of answers, always asks with the
	 * prompt. A hold entry's button needs a hold time: its own Hold Data, or the project's Default Hold Data, in Project Settings > Game >
	 * Common Input Settings. Without one, the entry asks with the prompt instead, and the log says so.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Context Menu|Prompt")
	EModularConfirmStyle ConfirmStyle = EModularConfirmStyle::Prompt;

	/**
	 * What Description Text says for an entry whose button has to be held, so the player knows to hold it before pressing it. {Description} is
	 * what the entry does, such as "{Description} Hold to confirm.". {Description} alone adds nothing.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Context Menu|Prompt")
	FText HoldDescriptionFormat = INVTEXT("{Description}");

	/**
	 * The dialog a Dialog prompt asks in, which starts, says the count and takes a right-click as its own Confirm Starts On Cancel, Quantity
	 * Format and Right Click say, though a right-click this menu's Right Click makes Back still answers no. Without one it asks Inline instead.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Context Menu|Prompt", meta = (EditCondition = "PromptPresentation == EModularPromptPresentation::Dialog", EditConditionHides))
	TSubclassOf<UModularPromptWidget> PromptClass;

	/**
	 * The layer a Dialog prompt is pushed onto, a Modular UI layer. Pick one above the menu's own, or the menu would be put aside under the
	 * dialog, as a stack only shows its top. Without a layer it asks Inline instead.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Context Menu|Prompt", meta = (Categories = "UI.Layer", EditCondition = "PromptPresentation == EModularPromptPresentation::Dialog", EditConditionHides))
	FGameplayTag PromptLayer;

	// Transition
	/**
	 * How the menu comes in as it opens: a fade, a slide and a growth, each optional. The whole menu fades, and Menu Panel slides and grows
	 * from wherever it opened, such as out from its anchor. It adds to the render opacity and transform they have in the designer. Leave
	 * the layer's own transition at 0, so the two don't play over each other.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Modular UI|Transition")
	FModularUITransition OpenTransition;

	/**
	 * The menu comes out from behind what it opened beside, rather than over it, as a drawer pulled out from under it: Menu Panel clips Menu
	 * Content, which slides out of Menu Panel's edge nearest the anchor, from all the way behind it, so nothing of the menu ever covers the
	 * anchor. Open Transition's timing, easing, fade and growth still apply, and its slide covers the menu's whole width or height, whatever
	 * its Slide Distance. Needs Menu Content inside Menu Panel; without it, the menu slides as Open Transition says. Where the menu has a
	 * Menu Clip, that clips in Menu Panel's place, so a shadow beside it can reach past the menu's edge.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Modular UI|Transition")
	bool bSlideFromBehindAnchor = false;

	/** Whether the menu slides from behind its anchor: Slide From Behind Anchor is on, with Menu Content inside Menu Panel. */
	bool SlidesFromBehindAnchor() const;

	/** What clips Menu Content as it slides from behind the anchor: Menu Clip, where it's inside Menu Panel and around Menu Content, or else Menu Panel. */
	UWidget* GetSlideClipWidget() const;

private:
	/** An entry Add Entry made, and its button. */
	struct FMadeEntry
	{
		TWeakObjectPtr<UCommonButtonBase> Button;
		FModularMenuEntry Entry;

		/** It confirms by being held, rather than with its prompt. */
		bool bConfirmsByHold = false;
	};

	void PlaceBeside(const FBox2D& Box);

	/** Places the menu once more from the core ticker, and each frame until the widget it opened beside stands still. */
	void PlaceNextFrame();
	bool GetCanvasGeometry(FGeometry& OutGeometry) const;
	FVector2D AbsoluteToCanvas(const FVector2D& AbsolutePoint);
	FVector2D GetCanvasSize();
	FVector2D MeasureMenuPanel();

	/** Back, from a key or a right-click: answers a prompt with no, or closes the menu. */
	void GoBack();

	/** A press off the menu: passes it through where it can, or closes the menu. */
	FReply PressOutside(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent, bool bPassThrough);

	void ForEachEntry(TFunctionRef<void(UCommonButtonBase&)> Callback) const;

	void HandleMadeEntryClicked(int32 Index);
	void ChooseEntry(FName EntryId, int32 Count, FName Answer, bool bKeepsMenuOpen);

	// Prompt
	void ShowPromptHere(EModularPromptPresentation Presentation);
	void HidePrompt();

	/** Highlights the entry that asked again, or where the menu starts if the entries changed under the prompt. */
	void RestoreHighlightAfterPrompt();

	/** Gives an answer, by its place among the prompt's. */
	void AnswerPrompt(int32 Answer);
	void HandleDialogAnswered(bool bConfirmed, int32 Count, FName Answer);
	void HandlePromptAnswerPicked(int32 Answer);
	void HandlePromptConfirmed();
	void HandlePromptCancelled();

	UFUNCTION()
	void HandleQuantityChanged(float Value);

	/**
	 * Confirm's binding saw Accept, which only happens when nothing focused took it first, so focus has left the entries: the highlighted
	 * entry takes focus back, for the next Accept to pick it.
	 */
	void HandleConfirmAction();

	/**
	 * Works out again which entry shows the highlight, and when that changed, describes it, in Description Text and on the screen's, and says
	 * so: the highlighted entry, or with Always Show Highlight off, only while it has focus and the player steps to it or points at it.
	 */
	void RefreshShownEntry();

	// Description: says what the highlighted entry does on the screen's Description Text, or stops.
	void SayOnScreen(const FText& Description);
	void StopSayingOnScreen();

	TWeakObjectPtr<UModularActivatableWidget> DescriptionScreen;
	TWeakObjectPtr<UModularActivatableWidget> DescribedScreen;

	TWeakObjectPtr<UWidget> AnchorWidget;
	FBox2D AnchorBox = FBox2D(ForceInit);
	bool bHasAnchor = false;

	/** The widget the menu opened beside, until it has stood still for a frame. The menu stays where it is from then on, whatever becomes of it. */
	TWeakPtr<SWidget> MovingAnchor;

	/** Where the cursor was as the menu was anchored, for At Cursor, so the menu stays there as its size changes. */
	TOptional<FVector2D> OpeningCursor;

	TArray<FMadeEntry> MadeEntries;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UCommonButtonBase>> MadeEntryButtons;

	/** The entry highlighted now. Kept as the menu closes. */
	TWeakObjectPtr<UCommonButtonBase> HighlightedEntry;

	/** The entry focus is on, as the menu last saw focus change, or none. */
	TWeakObjectPtr<UCommonButtonBase> FocusedEntry;

	/** The entry last described as showing the highlight, or none. */
	TWeakObjectPtr<UCommonButtonBase> ShownEntry;

	/** Each entry's Requires Hold from before the menu first changed it, to put back once it no longer confirms by holding. */
	TMap<TWeakObjectPtr<UCommonButtonBase>, bool> DesignedRequiresHold;

	// Prompt
	FModularPromptView PromptView;

	/** An Inline or Overlay prompt's answers wait for the pointer to move before they take mouse presses. */
	FModularPromptPressWait PromptPressWait;

	bool bPrompting = false;
	bool bPromptShown = false;
	EModularPromptPresentation ShownPresentation = EModularPromptPresentation::Inline;
	TFunction<void(bool, int32, FName)> PromptAnswer;
	TWeakObjectPtr<UModularPromptWidget> PromptDialog;

	/** The entry that asked, highlighted again as the prompt goes. */
	TWeakObjectPtr<UCommonButtonBase> PromptEntry;

	/** How the designer left the panels, to show them again as they were. */
	ESlateVisibility EntriesVisibility = ESlateVisibility::SelfHitTestInvisible;
	ESlateVisibility PromptPanelVisibility = ESlateVisibility::SelfHitTestInvisible;
	ESlateVisibility PromptBackdropVisibility = ESlateVisibility::Visible;

	FTSTicker::FDelegateHandle PlaceHandle;

#if WITH_EDITORONLY_DATA
	// Replaced by Project Settings > Plugins > Modular UI > Highlight > Always Show Highlight, for every menu at once, with entries showing the
	// highlight with their Highlight Style. Loaded only so a menu that had it on is warned about.
	UPROPERTY()
	bool bKeepEntryHighlighted_DEPRECATED = false;
#endif
};
