#pragma once

#include "CoreMinimal.h"

#include "Subsystems/LocalPlayerSubsystem.h"

#include "ModularUICursorSubsystem.generated.h"

class FModularUICursorProcessor;
class FSlateApplication;
class SWidget;
class UWidget;
struct FAnalogInputEvent;
struct FKeyEvent;
struct FPointerEvent;


/** Helpers for telling the mouse from the keyboard and gamepad. */
namespace ModularUI
{
	/** How far the cursor has to move, in pixels, for the mouse to take over from the keyboard. */
	inline constexpr double MouseTakeOverDistance = 2.0;

	/** Whether the cursor moved far enough from From to To for the mouse to take over from the keyboard. */
	inline bool HasMouseMoved(const FVector2D& From, const FVector2D& To)
	{
		return FVector2D::DistSquared(From, To) >= FMath::Square(MouseTakeOverDistance);
	}

	/**
	 * Whether a press that steps the selection, an arrow key, Tab or a gamepad direction, only shows where focus is, as First Press Shows Focus
	 * says: the first while the player points with the mouse, not a held key repeating, and not once stepping has begun.
	 */
	inline bool IsFirstStep(bool bFirstPressShowsFocus, bool bStepping, bool bRepeat)
	{
		return bFirstPressShowsFocus && !bStepping && !bRepeat;
	}
}


/**
 * Which hand moves the selection in menus, one local player's: pointing, with the mouse, or stepping, with the arrow keys, Tab, a gamepad's
 * D-pad or its stick. As console games on PC do, there's one selection, and the cursor is either where the player put it or hidden on it:
 * - Stepping takes over with the first key or gamepad direction that moves focus. With the keyboard, the cursor goes onto the focused widget
 *   and hides there, as Project Settings > Plugins > Modular UI > Keyboard Cursor says, so the focused widget's hover look shows it. With a
 *   gamepad, Common UI moves and hides the cursor itself.
 * - With First Press Shows Focus, that first press shows where focus is, rather than moving it, where the player couldn't see it. Menus and
 *   inventory screens ask Consume First Press as they're navigated.
 * - Moving the mouse, or pressing it, hands back to pointing at once: the cursor shows where it is, on the selection.
 * - Shortcut keys, such as I to open an inventory, Escape or a tab key, never hand over: they leave the cursor where it is.
 * A menu that opens, or a page that comes back, shows where focus is while stepping, and lights nothing new while pointing.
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

	/** Whether the keyboard steps the selection now: a key that moves focus was pressed, and the mouse hasn't moved or pressed since. */
	UFUNCTION(BlueprintPure, Category = "Modular UI|Cursor")
	bool IsKeyboardNavigating() const { return bKeyboardNavigating; }

	/** Whether the selection is stepped now, by the keyboard or a gamepad, rather than pointed at with the mouse. */
	UFUNCTION(BlueprintPure, Category = "Modular UI|Cursor")
	bool IsStepping() const { return bKeyboardNavigating || bGamepadStepping; }

	/**
	 * For a menu being navigated: whether this press is the first of stepping after the mouse, which only shows where focus is, as First Press
	 * Shows Focus says. True once per such press: whatever asks first acts on it, such as an inventory grid's cell before the menu it's on.
	 */
	bool ConsumeFirstPress();

	/** The keyboard steps the selection from now on: the cursor goes onto the focused widget, hidden as Keyboard Cursor says, until the mouse moves or presses. */
	UFUNCTION(BlueprintCallable, Category = "Modular UI|Cursor")
	void BeginKeyboardNavigation();

	/** The mouse moves the selection from now on: the cursor shows where it is. */
	UFUNCTION(BlueprintCallable, Category = "Modular UI|Cursor")
	void EndKeyboardNavigation();

	/** The keyboard started or stopped moving the selection. */
	FSimpleMulticastDelegate OnKeyboardNavigationChanged;

	/** The subsystem moved the cursor onto the focused widget, so whatever compares where the cursor is takes where it is now as where it rests. */
	FSimpleMulticastDelegate OnCursorMoved;

private:
	friend class FModularUICursorProcessor;

	void HandleKeyDown(const FKeyEvent& KeyEvent);
	void HandleAnalogInput(const FAnalogInputEvent& AnalogEvent);
	void HandlePointerMoved(const FPointerEvent& PointerEvent);
	void HandlePointerPressed(const FPointerEvent& PointerEvent);

	/** After Common UI's analog cursor each frame: while the keyboard moves focus in a menu, moves the cursor onto the focused widget and hides it. */
	void TickCursor(FSlateApplication& SlateApp);

	/** The mouse took over: from now on the last input was the mouse, and the keyboard no longer moves the selection. */
	void HandOverToMouse(const FVector2D& CursorPosition);

	bool IsOwnUser(int32 UserIndex) const;

	/** Whether the UI takes input now, alone or with the game, and the game viewport hasn't taken the cursor, so the cursor is the UI's to move. */
	bool IsMenuInput() const;

	TOptional<FVector2D> GetCursorPosition() const;

	TSharedPtr<FModularUICursorProcessor> Processor;

	bool bKeyboardNavigating = false;
	bool bGamepadStepping = false;

	/** The press being handled now took over from the mouse, so it only shows where focus is. Cleared once asked, and at the end of the frame. */
	bool bFirstPressPending = false;

	/** Where the cursor rests: where it was as stepping began, or where the subsystem last moved it. The mouse takes over once it moves from here. */
	FVector2D CursorRest = FVector2D::ZeroVector;

	/** The widget the cursor was last moved onto, and where, so it moves again only as focus or that widget moves. */
	TWeakPtr<SWidget> CursorTarget;
	FVector2D CursorTargetCenter = FVector2D::ZeroVector;
};
