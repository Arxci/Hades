#pragma once

#include "CoreMinimal.h"

#include "Containers/Ticker.h"
#include "Subsystems/LocalPlayerSubsystem.h"

#include "ModularUINavigationState.h"

#include "ModularUICursorSubsystem.generated.h"

class FModularUICursorProcessor;
class FSlateApplication;
class SWidget;
class UCommonInputSubsystem;
enum class ECommonInputType : uint8;
struct FAnalogInputEvent;
struct FInputEvent;
struct FKeyEvent;
struct FPointerEvent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FModularNavigationInputChangedSignature, EModularNavigationInput, NavigationInput);
DECLARE_MULTICAST_DELEGATE_OneParam(FModularNavigationInputChangedNativeSignature, EModularNavigationInput /*NavigationInput*/);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FModularGameWindowActiveChangedSignature, bool, bActive);
DECLARE_MULTICAST_DELEGATE_OneParam(FModularGameWindowActiveChangedNativeSignature, bool /*bActive*/);


/**
 * How one local player moves the highlight in menus, the one lit thing a menu has: pointing with the mouse, or stepping with the arrow keys,
 * Tab, or a gamepad's D-pad or stick. As console games on PC do, there's one highlight, and the cursor is either where the player put it or
 * hidden on the highlight:
 * - Keys: an arrow key, or Tab, as Project Settings > Plugins > Modular UI > Navigation allows, pressed while a menu of the game takes input
 *   and the game viewport has focus, so keys in play, and in the editor's panels while the game plays in the editor, never count. The cursor
 *   goes onto the focused widget and hides there, so the highlight is the one thing lit.
 * - Gamepad: Common Input switching to a gamepad, or a gamepad direction. Common UI moves the cursor onto focus and hides it. A keyboard key
 *   after it keeps the player stepping, with the keys, and the cursor stays hidden.
 * - Pointer: the mouse moving 2 pixels from where the cursor rests, a mouse press that isn't a gamepad's, or the wheel. The cursor shows where
 *   it is, and the widget the pointer moves onto takes focus (see Modular Activatable Widget).
 * - Shortcut keys, such as I to open an inventory, Escape or a tab key, never start stepping. As gameplay takes the cursor back, Keys becomes
 *   Pointer; Gamepad stays, as Common Input decides it.
 * - During a drag and drop with the mouse, the navigation keys and the stick move neither focus nor the cursor.
 * The first navigation press after pointing is the first press: First Press Shows Highlight may answer it by only showing the highlight.
 * While another window has the keyboard, such as another application's, no menu shows the highlight; it shows again as the game's window is
 * the active one again, and On Game Window Active Changed says when.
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

	/** Whether Modular UI keeps the cursor hidden on the highlight now, as the keys step it. */
	bool IsCursorHiddenOnHighlight() const { return bCursorHiddenOnHighlight; }

	/** Whether an input event is this local player's own, rather than another player's. */
	bool IsOwnInput(const FInputEvent& InputEvent) const;

	/**
	 * Has Slate work out again, on the next frame, what's under the cursor while the player points, so what appeared, went or moved under a
	 * still pointer looks hovered, or stops looking hovered, as it is: such as a button that a menu closing uncovers, or one a menu opening
	 * covers. Slate itself only does so as the mouse moves. It moves neither the cursor nor the highlight: only the player moving the pointer
	 * moves the highlight. Modular Activatable Widgets call it as they open, close and start to close; call it after changing what's under the
	 * cursor some other way, such as showing or hiding part of a widget.
	 */
	UFUNCTION(BlueprintCallable, Category = "Modular UI|Navigation")
	void RefreshHoverUnderCursor();

	/** The navigation input changed: the player started pointing with the mouse, or stepping with the keys or a gamepad. */
	UPROPERTY(BlueprintAssignable, Category = "Modular UI|Navigation")
	FModularNavigationInputChangedSignature OnNavigationInputChanged;

	/** On Navigation Input Changed, for C++. */
	FModularNavigationInputChangedNativeSignature OnNavigationInputChangedNative;

	/**
	 * The player's game window became the active one again, or another window took the keyboard, such as another application's, or the
	 * editor's while the game plays in a window of its own. No menu shows the highlight while the game's window isn't the active one, as
	 * Modular UI's Is Highlight Shown says, and it shows again once it is: ask Is Highlight Shown again then, for widgets of your own.
	 */
	UPROPERTY(BlueprintAssignable, Category = "Modular UI|Highlight")
	FModularGameWindowActiveChangedSignature OnGameWindowActiveChanged;

	/** On Game Window Active Changed, for C++. */
	FModularGameWindowActiveChangedNativeSignature OnGameWindowActiveChangedNative;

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

	/** Common Input switched input method: a switch to a gamepad steps with it. */
	void HandleInputMethodChanged(ECommonInputType InputType);

	/**
	 * After Common UI's analog cursor each frame: while the player steps with the mouse and keyboard in use, moves the cursor onto the
	 * focused widget and hides it. Common UI shows the cursor every frame the mouse and keyboard are in use, keyboard navigation included,
	 * so it's hidden again after that.
	 */
	void TickCursor(FSlateApplication& SlateApp);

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

	FModularNavigationState State;

	/** The widget the cursor was last moved onto, and where, so it moves again only as focus or that widget moves. */
	TWeakPtr<SWidget> CursorTarget;
	FVector2D CursorTargetCenter = FVector2D::ZeroVector;

	/** Modular UI hid the cursor on the highlight on the last tick. */
	bool bCursorHiddenOnHighlight = false;

	/** The player's game window was the active one on the last tick. See On Game Window Active Changed. */
	bool bWasGameWindowActive = true;

	// Whether a menu took input, and the game viewport had the mouse captured, on the last tick, and how many ticks from now the cursor still
	// rests wherever it is, as the engine places it itself after either changes.
	bool bWasMenuInput = false;
	bool bWasViewportCaptured = false;
	int32 RestRebaseTicks = 0;

	/** The hover refresh waiting for the next frame, from Refresh Hover Under Cursor. */
	FTSTicker::FDelegateHandle HoverRefreshHandle;
};
