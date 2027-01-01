#pragma once

#include "CoreMinimal.h"

#include "CommonActivatableWidget.h"
#include "Containers/Ticker.h"
#include "Input/CommonUIInputTypes.h"
#include "Input/UIActionBindingHandle.h"

#include "ModularUIFocus.h"
#include "ModularUINavigationState.h"
#include "ModularUIReveal.h"
#include "ModularUITransition.h"

#include "ModularActivatableWidget.generated.h"

class FModularUIClosingPicture;
class FModularUIInputGuard;
class FWeakWidgetPath;
class FWidgetPath;
class SWidget;
class UCommonActivatableWidgetContainerBase;
class UCommonAnimatedSwitcher;
class UCommonUIActionRouterBase;
class UInputAction;
class UModularTabListWidget;
class UModularUICursorSubsystem;
class USoundBase;
class UTextBlock;
class UWidgetAnimation;
struct FFocusEvent;
struct FKeyEvent;
struct FPointerEvent;
struct FUIInputConfig;


/** Whether input reaches the game, the UI or both while a widget is active. */
UENUM(BlueprintType)
enum class EModularUIInputMode : uint8
{
	/** Leaves the input mode to whatever else is active, such as the screen under this one. */
	Default,
	/** The game and the UI both get input, such as a HUD the player plays through, or a screen the player can keep walking with. */
	GameAndMenu,
	/** Only the game gets input. */
	Game,
	/** Only the UI gets input, and the cursor shows, such as a menu. */
	Menu
};


/**
 * The base for screens, menus and popups: an activatable widget that sets the input mode while it's active, comes in and goes with
 * transitions, and can pause the game while it's open.
 * As it opens, Open Reveal brings its parts in one after another, such as a panel, then its title, then its text, and an animation named
 * OpenAnimation plays. Close Widget sends the parts back out and plays CloseAnimation, or OpenAnimation backwards. Back, and Close Input
 * Actions, close it the same way. Use Close Widget rather than Deactivate Widget, so the close plays.
 * That close is only a picture: as it starts, the widget is deactivated, so the world goes on, and the input, the focus and the pointer go to
 * what's under it at once, and no press waits for a fade. What still shows keeps its highlight and its description, and takes nothing. On
 * Closed says that nothing of it shows any more. Opened again before that, it turns round and comes back in.
 * Every key it binds is an Enhanced Input action players can rebind (see ModularUIInput.h). Accept stays Common UI's: Confirm Display Name
 * only says what it does here. On a widget that handles Back, the project's Extra Back Keys go Back too.
 * Transitions are for motion that depends on where and how the widget opened, or that many widgets share; widget animations are for
 * anything else, such as colors, materials and glows. Both play together, and a close shows until the later one ends.
 * Description Text, the line along the bottom of a console menu, says what the player can do now: what the highlighted option of a menu
 * open over this one does, what to do in a mode the widget is in, such as "Select an item to combine with.", or what the highlighted
 * button does. It never says what a thing is: that belongs in a details panel. With nothing to say, it's empty.
 * The highlight, the one thing lit, is the widget with keyboard and gamepad focus, as Modular UI's Is Highlight Shown says. While the player
 * points with the mouse, the button the pointer moves onto takes focus, so Accept and the keys act on and go on from what the player sees.
 * It remembers where focus was on it: as a dialog over it closes, or a screen pushed over it on its own layer goes, focus comes back there.
 * While the player points, what the still pointer is on, as Find Pointer Target finds it, then takes focus from there, without a sound, with
 * either Always Show Highlight setting.
 * Covered on its own layer, it's only put aside, not closed: it keeps the world paused, plays no sound, and comes back without its opening.
 * As a menu opens, no press reaches what's under it any more, even before Common UI gives the menu the input, a frame or two later. And the
 * second click of a double-click never presses anything on it as it opens, nor on what's under it as it closes.
 * For a widget with pages, such as an options menu, name a Modular Page Switcher Pages and a Modular Tab List TabList: it links the two.
 */
UCLASS(Abstract, Blueprintable)
class MODULARUI_API UModularActivatableWidget : public UCommonActivatableWidget
{
	GENERATED_BODY()

public:
	UModularActivatableWidget(const FObjectInitializer& ObjectInitializer);

	//~ Begin UObject Interface
	virtual void PostLoad() override;
	//~ End UObject Interface

	//~ Begin UCommonActivatableWidget Interface
	virtual TOptional<FUIInputConfig> GetDesiredInputConfig() const override;
	//~ End UCommonActivatableWidget Interface

#if WITH_EDITOR
	virtual void ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, class IWidgetCompilerLog& CompileLog) const override;
	virtual void ValidateCompiledDefaults(class IWidgetCompilerLog& CompileLog) const override;
#endif

	/**
	 * Closes it, with its close transition and animation. What's under it has the input at once, while they play. On Closed says when they have
	 * ended.
	 */
	UFUNCTION(BlueprintCallable, Category = "Modular UI")
	void CloseWidget();

	/**
	 * Close Widget, then After Close once nothing of it shows any more: as its close transition and animation end, or sooner should the close be
	 * cut short, such as with Close Widget Now, or as it opens again. Nothing runs unless it's open, nor should its level go first, such as as
	 * another one loads. With bPlayCloseSound false, Close Sound doesn't play, such as for a menu another menu may replace at once, whose Open
	 * Sound is the only sound then: play Close Sound yourself should nothing replace it.
	 */
	void CloseWidgetThen(TFunction<void()>&& AfterClose, bool bPlayCloseSound = true);

	/** Closes it at once, without its close transition or animation, or takes away what still shows of a close. */
	UFUNCTION(BlueprintCallable, Category = "Modular UI")
	void CloseWidgetNow();

	/** It has closed, and its close transition or animation still shows. It isn't activated any more, and takes no input. */
	UFUNCTION(BlueprintPure, Category = "Modular UI")
	bool IsClosing() const { return bClosing; }

	/**
	 * Gives Target focus once it's drawn and can take it, such as a cell on a page a tab switcher is still bringing in, or a button a menu
	 * has only just shown. Gives up after a second, and when this closes.
	 */
	UFUNCTION(BlueprintCallable, Category = "Modular UI|Focus")
	void FocusWhenDrawn(UWidget* Target);

	/**
	 * Whether Keep Focus is on, so it keeps keyboard and gamepad focus on itself while it's open. With Always Show Highlight on (Project
	 * Settings > Plugins > Modular UI > Highlight), every menu keeps its focus that way, whatever this says.
	 */
	UFUNCTION(BlueprintPure, Category = "Modular UI|Focus")
	bool KeepsFocus() const { return bKeepFocus; }

	/**
	 * Whether it takes back focus it loses now: Keep Focus is on, or Always Show Highlight is (Project Settings > Plugins > Modular UI >
	 * Highlight); its Input Config is Menu or Default; it's open and taking input; only the UI takes input; and no open Modular Activatable
	 * Widget around it takes input, which keeps focus for both.
	 */
	bool ShouldKeepFocusNow() const;

	/**
	 * Whether it would take focus back from where a focus change is putting it, at the end of New Focus Path: it takes back focus it loses
	 * now, as Should Keep Focus Now says, and focus there is lost to it, as on nothing, the game viewport, this widget itself or a widget
	 * under it. For a widget on it asking from its own focus events, where Slate hasn't recorded the new focus yet, whether focus is about
	 * to come back, such as to keep its highlight lit meanwhile. See FModularHighlightHold.
	 */
	bool TakesFocusBackFrom(const FWidgetPath& NewFocusPath) const;

	/**
	 * Whether it's giving focus back now: a check of where focus went, focus going back to where it was, or the still pointer taking the
	 * highlight after it, is still waiting to run. All three run from the core ticker, and none waits longer than Page Drawn Timeout.
	 */
	bool IsReturningFocus() const;

	/**
	 * Takes back focus it has lost now, rather than at the end of the frame, if it keeps its focus, such as before a key is pressed for the
	 * player on what's highlighted, right after a click that took focus off it. False when it had nothing to take back.
	 */
	bool TakeFocusBackNow() const;

	/**
	 * Whether it takes input now, as Common UI routes it: one of the bindings it made is among its player's active ones, so nothing modal is
	 * open over it. Every Modular Activatable Widget binds something for this, a hidden Accept that lets Accept through, unless it binds
	 * Confirm, shows every action it binds with Display in Action Bar, or a subclass binds Accept in its place, with Set Presence Binding
	 * Bound. Any binding it made counts, so it stays right whichever Accept is bound.
	 */
	bool IsTakingInput() const;

	/**
	 * The Modular UI Subsystem pushed it onto Layer, so it can tell being covered there, by a widget pushed over it, from being closed. Called
	 * by the subsystem as it pushes it, before it opens.
	 */
	void SetPushedLayer(UCommonActivatableWidgetContainerBase* Layer);

	/**
	 * Whether a widget pushed over it on its own layer covers it now: it's put aside rather than closed, so it keeps its pause request and
	 * where focus was on it, and comes back as it was, with no sound and without its opening, as that widget goes.
	 */
	bool IsCovered() const { return bCovered; }

	/** What the arrow keys and a gamepad's directions do at its edges, as Navigation Edge says. */
	EModularNavigationEdge GetNavigationEdge() const { return NavigationEdge; }

	/**
	 * Where focus goes on this widget as it takes input: to the widget on it that had focus last, while that can still take it and focus is
	 * somewhere else, such as as a dialog over this widget closes; otherwise where its Blueprint starts it, as Get Blueprint Focus Target says.
	 * So focus comes back to where it was rather than to the start: Common UI's own focus lands there, and nothing else is lit first. Asked
	 * while focus is on this widget already, it answers with the Blueprint's start, such as for a Blueprint that refreshes focus as it changes
	 * what it shows. A widget with a start of its own overrides it, and asks Get Blueprint Focus Target first for what the Blueprint says.
	 */
	virtual UWidget* FindFocusTarget() const;

	/**
	 * Where focus goes as Page shows, a page of a Modular Tab List on this widget. By default nothing, which leaves it to the tab list: back
	 * where focus was on the page, or the tab's Focus Widget. Override it for a widget that keeps where it was on a page itself, such as an
	 * inventory screen's highlighted cell, so the tab list and the widget give focus back to the same place.
	 */
	virtual UWidget* GetPageFocusTarget(const UWidget& Page) const { return nullptr; }

	/**
	 * Starts on Page, which a Modular Tab List on this widget has just changed to, when nothing else says where focus goes on it: on the page's
	 * first control, as a menu without a start of its own does. A page without one leaves focus on what's lit beside the pages, or else gives
	 * it to the first control this widget still shows, or to this widget itself, so no press reaches the page that was left. Focus stays where
	 * it is under a dialog, which gives it back as it closes, and with the game on a widget the game takes input through too.
	 */
	void StartOnPage(UWidget& Page);

	/** The description line stops saying what the widget lit last does once that isn't drawn any more, such as on a page that was left. */
	void ForgetHiddenHighlight();

	/**
	 * For a widget on this one that answers navigation itself, such as a grid cell, from its own Native On Navigation: answers the first press,
	 * the first arrow key, Tab or gamepad direction after the player pointed with the mouse, as Project Settings > Plugins > Modular UI >
	 * Highlight > First Press Shows Highlight says. True with Out Reply when the press only shows the highlight, on Find First Press Target,
	 * and false to navigate as usual, such as where the highlight already shows. From is the widget asking, focus being on it. This widget's
	 * own navigation asks it too.
	 */
	bool ShowHighlightForFirstPress(const UWidget* From, FNavigationReply& OutReply);

	/**
	 * A mouse press during a drag and drop with the mouse, of a button other than the drag's own, at a position on this widget: whether it
	 * used it. Slate passes no press to any widget during a drag, so the Modular UI Cursor Subsystem offers each to the Modular Activatable
	 * Widgets under the pointer that take input, the innermost first, until one uses it. Only while it's open and taking input; then Native On
	 * Press During Drag answers.
	 */
	bool HandlePressDuringDrag(const FPointerEvent& Press);

	// Description
	/**
	 * Says Description in Description Text instead of what's highlighted, such as what to do in a mode the widget is in, "Select an item
	 * to combine with.", until Show Description is called again. Empty goes back to what's highlighted. Show Description From for this
	 * widget.
	 */
	UFUNCTION(BlueprintCallable, Category = "Modular UI|Description", meta = (AutoCreateRefTerm = "Description"))
	void ShowDescription(const FText& Description);

	/**
	 * Says Description in Description Text on Source's behalf, such as a menu open over this widget saying what its highlighted option
	 * does, along the bottom of the screen as console menus say it. It stays until Source says something else, or Clear Description From.
	 * The source that started saying something last comes first, and as it stops, the one before it shows again, so a menu closing never
	 * clears what a newer one says. Empty is Clear Description From. Context menus do this themselves, with Show Description On Screen.
	 */
	UFUNCTION(BlueprintCallable, Category = "Modular UI|Description", meta = (AutoCreateRefTerm = "Description"))
	void ShowDescriptionFrom(const UObject* Source, const FText& Description);

	/** Source stops saying anything in Description Text, such as a menu as it starts to close. */
	UFUNCTION(BlueprintCallable, Category = "Modular UI|Description")
	void ClearDescriptionFrom(const UObject* Source);

	/** What Description Text says now. */
	UFUNCTION(BlueprintPure, Category = "Modular UI|Description")
	FText GetShownDescription() const { return ShownDescription; }

	/** Works out again what Description Text says, such as after what it describes changed. */
	UFUNCTION(BlueprintCallable, Category = "Modular UI|Description")
	void RefreshDescription();

	/**
	 * A widget inside this one shows the highlight, as Modular UI's Is Highlight Shown says. Description Text says what it does from now on,
	 * by Get Description Of, until something else is highlighted, or with Always Show Highlight off (Project Settings > Plugins > Modular UI >
	 * Highlight), until it isn't. Modular Buttons with a Description call it for themselves; call it for widgets of your own.
	 */
	UFUNCTION(BlueprintCallable, Category = "Modular UI|Description")
	void HighlightForDescription(UWidget* Widget);

	/** The widget doesn't show the highlight any more: focus left it, or with Always Show Highlight off, the pointer did. */
	UFUNCTION(BlueprintCallable, Category = "Modular UI|Description")
	void UnhighlightForDescription(UWidget* Widget);

	/**
	 * Describes what's highlighted with Description, for something highlighted that isn't a widget of its own, such as an entry a menu
	 * lists. Source tells it apart, for Clear Highlighted Description. Empty describes nothing, so Default Description shows: call it
	 * so for something that says nothing, such as an item under the cursor, so the last button's description isn't kept for it.
	 */
	void SetHighlightedDescription(const FText& Description, const UObject* Source);

	/**
	 * Source's highlight ended. Its description goes, unless Always Show Highlight keeps it until something else is highlighted; with
	 * bEvenIfKept it goes either way, such as once what it describes is no longer on screen.
	 */
	void ClearHighlightedDescription(const UObject* Source, bool bEvenIfKept = false);

	/** Whether it has somewhere to show a description: Description Text or Description Panel. */
	bool HasDescriptionLine() const;

protected:
	//~ Begin UUserWidget Interface
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual FReply NativeOnPreviewMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDoubleClick(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FNavigationReply NativeOnNavigation(const FGeometry& MyGeometry, const FNavigationEvent& InNavigationEvent, const FNavigationReply& InDefaultReply) override;
	//~ End UUserWidget Interface

	//~ Begin UCommonActivatableWidget Interface
	virtual void NativeOnActivated() override;
	virtual void NativeOnDeactivated() override;
	virtual bool NativeOnHandleBackAction() override;

	/**
	 * What Common UI is told as it asks with Get Desired Focus Target where to give focus: Find Focus Target, which is the one to override. As
	 * the player changes input method, such as as they pick up a gamepad, Common UI asks as if the widget had just opened: then what has focus
	 * keeps it, so what's lit stays lit.
	 */
	virtual UWidget* NativeGetDesiredFocusTarget() const override final;
	//~ End UCommonActivatableWidget Interface

	/**
	 * Where its Blueprint starts focus, with the Get Desired Focus Target function, or null when the Blueprint doesn't say. Never where focus
	 * was last, which Find Focus Target puts first.
	 */
	UWidget* GetBlueprintFocusTarget() const;

	/** Before On Close Started, for C++ subclasses, such as to stop saying something on another screen. It's still open. */
	virtual void NativeOnCloseStarted() {}

	/**
	 * Before On Closed, for C++ subclasses: nothing of it shows any more, so what shows on it can be put back to how it starts. Once for each
	 * close, however it closed: as its close transition and animation end, at once when it closed without them, or as it opens again before they
	 * end. A page of a screen that closes shows for as long as the screen does, so it comes just before the screen's. Not as a widget pushed
	 * over it on its layer covers it. What doesn't show, such as the listeners it unbinds, belongs in Native On Deactivated, as the close starts.
	 */
	virtual void NativeOnClosed() {}

	/**
	 * Binds Accept, only to show Confirm Display Name beside Accept's key in action bars: Accept itself still goes to the focused button.
	 * Override to bind it yourself, such as to click whatever the mouse is over.
	 */
	virtual void RegisterConfirmAction();

	/**
	 * For a subclass that binds Accept itself, such as to click whatever the mouse is over: false lets go of the hidden Accept the widget binds
	 * for Is Taking Input, as Common UI refuses a second binding of one action on one widget, and true binds it again. Let go of it just
	 * before binding your own Accept, and bind it again just after unbinding yours: meanwhile Is Taking Input counts your Accept, as it counts
	 * any binding the widget made. While it's let go, nothing binds it again, so letting go of it in Register Confirm Action, which runs first,
	 * starts the widget without it.
	 */
	void SetPresenceBindingBound(bool bBound);

	/**
	 * Binds an input action, run while this is active, and shown in action bars by its Description with bDisplayInActionBar. With a Hold
	 * trigger on it, it runs once its key has been held for the trigger's Hold Time Threshold, and meanwhile the action bar shows the
	 * progress. Nothing is bound for a null action. Unregister the handle to unbind it.
	 */
	FUIActionBindingHandle RegisterInputAction(const UInputAction* InputAction, bool bShouldDisplayInActionBar, const FSimpleDelegate& OnExecuteAction);

	/**
	 * Adds parts of its own to the reveal, after Open Reveal's, such as a menu's panel that slides out of whatever it opened beside. Called
	 * once, as it's initialized.
	 */
	virtual void AddRevealParts(FModularUIReveal& InReveal) {}

	/** Where the reveal's transitions coming From Origin come from, such as away from what a menu opened beside. See the reveal's Set Origin. */
	void SetTransitionOrigin(const FVector2D& Away, const FVector2D& Corner);

	/** Calls Callback once Target is drawn, while this is still open, giving up after Timeout seconds. A new call replaces the last. */
	void CallWhenDrawn(UWidget* Target, TFunction<void(UWidget&)>&& Callback, float Timeout = 1.0f);

	/** Close Widget was called: the close transition and animation start. It's still open here, and is deactivated right after. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Modular UI")
	void OnCloseStarted();

	/**
	 * Nothing of it shows any more, once for each close, however it closed. Put what shows on it back to how it starts here, rather than in On
	 * Deactivated, which comes as the close starts, while the widget still shows. Not as a widget pushed over it on its layer covers it.
	 */
	UFUNCTION(BlueprintImplementableEvent, Category = "Modular UI")
	void OnClosed();

	/**
	 * What a highlighted widget does, for Description Text: a Modular Button's Description. Override it for widgets of your own, such as a
	 * menu's entries.
	 */
	virtual FText GetDescriptionOf(const UWidget& Widget) const;

	/**
	 * What the widget asks of the player now, such as "Select an area to place this item." while one is held, said in Description Text
	 * ahead of what's highlighted, though after what Show Description and menus over it say. Empty, the default, lets what's highlighted
	 * be described. Call Refresh Description as it changes.
	 */
	virtual FText GetHint() const { return FText::GetEmpty(); }

	/** What Description Text says changed, before On Description Changed, for C++ subclasses. */
	virtual void NativeOnDescriptionChanged(const FText& Description) {}

	/** What Description Text says changed, such as to animate it. After Description Text shows it. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Modular UI|Description")
	void OnDescriptionChanged(const FText& Description);

	// Highlight
	/**
	 * The widget on this one that the pointer is on and that takes the highlight, focus, as the pointer moves onto it while the player points,
	 * or null for none, such as over a gap. By default, the deepest enabled Common UI button under the pointer, so pointing never gives focus
	 * to a text box or a slider. Override it for widgets that map the pointer themselves, such as a grid whose gaps belong to the cells beside
	 * them. It's asked for the still pointer too, with no distance moved, once a menu or dialog over this one closes while the player points
	 * (the Modular UI Cursor Subsystem's Move Highlight To Still Pointer).
	 */
	virtual UWidget* FindPointerTarget(const FPointerEvent& MouseEvent) const;

	/**
	 * Where the highlight is, for a first press, and for a press while focus is on this widget itself, rather than on anything on it: by
	 * default the focused widget on it, such as the button the pointer last moved onto, or else Get Focus Return Target. Override it for a
	 * widget that keeps its highlight somewhere of its own.
	 */
	virtual UWidget* FindFirstPressTarget() const;

	/**
	 * Where focus goes back to: as a dialog over this widget closes, as a widget pushed over it on its layer goes, when it takes back focus it
	 * lost, and for a press while focus is on the widget itself. By default the widget on it that had focus last, while it's still drawn,
	 * shown and enabled; else Find Focus Target; else, for a widget whose Input Config is Menu, its first control in designer order, such as a
	 * button or a slider, looking inside the user widgets on it too. Override it for a widget that keeps where it was some other way, such as a
	 * grid's highlighted cell. Common UI's own focus, as this widget takes input again, goes to the same place, as Find Focus Target says.
	 */
	virtual UWidget* GetFocusReturnTarget() const;

	/** Forgets where focus was on it, so it starts afresh: as it closes, or as what was lit stands for something else now, such as an answer. */
	void ForgetFocus();

	/**
	 * A left double-click on this widget in the half second after it opened, usually the second click of the click that opened it, which is
	 * kept from everything on it so it presses nothing there, such as an answer of a dialog opened under the cursor. Override it to use it,
	 * such as to pass it on to what the widget opened for; by default it's dropped.
	 */
	virtual void NativeOnOpeningDoubleClick(const FPointerEvent& MouseEvent) {}

	/**
	 * Whether a mouse press, or double-click, at Mouse Event's position is kept from what's on this widget now. Override it to keep presses from a
	 * part of it for a while, such as a prompt's answers until the pointer moves. False by default.
	 */
	virtual bool KeepsPressFromContent(const FPointerEvent& MouseEvent) const { return false; }

	/**
	 * For a mouse press this widget answers: Reply, or, while it keeps its focus, as Should Keep Focus Now says, a reply that keeps focus
	 * where it is. Slate gives a press's focus, when the reply that ends it asks for none, to the deepest widget under the pointer that takes
	 * focus, which on a menu is usually the game viewport, and the highlight would go out until Keep Focus brings it back. So for this
	 * player's press, answered without setting or clearing focus, while focus is on something on this widget, focus is kept when Slate would
	 * give it to this widget itself or to something outside it; one inside it that takes focus, such as a focusable list or scroll box, still
	 * takes it. The reply keeping focus is handled, as Slate reads a focus request only from the reply that ends a press. Native On Mouse
	 * Button Down uses it; call it in a subclass that answers presses itself, once it has. A press that closed the widget leaves focus where it
	 * is too, until Common UI gives it to what's under the widget, at the end of the frame, so nothing else lights up in between.
	 */
	FReply KeepFocusThroughPress(const FReply& Reply, const FPointerEvent& Press) const;

	/**
	 * A mouse press during a drag and drop with the mouse, of a button other than the drag's own, offered by Handle Press During Drag while
	 * it's open and taking input: true when it used it, and the press goes no further. The press's release doesn't end the drag either way. By
	 * default, one of the project's Extra Back Keys goes Back, as it would without a drag, if this widget handles Back. Override it to give
	 * other buttons a use during a drag, such as putting what's dragged back; call the base's for Extra Back Keys.
	 */
	virtual bool NativeOnPressDuringDrag(const FPointerEvent& Press);

	/**
	 * As it's deactivated, whether that's because a widget was pushed over it on the layer the Modular UI Subsystem pushed it onto, rather than
	 * because it closed: it's in that stack's list with another widget after it. Ask it from Native On Deactivated before calling the base's,
	 * such as to keep what should still be there as the widget shows again; the base then reports it with Is Covered.
	 */
	bool IsCoveredOnLayer() const;

	/**
	 * Whether the player saw the highlight on Widget while pointing with the mouse, so a first press moves on from it and Accept acts on it:
	 * Always Show Highlight is on, or the pointer is on Widget. By default, the pointer is on it while it's hovered; override it for a widget
	 * that maps the pointer itself.
	 */
	virtual bool IsHighlightShownOn(const UWidget& Widget) const;

	/** The player started pointing with the mouse, or stepping with the keys or a gamepad, while this is active. */
	virtual void NativeOnNavigationInputChanged(EModularNavigationInput NavigationInput) {}

	/**
	 * The player's game window became the active one again, or another window took the keyboard, such as another application's, while this
	 * is active. No menu shows the highlight while the game's window isn't the active one, as Modular UI's Is Highlight Shown says.
	 */
	virtual void NativeOnGameWindowActiveChanged(bool bActive) {}

	/** The gamepad the player uses was disconnected, while this is active, as the Modular UI Cursor Subsystem's On Gamepad Disconnected says. */
	virtual void NativeOnGamepadDisconnected() {}

	// Input
	/** Whether input reaches the game, the UI or both while this is active. Default leaves it to whatever else is active. */
	UPROPERTY(EditDefaultsOnly, Category = "Modular UI|Input")
	EModularUIInputMode InputConfig = EModularUIInputMode::Default;

	/**
	 * How the mouse behaves while the game gets input, with Input Config Game or Game And Menu. Capture Permanently hides the cursor and keeps
	 * the mouse for play, as a HUD the player plays through needs; use No Capture for a widget the player points at, whose buttons the mouse
	 * couldn't reach otherwise.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Modular UI|Input", meta = (EditCondition = "InputConfig == EModularUIInputMode::Game || InputConfig == EModularUIInputMode::GameAndMenu", EditConditionHides))
	EMouseCaptureMode GameMouseCaptureMode = EMouseCaptureMode::CapturePermanently;

	/**
	 * What Accept does here, such as Select, shown in action bars beside Accept's key. Accept is Common UI's, set once in the project's Common
	 * UI Input Data, so there's no key to set here. Empty shows nothing.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Modular UI|Input")
	FText ConfirmDisplayName;

	/**
	 * Input actions that close this as Back does, such as the key that opened it, so the same key toggles it: I for an inventory, or M for a
	 * map. Shown in action bars only with Show Close Input Actions. One on the left, right or middle mouse button never runs while a menu with
	 * Input Config Menu is open, as Common UI then passes only the mouse's thumb buttons on as keys, so those work. To close with the right
	 * mouse button, add it to the project's Extra Back Keys (Project Settings > Plugins > Modular UI > Input) instead.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Modular UI|Input")
	TArray<TObjectPtr<const UInputAction>> CloseInputActions;

	/**
	 * Close Input Actions show in action bars too, each by its Description beside its key, such as Resume beside the gamepad's Start on a
	 * pause menu. Off, they work without showing, as for a key that opened the screen. The project's Extra Back Keys never show in action
	 * bars, whatever this says.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Modular UI|Input")
	bool bShowCloseInputActions = false;

	/**
	 * While it's on top and only the UI takes input, keyboard and gamepad focus stays on it, so the arrow keys, Tab and the gamepad always
	 * reach something: when focus is lost to nothing, to the game viewport, to this widget itself rather than anything on it, or to a widget
	 * under it, such as after a click on a tab, which takes no focus, focus goes back where it was on it, as Get Focus Return Target says,
	 * once that's drawn. A press on it that nothing uses, such as on its empty space or a gap, leaves focus where it is. Focus that something
	 * else takes, such as a dialog over it, or another window, such as the editor's, is left there; while the game plays in the editor, focus
	 * lost to nothing comes back only while the cursor is over the game. It doesn't move the mouse's hover. Only for Input Config Menu, or
	 * Default over a menu. It matters only while Always Show Highlight is off (Project Settings > Plugins > Modular UI > Highlight): with it
	 * on, every menu keeps its focus this way, so one highlight always shows. Off, focus stays wherever Slate and Common UI leave it.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Modular UI|Navigation", meta = (EditCondition = "InputConfig == EModularUIInputMode::Menu || InputConfig == EModularUIInputMode::Default", EditConditionHides))
	bool bKeepFocus = true;

	/**
	 * What the arrow keys, Tab, Shift+Tab and a gamepad's directions do at its edges, so focus stays on it while it's open: Stop, the default,
	 * keeps focus on it, Wrap goes round to the far side, such as from a menu's last entry to its first, and Leave lets focus go to whatever is
	 * beside it. Use Leave on a widget placed inside another, such as a page of a screen, so the keys can reach the rest of that screen.
	 * Navigation set in the designer on the widgets inside it, and on its root, stands.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Modular UI|Navigation")
	EModularNavigationEdge NavigationEdge = EModularNavigationEdge::Stop;

	/** Whether Confirm has anything to show: a Confirm Display Name, and an Accept in the project's Common UI Input Data. */
	bool HasConfirmAction() const;

	/** Binding arguments for Confirm: Common UI's Accept, named Confirm Display Name. */
	FBindUIActionArgs MakeConfirmBindArgs(bool bShouldDisplayInActionBar, const FSimpleDelegate& OnExecuteAction) const;

	// Pause
	/** The world stops while this is open. It starts again as this closes, while the close still shows. */
	UPROPERTY(EditDefaultsOnly, Category = "Modular UI|Pause")
	bool bPauseGame = false;

	// Transition
	/**
	 * The parts that come in as this opens, each once its own Delay has passed, such as a panel, then its title, then its text. Each names
	 * a widget in the designer. Leave their render opacity and render transform to the reveal.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Modular UI|Transition", meta = (TitleProperty = "Widget"))
	TArray<FModularUIRevealStep> OpenReveal;

	/**
	 * Closing sends the parts back the way they came, all at once, from wherever they got to, and plays OpenAnimation backwards unless
	 * there's a CloseAnimation. Off, the parts all go with Close Transition, and only a CloseAnimation plays, never OpenAnimation backwards.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Modular UI|Transition")
	bool bCloseReversesOpen = true;

	/**
	 * How the parts all go as this closes, from however they look then, such as a quick fade. It plays only on the reveal's parts, Open
	 * Reveal's and any a subclass adds, so it does nothing on a widget without them; widget animations go with CloseAnimation. Shown while
	 * Close Reverses Open is off.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Modular UI|Transition", meta = (EditCondition = "!bCloseReversesOpen", EditConditionHides))
	FModularUITransition CloseTransition;

	/** Played as this opens, along with the reveal. Name an animation OpenAnimation to use one. */
	UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
	TObjectPtr<UWidgetAnimation> OpenAnimation;

	/** Played as this closes with Close Widget, along with its close transition. Name an animation CloseAnimation to use one. */
	UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
	TObjectPtr<UWidgetAnimation> CloseAnimation;

	// Sound
	/** Played as it opens; not as it shows again once a widget pushed over it on its layer goes, as it was only covered. */
	UPROPERTY(EditDefaultsOnly, Category = "Modular UI|Sound")
	TObjectPtr<USoundBase> OpenSound;

	/** Played as the close starts, however it closes; not as a widget pushed over it on its layer covers it, as it isn't closing. */
	UPROPERTY(EditDefaultsOnly, Category = "Modular UI|Sound")
	TObjectPtr<USoundBase> CloseSound;

	// Pages
	/** A tab for each page of Pages, in the same order. It's linked to them just before Event Construct, unless something linked it already. */
	UPROPERTY(BlueprintReadOnly, Category = "Modular UI|Pages", meta = (BindWidgetOptional))
	TObjectPtr<UModularTabListWidget> TabList;

	/** Its pages, such as Audio, Video and Controls. Best a Modular Page Switcher, which brings each page in with a quick transition. */
	UPROPERTY(BlueprintReadOnly, Category = "Modular UI|Pages", meta = (BindWidgetOptional))
	TObjectPtr<UCommonAnimatedSwitcher> Pages;

	// Description
	/**
	 * The line along the bottom of a console menu, saying what the player can do now: what a menu open over this one, or Show Description,
	 * says, the newest first, such as "Use the item." for a highlighted option; else what this widget asks, Get Hint, such as where to put
	 * a held item; else what the highlighted button does, such as "Adjust mouse and keyboard control settings."; else Default Description.
	 * Never what a thing is, such as an item's description: that goes in a details panel.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Modular UI|Description", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> DescriptionText;

	/** Shown while there's a description, and hidden, not collapsed, while there isn't, so nothing around it moves. Put Description Text inside it. */
	UPROPERTY(BlueprintReadOnly, Category = "Modular UI|Description", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> DescriptionPanel;

	/**
	 * What Description Text says while nothing else does, such as what the screen is for. Empty, as an inventory's line is while the
	 * player browses it, hides Description Panel then. With Always Show Highlight off, it shows while the pointer is over nothing.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Modular UI|Description", meta = (MultiLine = true))
	FText DefaultDescription;

private:
	friend class FModularUIInputGuard;

	void SetPauseRequested(bool bRequested);

	/**
	 * Binds a hidden Accept that lets Accept through, so Is Taking Input knows when nothing modal is open over it, whatever else it binds.
	 * Not when it binds Confirm, which is Accept already, nor when Display in Action Bar would show it, nor while a subclass binds Accept in its
	 * place, with Set Presence Binding Bound. Nothing happens while it's bound already.
	 */
	void RegisterPresenceBinding();

	/** Goes Back for one of the project's Extra Back Keys, while this is open, handles Back and takes input. False when it didn't. */
	bool HandleExtraBackKey(const FKey& Key);

	/**
	 * Goes Back for a mouse button nothing on this widget used, if it's one of the Extra Back Keys, and says so in the reply. Consume Pointer
	 * Input reports every press as handled, though nothing used it, so it doesn't stop them.
	 */
	FReply GoBackForUnusedPress(const FReply& Reply, const FKey& Button);

	/** Whether Common UI's Consume Pointer Input is on for it. Common UI keeps the setting private, so it's read through reflection. */
	bool ConsumesPointerInput() const;

	// Highlight
	/**
	 * Gives Find Pointer Target focus, as the pointer really moved onto it while the player points; or, during the Modular UI Cursor
	 * Subsystem's Move Highlight To Still Pointer, as the still pointer is on it, with no distance moved, a mouse button held or not, and
	 * set directly, so without a sound.
	 */
	void MoveHighlightToPointer(const FPointerEvent& MouseEvent);

	/**
	 * Whether the pointer may move focus on it: its Input Config is Menu, or Default, following the screen under it, and only the UI takes
	 * input, so the pointer never takes focus from play, such as on a HUD's buttons. It also has to take input itself, asked last.
	 */
	bool TakesPointerFocus() const;

	/** Whether it's a menu now: its Input Config is Menu, or Default, following the screen under it, and only the UI takes input. */
	bool IsMenuNow() const;

	/** For a press while focus is on this widget itself, which reaches nothing in any direction: the reply sending it to Find First Press Target. */
	bool SendPressToHighlight(FNavigationReply& OutReply);

	/**
	 * Whether a key is Accept for a button on it that doesn't show the highlight, which Accept then leaves alone: with Always Show Highlight
	 * off, while the player points at nothing, nothing is highlighted.
	 */
	bool IsAcceptWithoutHighlight(const FKeyEvent& KeyEvent) const;

	// The navigation input, whether the game's window is the active one, and the gamepad in use are watched while it's active, for Native On
	// Navigation Input Changed, Native On Game Window Active Changed and Native On Gamepad Disconnected.
	void StartWatchingNavigationInput();
	void StopWatchingNavigationInput();
	void HandleNavigationInputChanged(EModularNavigationInput NavigationInput);
	void HandleGameWindowActiveChanged(bool bActive);
	void HandleGamepadDisconnected();

	// Focus: Slate's focus changes are watched while it's open, to remember where focus was on it, and for Keep Focus each is checked at the
	// end of the frame, from the core ticker, once it has settled.
	void StartKeepingFocus();
	void StopKeepingFocus();
	void HandleSlateFocusChanging(const FFocusEvent& FocusEvent, const FWeakWidgetPath& OldFocusedWidgetPath, const TSharedPtr<SWidget>& OldFocusedWidget,
		const FWidgetPath& NewFocusedWidgetPath, const TSharedPtr<SWidget>& NewFocusedWidget);
	void ScheduleFocusCheck();

	/** Remembers the widget on it that focus is going to, from the path focus is taking, while it takes input. */
	void RememberFocus(const FWidgetPath& NewFocusedWidgetPath, const TSharedPtr<SWidget>& NewFocusedWidget);

	/** Gives Get Focus Return Target focus back, once it's drawn, if focus has been lost, as Should Keep Focus Now says. */
	void ReturnFocusIfLost();

	/**
	 * Gives Get Focus Return Target focus once it's drawn, while it's a menu that's open and taking input, and no open Modular Activatable
	 * Widget around it takes input. With bOnlyIfLost, only if focus has been lost by then, as Has Lost Focus says. Without it, as a menu or
	 * dialog over it closed, Move Highlight To Still Pointer When Drawn follows.
	 */
	void ReturnFocusWhenDrawn(bool bOnlyIfLost);

	/**
	 * While the player points, with either Always Show Highlight setting: once a frame has been drawn since, and focus has come back, has the
	 * Modular UI Cursor Subsystem give the highlight to what's under the still pointer (Move Highlight To Still Pointer), if it's still a menu
	 * that's open and taking input, and no open Modular Activatable Widget around it takes input. Gives up after Page Drawn Timeout.
	 */
	void MoveHighlightToStillPointerWhenDrawn();

	/** Gives Target focus: the very Slate widget that had it last when Target is the widget remembered, such as a slider in a row, else Target. */
	void GiveFocusTo(UWidget& Target) const;

	/**
	 * What has focus, in the frame the player changed input method in, on this widget or on the screen it's a page of. Null for something that
	 * isn't a user widget that takes focus, such as a slider: Common UI leaves focus on it when told of nothing else. Unset at any other time.
	 */
	TOptional<UWidget*> GetFocusKeptThroughInputChange() const;

	/** Whether focus has been lost to nothing, the game viewport, this widget itself or a widget under it, so it should come back. */
	bool HasLostFocus() const;

	/** Whether focus in Place, as seen from this widget, is lost to it, so it should come back. Has Lost Focus asks it for where focus is now. */
	bool IsFocusLostIn(ModularUI::EFocusPlace Place) const;

	/**
	 * The widget on it that had focus last, while it can still take focus: shown and enabled, and drawn, unless this widget isn't drawn itself
	 * yet, such as as it shows again from under another, when whether that widget is drawn can't be told, so it's trusted. Null otherwise.
	 */
	UWidget* GetRememberedFocusTarget() const;

	/** Whether an open Modular Activatable Widget around this one, such as the screen a page is on, takes input, and so returns focus for both. */
	bool LeavesFocusToEnclosing() const;

	// Input: the player's bound actions are watched while it's open, so focus comes back where it was as it takes input again, such as once a
	// dialog over it closes.
	void StartWatchingBoundActions();
	void StopWatchingBoundActions();
	void HandleBoundActionsUpdated();

	/** Plays the reveal and Open Animation: from the start, or from where a close of it that still plays has got to. */
	void PlayOpening();

	/**
	 * Moves the reveal on, and watches the close animation, from the core ticker, so both play with the game paused too. A close ends once
	 * neither has anything left.
	 */
	void StartTicker();

	/** Stops the reveal, and the close animation, where they are. */
	void StopPlaying();

	/** Whether the reveal, or the animation a close shows, still plays. */
	bool IsPlaying() const;

	/** Whether it's a menu of its own now, rather than a page placed on one: its Input Config is Menu, or Default over another menu. */
	bool IsMenuOfItsOwn() const;

	/**
	 * Ends a close, if it still shows: takes what's drawn of it away, says so with On Closed, and runs what was to happen after. As it opens
	 * again, bOpensAgain, it keeps the look it had, and what draws it, so its opening turns round from there.
	 */
	void FinishClosing(bool bOpensAgain);

	/** Ends being covered, for a widget that never shows again from under what covered it, such as one taken off its layer: it closes. */
	void CloseWhileCovered();

	/** The input guard keeps double-clicks from it, as Slate gives them no preview: registered with Slate while it's open and on screen. */
	void AddInputGuard();
	void RemoveInputGuard();

	FModularUIReveal Reveal;
	FTSTicker::FDelegateHandle TickHandle;
	FTSTicker::FDelegateHandle DrawnHandle;

	// Focus: Slate's focus changes, the check at the end of the frame, giving focus back, with a wait of its own, and the still pointer taking
	// the highlight after it, with a wait of its own too.
	FDelegateHandle FocusChangingHandle;
	FTSTicker::FDelegateHandle FocusCheckHandle;
	FTSTicker::FDelegateHandle FocusReturnHandle;
	FTSTicker::FDelegateHandle StillPointerHandle;

	/**
	 * Where focus was on it last: the user widget, such as a button, and the very Slate widget, such as a slider inside a row. Kept while it's
	 * covered on its layer, and forgotten as it closes.
	 */
	TWeakObjectPtr<UWidget> RememberedFocus;
	TWeakPtr<SWidget> RememberedFocusSlate;

	// The navigation input, whether the game's window is the active one, and the gamepad in use, watched while it's active.
	FDelegateHandle NavigationInputHandle;
	FDelegateHandle GameWindowHandle;
	FDelegateHandle GamepadHandle;
	TWeakObjectPtr<UModularUICursorSubsystem> WatchedCursor;

	// The player's bound actions, watched while it's active, and whether it took input, and lost it, since it opened.
	FDelegateHandle BoundActionsHandle;
	TWeakObjectPtr<UCommonUIActionRouterBase> WatchedRouter;
	bool bWasTakingInput = false;
	bool bLostInput = false;

	/** The hidden Accept Register Presence Binding made, while it's bound. */
	FUIActionBindingHandle PresenceHandle;

	/** A subclass let go of the hidden Accept with Set Presence Binding Bound, to bind Accept itself. */
	bool bPresenceLetGo = false;

	/** Keeps the second click of the click that opened it from it, and the double-clicks it keeps from its content itself. */
	TSharedPtr<FModularUIInputGuard> InputGuard;

	/** When it last opened, or showed again after being covered, in FPlatformTime seconds, as the game may be paused. */
	double OpenedTime = 0.0;

	/** The engine frame that was in. It's drawn for the first time at the end of it. */
	uint64 OpenedFrame = 0;

	/** The layer the Modular UI Subsystem pushed it onto, if it did. */
	TWeakObjectPtr<UCommonActivatableWidgetContainerBase> PushedLayer;

	/** A widget pushed over it on its own layer covers it. See Is Covered. */
	bool bCovered = false;

	/** What still shows of its close, while its close transition or animation plays. */
	TSharedPtr<FModularUIClosingPicture> ClosingPicture;

	/** The animation a close shows until the end of. */
	TWeakObjectPtr<const UWidgetAnimation> AwaitedAnimation;

	/** What Close Widget Then runs once the close is over. */
	TFunction<void()> AfterClosing;

	/** The pages on it that closed with it, whose closes end with its own. */
	TArray<TWeakObjectPtr<UModularActivatableWidget>> ClosingPages;

	/** Something said in Description Text on a source's behalf, with Show Description From. */
	struct FSaidDescription
	{
		TWeakObjectPtr<const UObject> Source;
		FText Text;
	};

	// Description: what's said on sources' behalf, oldest first, what's highlighted and what highlighted it, and what Description Text says
	// now.
	TArray<FSaidDescription> SaidDescriptions;
	FText HighlightedDescription;
	TWeakObjectPtr<const UObject> HighlightedSource;
	FText ShownDescription;

	/** It's closing, or has closed and its close still shows. See Is Closing. */
	bool bClosing = false;
	bool bPauseRequested = false;

#if WITH_EDITORONLY_DATA
	// Replaced by Project Settings > Plugins > Modular UI > Highlight > Always Show Highlight, for every menu at once. Loaded only so a widget
	// that had it off is warned about.
	UPROPERTY()
	bool bKeepLastDescription_DEPRECATED = true;
#endif
};
