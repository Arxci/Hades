#include "ModularUICursorSubsystem.h"

#include "CommonInputSubsystem.h"
#include "CommonInputTypeEnum.h"
#include "CommonUITypes.h"
#include "Components/Widget.h"
#include "CoreGlobals.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/NavigationConfig.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"
#include "GameFramework/PlayerController.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "Input/CommonUIActionRouterBase.h"
#include "Input/CommonUIInputSettings.h"
#include "InputCoreTypes.h"
#include "Layout/WidgetPath.h"
#include "Widgets/SViewport.h"

#include "ModularActivatableWidget.h"
#include "ModularUI.h"
#include "ModularUIFocus.h"
#include "ModularUIHoldSubsystem.h"
#include "ModularUISettings.h"

namespace
{
	/**
	 * Sends Slate a move to where the player's cursor already is, like the moves Slate makes up itself on its own schedule: widgets no longer
	 * under it get Mouse Leave and stop looking hovered, and the one under it now gets Mouse Enter, from what was drawn last. Synthetic, with
	 * no distance moved, so it changes neither the navigation input nor tooltips.
	 */
	void SendStillMove(const FSlateUser& SlateUser)
	{
		FSlateApplication& SlateApp = FSlateApplication::Get();
		const FVector2D Position = SlateUser.GetCursorPosition();
		const FModifierKeysState Modifiers = SlateApp.GetPlatformApplication()->GetModifierKeys();
		const uint32 UserIndex = static_cast<uint32>(SlateUser.GetUserIndex());
		const FPointerEvent Move(UserIndex, FSlateApplication::CursorPointerIndex, Position, Position, SlateApp.GetPressedMouseButtons(), EKeys::Invalid, 0.0f, Modifiers);
		SlateApp.ProcessMouseMoveEvent(Move, /*bIsSynthetic*/ true);
	}
}

/**
 * Watches one player's input for how the highlight moves, and moves the cursor while the keys step it. Registered after Common UI's analog
 * cursor, so its tick comes after Common UI's each frame: Common UI shows the cursor every frame the mouse and keyboard are in use, keyboard
 * navigation included, so it's hidden again after that. It takes no input from anything, except during a drag and drop with the mouse: the
 * navigation keys and the stick, so they don't move focus from under the drag, and in a menu, the presses and releases of mouse buttons other
 * than the drag's own, so they don't end the drag as a drop.
 */
class FModularUICursorProcessor final : public IInputProcessor
{
public:
	explicit FModularUICursorProcessor(UModularUICursorSubsystem& InOwner) : Owner(&InOwner)
	{
	}

	//~ Begin IInputProcessor Interface
	virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override
	{
		if (UModularUICursorSubsystem* Subsystem = Owner.Get())
		{
			Subsystem->TickCursor(SlateApp);
		}
	}

	virtual bool HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override
	{
		UModularUICursorSubsystem* Subsystem = Owner.Get();
		return Subsystem && Subsystem->HandleKeyDown(InKeyEvent);
	}

	virtual bool HandleAnalogInputEvent(FSlateApplication& SlateApp, const FAnalogInputEvent& InAnalogInputEvent) override
	{
		UModularUICursorSubsystem* Subsystem = Owner.Get();
		return Subsystem && Subsystem->HandleAnalogInput(InAnalogInputEvent);
	}

	virtual bool HandleMouseMoveEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override
	{
		if (UModularUICursorSubsystem* Subsystem = Owner.Get())
		{
			Subsystem->HandlePointerMoved(MouseEvent);
		}
		return false;
	}

	virtual bool HandleMouseButtonDownEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override
	{
		UModularUICursorSubsystem* Subsystem = Owner.Get();
		if (!Subsystem)
		{
			return false;
		}
		Subsystem->HandlePointerPressed(MouseEvent);
		return Subsystem->HandlePressDuringDrag(MouseEvent);
	}

	/** The second of two quick presses of a mouse button comes as a double-click, which Slate passes to widgets even during a drag. */
	virtual bool HandleMouseButtonDoubleClickEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override
	{
		UModularUICursorSubsystem* Subsystem = Owner.Get();
		return Subsystem && Subsystem->HandlePressDuringDrag(MouseEvent);
	}

	virtual bool HandleMouseButtonUpEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override
	{
		UModularUICursorSubsystem* Subsystem = Owner.Get();
		return Subsystem && Subsystem->HandleReleaseDuringDrag(MouseEvent);
	}

	virtual bool HandleMouseWheelOrGestureEvent(FSlateApplication& SlateApp, const FPointerEvent& InWheelEvent, const FPointerEvent* InGestureEvent) override
	{
		if (UModularUICursorSubsystem* Subsystem = Owner.Get())
		{
			Subsystem->HandleWheel(InWheelEvent);
		}
		return false;
	}

	virtual const TCHAR* GetDebugName() const override { return TEXT("ModularUICursor"); }
	//~ End IInputProcessor Interface

private:
	TWeakObjectPtr<UModularUICursorSubsystem> Owner;
};

UModularUICursorSubsystem* UModularUICursorSubsystem::Get(const ULocalPlayer* LocalPlayer)
{
	return LocalPlayer ? LocalPlayer->GetSubsystem<UModularUICursorSubsystem>() : nullptr;
}

void UModularUICursorSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	// Common UI's router registers its analog cursor as it initializes, so this one, registered after it, ticks after it.
	Collection.InitializeDependency(UCommonUIActionRouterBase::StaticClass());

	// Common Input decides when a gamepad is in use, such as for a face button, which no navigation press shows.
	if (UCommonInputSubsystem* Input = Collection.InitializeDependency<UCommonInputSubsystem>())
	{
		Input->OnInputMethodChangedNative.AddUObject(this, &ThisClass::HandleInputMethodChanged);
		WatchedInput = Input;
	}
	IPlatformInputDeviceMapper::Get().GetOnInputDeviceConnectionChange().AddUObject(this, &ThisClass::HandleDeviceConnectionChanged);
	Super::Initialize(Collection);

	if (FSlateApplication::IsInitialized())
	{
		Processor = MakeShared<FModularUICursorProcessor>(*this);
		FSlateApplication::Get().RegisterInputPreProcessor(Processor);
	}
}

void UModularUICursorSubsystem::Deinitialize()
{
	FTSTicker::GetCoreTicker().RemoveTicker(HoverRefreshHandle);
	HoverRefreshHandle = FTSTicker::FDelegateHandle();

	if (Processor)
	{
		if (FSlateApplication::IsInitialized())
		{
			FSlateApplication::Get().UnregisterInputPreProcessor(Processor);
		}
		Processor.Reset();
	}
	if (UCommonInputSubsystem* Input = WatchedInput.Get())
	{
		Input->OnInputMethodChangedNative.RemoveAll(this);
	}
	WatchedInput.Reset();
	IPlatformInputDeviceMapper::Get().GetOnInputDeviceConnectionChange().RemoveAll(this);

	Super::Deinitialize();
}

void UModularUICursorSubsystem::BeginKeyboardNavigation()
{
	const EModularNavigationInput Previous = State.GetInput();
	State.SetInput(EModularNavigationInput::Keys);
	FinishInputChange(Previous);
}

void UModularUICursorSubsystem::EndKeyboardNavigation()
{
	if (State.GetInput() != EModularNavigationInput::Keys)
	{
		return;
	}
	const EModularNavigationInput Previous = State.GetInput();
	State.SetInput(EModularNavigationInput::Pointer);
	FinishInputChange(Previous);
}

bool UModularUICursorSubsystem::HandleKeyDown(const FKeyEvent& KeyEvent)
{
	// Only the game's own keys: never another player's, nor the editor's while the game plays in it.
	const FKey Key = KeyEvent.GetKey();
	if (Key.IsMouseButton() || !IsOwnInput(KeyEvent) || !IsGameInput())
	{
		return false;
	}

	// An arrow key or Tab, as the navigation settings allow, or the D-pad: a shortcut key, such as I or a tab key, isn't one.
	FSlateApplication& SlateApp = FSlateApplication::Get();
	const bool bNavigationKey = SlateApp.GetNavigationDirectionFromKey(KeyEvent) != EUINavigation::Invalid;
	const bool bDragDropping = SlateApp.IsDragDropping();
	const EModularNavigationInput Previous = State.GetInput();
	if (Key.IsGamepadKey())
	{
		if (bNavigationKey)
		{
			State.OnGamepadDirection(bDragDropping);
		}
	}
	else
	{
		State.OnKeyboardKey(bNavigationKey, IsMenuInput(), KeyEvent.IsRepeat(), bDragDropping);
	}
	FinishInputChange(Previous);

	// A drag and drop is the mouse's: the keys don't move focus, and so the drag, meanwhile.
	return bNavigationKey && bDragDropping;
}

bool UModularUICursorSubsystem::HandleAnalogInput(const FAnalogInputEvent& AnalogEvent)
{
	if (!IsOwnInput(AnalogEvent) || !IsNavigationStick(AnalogEvent) || !IsGameInput())
	{
		return false;
	}

	const bool bDragDropping = FSlateApplication::Get().IsDragDropping();
	const EModularNavigationInput Previous = State.GetInput();
	State.OnGamepadDirection(bDragDropping);
	FinishInputChange(Previous);
	return bDragDropping;
}

bool UModularUICursorSubsystem::IsNavigationStick(const FAnalogInputEvent& AnalogEvent) const
{
	// Read from Slate's navigation setup rather than asked of it, as asking times repeated presses.
	const TSharedPtr<FNavigationConfig> Config = FSlateApplication::Get().GetNavigationConfig();
	if (!Config || !Config->bAnalogNavigation)
	{
		return false;
	}
	const FKey Key = AnalogEvent.GetKey();
	const float Value = FMath::Abs(AnalogEvent.GetAnalogValue());
	if (Key == Config->AnalogHorizontalKey)
	{
		return Value >= Config->AnalogNavigationHorizontalThreshold;
	}
	if (Key == Config->AnalogVerticalKey)
	{
		return Value >= Config->AnalogNavigationVerticalThreshold;
	}
	return false;
}

void UModularUICursorSubsystem::HandlePointerMoved(const FPointerEvent& PointerEvent)
{
	if (IsOwnInput(PointerEvent))
	{
		NoteCursorShown();
		LastPointerMovePosition = FVector2D(PointerEvent.GetScreenSpacePosition());
		LastPointerMoveFrame = GFrameCounter;

		const EModularNavigationInput Previous = State.GetInput();
		State.OnPointerMoved(FVector2D(PointerEvent.GetScreenSpacePosition()), IsMouseAndKeyboardInUse());
		FinishInputChange(Previous);
	}
}

void UModularUICursorSubsystem::HandlePointerPressed(const FPointerEvent& PointerEvent)
{
	if (IsOwnInput(PointerEvent))
	{
		NoteCursorShown();
		const UCommonInputSubsystem* Input = UCommonInputSubsystem::Get(GetLocalPlayer());
		const bool bSimulated = Input && Input->GetIsGamepadSimulatedClick();
		const EModularNavigationInput Previous = State.GetInput();
		State.OnPointerPressed(FVector2D(PointerEvent.GetScreenSpacePosition()), bSimulated);
		FinishInputChange(Previous);
	}
}

bool UModularUICursorSubsystem::HandlePressDuringDrag(const FPointerEvent& PointerEvent)
{
	// Only this player's own mouse: never another player's, nor a touch.
	if (!IsOwnInput(PointerEvent) || PointerEvent.IsTouchEvent() || !FSlateApplication::IsInitialized())
	{
		return false;
	}

	// During a drag and drop, Slate passes no press to any widget, and ends the drag as a drop at the release of any button. So in a menu of
	// the game, the press of a button other than the drag's own is taken, with its release, and offered to the menus under the pointer, the
	// innermost first, until one uses it. Never Common UI's simulated click for a gamepad's Accept, which goes on as before.
	FSlateApplication& SlateApp = FSlateApplication::Get();
	const UCommonInputSubsystem* Input = UCommonInputSubsystem::Get(GetLocalPlayer());
	const bool bSimulated = Input && Input->GetIsGamepadSimulatedClick();
	const bool bDragging = SlateApp.IsDragDropping();
	const bool bMayTake = bDragging && !bSimulated && IsGameInput() && IsMenuInput();
	if (!DragPresses.OnPress(PointerEvent.GetEffectingButton(), bDragging, SlateApp.GetPressedMouseButtons(), bMayTake))
	{
		return false;
	}

	for (UModularActivatableWidget* Menu : ModularUI::FindMenusUnderPointer(PointerEvent))
	{
		if (Menu->HandlePressDuringDrag(PointerEvent))
		{
			break;
		}
	}
	return true;
}

bool UModularUICursorSubsystem::HandleReleaseDuringDrag(const FPointerEvent& PointerEvent)
{
	if (!IsOwnInput(PointerEvent) || PointerEvent.IsTouchEvent() || !FSlateApplication::IsInitialized())
	{
		return false;
	}

	// The release of a press kept from Slate is kept from it too, while the drag goes on, so the drag isn't ended as a drop.
	FSlateApplication& SlateApp = FSlateApplication::Get();
	const bool bDragging = SlateApp.IsDragDropping();
	const bool bMayTake = bDragging && IsGameInput() && IsMenuInput();
	return DragPresses.OnRelease(PointerEvent.GetEffectingButton(), bDragging, SlateApp.GetPressedMouseButtons(), bMayTake);
}

void UModularUICursorSubsystem::HandleWheel(const FPointerEvent& WheelEvent)
{
	if (IsOwnInput(WheelEvent))
	{
		NoteCursorShown();
		const EModularNavigationInput Previous = State.GetInput();
		State.OnWheel(FVector2D(WheelEvent.GetScreenSpacePosition()), IsMouseAndKeyboardInUse());
		FinishInputChange(Previous);
	}
}

void UModularUICursorSubsystem::HandleInputMethodChanged(ECommonInputType InputType)
{
	bInputMethodChanged = true;
	if (InputType != ECommonInputType::Gamepad)
	{
		return;
	}

	// Whether the player saw a highlight, asked before stepping shows it: the press that switches never presses one it only brings up.
	ULocalPlayer* LocalPlayer = GetLocalPlayer();
	const TSharedPtr<FSlateUser> SlateUser = LocalPlayer ? LocalPlayer->GetSlateUser() : TSharedPtr<FSlateUser>();
	const TSharedPtr<SWidget> Focused = SlateUser ? SlateUser->GetFocusedWidget() : TSharedPtr<SWidget>();
	const bool bHighlightShown = ModularUI::ShouldShowHighlight(Focused.IsValid(), State.IsStepping(), Focused && Focused->IsHovered(),
		GetDefault<UModularUISettings>()->bAlwaysShowHighlight);

	const EModularNavigationInput Previous = State.GetInput();
	State.OnGamepadInputMethod();
	FinishInputChange(Previous);

	TSharedPtr<SWidget> Target;
	FVector2D Center = FVector2D::ZeroVector;
	if (bHighlightShown && IsMenuInput() && IsGameInput() && UCommonUIInputSettings::Get().ShouldLinkCursorToGamepadFocus()
		&& ModularUI::FindCursorTarget(LocalPlayer, Target, Center))
	{
		SlateUser->SetCursorPosition(Center);
		State.RestCursorAt(Center);
	}
}

void UModularUICursorSubsystem::HandleDeviceConnectionChanged(EInputDeviceConnectionState ConnectionState, FPlatformUserId PlatformUser, FInputDeviceId Device)
{
	// The gamepad they put down for the mouse and keyboard isn't missed.
	ULocalPlayer* LocalPlayer = GetLocalPlayer();
	UModularUIHoldSubsystem* Presses = ULocalPlayer::GetSubsystem<UModularUIHoldSubsystem>(LocalPlayer);
	const UCommonInputSubsystem* Input = UCommonInputSubsystem::Get(LocalPlayer);
	const bool bWasUsed = ConnectionState == EInputDeviceConnectionState::Disconnected && Presses && Presses->NoteDeviceDisconnected(Device);
	if (!bWasUsed || !Input || Input->GetCurrentInputType() != ECommonInputType::Gamepad)
	{
		return;
	}

	if (ModularUI::IsWatchingFocus())
	{
		UE_LOG(LogModularUI, Display, TEXT("[Modular UI] %s: the gamepad in use was disconnected."), *GetNameSafe(LocalPlayer));
	}
	OnGamepadDisconnectedNative.Broadcast();
	OnGamepadDisconnected.Broadcast();
}

bool UModularUICursorSubsystem::HasInputMethodJustChanged() const
{
	// Common UI can hear of a change before this does, so the method in use is compared too.
	const UCommonInputSubsystem* Input = UCommonInputSubsystem::Get(GetLocalPlayer());
	return bInputMethodChanged || (Input && LastTickInputType.IsSet() && LastTickInputType.GetValue() != Input->GetCurrentInputType());
}

void UModularUICursorSubsystem::NoteCursorShown()
{
	ULocalPlayer* LocalPlayer = GetLocalPlayer();
	const TSharedPtr<FSlateUser> SlateUser = LocalPlayer ? LocalPlayer->GetSlateUser() : TSharedPtr<FSlateUser>();
	const APlayerController* Controller = LocalPlayer ? LocalPlayer->GetPlayerController(LocalPlayer->GetWorld()) : nullptr;
	const bool bShown = Controller && Controller->ShouldShowMouseCursor();
	if (bShown && !bWasCursorShown && SlateUser)
	{
		// Where Slate last had the cursor, which is where it was put, rather than where it is now: the player may be moving it on already.
		State.OnCursorPlaced(FVector2D(SlateUser->GetPreviousCursorPosition()));
	}
	bWasCursorShown = bShown;
}

void UModularUICursorSubsystem::FinishInputChange(EModularNavigationInput Previous)
{
	const EModularNavigationInput Current = State.GetInput();
	if (Current == Previous)
	{
		return;
	}

	ULocalPlayer* LocalPlayer = GetLocalPlayer();
	const TSharedPtr<FSlateUser> SlateUser = LocalPlayer ? LocalPlayer->GetSlateUser() : TSharedPtr<FSlateUser>();
	CursorTarget.Reset();
	if (Previous == EModularNavigationInput::Pointer && SlateUser)
	{
		// Stepping starts with the cursor resting where it is, until it's moved onto the highlight.
		State.RestCursorAt(FVector2D(SlateUser->GetCursorPosition()));
	}
	if (Current == EModularNavigationInput::Pointer)
	{
		// Shown at once, rather than when Common UI next shows it. Not while gameplay has the cursor, which the game shows or hides.
		bCursorHiddenOnHighlight = false;
		if (SlateUser && IsMouseAndKeyboardInUse() && IsMenuInput())
		{
			SlateUser->SetCursorVisibility(true);
		}
	}

	if (ModularUI::IsWatchingFocus())
	{
		const UEnum* InputEnum = StaticEnum<EModularNavigationInput>();
		UE_LOG(LogModularUI, Display, TEXT("[Modular UI] %s: navigation input %s, was %s."), *GetNameSafe(LocalPlayer),
			*InputEnum->GetNameStringByValue(static_cast<int64>(Current)), *InputEnum->GetNameStringByValue(static_cast<int64>(Previous)));
	}
	OnNavigationInputChangedNative.Broadcast(Current);
	OnNavigationInputChanged.Broadcast(Current);
}

bool UModularUICursorSubsystem::IsGameWindowActive() const
{
	return ModularUI::IsGameWindowActive(GetLocalPlayer());
}

void UModularUICursorSubsystem::TickCursor(FSlateApplication& SlateApp)
{
	ULocalPlayer* LocalPlayer = GetLocalPlayer();
	const TSharedPtr<FSlateUser> SlateUser = LocalPlayer ? LocalPlayer->GetSlateUser() : TSharedPtr<FSlateUser>();
	const TSharedPtr<SViewport> Viewport = LocalPlayer && LocalPlayer->ViewportClient ? LocalPlayer->ViewportClient->GetGameViewportWidget() : TSharedPtr<SViewport>();
	if (const UCommonInputSubsystem* Input = UCommonInputSubsystem::Get(LocalPlayer))
	{
		LastTickInputType = Input->GetCurrentInputType();
	}
	bInputMethodChanged = false;

	// With the keyboard in another window, such as another application's, no menu shows the highlight, as Is Highlight Shown says, and it
	// shows again as the game's window is the active one again: widgets showing it are told to look again.
	const bool bGameWindowActive = ModularUI::IsGameWindowActive(LocalPlayer);
	if (bGameWindowActive != bWasGameWindowActive)
	{
		bWasGameWindowActive = bGameWindowActive;
		if (ModularUI::IsWatchingFocus())
		{
			UE_LOG(LogModularUI, Display, TEXT("[Modular UI] %s: the game's window is %s."), *GetNameSafe(LocalPlayer),
				bGameWindowActive ? TEXT("the active one again, so menus show the highlight") : TEXT("no longer the active one, so menus show no highlight"));
		}
		OnGameWindowActiveChangedNative.Broadcast(bGameWindowActive);
		OnGameWindowActiveChanged.Broadcast(bGameWindowActive);
	}

	// The engine places the cursor itself as a menu starts taking input or the game viewport's mouse capture changes, such as back where it
	// was before play captured it: never the player pointing, so the cursor rests wherever it lands, on this tick and the next, as the move
	// can reach Slate a frame late.
	NoteCursorShown();
	const bool bMenuInput = IsMenuInput();
	const bool bViewportCaptured = SlateUser && Viewport && SlateUser->DoesWidgetHaveCursorCapture(Viewport);
	if (bMenuInput != bWasMenuInput || bViewportCaptured != bWasViewportCaptured)
	{
		RestRebaseTicks = 2;
	}
	bWasMenuInput = bMenuInput;
	bWasViewportCaptured = bViewportCaptured;
	if (RestRebaseTicks > 0)
	{
		--RestRebaseTicks;
		if (SlateUser)
		{
			State.RestCursorAt(FVector2D(SlateUser->GetCursorPosition()));
		}
	}

	// Gameplay took the cursor back, as the menus closed: the keys no longer step, and the cursor stays as play has it. Not on every frame
	// without menu input, as a menu pushed while its class loads leaves frames without one between two menus.
	if (State.GetInput() == EModularNavigationInput::Keys && bViewportCaptured)
	{
		const EModularNavigationInput Previous = State.GetInput();
		State.OnViewportCapturedCursor();
		FinishInputChange(Previous);
	}

	// This frame's input is handled, so a first press nothing answered, such as outside any menu, is over.
	State.EndFrame();

	// A drag and drop started this frame takes the buttons held now as its own; one that ended lets go of the presses taken during it.
	DragPresses.OnTick(SlateApp.IsDragDropping(), SlateApp.GetPressedMouseButtons());

	// While the player steps with the mouse and keyboard in use, in a menu of the game, the cursor goes onto the highlight and hides there. A
	// gamepad's is Common UI's to move. Never during a drag and drop, which is the mouse's.
	if (!State.IsStepping() || !SlateUser || !IsMouseAndKeyboardInUse() || !IsMenuInput() || !IsGameInput() || SlateApp.IsDragDropping())
	{
		CursorTarget.Reset();
		bCursorHiddenOnHighlight = false;
		return;
	}

	// Onto the middle of the focused widget, whenever focus moves or what has it moves, as Common UI's analog cursor does with a gamepad.
	TSharedPtr<SWidget> Target;
	FVector2D Center = FVector2D::ZeroVector;
	if (ModularUI::FindCursorTarget(LocalPlayer, Target, Center) && (Target != CursorTarget.Pin() || !Center.Equals(CursorTargetCenter, 0.5)))
	{
		SlateUser->SetCursorPosition(Center);
		CursorTarget = Target;
		CursorTargetCenter = Center;
		State.RestCursorAt(Center);
	}

	// As Common UI hides it with a gamepad. It shows it again each frame while the mouse and keyboard are in use, so this follows it.
	SlateApp.SetPlatformCursorVisibility(false);
	SlateUser->SetCursorVisibility(false);
	bCursorHiddenOnHighlight = true;
}

void UModularUICursorSubsystem::RefreshHoverUnderCursor()
{
	// At the end of this engine frame, from the core ticker, once the change has been drawn: what's under the cursor is found from what was
	// drawn last. Asked from the core ticker itself, it runs later in that same pass, before anything new is drawn. Several calls in one frame
	// refresh it once.
	if (HoverRefreshHandle.IsValid())
	{
		return;
	}
	HoverRefreshHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float)
	{
		HoverRefreshHandle = FTSTicker::FDelegateHandle();

		// Only while the player points: while the keys or a gamepad step, the hidden cursor is on the highlight, where it belongs.
		ULocalPlayer* LocalPlayer = GetLocalPlayer();
		const TSharedPtr<FSlateUser> SlateUser = LocalPlayer && FSlateApplication::IsInitialized() ? LocalPlayer->GetSlateUser() : TSharedPtr<FSlateUser>();
		if (!SlateUser || !State.IsPointing() || !IsMouseAndKeyboardInUse())
		{
			return false;
		}

		// With no distance moved, it doesn't move the highlight either.
		SendStillMove(*SlateUser);
		return false;
	}));
}

void UModularUICursorSubsystem::MoveHighlightToStillPointer()
{
	ULocalPlayer* LocalPlayer = GetLocalPlayer();
	const TSharedPtr<FSlateUser> SlateUser = LocalPlayer && FSlateApplication::IsInitialized() ? LocalPlayer->GetSlateUser() : TSharedPtr<FSlateUser>();
	if (!SlateUser || !State.IsPointing() || !IsMouseAndKeyboardInUse() || bMovingHighlightToStillPointer)
	{
		return;
	}

	// Allowed around this one move only, and cleared once it's handled, whatever it found, so no other move, the player's or one Slate makes,
	// ever gives the highlight this way.
	TGuardValue<bool> MovingHighlight(bMovingHighlightToStillPointer, true);
	SendStillMove(*SlateUser);
}

bool UModularUICursorSubsystem::StepTo(UWidget* Widget)
{
	ULocalPlayer* LocalPlayer = GetLocalPlayer();
	const TSharedPtr<FSlateUser> SlateUser = LocalPlayer && FSlateApplication::IsInitialized() ? LocalPlayer->GetSlateUser() : TSharedPtr<FSlateUser>();
	const TSharedPtr<SWidget> Target = Widget ? Widget->GetCachedWidget() : TSharedPtr<SWidget>();
	FWidgetPath Path;
	if (!SlateUser || !Target || FSlateApplication::Get().IsDragDropping() || !FSlateApplication::Get().FindPathToWidget(Target.ToSharedRef(), Path))
	{
		return false;
	}

	// Stepping first, so the widget finds the highlight showing as focus comes to it, with either Always Show Highlight setting.
	if (State.IsPointing())
	{
		const EModularNavigationInput Previous = State.GetInput();
		State.SetInput(EModularNavigationInput::Keys);
		FinishInputChange(Previous);
	}

	// A widget that has the focus already keeps it, as Slate would take it off the widget and give it back.
	if (!SlateUser->HasFocus(Target) && !SlateUser->HasFocusedDescendants(Target.ToSharedRef()))
	{
		FSlateApplication::Get().SetUserFocus(static_cast<uint32>(SlateUser->GetUserIndex()), Path, EFocusCause::Navigation);
	}
	return true;
}

bool UModularUICursorSubsystem::IsPlayerMovingPointer() const
{
	// The player's own move was recorded before Slate handles it, and Slate records where a move took the cursor only once it has handled
	// it, so while it handles the player's move, the cursor's previous position is still where the cursor was before. A move Slate or Modular
	// UI makes where the cursor already is finds the previous position where the cursor is, and once the move is handled, or in a later
	// frame, the player's move is over.
	ULocalPlayer* LocalPlayer = GetLocalPlayer();
	const TSharedPtr<FSlateUser> SlateUser = LocalPlayer && FSlateApplication::IsInitialized() ? LocalPlayer->GetSlateUser() : TSharedPtr<FSlateUser>();
	if (!SlateUser || !LastPointerMoveFrame.IsSet() || LastPointerMoveFrame.GetValue() != GFrameCounter || !State.IsPointing() || !IsMouseAndKeyboardInUse())
	{
		return false;
	}
	return FVector2D(SlateUser->GetPreviousCursorPosition()) != LastPointerMovePosition;
}

bool UModularUICursorSubsystem::IsOwnInput(const FInputEvent& InputEvent) const
{
	ULocalPlayer* LocalPlayer = GetLocalPlayer();
	const TSharedPtr<FSlateUser> SlateUser = LocalPlayer ? LocalPlayer->GetSlateUser() : TSharedPtr<FSlateUser>();
	return SlateUser && SlateUser->GetUserIndex() == static_cast<int32>(InputEvent.GetUserIndex());
}

bool UModularUICursorSubsystem::IsMenuInput() const
{
	// The UI takes input, alone or with the game, as for a menu with Input Config Menu or Game And Menu, and the game viewport hasn't taken the
	// cursor, as it does during play.
	ULocalPlayer* LocalPlayer = GetLocalPlayer();
	const UCommonUIActionRouterBase* Router = LocalPlayer ? LocalPlayer->GetSubsystem<UCommonUIActionRouterBase>() : nullptr;
	const TSharedPtr<FSlateUser> SlateUser = LocalPlayer ? LocalPlayer->GetSlateUser() : TSharedPtr<FSlateUser>();
	const TSharedPtr<SViewport> Viewport = LocalPlayer && LocalPlayer->ViewportClient ? LocalPlayer->ViewportClient->GetGameViewportWidget() : TSharedPtr<SViewport>();
	const bool bViewportHasCursor = SlateUser && Viewport && SlateUser->DoesWidgetHaveCursorCapture(Viewport);
	return Router && Router->GetActiveInputMode() != ECommonInputMode::Game && !bViewportHasCursor;
}

bool UModularUICursorSubsystem::IsGameInput() const
{
	ULocalPlayer* LocalPlayer = GetLocalPlayer();
	const TSharedPtr<FSlateUser> SlateUser = LocalPlayer ? LocalPlayer->GetSlateUser() : TSharedPtr<FSlateUser>();
	const TSharedPtr<SViewport> Viewport = LocalPlayer && LocalPlayer->ViewportClient ? LocalPlayer->ViewportClient->GetGameViewportWidget() : TSharedPtr<SViewport>();
	return SlateUser && Viewport && ModularUI::IsGameWindowActive(LocalPlayer) && SlateUser->IsWidgetInFocusPath(Viewport);
}

bool UModularUICursorSubsystem::IsMouseAndKeyboardInUse() const
{
	const UCommonInputSubsystem* Input = UCommonInputSubsystem::Get(GetLocalPlayer());
	return Input && Input->GetCurrentInputType() == ECommonInputType::MouseAndKeyboard;
}

TOptional<FVector2D> UModularUICursorSubsystem::GetCursorPosition() const
{
	ULocalPlayer* LocalPlayer = GetLocalPlayer();
	const TSharedPtr<FSlateUser> SlateUser = LocalPlayer ? LocalPlayer->GetSlateUser() : TSharedPtr<FSlateUser>();
	return SlateUser ? TOptional<FVector2D>(FVector2D(SlateUser->GetCursorPosition())) : TOptional<FVector2D>();
}
