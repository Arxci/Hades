#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Blueprint/WidgetTree.h"
#include "CommonInputSettings.h"
#include "CommonInputSubsystem.h"
#include "CommonUserWidget.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Containers/Ticker.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"
#include "GameFramework/PlayerInput.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "HAL/PlatformTime.h"
#include "ICommonInputModule.h"
#include "Input/CommonUIActionRouterBase.h"
#include "Input/Events.h"
#include "InputCoreTypes.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"
#include "TimerManager.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UnrealType.h"
#include "Widgets/CommonActivatableWidgetContainer.h"
#include "Widgets/SOverlay.h"

#include "Layers/ModularUISubsystem.h"
#include "ModularUIGameplayTags.h"
#include "ModularUISettings.h"
#include "Tests/ModularUITestPlayer.h"
#include "Tests/ModularUITestScreen.h"
#include "Tests/ModularUITestTypes.h"


/**
 * The first player with a screen to open menus on, for tests of who gets a press. As on a game's root layout, there's a layer for the HUD, one
 * over it for menus, and one over that for dialogs, and an open HUD leaves the input to the game. Nothing moves on until a test lets a frame pass.
 */
class FModularUITestMenus
{
public:
	/** How long a frame takes. A test menu fades in or out in four. */
	static constexpr float FrameTime = 0.025f;

	explicit FModularUITestMenus(FAutomationTestBase& Test) : Player(Test)
	{
		// Common UI warns each time who gets input changes, as there's no game window to change it in.
		Test.AddExpectedMessagePlain(TEXT("ViewportWidget was null"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, /*Occurrences*/ 0);

		FClassProperty& Data = GetInputDataProperty();
		InputDataBefore.Reset(Cast<UClass>(Data.GetObjectPropertyValue_InContainer(&ICommonInputModule::GetSettings())));
		Data.SetObjectPropertyValue_InContainer(&ICommonInputModule::GetSettings(), UModularUITestInputData::StaticClass());

		// In the game, Common UI also has it forget its keys at the world's next tick once menus take the input. Without a window, this does.
		APlayerController* Controller = Player.Controller;
		GetRouter().OnActiveInputModeChanged().AddWeakLambda(Controller, [Controller](ECommonInputMode Mode)
		{
			if (Mode == ECommonInputMode::Menu)
			{
				Controller->GetWorldTimerManager().SetTimerForNextTick(Controller, &APlayerController::FlushPressedKeys);
			}
		});

		// The player is at the keyboard, whatever the project starts with.
		GetInput().SetCurrentInputType(ECommonInputType::MouseAndKeyboard);

		Root.Reset(CreateWidget<UCommonUserWidget>(Player.Controller, UCommonUserWidget::StaticClass()));
		UOverlay* Layers = Root->WidgetTree->ConstructWidget<UOverlay>();
		Root->WidgetTree->RootWidget = Layers;
		for (const FGameplayTag& Tag : { ModularUIGameplayTags::UI_Layer_Game.GetTag(), ModularUIGameplayTags::UI_Layer_Menu.GetTag(), ModularUIGameplayTags::UI_Layer_Modal.GetTag() })
		{
			UCommonActivatableWidgetStack* Layer = Root->WidgetTree->ConstructWidget<UCommonActivatableWidgetStack>();
			Layer->SetTransitionDuration(0.0f);
			UOverlaySlot* LayerSlot = Layers->AddChildToOverlay(Layer);
			LayerSlot->SetHorizontalAlignment(HAlign_Fill);
			LayerSlot->SetVerticalAlignment(VAlign_Fill);
			GetSubsystem().RegisterLayer(Tag, Layer);
		}

		Screen = MakeUnique<FModularUITestScreen>(Root->TakeWidget());
		FSlateApplication::Get().RegisterVirtualWindow(Screen->GetWindow());
		FocusBefore = GetSlateUser().GetFocusedWidget();

		HUD = &Open(ModularUIGameplayTags::UI_Layer_Game, EModularUIInputMode::Game);
		PassFrames(4);
	}

	~FModularUITestMenus()
	{
		// With a gamepad, the cursor would stay hidden.
		GetInput().SetCurrentInputType(ECommonInputType::MouseAndKeyboard);
		LeaveScreen();
		FSlateApplication::Get().UnregisterVirtualWindow(Screen->GetWindow());
		if (FocusBefore)
		{
			FSlateApplication::Get().SetUserFocus(0, FocusBefore);
		}
		FSlateApplication::Get().ProcessApplicationActivationEvent(bWasActive);
		GetInputDataProperty().SetObjectPropertyValue_InContainer(&ICommonInputModule::GetSettings(), InputDataBefore.Get());
	}
	UE_NONCOPYABLE(FModularUITestMenus);

	/** Opens a menu on a layer. It's drawn, and gets the input, as the next frame passes. */
	UModularUITestMenu& Open(FGameplayTag Layer, EModularUIInputMode Mode = EModularUIInputMode::Menu, bool bPausesGame = false)
	{
		return *GetSubsystem().PushWidgetToLayer<UModularUITestMenu>(Layer, UModularUITestMenu::StaticClass(), [Mode, bPausesGame](UModularUITestMenu& Menu)
		{
			Menu.SetInputMode(Mode);
			Menu.SetPausesGame(bPausesGame);
		});
	}

	/** Opens a menu on a layer, and lets it fade in. */
	UModularUITestMenu& OpenFully(FGameplayTag Layer, EModularUIInputMode Mode = EModularUIInputMode::Menu)
	{
		UModularUITestMenu& Menu = Open(Layer, Mode);
		PassFrames(5);
		return Menu;
	}

	/** Opens a new menu that Lay Out has given its pages, and lets it fade in. */
	UModularUITestMenu& OpenWithTabs(TFunction<void(UModularUITestMenu&)> LayOut, EModularUIInputMode Mode = EModularUIInputMode::Menu)
	{
		const TGuardValue<TFunction<void(UModularUITestMenu&)>> LaidOut(UModularUITestMenu::LayOut, MoveTemp(LayOut));
		return OpenFully(ModularUIGameplayTags::UI_Layer_Menu, Mode);
	}

	/** Has the screen be the game's window, with the player at it, rather than at another one, such as the editor's. A menu lights nothing otherwise. */
	void BringToFront()
	{
		FSlateApplication::Get().ProcessApplicationActivationEvent(true);
		GetLocalPlayer().ViewportClient->SetViewportOverlayWidget(Screen->GetWindow(), SNew(SOverlay));

		// To Slate, the window with the focus in it is the active one.
		FocusGame();
	}

	/** Puts focus where the game has it, as Common UI does as the last menu closes: in the game on its viewport, here on the HUD. */
	void FocusGame() { FSlateApplication::Get().SetUserFocus(0, HUD->First->GetCachedWidget()); }

	/** Opens a page of a menu, as a click on its tab does, and lets it come in. */
	void OpenPage(const UModularUITestMenu& Menu, int32 Index)
	{
		Menu.GetTabs().OpenTabAtIndex(Index);
		PassFrames(5);
	}

	/**
	 * Lets the frame pass, in the engine's order: its input is over, the game looks at its keys, the world moves on, the screen is drawn, and
	 * then comes what waits for the end of a frame, AtItsEnd first.
	 */
	void PassFrame(TFunctionRef<void()> AtItsEnd = []() {})
	{
		// Ticking a test's world counts the frame as passed, which it only is once the rest of it has.
		const uint64 Frame = GFrameCounter;
		FSlateApplication::Get().FinishedInputThisFrame();
		LookAtKeys();
		Player.Tick(FrameTime);
		GFrameCounter = Frame;
		Screen->Draw(FrameTime);
		AtItsEnd();
		FTSTicker::GetCoreTicker().Tick(FrameTime);
		GFrameCounter = Frame + 1;
	}

	void PassFrames(int32 Count)
	{
		for (int32 Frame = 0; Frame < Count; ++Frame)
		{
			PassFrame();
		}
	}

	/** Presses a key, or repeats it, as the system does while it's held. Whether it was kept from every widget and the game. */
	bool Press(const FKey& Key, bool bIsRepeat = false)
	{
		const FKeyEvent Event(Key, FModifierKeysState(), 0u, bIsRepeat, 0, 0);
		return SendKey(Event, bIsRepeat ? IE_Repeat : IE_Pressed, [&Event](FSlateApplication& Slate) { return Slate.ProcessKeyDownEvent(Event); });
	}

	void Release(const FKey& Key)
	{
		const FKeyEvent Event(Key, FModifierKeysState(), 0u, /*bIsRepeat*/ false, 0, 0);
		SendKey(Event, IE_Released, [&Event](FSlateApplication& Slate) { return Slate.ProcessKeyUpEvent(Event); });
	}

	/** Taps a key that an open menu has bound, such as one for its tabs, as the game's viewport hands it to Common UI. */
	void TapBound(const FKey& Key)
	{
		GetRouter().ProcessInput(Key, IE_Pressed);
		GetRouter().ProcessInput(Key, IE_Released);
	}

	/** Taps a gamepad's button, or pushes a stick for a moment, as this player, or another one, does. No widget gets it. */
	void TapGamepad(FInputDeviceId Gamepad, const FKey& Key, int32 UserIndex = 0)
	{
		const FKeyEvent Event(Key, FModifierKeysState(), Gamepad, /*bIsRepeat*/ false, 0, 0, UserIndex);
		IsKept(/*bGoesOn*/ false, [&Event](FSlateApplication& Slate)
		{
			Slate.ProcessKeyDownEvent(Event);
			Slate.ProcessKeyUpEvent(Event);
		});
	}

	/** Disconnects a gamepad, as the system says it: it's no player's any more by then. */
	void DisconnectGamepad(FInputDeviceId Gamepad)
	{
		IPlatformInputDeviceMapper::Get().GetOnInputDeviceConnectionChange().Broadcast(EInputDeviceConnectionState::Disconnected, PLATFORMUSERID_NONE, Gamepad);
	}

	/** Clicks. Whether the click was kept from whatever is under the cursor, which never gets it: it's the editor. */
	bool Click()
	{
		const bool bKept = PressMouse();
		ReleaseMouse();
		return bKept;
	}

	/** Presses the left mouse button, so soon after a click that Slate makes a double-click of it, or not. Whether it was kept, as Click says. */
	bool PressMouse(bool bDoubleClick = false)
	{
		const TSet<FKey> Down{ EKeys::LeftMouseButton };
		return IsKept(/*bGoesOn*/ false, [&](FSlateApplication& Slate)
		{
			if (bDoubleClick)
			{
				Slate.ProcessMouseButtonDoubleClickEvent(nullptr, MakeMouseEvent(Down));
			}
			else
			{
				Slate.ProcessMouseButtonDownEvent(nullptr, MakeMouseEvent(Down));
			}
		});
	}

	void ReleaseMouse()
	{
		const TSet<FKey> None;
		IsKept(/*bGoesOn*/ false, [&](FSlateApplication& Slate) { Slate.ProcessMouseButtonUpEvent(MakeMouseEvent(None)); });
	}

	/** Whether the game has a key down, once it has looked at its keys again. */
	bool IsDownInGame(const FKey& Key)
	{
		LookAtKeys();
		return Player.Controller->IsInputKeyDown(Key);
	}

	/** How many menus were drawn last, the HUD among them. */
	int32 CountDrawn() const
	{
		int32 Count = 0;
		for (const FIntRect& Box : Screen->GetBoxes())
		{
			Count += Box == FIntRect(0, 0, 400, 300) ? 1 : 0;
		}
		return Count;
	}

	/** Whether focus is on a widget, or on something in it, such as the button in a user widget that is one. */
	bool HasFocus(const UWidget& Widget) const
	{
		const TSharedPtr<SWidget> Slate = Widget.GetCachedWidget();
		return Slate && (GetSlateUser().HasFocus(Slate).IsSet() || GetSlateUser().HasFocusedDescendants(Slate.ToSharedRef()));
	}

	/** Everything on the screen goes at once, as it does when the level changes. */
	void LeaveScreen() { Screen->GetWindow()->SetContent(SNullWidget::NullWidget); }

	UWorld& GetWorld() const { return Player.GetWorld(); }
	ULocalPlayer& GetLocalPlayer() const { return Player.GetLocalPlayer(); }
	FSlateUser& GetSlateUser() const { return *GetLocalPlayer().GetSlateUser(); }
	UCommonInputSubsystem& GetInput() const { return *UCommonInputSubsystem::Get(&GetLocalPlayer()); }
	UModularUISubsystem& GetSubsystem() const { return *UModularUISubsystem::Get(&GetLocalPlayer()); }

	UModularUITestMenu* HUD = nullptr;

private:
	/** The game looks at its keys, as the player's controller has it do in every frame of play. */
	void LookAtKeys() { Player.Controller->PlayerInput->ProcessInputStack({}, FrameTime, GetWorld().IsPaused()); }

	/** The last of Slate's processors, which get input before any widget does: what comes this far, none of them kept. */
	class FLastProcessor final : public IInputProcessor
	{
	public:
		explicit FLastProcessor(bool bInGoesOn) : bGoesOn(bInGoesOn)
		{
		}

		//~ Begin IInputProcessor Interface
		virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override {}
		virtual bool HandleKeyDownEvent(FSlateApplication& SlateApp, const FKeyEvent& KeyEvent) override { return Get(); }
		virtual bool HandleKeyUpEvent(FSlateApplication& SlateApp, const FKeyEvent& KeyEvent) override { return Get(); }
		virtual bool HandleMouseButtonDownEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override { return Get(); }
		virtual bool HandleMouseButtonDoubleClickEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override { return Get(); }
		virtual bool HandleMouseButtonUpEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override { return Get(); }
		//~ End IInputProcessor Interface

		bool bGotInput = false;

	private:
		bool Get()
		{
			bGotInput = true;
			return !bGoesOn;
		}

		/** Whether the input goes on to the widgets. */
		bool bGoesOn = false;
	};

	/**
	 * Sends input of a key to the screen, if focus is there. What nothing there uses, the game gets, as its viewport hands it on, unless menus
	 * have the input alone. Whether it was kept from both.
	 */
	bool SendKey(const FKeyEvent& Key, EInputEvent Event, TFunctionRef<bool(FSlateApplication&)> Send)
	{
		bool bUsed = false;
		const bool bIsForScreen = IsFocusOnScreen();
		const bool bKept = IsKept(bIsForScreen, [&](FSlateApplication& Slate) { bUsed = Send(Slate) && bIsForScreen; });
		if (!bKept && !bUsed && GetRouter().GetActiveInputMode() != ECommonInputMode::Menu)
		{
			Player.Controller->InputKey(FInputKeyEventArgs(/*Viewport*/ nullptr, Key.GetInputDeviceId(), Key.GetKey(), Event, FPlatformTime::Cycles64()));
		}
		return bKept;
	}

	/** Sends input, and lets it go on to the widgets or not. Whether it was kept from them before that. */
	static bool IsKept(bool bGoesOn, TFunctionRef<void(FSlateApplication&)> Send)
	{
		const TSharedRef<FLastProcessor> Last = MakeShared<FLastProcessor>(bGoesOn);
		FSlateApplication& Slate = FSlateApplication::Get();
		Slate.RegisterInputPreProcessor(Last);
		Send(Slate);
		Slate.UnregisterInputPreProcessor(Last);
		return !Last->bGotInput;
	}

	/** An event of the left mouse button, which only points at the buttons that are down. */
	static FPointerEvent MakeMouseEvent(const TSet<FKey>& Down)
	{
		return FPointerEvent(/*UserIndex*/ 0u, FSlateApplicationBase::CursorPointerIndex, FVector2f::ZeroVector, FVector2f::ZeroVector, Down,
			EKeys::LeftMouseButton, /*WheelDelta*/ 0.0f, FModifierKeysState());
	}

	/** Whether a key would go to the test's screen, and not to the editor. */
	bool IsFocusOnScreen() const { return GetSlateUser().HasFocusedDescendants(Screen->GetWindow()); }

	UCommonUIActionRouterBase& GetRouter() const { return *GetLocalPlayer().GetSubsystem<UCommonUIActionRouterBase>(); }

	/** What Common Input has loaded of the project's Common UI Input Data, which holds Accept. It's private to it. */
	static FClassProperty& GetInputDataProperty()
	{
		return *FindFProperty<FClassProperty>(UCommonInputSettings::StaticClass(), TEXT("InputDataClass"));
	}

	FModularUITestPlayer Player;
	TStrongObjectPtr<UClass> InputDataBefore;

	/** Whatever the project says, one highlight always shows, so a menu that opens takes focus by itself, too, not only from Common UI. */
	TGuardValue<bool> AlwaysShowHighlight{ GetMutableDefault<UModularUISettings>()->bAlwaysShowHighlight, true };
	TStrongObjectPtr<UCommonUserWidget> Root;
	TUniquePtr<FModularUITestScreen> Screen;

	/** What had the keyboard before the test, such as the editor's own window. It gets it back. */
	TSharedPtr<SWidget> FocusBefore;

	/** Whether the player was at one of the editor's windows before the test, and not at another program. */
	bool bWasActive = FSlateApplication::Get().IsActive();
};


/**
 * A mouse of the test's own, so the one of whoever runs the test stays where it is. Slate only looks in real windows for what's under the cursor,
 * so here a menu gets what the mouse does by having it captured, once whatever gets input before the widgets has seen it.
 */
class FModularUITestMouse
{
public:
	FModularUITestMouse(const FModularUITestMenus& Menus, const FVector2D& Position)
		: Controller(*Menus.GetLocalPlayer().PlayerController), User(Menus.GetSlateUser()), SystemPosition(Position)
	{
		FSlateApplication::Get().UsePlatformCursorForCursorUser(false);
		User.SetCursorPosition(Position);
	}

	~FModularUITestMouse()
	{
		User.ReleaseCursorCapture();
		FSlateApplication::Get().UsePlatformCursorForCursorUser(true);
	}
	UE_NONCOPYABLE(FModularUITestMouse);

	/** A menu gets what it does from now on. */
	void CaptureFor(const UWidget& Menu)
	{
		const TSharedRef<SWidget> Slate = Menu.GetCachedWidget().ToSharedRef();
		FWidgetPath Path;
		verify(FSlateApplication::Get().FindPathToWidget(Slate, Path) && User.SetCursorCaptor(Slate, Path));
	}

	/** Moves it there. Slate hears of it from the system, which measures from where it last said the mouse was. */
	void MoveTo(const FVector2D& Position)
	{
		const TSet<FKey> NoneDown;
		const FPointerEvent Move(static_cast<uint32>(User.GetUserIndex()), FSlateApplicationBase::CursorPointerIndex, Position, SystemPosition, NoneDown,
			EKeys::Invalid, /*WheelDelta*/ 0.0f, FModifierKeysState());
		SystemPosition = Position;
		FSlateApplication::Get().ProcessMouseMoveEvent(Move);
		User.SetCursorPosition(Position);
	}

	/**
	 * What Common UI does in a game's window as a menu takes the input from play, which hides the cursor: it shows it again and puts it in the middle
	 * of the screen, here wherever a test says. The system then says that it's there, as if the player had moved it.
	 */
	void ShowAt(const FVector2D& Position)
	{
		Controller.SetShowMouseCursor(true);
		User.SetCursorPosition(Position);
		MoveTo(Position);
	}

private:
	APlayerController& Controller;
	FSlateUser& User;
	FVector2D SystemPosition;
};

#endif // WITH_DEV_AUTOMATION_TESTS
