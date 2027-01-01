#pragma once

#include "CoreMinimal.h"

#include "Containers/Ticker.h"
#include "Misc/Optional.h"
#include "Subsystems/LocalPlayerSubsystem.h"

#include "ModularUIDragPresses.h"
#include "ModularUINavigationState.h"

#include "ModularUICursorSubsystem.generated.h"

class FModularUICursorProcessor;
class FSlateApplication;
class SWidget;
class UCommonInputSubsystem;
class UWidget;
enum class ECommonInputType : uint8;
enum class EInputDeviceConnectionState : uint8;
struct FAnalogInputEvent;
struct FInputEvent;
struct FKeyEvent;
struct FPointerEvent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FModularNavigationInputChangedSignature, EModularNavigationInput, NavigationInput);
DECLARE_MULTICAST_DELEGATE_OneParam(FModularNavigationInputChangedNativeSignature, EModularNavigationInput /*NavigationInput*/);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FModularGameWindowActiveChangedSignature, bool, bActive);
DECLARE_MULTICAST_DELEGATE_OneParam(FModularGameWindowActiveChangedNativeSignature, bool /*bActive*/);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FModularGamepadDisconnectedSignature);


/**
 * How one local player moves the highlight in menus, the one lit thing a menu has: pointing with the mouse, or stepping with the arrow keys,
 * Tab, or a gamepad's D-pad or stick. As console games on PC do, there's one highlight, and the cursor is either where the player put it or
 * hidden on the highlight:
 * - Keys: an arrow key, or Tab, as Project Settings > Plugins > Modular UI > Navigation allows, pressed while a menu of the game takes input
 *   and the game viewport has focus, so keys in play, and in the editor's panels while the game plays in the editor, never count. The cursor
 *   goes onto the focused widget and hides there, so the highlight is the one thing lit.
 * - Gamepad: Common Input switching to a gamepad, or a gamepad direction. Common UI moves the cursor onto focus and hides it. A keyboard key
 *   after it keeps the player stepping, with the keys, and the cursor stays hidden. As the player switches from the mouse, the cursor goes
 *   onto the highlight at once, so the very press that switches counts: Accept presses what's lit.
 * - Pointer: the mouse moving 2 pixels from where the cursor rests, a mouse press that isn't a gamepad's, or the wheel. The cursor shows where
 *   it is, and the widget the pointer moves onto takes focus (see Modular Activatable Widget). Once a menu or dialog over a menu closes, the
 *   widget under the still pointer takes it too, without a sound, with either Always Show Highlight setting: see Move Highlight To Still
 *   Pointer. A menu that opens from play gets the cursor where the engine shows it again, in the middle of the screen: that's not the player
 *   pointing, so it points at nothing until they move it: see Is Cursor As Placed.
 * - Shortcut keys, such as I to open an inventory, Escape or a tab key, never start stepping, except one that stands for a widget on the menu,
 *   such as a slot's own key: Step To moves the highlight there. As gameplay takes the cursor back, Keys becomes Pointer; Gamepad stays, as
 *   Common Input decides it.
 * - During a drag and drop with the mouse, the navigation keys and the stick move neither focus nor the cursor. While a menu takes the input,
 *   a press of a mouse button other than the drag's own, which Slate passes to no widget then, goes to the Modular Activatable Widgets under
 *   the pointer that take input, the innermost first, until one uses it, such as one of the project's Extra Back Keys going Back; and its
 *   release, which would end the drag as a drop, is kept from Slate while the drag goes on.
 * The first navigation press after pointing is the first press: First Press Shows Highlight may answer it by only showing the highlight.
 * While another window has the keyboard, such as another application's, no menu shows the highlight; it shows again as the game's window is
 * the active one again, and On Game Window Active Changed says when. On Gamepad Disconnected says when the gamepad the player uses has gone.
 */
UCLASS()
class MODULARUI_API UModularUICursorSubsystem : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

public:
	/** The local player's subsystem, or null. */
	static UModularUICursorSubsystem* Get(const ULocalPlayer* LocalPlayer);

	//~ Begin USubsystem Interface
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	//~ End USubsystem Interface

	/** How the player moves the highlight now: Pointer with the mouse, or Keys or Gamepad, stepping. */
	UFUNCTION(BlueprintPure, Category = "Modular UI|Navigation")
	EModularNavigationInput GetNavigationInput() const { return State.GetInput(); }

	/** Whether the player points with the mouse now, so the widget the pointer moves onto takes the highlight. */
	UFUNCTION(BlueprintPure, Category = "Modular UI|Navigation")
	bool IsPointing() const { return State.IsPointing(); }

	/** Whether the player steps the highlight now, with the keys or a gamepad, rather than pointing with the mouse. */
	UFUNCTION(BlueprintPure, Category = "Modular UI|Navigation")
	bool IsStepping() const { return State.IsStepping(); }

	/**
	 * For a widget answering navigation itself, such as with a Custom navigation function: whether this press is the first press, the first
	 * arrow key, Tab or gamepad direction after the player pointed with the mouse, which First Press Shows Highlight may answer by only
	 * showing the highlight where it is. True once per such press, so whatever asks first answers it, such as a grid's cell before the menu
	 * it's on. Modular Activatable Widgets ask it themselves.
	 */
	UFUNCTION(BlueprintCallable, Category = "Modular UI|Navigation")
	bool ConsumeFirstPress() { return State.ConsumeFirstPress(); }

	/** Whether a first press waits to be answered, without answering it. It's over at the end of the frame it was pressed in. */
	bool IsFirstPressPending() const { return State.IsFirstPressPending(); }

	/** Where the player's cursor is now, in absolute (desktop) space, whatever the navigation input. Unset without a Slate user. */
	TOptional<FVector2D> GetCursorPosition() const;

	/** Where the cursor rests: the mouse takes over once it moves 2 pixels from here. */
	FVector2D GetCursorRest() const { return State.GetCursorRest(); }

	/**
	 * Whether the cursor is still where it showed again after play hid it, such as in the middle of the screen as a menu opened from play. The
	 * engine put it there, not the player, so until it has moved 2 pixels from there, it points at nothing: what's under it takes neither the
	 * highlight nor a click that answers a prompt.
	 */
	bool IsCursorAsPlaced() const { return State.IsCursorAsPlaced(); }

	/** Whether Modular UI keeps the cursor hidden on the highlight now, as the keys step it. */
	bool IsCursorHiddenOnHighlight() const { return bCursorHiddenOnHighlight; }

	/** Whether an input event is this local player's own, rather than another player's. */
	bool IsOwnInput(const FInputEvent& InputEvent) const;

	/**
	 * Whether the player has changed input method in this frame, such as from the mouse to a gamepad, or changed it and back. Common UI asks
	 * the menu that takes input where its focus belongs at each change, as if the menu had just opened: Modular Activatable Widgets answer
	 * with what has focus already, so what's lit stays lit.
	 */
	bool HasInputMethodJustChanged() const;

	/**
	 * Whether the hover or pointer move being handled now comes from the player moving the mouse: a move of the player's own, to somewhere
	 * new, while the player points with the mouse and keyboard in use. False outside a move, and for the moves Slate and Modular UI make where
	 * the cursor already is, as what's under a still pointer changes. Ask it from a widget's hover or mouse move events, such as to play a
	 * sound only as the player's own pointing lights something.
	 */
	UFUNCTION(BlueprintPure, Category = "Modular UI|Navigation")
	bool IsPlayerMovingPointer() const;

	/**
	 * Has Slate work out again, at the end of the frame, from what was drawn last, what's under the cursor while the player points, so what
	 * appeared, went or moved under a still pointer looks hovered, or stops looking hovered, as it is: such as a button that a menu closing
	 * uncovers, or one a menu opening covers. It sends Slate one move to where the cursor already is, without waiting for the still moves
	 * Slate sends of its own: in a game those come on most frames, as Slate.AllowSlateToSleep is off there by default, and none come while
	 * Slate sleeps, which the editor lets it do, so what looks hovered can then wait for the player's own next move. It moves neither the
	 * cursor nor the highlight: the highlight moves with the player moving the pointer, and as Move Highlight To Still Pointer says. Modular
	 * Activatable Widgets call it as they open and close; call it after changing what's under the cursor some other way, such as showing or
	 * hiding part of a widget.
	 */
	UFUNCTION(BlueprintCallable, Category = "Modular UI|Navigation")
	void RefreshHoverUnderCursor();

	/**
	 * Gives the highlight to what's under the still pointer, at once, without a sound: one move to where the cursor already is, during which
	 * each Modular Activatable Widget under the pointer takes it as the player pointing, so the deepest finds what's under the pointer its own
	 * way, such as an inventory grid's cell, and gives it focus, set directly. Only while the player points with the mouse and keyboard in
	 * use, from what was drawn last. Modular Activatable Widgets call it once a frame has been drawn after a menu or dialog over them closed
	 * and focus came back, with either Always Show Highlight setting. Over nothing, focus stays where it came back.
	 */
	void MoveHighlightToStillPointer();

	/** Whether Move Highlight To Still Pointer's move is being handled now. */
	bool IsMovingHighlightToStillPointer() const { return bMovingHighlightToStillPointer; }

	/**
	 * Moves the highlight to a widget for a key of the player's that stands for it, such as a slot's own key in a menu that lists the slots, as
	 * stepping there with the arrow keys would: a player who was pointing with the mouse steps with the keys from now on, with the cursor hidden
	 * on the highlight, until the mouse moves or presses, and a Modular Button plays its Highlight Sound. False, changing nothing, for a widget
	 * that isn't on the screen, and during a drag and drop with the mouse.
	 */
	UFUNCTION(BlueprintCallable, Category = "Modular UI|Navigation")
	bool StepTo(UWidget* Widget);

	/** The navigation input changed: the player started pointing with the mouse, or stepping with the keys or a gamepad. */
	UPROPERTY(BlueprintAssignable, Category = "Modular UI|Navigation")
	FModularNavigationInputChangedSignature OnNavigationInputChanged;

	/** On Navigation Input Changed, for C++. */
	FModularNavigationInputChangedNativeSignature OnNavigationInputChangedNative;

	/**
	 * Whether the player's game window is the active one now, so the keyboard is theirs. On Game Window Active Changed only tells of a change: a
	 * HUD that pauses for another window asks this too, once, a frame after it opens, as the level can have loaded behind that window.
	 */
	UFUNCTION(BlueprintPure, Category = "Modular UI|Highlight")
	bool IsGameWindowActive() const;

	/**
	 * The player's game window became the active one again, or another window took the keyboard, such as another application's, or the
	 * editor's while the game plays in a window of its own. No menu shows the highlight while the game's window isn't the active one, as
	 * Modular UI's Is Highlight Shown says, and it shows again once it is: ask Is Highlight Shown again then, for widgets of your own.
	 */
	UPROPERTY(BlueprintAssignable, Category = "Modular UI|Highlight")
	FModularGameWindowActiveChangedSignature OnGameWindowActiveChanged;

	/** On Game Window Active Changed, for C++. */
	FModularGameWindowActiveChangedNativeSignature OnGameWindowActiveChangedNative;

	/**
	 * The gamepad the player uses was disconnected, such as when its battery is empty or its cable is pulled, so they can do nothing until they
	 * reach for something else: a game can pause now. It's said once, until the player uses a gamepad again, and only of the one they pressed
	 * something on last, never while they use the mouse and keyboard.
	 */
	UPROPERTY(BlueprintAssignable, Category = "Modular UI|Input")
	FModularGamepadDisconnectedSignature OnGamepadDisconnected;

	/** On Gamepad Disconnected, for C++. */
	FSimpleMulticastDelegate OnGamepadDisconnectedNative;

	/** Whether the keyboard steps the highlight now. */
	UFUNCTION(BlueprintPure, Category = "Modular UI|Navigation", meta = (DeprecatedFunction, DeprecationMessage = "Use Get Navigation Input, which is Keys while the keyboard steps the highlight, or Is Stepping, which a gamepad stepping makes true too."))
	bool IsKeyboardNavigating() const { return State.GetInput() == EModularNavigationInput::Keys; }

	/** Sets the navigation input to Keys. */
	UFUNCTION(BlueprintCallable, Category = "Modular UI|Navigation", meta = (DeprecatedFunction, DeprecationMessage = "Modular UI sets the navigation input itself, from the keys and the mouse. This still sets it to Keys, until the mouse moves or presses."))
	void BeginKeyboardNavigation();

	/** Sets the navigation input to Pointer while it's Keys. */
	UFUNCTION(BlueprintCallable, Category = "Modular UI|Navigation", meta = (DeprecatedFunction, DeprecationMessage = "Modular UI sets the navigation input itself, from the keys and the mouse. This still sets it to Pointer while it's Keys."))
	void EndKeyboardNavigation();

private:
	friend class FModularUICursorProcessor;

	/** A key went down. True to keep it from moving focus: a navigation key during a mouse drag and drop. */
	bool HandleKeyDown(const FKeyEvent& KeyEvent);

	/** A stick moved. True to keep it from moving focus: the stick during a mouse drag and drop. */
	bool HandleAnalogInput(const FAnalogInputEvent& AnalogEvent);

	void HandlePointerMoved(const FPointerEvent& PointerEvent);
	void HandlePointerPressed(const FPointerEvent& PointerEvent);
	void HandleWheel(const FPointerEvent& WheelEvent);

	/**
	 * A mouse button went down, or went down again as a double-click. True to keep it from Slate: during a drag and drop with the mouse, in a
	 * menu, a button other than the drag's own, after offering it to the menus under the pointer.
	 */
	bool HandlePressDuringDrag(const FPointerEvent& PointerEvent);

	/** A mouse button came up. True to keep it from Slate, so it doesn't end the drag as a drop: see Drag Presses. */
	bool HandleReleaseDuringDrag(const FPointerEvent& PointerEvent);

	/**
	 * Common Input switched input method: a switch to a gamepad steps with it, and puts the cursor onto the highlight the player sees at once.
	 * Common Input gives a gamepad a cursor of its own, off the screen, which Common UI only puts onto focus on its next tick, while the press
	 * that switched is still on its way, and Accept is a press at the cursor.
	 */
	void HandleInputMethodChanged(ECommonInputType InputType);

	/** Some device was connected or disconnected. One that was disconnected is no player's any more, so only the device tells whose it was. */
	void HandleDeviceConnectionChanged(EInputDeviceConnectionState ConnectionState, FPlatformUserId PlatformUser, FInputDeviceId Device);

	/**
	 * After Common UI's analog cursor each frame: while the player steps with the mouse and keyboard in use, moves the cursor onto the
	 * focused widget and hides it. Common UI shows the cursor every frame the mouse and keyboard are in use, keyboard navigation included,
	 * so it's hidden again after that.
	 */
	void TickCursor(FSlateApplication& SlateApp);

	/**
	 * Notes that the cursor shows again after play hid it: Common UI puts it in the middle of the player's view as a menu takes the input. It's
	 * looked at before anything the mouse does, too, as Slate hears of that as a move of the mouse, which can come before the next tick.
	 */
	void NoteCursorShown();

	/** After State may have changed from Previous: starts or ends what the new input needs, and says it changed. */
	void FinishInputChange(EModularNavigationInput Previous);

	/** Whether the UI takes input now, alone or with the game, and the game viewport hasn't taken the cursor, so the cursor is the UI's to move. */
	bool IsMenuInput() const;

	/** Whether input now is the game's: its window is active, and its viewport is in the focus path, so not the editor's while the game plays in it. */
	bool IsGameInput() const;

	/** Whether Common Input says the mouse and keyboard are in use. */
	bool IsMouseAndKeyboardInUse() const;

	/** Whether a stick event is a navigation direction: an axis Slate navigates with, past its threshold. */
	bool IsNavigationStick(const FAnalogInputEvent& AnalogEvent) const;

	TSharedPtr<FModularUICursorProcessor> Processor;

	/** The player's Common Input subsystem, whose switches to a gamepad are watched. */
	TWeakObjectPtr<UCommonInputSubsystem> WatchedInput;

	/** The input method in use on the last tick, and whether it has changed since. See Has Input Method Just Changed. */
	TOptional<ECommonInputType> LastTickInputType;
	bool bInputMethodChanged = false;

	FModularNavigationState State;

	/** Which mouse presses and releases are kept from Slate during a drag and drop with the mouse. */
	FModularUIDragPresses DragPresses;

	/** The widget the cursor was last moved onto, and where, so it moves again only as focus or that widget moves. */
	TWeakPtr<SWidget> CursorTarget;
	FVector2D CursorTargetCenter = FVector2D::ZeroVector;

	/** Modular UI hid the cursor on the highlight on the last tick. */
	bool bCursorHiddenOnHighlight = false;

	/** The player's controller had the cursor show when Note Cursor Shown last looked. In play, it's hidden. */
	bool bWasCursorShown = false;

	/** The player's game window was the active one on the last tick. See On Game Window Active Changed. */
	bool bWasGameWindowActive = true;

	// Whether a menu took input, and the game viewport had the mouse captured, on the last tick, and how many ticks from now the cursor still
	// rests wherever it is, as the engine places it itself after either changes.
	bool bWasMenuInput = false;
	bool bWasViewportCaptured = false;
	int32 RestRebaseTicks = 0;

	/** The hover refresh waiting for the end of the frame, from Refresh Hover Under Cursor. */
	FTSTicker::FDelegateHandle HoverRefreshHandle;

	/** True only while Move Highlight To Still Pointer's move is handled. */
	bool bMovingHighlightToStillPointer = false;

	/**
	 * Where the player's own last move took the cursor, recorded before Slate handles the move, and in which frame. Slate records where a
	 * move went only once it has handled it, so its previous cursor position differs from this only while it handles the move: see Is Player
	 * Moving Pointer.
	 */
	FVector2D LastPointerMovePosition = FVector2D::ZeroVector;
	TOptional<uint64> LastPointerMoveFrame;
};
