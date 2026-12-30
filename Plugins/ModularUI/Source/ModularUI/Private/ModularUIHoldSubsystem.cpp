#include "ModularUIHoldSubsystem.h"

#include "CommonInputSubsystem.h"
#include "CommonUITypes.h"
#include "Components/Widget.h"
#include "Containers/Ticker.h"
#include "CoreGlobals.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputSubsystems.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformTime.h"
#include "Input/CommonUIActionRouterBase.h"
#include "Input/UIActionBinding.h"
#include "InputAction.h"
#include "InputKeyEventArgs.h"
#include "TimerManager.h"

#include "ModularActivatableWidget.h"
#include "ModularUIHoldTimer.h"
#include "ModularUIInput.h"
#include "ModularUIPresses.h"
#include "ModularUISettings.h"

/**
 * Watches one local player's keys, and times their hold in progress from the core ticker, which runs with the game paused too. Knowing when a
 * key went down from before the hold starts, it times a hold from the press itself, and knowing when the last key came up, a key let go just
 * short of the time never completes it. Each frame of the hold, it checks the hold's binding still takes input.
 * It takes only the input that mustn't count: presses while a menu opens, the repeats of keys held back from the game, and the second click of
 * a click that closed a menu. And as the menus give the game its input back, it presses there the keys the game should have, for as long as
 * the player does.
 */
class FModularUIHoldProcessor final : public IInputProcessor, public TSharedFromThis<FModularUIHoldProcessor>
{
public:
	explicit FModularUIHoldProcessor(ULocalPlayer& InPlayer) : Player(&InPlayer)
	{
	}

	virtual ~FModularUIHoldProcessor() override
	{
		StopTicker();
		StopHandingKeys();
	}

	void NoteMenuOpened(const UModularActivatableWidget& Menu)
	{
		// From the first menu on, rather than as the player's subsystems start: a game can have an action router of its own, which starts after.
		const ULocalPlayer* LocalPlayer = Player.Get();
		UCommonUIActionRouterBase* Router = LocalPlayer ? LocalPlayer->GetSubsystem<UCommonUIActionRouterBase>() : nullptr;
		if (Router && Router != WatchedRouter.Get())
		{
			WatchedRouter = Router;
			Router->OnActiveInputModeChanged().AddSP(this, &FModularUIHoldProcessor::HandleInputModeChanged);
			HandleInputModeChanged(Router->GetActiveInputMode());
		}

		Presses.OnMenuOpened();
		OpeningMenus.Add({ &Menu, GFrameCounter });
	}

	void NoteMenuClosed()
	{
		Presses.OnMenuClosed(GFrameCounter);
	}

	bool IsMenuOpening(const UModularActivatableWidget& Menu) const
	{
		return OpeningMenus.ContainsByPredicate([&Menu](const FOpeningMenu& Opening) { return Opening.Menu.Get() == &Menu && Opening.IsWaiting(); });
	}

	bool NoteDeviceDisconnected(FInputDeviceId Device)
	{
		if (!Gamepad.IsValid() || Device != Gamepad)
		{
			return false;
		}
		Gamepad = INPUTDEVICEID_NONE;
		return true;
	}

	/** Common UI's input mode changed. In Menu, only the menus get input; in any other, the game does too. */
	void HandleInputModeChanged(ECommonInputMode InputMode)
	{
		ULocalPlayer* LocalPlayer = Player.Get();
		UWorld* World = LocalPlayer ? LocalPlayer->GetWorld() : nullptr;
		const bool bMenusOnly = InputMode == ECommonInputMode::Menu;
		if (!World || bMenusOnly == bMenusHaveInput)
		{
			return;
		}
		bMenusHaveInput = bMenusOnly;
		if (!bMenusHaveInput)
		{
			Presses.OnGameTakesInput(GFrameCounter, FindKeysGoingOn());
			StartHandingKeys();
			return;
		}

		// Common UI has just set the world's next timer tick to have the game forget every key, which comes only once a menu that pauses the
		// game has closed. A timer set now runs in that same tick.
		Presses.OnMenusTakeInput();
		StopHandingKeys();
		ForgettingWorld = World;
		ForgotFrame.Reset();
		World->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateSPLambda(this, [this]()
		{
			ForgettingWorld.Reset();
			ForgotFrame = GFrameCounter;
		}));
	}

	void Start(const TArray<FKey>& Keys, FUIActionBindingHandle InBinding, float HoldSeconds, const FSimpleDelegate& InOnComplete)
	{
		const bool bWasHolding = Timer.IsHolding();
		const FUIActionBindingHandle Replaced = Binding;
		if (!Timer.Start(Keys, HoldSeconds))
		{
			return;
		}

		// The hold of another press it replaced ends without its action, and its progress drops to 0.
		if (bWasHolding)
		{
			ShowProgress(Replaced, 0.0f);
		}
		Binding = InBinding;
		OnComplete = InOnComplete;
		HoldKeys = Keys;
		StartTicker();
	}

	/** Ends the hold in progress without running it. */
	void Cancel()
	{
		if (Timer.IsHolding())
		{
			Timer.Cancel();
			Finish(/*bCompleted*/ false);
		}
	}

	//~ Begin IInputProcessor Interface
	virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override
	{
		// This frame's presses are handled. A menu that has the input, or never got it, waits no more, even should another take it from there.
		Presses.SetActingKeys({});
		OpeningMenus.RemoveAll([](const FOpeningMenu& Opening) { return !Opening.IsWaiting(); });

		// Keys let go while the game is in the background never say so.
		if (!SlateApp.IsActive() && Timer.HasKeysDown())
		{
			Timer.ReleaseAll(FPlatformTime::Seconds());
			Presses.ReleaseAll();
		}
	}

	virtual bool HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override
	{
		if (!IsPlayersInput(InKeyEvent.GetUserIndex()))
		{
			return false;
		}
		if (!InKeyEvent.IsRepeat())
		{
			Timer.Press(InKeyEvent.GetKey(), FPlatformTime::Seconds());
			Presses.Press(InKeyEvent.GetKey(), InKeyEvent.GetInputDeviceId());
			if (InKeyEvent.GetKey().IsGamepadKey())
			{
				Gamepad = InKeyEvent.GetInputDeviceId();
			}
		}
		return Presses.IsHeldBack(InKeyEvent.GetKey()) || IsAnyMenuOpening();
	}

	virtual bool HandleKeyUpEvent(FSlateApplication& SlateApp, const FKeyEvent& InKeyEvent) override
	{
		if (IsPlayersInput(InKeyEvent.GetUserIndex()))
		{
			Timer.Release(InKeyEvent.GetKey(), FPlatformTime::Seconds());
			Presses.Release(InKeyEvent.GetKey());
		}
		return false;
	}

	/** A trigger is a button and an axis, and goes on, or is held back, as both. */
	virtual bool HandleAnalogInputEvent(FSlateApplication& SlateApp, const FAnalogInputEvent& InAnalogInputEvent) override
	{
		return IsPlayersInput(InAnalogInputEvent.GetUserIndex()) && Presses.IsHeldBack(InAnalogInputEvent.GetKey());
	}

	virtual bool HandleMouseButtonDownEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override
	{
		if (!IsPlayersInput(MouseEvent.GetUserIndex()))
		{
			return false;
		}
		PressMouseButton(MouseEvent);
		return IsAnyMenuOpening();
	}

	virtual bool HandleMouseButtonUpEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override
	{
		if (IsPlayersInput(MouseEvent.GetUserIndex()))
		{
			Timer.Release(MouseEvent.GetEffectingButton(), FPlatformTime::Seconds());
			Presses.Release(MouseEvent.GetEffectingButton());
		}
		return false;
	}

	/**
	 * The second of two quick presses of a mouse button comes as a double-click: a press like the first. While a menu opens, that menu keeps it
	 * itself, as it may use the second click of the click that opened it.
	 */
	virtual bool HandleMouseButtonDoubleClickEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override
	{
		if (!IsPlayersInput(MouseEvent.GetUserIndex()))
		{
			return false;
		}
		const bool bKept = Presses.IsSecondClickOfClose(MouseEvent.GetEffectingButton());
		PressMouseButton(MouseEvent);
		return bKept;
	}

	virtual const TCHAR* GetDebugName() const override { return TEXT("ModularUIHold"); }
	//~ End IInputProcessor Interface

private:
	/** A menu that opened, and the frame it did in. */
	struct FOpeningMenu
	{
		TWeakObjectPtr<const UModularActivatableWidget> Menu;
		uint64 Frame = 0;

		/** Whether it's still open, and waits for Common UI to give it the input. */
		bool IsWaiting() const
		{
			const UModularActivatableWidget* Opened = Menu.Get();
			return Opened && Opened->IsActivated() && ModularUI::ShouldMenuAwaitInput(Opened->IsTakingInput(), GFrameCounter - Frame);
		}
	};

	/** A key pressed in the game from here, and the frame it was pressed in. */
	struct FKeyInGame
	{
		FModularUIPresses::FKeyForGame Press;
		uint64 Frame = 0;
	};

	bool IsAnyMenuOpening() const
	{
		return OpeningMenus.ContainsByPredicate([](const FOpeningMenu& Opening) { return Opening.IsWaiting(); });
	}

	void PressMouseButton(const FPointerEvent& MouseEvent)
	{
		using EPressKind = FModularUIPresses::EPressKind;
		const UCommonInputSubsystem* Input = UCommonInputSubsystem::Get(Player.Get());
		const EPressKind Kind = MouseEvent.IsTouchEvent() ? EPressKind::Touch
			: Input && Input->GetIsGamepadSimulatedClick() ? EPressKind::GamepadClick : EPressKind::Key;
		Timer.Press(MouseEvent.GetEffectingButton(), FPlatformTime::Seconds());
		Presses.Press(MouseEvent.GetEffectingButton(), MouseEvent.GetInputDeviceId(), Kind);
	}

	/** Whether input came from the player's own devices, as Slate tells players apart, so another player's press never holds this one's. */
	bool IsPlayersInput(uint32 UserIndex) const
	{
		ULocalPlayer* LocalPlayer = Player.Get();
		const TSharedPtr<FSlateUser> SlateUser = LocalPlayer ? LocalPlayer->GetSlateUser() : TSharedPtr<FSlateUser>();
		return SlateUser && static_cast<uint32>(SlateUser->GetUserIndex()) == UserIndex;
	}

	/** Whether the hold's binding still takes input: it's one of the player's active bindings, such as those action bars show. */
	bool IsBindingActive() const
	{
		ULocalPlayer* LocalPlayer = Player.Get();
		UCommonUIActionRouterBase* Router = LocalPlayer ? LocalPlayer->GetSubsystem<UCommonUIActionRouterBase>() : nullptr;
		return Router && Binding.IsValid() && Router->GatherActiveBindings().Contains(Binding);
	}

	void StartTicker()
	{
		if (!TickerHandle.IsValid())
		{
			TickerHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateRaw(this, &FModularUIHoldProcessor::TickHold));
		}
	}

	void StopTicker()
	{
		if (TickerHandle.IsValid())
		{
			FTSTicker::GetCoreTicker().RemoveTicker(TickerHandle);
			TickerHandle = FTSTicker::FDelegateHandle();
		}
	}

	bool TickHold(float DeltaTime)
	{
		// The action a hold runs can take the player's subsystem away, such as by removing the player, so this lives until it returns.
		const TSharedRef<FModularUIHoldProcessor> KeepAlive = AsShared();

		// Its binding stopped taking input, such as under a menu that opened over its widget, or as its widget closed or unbound it: the hold
		// goes without its action.
		if (Timer.IsHolding() && !IsBindingActive())
		{
			Timer.Cancel();
			Finish(/*bCompleted*/ false);
		}

		float Progress = 0.0f;
		switch (Timer.Advance(FPlatformTime::Seconds(), Progress))
		{
		case FModularUIHoldTimer::EStep::Holding:
			ShowProgress(Binding, Progress);
			break;
		case FModularUIHoldTimer::EStep::Completed:
			Finish(/*bCompleted*/ true);
			break;
		case FModularUIHoldTimer::EStep::Cancelled:
			Finish(/*bCompleted*/ false);
			break;
		case FModularUIHoldTimer::EStep::None:
			break;
		}

		// The action that just ran can start another hold, which this ticker goes on to time.
		if (Timer.IsHolding())
		{
			return true;
		}
		TickerHandle = FTSTicker::FDelegateHandle();
		return false;
	}

	static void ShowProgress(const FUIActionBindingHandle& ShownBinding, float Progress)
	{
		if (const TSharedPtr<FUIActionBinding> FoundBinding = FUIActionBinding::FindBinding(ShownBinding))
		{
			FoundBinding->OnHoldActionProgressed.Broadcast(Progress);
		}
	}

	/**
	 * Ends the hold the timer just ended. Completed, it reports 1 first, so a button can show the hold finished. Either way the progress drops
	 * to 0 at once, and the hold is over before the action runs, so the action can start another.
	 */
	void Finish(bool bCompleted)
	{
		const FUIActionBindingHandle Ended = Binding;
		const FSimpleDelegate Completed = OnComplete;
		const TArray<FKey> Held = HoldKeys;
		Binding = FUIActionBindingHandle();
		OnComplete.Unbind();
		HoldKeys.Reset();

		if (bCompleted)
		{
			ShowProgress(Ended, 1.0f);
		}
		ShowProgress(Ended, 0.0f);
		if (bCompleted)
		{
			// The keys held act now, as a key does while its press is handled, such as when the action closes a menu.
			Presses.SetActingKeys(Held);
			Completed.ExecuteIfBound();
			Presses.SetActingKeys({});
		}
	}

	/** The keys the player has for the project's Actions Held Through Menus now. */
	TArray<FKey> FindKeysGoingOn() const
	{
		const ULocalPlayer* LocalPlayer = Player.Get();
		const UEnhancedInputLocalPlayerSubsystem* EnhancedInput = LocalPlayer ? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
		TArray<FKey> Keys;
		for (const TSoftObjectPtr<UInputAction>& HeldAction : GetDefault<UModularUISettings>()->ActionsHeldThroughMenus)
		{
			// One that isn't loaded is in no mapping context the player has.
			if (const UInputAction* Loaded = EnhancedInput ? HeldAction.Get() : nullptr)
			{
				Keys.Append(EnhancedInput->QueryKeysMappedToAction(Loaded));
			}
		}
		return Keys;
	}

	/** Hands the game its keys, at once and then each frame, for as long as there may be more to do. */
	void StartHandingKeys()
	{
		if (HandKeys() && !HandKeysHandle.IsValid())
		{
			HandKeysHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateSPLambda(this, [this](float)
			{
				if (HandKeys())
				{
					return true;
				}
				HandKeysHandle = FTSTicker::FDelegateHandle();
				return false;
			}));
		}
	}

	/**
	 * Presses the keys in the game that it should have, once it has forgotten those from before the menu, and lets go there of those the
	 * player let go. A release may not reach the game by itself, such as that of a mouse button pressed while a menu still showed under the
	 * cursor. Returns whether there may be more to do: a key pressed here is still down, or one held back may go on yet.
	 */
	bool HandKeys()
	{
		// What the game does with a key can take the player's subsystem away, such as by removing the player, so this lives until it returns.
		const TSharedRef<FModularUIHoldProcessor> KeepAlive = AsShared();

		ULocalPlayer* LocalPlayer = Player.Get();
		UWorld* World = LocalPlayer ? LocalPlayer->GetWorld() : nullptr;
		APlayerController* PlayerController = World ? LocalPlayer->GetPlayerController(World) : nullptr;
		if (!PlayerController || World == ForgettingWorld.Get())
		{
			return true;
		}

		// Forgetting a key lets it go, which only counts as the game looks at its keys in the next frame. A press before that would come with
		// that release, and the game takes the two together for a key that's still up.
		if (ForgotFrame.IsSet())
		{
			if (ForgotFrame.GetValue() == GFrameCounter)
			{
				return true;
			}
			ForgotFrame.Reset();
			Presses.OnGameForgotKeys(FindKeysGoingOn());
		}

		// One let go at once stays down until the next frame ends, as the game may have looked at its keys in this one before it was pressed.
		TArray<FModularUIPresses::FKeyForGame> LetGo;
		KeysInGame.RemoveAll([this, &LetGo](const FKeyInGame& InGame)
		{
			const bool bOver = GFrameCounter > InGame.Frame && !Presses.IsDown(InGame.Press.Key);
			if (bOver)
			{
				LetGo.Add(InGame.Press);
			}
			return bOver;
		});

		FViewport* Viewport = LocalPlayer->ViewportClient ? LocalPlayer->ViewportClient->Viewport : nullptr;
		for (const FModularUIPresses::FKeyForGame& Key : LetGo)
		{
			if (PlayerController->IsInputKeyDown(Key.Key))
			{
				PlayerController->InputKey(FInputKeyEventArgs(Viewport, Key.Device, Key.Key, IE_Released, FPlatformTime::Cycles64()));
			}
		}
		for (const FModularUIPresses::FKeyForGame& Key : Presses.TakeKeysForGame(FindKeysGoingOn()))
		{
			if (!PlayerController->IsInputKeyDown(Key.Key))
			{
				KeysInGame.Add({ Key, GFrameCounter });
				PlayerController->InputKey(FInputKeyEventArgs(Viewport, Key.Device, Key.Key, IE_Pressed, FPlatformTime::Cycles64()));
			}
		}
		return !KeysInGame.IsEmpty() || Presses.MayMoreGoOn();
	}

	/** Menus take the input: the game forgets every key by itself. */
	void StopHandingKeys()
	{
		KeysInGame.Reset();
		if (HandKeysHandle.IsValid())
		{
			FTSTicker::GetCoreTicker().RemoveTicker(HandKeysHandle);
			HandKeysHandle = FTSTicker::FDelegateHandle();
		}
	}

	TWeakObjectPtr<ULocalPlayer> Player;
	TWeakObjectPtr<UCommonUIActionRouterBase> WatchedRouter;
	FModularUIHoldTimer Timer;
	FModularUIPresses Presses;
	TArray<FOpeningMenu> OpeningMenus;

	/** The gamepad the player pressed something on last, until it's disconnected. */
	FInputDeviceId Gamepad = INPUTDEVICEID_NONE;

	/** The hold in progress: its binding, the keys that hold it, and what runs once it completes. */
	FUIActionBindingHandle Binding;
	TArray<FKey> HoldKeys;
	FSimpleDelegate OnComplete;

	FTSTicker::FDelegateHandle TickerHandle;

	/** Common UI's input mode is Menu. */
	bool bMenusHaveInput = false;

	/** The world where the game still has to forget the keys it had before the menus took the input, so a key pressed there now wouldn't last. */
	TWeakObjectPtr<UWorld> ForgettingWorld;

	/** The frame it was made to forget them in, until it has looked at its keys again. */
	TOptional<uint64> ForgotFrame;

	/** The keys pressed in the game from here that it still has, and what goes on handing them over, each frame. */
	TArray<FKeyInGame> KeysInGame;
	FTSTicker::FDelegateHandle HandKeysHandle;
};

UModularUIHoldSubsystem* UModularUIHoldSubsystem::Get(const UWidget& Widget)
{
	return ULocalPlayer::GetSubsystem<UModularUIHoldSubsystem>(Widget.GetOwningLocalPlayer());
}

void UModularUIHoldSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	// First at the time it's registered, so it sees every press before whatever comes after it, which may take it.
	ULocalPlayer* LocalPlayer = GetLocalPlayer();
	if (LocalPlayer && FSlateApplication::IsInitialized())
	{
		Processor = MakeShared<FModularUIHoldProcessor>(*LocalPlayer);
		FSlateApplication::Get().RegisterInputPreProcessor(Processor, 0);
	}
}

void UModularUIHoldSubsystem::Deinitialize()
{
	if (Processor)
	{
		Processor->Cancel();
		if (FSlateApplication::IsInitialized())
		{
			FSlateApplication::Get().UnregisterInputPreProcessor(Processor);
		}
	}
	Processor.Reset();

	Super::Deinitialize();
}

void UModularUIHoldSubsystem::StartHold(const UInputAction& InputAction, FUIActionBindingHandle ActionBinding, float HoldSeconds, const FSimpleDelegate& OnComplete)
{
	if (!Processor)
	{
		return;
	}

	// The keys the player has mapped to it now, so a rebound key holds it.
	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	UEnhancedInputLocalPlayerSubsystem* EnhancedInput = LocalPlayer ? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
	const TArray<FKey> Keys = EnhancedInput ? EnhancedInput->QueryKeysMappedToAction(&InputAction) : TArray<FKey>();
	Processor->Start(Keys, ActionBinding, HoldSeconds, OnComplete);
}

void UModularUIHoldSubsystem::NoteMenuOpened(const UModularActivatableWidget& Menu)
{
	if (Processor)
	{
		Processor->NoteMenuOpened(Menu);
	}
}

bool UModularUIHoldSubsystem::IsMenuOpening(const UModularActivatableWidget& Menu) const
{
	return Processor && Processor->IsMenuOpening(Menu);
}

void UModularUIHoldSubsystem::NoteMenuClosed()
{
	if (Processor)
	{
		Processor->NoteMenuClosed();
	}
}

bool UModularUIHoldSubsystem::NoteDeviceDisconnected(FInputDeviceId Device)
{
	return Processor && Processor->NoteDeviceDisconnected(Device);
}
