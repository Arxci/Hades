#include "ModularUICursorSubsystem.h"

#include "CommonInputSubsystem.h"
#include "CommonInputTypeEnum.h"
#include "CommonUITypes.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"
#include "Input/CommonUIActionRouterBase.h"
#include "Layout/WidgetPath.h"
#include "Widgets/SViewport.h"

#include "ModularUISettings.h"

/**
 * Watches one player's input for which hand moves the selection, and moves the cursor while the keyboard does. Registered after Common UI's
 * analog cursor, so its tick comes after Common UI's each frame: Common UI shows the cursor every frame the mouse and keyboard are in use,
 * keyboard navigation included, so it's hidden again after that. It only watches, and never takes input from anything.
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
		if (UModularUICursorSubsystem* Subsystem = Owner.Get())
		{
			Subsystem->HandleKeyDown(InKeyEvent);
		}
		return false;
	}

	virtual bool HandleAnalogInputEvent(FSlateApplication& SlateApp, const FAnalogInputEvent& InAnalogInputEvent) override
	{
		if (UModularUICursorSubsystem* Subsystem = Owner.Get())
		{
			Subsystem->HandleAnalogInput(InAnalogInputEvent);
		}
		return false;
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
		if (UModularUICursorSubsystem* Subsystem = Owner.Get())
		{
			Subsystem->HandlePointerPressed(MouseEvent);
		}
		return false;
	}

	virtual bool HandleMouseWheelOrGestureEvent(FSlateApplication& SlateApp, const FPointerEvent& InWheelEvent, const FPointerEvent* InGestureEvent) override
	{
		if (UModularUICursorSubsystem* Subsystem = Owner.Get())
		{
			Subsystem->HandlePointerPressed(InWheelEvent);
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
	Super::Initialize(Collection);

	if (FSlateApplication::IsInitialized())
	{
		Processor = MakeShared<FModularUICursorProcessor>(*this);
		FSlateApplication::Get().RegisterInputPreProcessor(Processor);
	}
}

void UModularUICursorSubsystem::Deinitialize()
{
	if (Processor)
	{
		if (FSlateApplication::IsInitialized())
		{
			FSlateApplication::Get().UnregisterInputPreProcessor(Processor);
		}
		Processor.Reset();
	}

	Super::Deinitialize();
}

void UModularUICursorSubsystem::BeginKeyboardNavigation()
{
	// The cursor rests where it is until it's moved onto the focused widget, on the next tick.
	CursorRest = GetCursorPosition().Get(CursorRest);
	CursorTarget.Reset();
	if (!bKeyboardNavigating)
	{
		bKeyboardNavigating = true;
		OnKeyboardNavigationChanged.Broadcast();
	}
}

void UModularUICursorSubsystem::EndKeyboardNavigation()
{
	if (!bKeyboardNavigating)
	{
		return;
	}
	bKeyboardNavigating = false;
	CursorTarget.Reset();

	// Shown at once, rather than when Common UI next shows it.
	ULocalPlayer* LocalPlayer = GetLocalPlayer();
	const TSharedPtr<FSlateUser> SlateUser = LocalPlayer ? LocalPlayer->GetSlateUser() : TSharedPtr<FSlateUser>();
	const UCommonInputSubsystem* Input = UCommonInputSubsystem::Get(LocalPlayer);
	if (SlateUser && Input && Input->GetCurrentInputType() == ECommonInputType::MouseAndKeyboard)
	{
		SlateUser->SetCursorVisibility(true);
	}
	OnKeyboardNavigationChanged.Broadcast();
}

bool UModularUICursorSubsystem::ConsumeFirstPress()
{
	const bool bWasPending = bFirstPressPending;
	bFirstPressPending = false;
	return bWasPending;
}

void UModularUICursorSubsystem::HandleKeyDown(const FKeyEvent& KeyEvent)
{
	// Only a key that moves focus hands over to stepping: a shortcut, such as I or a tab key, leaves the mouse in charge.
	const FKey Key = KeyEvent.GetKey();
	if (!IsOwnUser(static_cast<int32>(KeyEvent.GetUserIndex())) || Key.IsMouseButton()
		|| FSlateApplication::Get().GetNavigationDirectionFromKey(KeyEvent) == EUINavigation::Invalid)
	{
		return;
	}

	// The first press after the mouse, which Slate handles straight after this, only shows where focus is.
	if (ModularUI::IsFirstStep(GetDefault<UModularUISettings>()->bFirstPressShowsFocus, IsStepping(), KeyEvent.IsRepeat()))
	{
		bFirstPressPending = true;
	}

	// A gamepad's cursor is Common UI's to move.
	if (Key.IsGamepadKey())
	{
		bGamepadStepping = true;
	}
	else
	{
		BeginKeyboardNavigation();
	}
}

void UModularUICursorSubsystem::HandleAnalogInput(const FAnalogInputEvent& AnalogEvent)
{
	// A stick pushed as far as Slate takes as a direction. Asked here rather than of Slate's navigation setup, which times repeated presses as
	// it's asked.
	if (!IsOwnUser(static_cast<int32>(AnalogEvent.GetUserIndex())) || FMath::Abs(AnalogEvent.GetAnalogValue()) < 0.5f)
	{
		return;
	}
	if (ModularUI::IsFirstStep(GetDefault<UModularUISettings>()->bFirstPressShowsFocus, IsStepping(), /*bRepeat*/ false))
	{
		bFirstPressPending = true;
	}
	bGamepadStepping = true;
}

void UModularUICursorSubsystem::HandlePointerMoved(const FPointerEvent& PointerEvent)
{
	// Only as far as the player moves it: the cursor moved onto the focused widget, by this or by Common UI, lands where it rests.
	const FVector2D Position(PointerEvent.GetScreenSpacePosition());
	if (IsOwnUser(static_cast<int32>(PointerEvent.GetUserIndex())) && ModularUI::HasMouseMoved(CursorRest, Position))
	{
		HandOverToMouse(Position);
	}
}

void UModularUICursorSubsystem::HandlePointerPressed(const FPointerEvent& PointerEvent)
{
	// Not a gamepad's Accept, which Common UI turns into a press of the left mouse button at the focused widget.
	const UCommonInputSubsystem* Input = UCommonInputSubsystem::Get(GetLocalPlayer());
	const bool bSimulated = Input && Input->GetIsGamepadSimulatedClick();
	if (!bSimulated && IsOwnUser(static_cast<int32>(PointerEvent.GetUserIndex())))
	{
		HandOverToMouse(FVector2D(PointerEvent.GetScreenSpacePosition()));
	}
}

void UModularUICursorSubsystem::HandOverToMouse(const FVector2D& CursorPosition)
{
	bGamepadStepping = false;
	bFirstPressPending = false;
	CursorRest = CursorPosition;
	EndKeyboardNavigation();
}

void UModularUICursorSubsystem::TickCursor(FSlateApplication& SlateApp)
{
	// This frame's input is handled, so a first press nothing asked about, such as outside any menu, is over.
	bFirstPressPending = false;

	const EModularKeyboardCursor Mode = GetDefault<UModularUISettings>()->KeyboardCursor;
	ULocalPlayer* LocalPlayer = GetLocalPlayer();
	const TSharedPtr<FSlateUser> SlateUser = LocalPlayer ? LocalPlayer->GetSlateUser() : TSharedPtr<FSlateUser>();
	const UCommonInputSubsystem* Input = UCommonInputSubsystem::Get(LocalPlayer);
	const bool bMouseAndKeyboard = Input && Input->GetCurrentInputType() == ECommonInputType::MouseAndKeyboard;
	if (!bKeyboardNavigating || Mode == EModularKeyboardCursor::Leave || !SlateUser || !bMouseAndKeyboard || !IsMenuInput())
	{
		CursorTarget.Reset();
		return;
	}

	// Onto the middle of the focused widget, whenever focus moves or what has it moves, as Common UI's analog cursor does with a gamepad.
	const TSharedPtr<SWidget> Focused = SlateUser->GetFocusedWidget();
	const TSharedPtr<SViewport> Viewport = LocalPlayer->ViewportClient ? LocalPlayer->ViewportClient->GetGameViewportWidget() : TSharedPtr<SViewport>();
	FWidgetPath Path;
	if (Focused && Focused != Viewport && SlateApp.FindPathToWidget(Focused.ToSharedRef(), Path) && Path.Widgets.Num() > 0)
	{
		const FGeometry& Geometry = Path.Widgets.Last().Geometry;
		const FVector2D Size(Geometry.GetLocalSize());
		const FVector2D Center(Geometry.GetAbsolutePositionAtCoordinates(FVector2D(0.5, 0.5)));
		const bool bMoved = Focused != CursorTarget.Pin() || !Center.Equals(CursorTargetCenter, 0.5);
		if (bMoved && Size.X > UE_SMALL_NUMBER && Size.Y > UE_SMALL_NUMBER)
		{
			SlateUser->SetCursorPosition(Center);
			CursorTarget = Focused;
			CursorTargetCenter = Center;
			CursorRest = Center;
			OnCursorMoved.Broadcast();
		}
	}

	// As Common UI hides it with a gamepad. It shows it again each frame while the mouse and keyboard are in use, so this follows it.
	if (Mode == EModularKeyboardCursor::HideOnFocus)
	{
		SlateApp.SetPlatformCursorVisibility(false);
		SlateUser->SetCursorVisibility(false);
	}
}

bool UModularUICursorSubsystem::IsOwnUser(int32 UserIndex) const
{
	ULocalPlayer* LocalPlayer = GetLocalPlayer();
	const TSharedPtr<FSlateUser> SlateUser = LocalPlayer ? LocalPlayer->GetSlateUser() : TSharedPtr<FSlateUser>();
	return SlateUser && SlateUser->GetUserIndex() == UserIndex;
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

TOptional<FVector2D> UModularUICursorSubsystem::GetCursorPosition() const
{
	ULocalPlayer* LocalPlayer = GetLocalPlayer();
	const TSharedPtr<FSlateUser> SlateUser = LocalPlayer ? LocalPlayer->GetSlateUser() : TSharedPtr<FSlateUser>();
	return SlateUser ? TOptional<FVector2D>(FVector2D(SlateUser->GetCursorPosition())) : TOptional<FVector2D>();
}
