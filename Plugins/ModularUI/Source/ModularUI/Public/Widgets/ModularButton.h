#pragma once

#include "CoreMinimal.h"

#include "CommonButtonBase.h"

#include "ModularButtonHold.h"
#include "ModularHighlightHold.h"
#include "ModularUINavigationState.h"

#include "ModularButton.generated.h"

class UImage;
class UModularInputKeyWidget;
class UModularUICursorSubsystem;
class USoundBase;
class UTextBlock;
class UTexture2D;


/** Where a button's icon and label sit in the button, together. */
UENUM(BlueprintType)
enum class EModularButtonJustify : uint8
{
	Left,
	Center,
	Right,
	/** Where the designer has them: the button leaves the row's alignment and the label's justification alone. */
	AsDesigned
};


/**
 * A Common UI button with an icon and a label, such as a row of a menu or a tab. The label takes the text style the button Style has for
 * the button's state: normal, hovered, selected or disabled. While it's its menu's highlight, or selected, the icon takes Lit Icon Color.
 * Put Icon, then Label, in a Horizontal Box, and that Horizontal Box in an Overlay; Justification moves the Horizontal Box within it.
 * Key Widget shows the button's own key, its Triggering Enhanced Input Action. Give it a column of its own, so it never covers the label:
 * an outer Horizontal Box holding that Overlay, filling, then Key Widget at the edge. Context menus and prompts set the label of entries
 * and buttons made from this class, and item menus their keys.
 * The highlight, the one thing lit in a menu, is the focused button, as Modular UI's Is Highlight Shown says, while the game's window is the
 * active one: it shows with Highlight Style, Highlight Sound plays as the player makes it the highlight, and while it's the highlight, its
 * Description shows in the Description Text of the screen it's on, such as what an option of an options menu does. It stays the highlight
 * through a focus change its menu is about to undo, such as a press on a tab or an entry of an action bar, which take no focus: nothing
 * goes out and comes back, and nothing is said or played again (see FModularHighlightHold).
 * For a look a style can't draw, such as a glow that reaches past the button, or a pulse, a widget named Highlight shows only while the
 * button is the highlight, and On Highlight Changed fires as that changes. Both work beside Highlight Style: neither replaces the other.
 * With Requires Hold, it has to be held to be pressed, such as for hold to confirm: Hold Fill shows the hold, and the button's own key holds
 * too, through the Modular UI Hold Subsystem. Buttons without Requires Hold behave as they always did.
 * A button for something the player can't do now, such as an item action that can't run, is locked with Common UI's Set Is Locked, rather than
 * disabled: it can still be the highlight, so its screen can say why, and a press only calls On Lock Clicked. It shows Unavailable Style
 * meanwhile, or Unavailable Highlight Style while it's the highlight.
 */
UCLASS(Abstract)
class MODULARUI_API UModularButton : public UCommonButtonBase
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Modular Button", meta = (AutoCreateRefTerm = "InText"))
	void SetLabelText(const FText& InText);

	UFUNCTION(BlueprintPure, Category = "Modular Button")
	FText GetLabelText() const { return LabelText; }

	/** None hides the icon. */
	UFUNCTION(BlueprintCallable, Category = "Modular Button")
	void SetIconTexture(UTexture2D* InTexture);

	/** What the button does, for the Description Text of the screen it's on. Updates it at once while the button is highlighted. */
	UFUNCTION(BlueprintCallable, Category = "Modular Button", meta = (AutoCreateRefTerm = "InDescription"))
	void SetDescription(const FText& InDescription);

	UFUNCTION(BlueprintPure, Category = "Modular Button")
	FText GetDescription() const { return Description; }

	/** What Hold Fill shows now, from 0 to 1: the hold's progress while the button is held, and full for a moment once a hold completes. */
	UFUNCTION(BlueprintPure, Category = "Modular Button|Hold")
	float GetHoldProgress() const { return Hold.GetProgress(); }

	/** Whether the button is its menu's highlight now, so it shows Highlight Style, as Modular UI's Is Highlight Shown says. */
	UFUNCTION(BlueprintPure, Category = "Modular Button")
	bool IsHighlighted() const { return bHighlighted; }

	/**
	 * Sets the look the button has while it isn't the highlight, its Style, such as one for an option that's the one in use. While it's the
	 * highlight, Highlight Style shows instead, if it has one. Use it rather than Set Style, whose look the highlight would replace.
	 */
	UFUNCTION(BlueprintCallable, Category = "Modular Button")
	void SetBaseStyle(TSubclassOf<UCommonButtonStyle> InStyle);

	/** The look the button has while it isn't the highlight: its Style, or what Set Base Style set since. */
	UFUNCTION(BlueprintPure, Category = "Modular Button")
	TSubclassOf<UCommonButtonStyle> GetBaseStyle() const { return BaseStyle; }

	/**
	 * Whether the button can ever be the highlight. True by default; false for a button that never takes focus, such as a tab, which then
	 * never shows Highlight Style, isn't asked for one, and never takes focus from the pointer.
	 */
	virtual bool CanBeHighlighted() const { return true; }

#if WITH_EDITOR
	virtual void ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, class IWidgetCompilerLog& CompileLog) const override;
	virtual void ValidateCompiledDefaults(class IWidgetCompilerLog& CompileLog) const override;
#endif

protected:
#if WITH_EDITOR
	/**
	 * Whether the designer has a widget that shows the highlight: one named Highlight. Override it for a button that lights a widget of its own
	 * from Native On Highlight Changed, so compiling doesn't say that nothing shows it.
	 */
	virtual bool HasHighlightWidget(const UWidgetTree& BlueprintWidgetTree) const;
#endif

	//~ Begin UUserWidget Interface
	virtual void NativeOnInitialized() override;
	virtual void NativePreConstruct() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeOnFocusChanging(const FWeakWidgetPath& PreviousFocusPath, const FWidgetPath& NewWidgetPath, const FFocusEvent& InFocusEvent) override;
	virtual void NativeOnAddedToFocusPath(const FFocusEvent& InFocusEvent) override;
	virtual void NativeOnRemovedFromFocusPath(const FFocusEvent& InFocusEvent) override;
	//~ End UUserWidget Interface

	//~ Begin UCommonButtonBase Interface
	virtual void NativeOnHovered() override;
	virtual void NativeOnUnhovered() override;
	virtual void NativeOnSelected(bool bBroadcast) override;
	virtual void NativeOnDeselected(bool bBroadcast) override;
	virtual void NativeOnEnabled() override;
	virtual void NativeOnDisabled() override;
	virtual void NativeOnCurrentTextStyleChanged() override;
	virtual void UpdateInputActionWidget() override;
	virtual void UpdateHoldData(ECommonInputType CurrentInputType) override;
	virtual void BindTriggeringInputActionToClick() override;
	virtual void HandleTriggeringActionCommited(bool& bPassthrough) override;
	virtual void HandleTriggeringActionCommited() override;
	virtual void HandleButtonPressed() override;
	virtual void NativeOnActionProgress(float HeldPercent) override;
	virtual void HoldReset() override;
	//~ End UCommonButtonBase Interface

	/**
	 * What Hold Fill shows changed, from 0 to 1: a hold's progress, its drop to 0 when it's let go early, and its emptying Completed Fill Time
	 * after it completed. For anything else that shows the hold, such as a sound that rises with it.
	 */
	UFUNCTION(BlueprintImplementableEvent, Category = "Modular Button|Hold")
	void OnHoldProgress(float Progress);

	/**
	 * The look shown while the button is the highlight: Highlight Style, or Unavailable Highlight Style, if it has one, while it's locked.
	 * Override it to show another for a state of the button's own, and call Refresh Highlight Style as that state changes.
	 */
	virtual TSubclassOf<UCommonButtonStyle> GetHighlightStyleToShow() const;

	/**
	 * Shows Get Highlight Style To Show while the button is the highlight, and otherwise its base style, or Unavailable Style while it's locked,
	 * such as after one of them changed.
	 */
	void RefreshHighlightStyle();

	/** Before On Highlight Changed, for C++ subclasses. */
	virtual void NativeOnHighlightChanged(bool bIsHighlighted) {}

	/**
	 * The button became, or stopped being, its menu's highlight, as Is Highlighted says. For whatever Highlight and Highlight Style can't
	 * show, such as an animation: play it on true and stop it on false. It also fires with false as a button that is the highlight leaves
	 * the screen, so nothing is left playing on a menu that's reused.
	 */
	UFUNCTION(BlueprintImplementableEvent, Category = "Modular Button")
	void OnHighlightChanged(bool bIsHighlighted);

	/**
	 * Shows Icon Texture at the Image Size set on it in the designer, or the size of a Size Box around it, tinted Icon Color, or Lit Icon
	 * Color while the button is the highlight or selected. Without a texture it collapses, with whatever holds it beside the label.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Modular Button", meta = (BindWidgetOptional))
	TObjectPtr<UImage> Icon;

	/** Shows Label Text in the button Style's text style for the button's state. Make it a Common Text, which text styles need. */
	UPROPERTY(BlueprintReadOnly, Category = "Modular Button", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> Label;

	/**
	 * Shows the button's own key, its Triggering Enhanced Input Action, such as an item action's key on its button in an item menu, in a
	 * Modular Input Key Widget of your own, so buttons show keys as the rest of the game does. Collapsed while the button has no such action,
	 * and while it's disabled, unless Display Input Action When Not Interactable is ticked. Its own Show On says which devices it shows the key
	 * for, such as Gamepad on a menu the mouse clicks. Use it instead of Common UI's Input Action Widget, not as well.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Modular Button", meta = (BindWidgetOptional))
	TObjectPtr<UModularInputKeyWidget> KeyWidget;

	/**
	 * Optional. Shown while the button is its menu's highlight, as Is Highlighted says, and hidden otherwise. It's only a switch, and how it
	 * looks is up to you: put in it whatever a style can't draw, such as a glow given a negative padding so it reaches past the button, or
	 * a frame, and animate it from On Highlight Changed. It works beside Highlight Style, and neither replaces the other: the style changes
	 * the button's own background and text, and this widget is drawn where you put it, so use either, or both. Hidden keeps its space, so
	 * nothing moves, and it never takes the pointer. In the designer it shows as you left it. Give it an Image Size smaller than the
	 * button, so it never sizes the button, and a cue beside color, such as an outline, so players who can't tell the colors apart see it.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Modular Button", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> Highlight;

	UPROPERTY(EditAnywhere, Category = "Modular Button")
	TObjectPtr<UTexture2D> IconTexture;

	UPROPERTY(EditAnywhere, Category = "Modular Button")
	FText LabelText;

	UPROPERTY(EditAnywhere, Category = "Modular Button")
	FLinearColor IconColor = FLinearColor::White;

	/**
	 * The icon's tint while the button is its menu's highlight, as Highlight Style shows, or selected, such as the open tab. In Unavailable Style
	 * and Unavailable Highlight Style, it takes the color of their text instead.
	 */
	UPROPERTY(EditAnywhere, Category = "Modular Button")
	FLinearColor LitIconColor = FLinearColor::Black;

	/**
	 * The look used instead of Style while the button is its menu's highlight, the one thing lit in a menu: while it has focus and the player
	 * steps to it with the keys or a gamepad, points at it, or, with Always Show Highlight on (Project Settings > Plugins > Modular UI >
	 * Highlight), whatever put focus on it, such as the menu opening on it. Never while another window has the keyboard. Give it the lit look
	 * in Normal Base and Normal Hovered alike, as the pointer is often on the highlight, and give Style a Normal Hovered equal to its Normal
	 * Base, so a button under a still pointer doesn't look lit without being the highlight. Make the change easy to see, as WCAG 2.4.13 asks:
	 * at least 3:1 contrast between the two looks, over at least a 2-pixel outline around the button or a fill of it. Empty, the button shows
	 * the highlight through a widget named Highlight, if it has one, and otherwise only through Style's hovered look, while the pointer, or
	 * the cursor hidden on it while the keys or a gamepad step, is on it. Needs a Style, the look it goes back to.
	 */
	UPROPERTY(EditAnywhere, Category = "Modular Button")
	TSubclassOf<UCommonButtonStyle> HighlightStyle;

	/**
	 * Played once each time the player makes the button the highlight: the pointer moving onto it, the keys or a gamepad stepping to it, or,
	 * with Always Show Highlight off, the pointer moving back onto it after leaving it for something that takes no highlight, such as a gap,
	 * which put its highlight out. Never as the game puts the highlight there itself, such as as a menu opens on it, as focus comes back to it
	 * after a dialog, or as a menu closing leaves the still pointer on it; and never as the pointer comes back onto it while it's still the
	 * highlight, as with Always Show Highlight on. Use it for the tick of a step, rather than a Hovered sound in Style or Highlight Style,
	 * which Common UI plays each time the cursor enters the button, the cursor hidden on the highlight included.
	 */
	UPROPERTY(EditAnywhere, Category = "Modular Button")
	TObjectPtr<USoundBase> HighlightSound;

	/**
	 * Where the icon and label sit in the button, together. A label that wraps lines up its lines the same way. As Designed leaves both as
	 * they're laid out in the designer.
	 */
	UPROPERTY(EditAnywhere, Category = "Modular Button")
	EModularButtonJustify Justification = EModularButtonJustify::Left;

	/**
	 * What the button does, such as "Adjust mouse and keyboard control settings.", shown in the Description Text of the screen it's on
	 * while the button is the highlight. A button that can't be the highlight, such as a tab, shows it while the pointer is on it and nothing
	 * on the screen is highlighted. Empty leaves Description Text to the rest.
	 */
	UPROPERTY(EditAnywhere, Category = "Modular Button", meta = (MultiLine = true))
	FText Description;

	/**
	 * Used instead of Style while the player can't use the button now, such as a greyed-out look: while it's locked, as Common UI's Locked and
	 * Set Is Locked say. An item menu locks the button of an action that can't run. Its Locked Clicked Sound answers a press, and its text's
	 * color goes to the icon, too. Empty, a locked button looks like any other.
	 */
	UPROPERTY(EditAnywhere, Category = "Modular Button|Unavailable")
	TSubclassOf<UCommonButtonStyle> UnavailableStyle;

	/**
	 * Used instead of Highlight Style while the button is locked and the highlight, such as Unavailable Style's greyed-out look with the
	 * highlight's outline, so the player sees both. Empty uses Highlight Style.
	 */
	UPROPERTY(EditAnywhere, Category = "Modular Button|Unavailable")
	TSubclassOf<UCommonButtonStyle> UnavailableHighlightStyle;

	/**
	 * Shows the hold while the button requires one, such as for hold to confirm: an Image, whose material's Hold Progress Parameter goes from
	 * 0 to 1 as the button is held, or a Progress Bar, whose Percent does. Collapsed while the button doesn't require a hold, so buttons that
	 * never hold look as they did. Letting go early empties it at once, and a completed hold stays full for Completed Fill Time. Lay it over
	 * the button's background and under its content, as the first child of the button's root Overlay, filling it, with an Image Size of 1 x 1
	 * so it never sizes the button.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Modular Button|Hold", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> HoldFill;

	/**
	 * Hold Fill covers the button's whole background, under the button Style's Button Padding, while the icon, label and key stay padded. Its
	 * slot's own Padding still applies, counted from the button's edges, and it follows the Style whenever it changes. Off, it stays inside
	 * Button Padding with the content. Only for a Hold Fill in an Overlay.
	 */
	UPROPERTY(EditAnywhere, Category = "Modular Button|Hold")
	bool bHoldFillCoversPadding = true;

	/** The scalar parameter of Hold Fill's material that follows the hold, from 0 to 1, when Hold Fill is an Image. */
	UPROPERTY(EditAnywhere, Category = "Modular Button|Hold")
	FName HoldProgressParameter = TEXT("Progress");

	/** How long Hold Fill stays full once a hold completes, so the player sees it finish. 0 empties it at once. */
	UPROPERTY(EditAnywhere, Category = "Modular Button|Hold", meta = (ClampMin = "0", Units = "s"))
	float CompletedFillTime = 0.25f;

private:
	/** Presses the button once its key's hold completed, which Common UI only allows with a hold complete. */
	void PressAfterKeyHold();

	/** Fits Hold Fill to the button Style's Button Padding, as Hold Fill Covers Padding says. */
	void FitHoldFill();

	/** Tells the screen it's on that it's highlighted, or isn't any more, for its Description Text. */
	void SetHighlightedForDescription(bool bInHighlighted);

	/**
	 * For a button that can't be the highlight, such as a tab: says what it does in the screen's Description Text while the pointer is on it
	 * and nothing on the screen shows the highlight, so the line describes the highlight whenever there is one. With bDescriptionChanged, it
	 * says the new Description at once while it's saying the last one.
	 */
	void RefreshHoverDescription(bool bDescriptionChanged = false);

	/**
	 * Works out again whether the button is the highlight, as Modular UI's highlight rule says, from its own focus and hover, as Slate tells a
	 * button of a focus change before it records it, and shows it.
	 */
	void RefreshHighlight();

	/** Shows Highlight while the button is the highlight, and hides it otherwise. */
	void RefreshHighlightWidget();

	/** Tells C++ subclasses, then Blueprint, that the button became or stopped being the highlight. */
	void ReportHighlightChanged();

	/**
	 * Refresh Highlight Style's work. With bAdoptStyleSetElsewhere, a style shown now that's neither the base look nor the one shown in its place,
	 * such as one set with Set Style, becomes the base look first; Set Base Style passes false, as the look shown then is the last base look.
	 */
	void ApplyHighlightStyle(bool bAdoptStyleSetElsewhere);

	void HandleNavigationInputChanged(EModularNavigationInput NavigationInput);
	void HandleGameWindowActiveChanged(bool bActive);

	/** Shows the button's own key in Key Widget while the button can be pressed, or nothing. */
	void RefreshKeyWidget();

	void RefreshIconColor();
	void ApplyTextStyle();
	void ApplyJustification();


	/** The widget beside the label that holds the icon, such as a Size Box around it, or the icon itself. */
	UWidget* FindIconInRow() const;

	/** The look while it isn't the highlight: Style as the button was made, or what Set Base Style set since. */
	UPROPERTY(Transient)
	TSubclassOf<UCommonButtonStyle> BaseStyle;

	/**
	 * The look the button last took in place of its base look, as the highlight or while locked, so it's never mistaken for a style set some other
	 * way. None while it shows its base look.
	 */
	UPROPERTY(Transient)
	TSubclassOf<UCommonButtonStyle> ShownInstead;

	// What the highlight rule reads: focus on the button or inside it, and the pointer on it. Focus still counts while Highlight Hold keeps
	// it through a focus change the button's menu is about to undo.
	bool bInFocusPath = false;
	bool bHovered = false;

	/** The button is the highlight. */
	bool bHighlighted = false;

	/** It's shown as locked, as Common UI's Locked last said. */
	bool bShownLocked = false;

	/** A button that can't be the highlight says what it does in the screen's Description Text, as the pointer is on it. */
	bool bDescribingOnHover = false;

	/** The player's navigation input, and whether their game window is the active one, watched while the button is constructed. */
	FDelegateHandle NavigationInputHandle;
	FDelegateHandle GameWindowHandle;
	TWeakObjectPtr<UModularUICursorSubsystem> WatchedCursor;

	FModularButtonHold Hold;

	/** Keeps the highlight lit through a focus change the button's menu is about to undo, such as a press on a tab. */
	FModularHighlightHold HighlightHold;
};
