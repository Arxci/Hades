#include "Hades/UI/HUD/HadesHUDLayout.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Blueprint/WidgetTree.h"
#include "CommonUserWidget.h"
#include "Components/Overlay.h"
#include "Containers/Ticker.h"
#include "Engine/AssetManager.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StreamableManager.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/Pawn.h"
#include "Input/UIActionBinding.h"
#include "Misc/AutomationTest.h"
#include "Tickable.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UnrealType.h"
#include "Widgets/CommonActivatableWidgetContainer.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SWindow.h"

#include "Hades/HadesGameplayTags.h"
#include "Hades/Interaction/HadesInteractableComponent.h"
#include "Hades/Inventory/HadesItemBox.h"
#include "Hades/Player/HadesPlayerController.h"
#include "Hades/Tests/HadesTestPlayer.h"
#include "Hades/Tests/HadesTestTypes.h"
#include "Hades/UI/Inventory/HadesInventoryScreen.h"

#include "Layers/ModularUISubsystem.h"
#include "Messages/ModularMessageSubsystem.h"
#include "ModularUICursorSubsystem.h"

/** A window for the game, in front of every other one for as long as this lives. Then the one that was in front before it is again. */
class FHadesTestGameWindow
{
public:
	explicit FHadesTestGameWindow(UGameViewportClient& Viewport)
		: Before(FSlateApplication::Get().GetActiveTopLevelWindow()), bWasActive(FSlateApplication::Get().IsActive())
	{
		Viewport.SetViewportOverlayWidget(Window, SNew(SOverlay));
		FSlateApplication::Get().ProcessApplicationActivationEvent(true);
		Tell(Before, FWindowActivateEvent::EA_Deactivate);
		Tell(Window, FWindowActivateEvent::EA_Activate);
	}

	~FHadesTestGameWindow()
	{
		// Slate forgets a window that's gone.
		Window.Reset();
		Tell(Before, FWindowActivateEvent::EA_Activate);
		FSlateApplication::Get().ProcessApplicationActivationEvent(bWasActive);
	}
	UE_NONCOPYABLE(FHadesTestGameWindow);

private:
	/** Tells Slate what became of a window, as Windows does. */
	static void Tell(const TSharedPtr<SWindow>& Of, FWindowActivateEvent::EActivationType What)
	{
		if (Of)
		{
			FSlateApplication::Get().ProcessWindowActivatedEvent(FWindowActivateEvent(What, Of.ToSharedRef()));
		}
	}

	TSharedPtr<SWindow> Window = SNew(SWindow);
	TSharedPtr<SWindow> Before;
	bool bWasActive = false;
};

BEGIN_DEFINE_SPEC(FHadesMenusSpec, "Hades.Menus", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TUniquePtr<THadesTestPlayer<AHadesPlayerController>> Player;

	/** The layers the game's screens open on, one over the other, as in its root layout. */
	TStrongObjectPtr<UCommonUserWidget> Root;
	TSharedPtr<SWidget> Screen;

	UModularUISubsystem& GetUI() const { return *UModularUISubsystem::Get(&Player->GetLocalPlayer()); }

	/** What's on top of a layer, if anything is. */
	template<typename WidgetType>
	WidgetType* GetTop(const FGameplayTag& Layer) const
	{
		return Cast<WidgetType>(GetUI().GetLayer(Layer)->GetActiveWidget());
	}

	/** Sets a property that names a widget's class, as a Blueprint does. */
	static void SetWidgetClass(UObject& Object, const TCHAR* Property, const FSoftObjectPath& WidgetClass)
	{
		FindFProperty<FSoftClassProperty>(Object.GetClass(), Property)->SetPropertyValue_InContainer(&Object, FSoftObjectPtr(WidgetClass));
	}

	/** What the inventory's class, which the item box's screen shares, starts a setting with. */
	template<typename ValueType>
	static const ValueType& GetInventoryDefault(const TCHAR* Property)
	{
		return *FindFProperty<FProperty>(UHadesInventoryScreen::StaticClass(), Property)->ContainerPtrToValuePtr<ValueType>(GetDefault<UHadesInventoryScreen>());
	}

	/** Whether something keeps a class loaded, whoever uses it. */
	static bool IsKeptLoaded(const UClass* Class)
	{
		TArray<TSharedRef<FStreamableHandle>> Handles;
		return UAssetManager::GetStreamableManager().GetActiveHandles(FSoftObjectPath(Class), Handles);
	}

	/** What tells the HUD that the gamepad is gone, or that another window has the keyboard. Without a window of its own, a test's game never has it. */
	UModularUICursorSubsystem& GetCursor() const { return *UModularUICursorSubsystem::Get(&Player->GetLocalPlayer()); }

	/** Opens the HUD whose keys open the test screens. */
	UCommonActivatableWidget& OpenHUD() const { return *GetUI().K2_PushWidgetToLayer(HadesGameplayTags::UI_Layer_Game, UHadesTestHUDLayout::StaticClass()); }

	/** Presses the HUD's key for the input action in a property, as Common UI does once the key has reached the HUD. */
	void Press(const UCommonActivatableWidget& HUD, const TCHAR* InputAction);

	/** Writes down what the player is told from now on. */
	TStrongObjectPtr<UHadesTestListener> ListenToNotices();

	/** How many menus lie on the pause menu's layer, one over the other. */
	int32 CountPauseMenus() const { return GetUI().GetLayer(HadesGameplayTags::UI_Layer_Menu)->GetNumWidgets(); }

	/** Puts an item box into the world. */
	AHadesItemBox& AddItemBox() const
	{
		AHadesItemBox* Box = Player->GetWorld().SpawnActor<AHadesItemBox>();
		SetWidgetClass(*Box, TEXT("ScreenClass"), FSoftObjectPath(UHadesTestScreen::StaticClass()));
		return *Box;
	}

	/** Whether what's open on a layer knows it's there: another screen over it then only covers it, instead of closing it. */
	void TestKnowsItsLayer(const TCHAR* What, const FGameplayTag& Layer);
END_DEFINE_SPEC(FHadesMenusSpec)

void FHadesMenusSpec::Press(const UCommonActivatableWidget& HUD, const TCHAR* InputAction)
{
	const UObject* Action = FindFProperty<FObjectProperty>(HUD.GetClass(), InputAction)->GetObjectPropertyValue_InContainer(&HUD);
	for (const FUIActionBindingHandle& Handle : HUD.GetActionBindings())
	{
		const TSharedPtr<FUIActionBinding> Binding = FUIActionBinding::FindBinding(Handle);
		if (Binding && Binding->InputAction.Get() == Action)
		{
			Binding->OnExecuteAction.Execute();
			return;
		}
	}
	AddError(FString::Printf(TEXT("The HUD hears no key for %s."), InputAction));
}

TStrongObjectPtr<UHadesTestListener> FHadesMenusSpec::ListenToNotices()
{
	// Said once in a game, however many come.
	AddExpectedMessagePlain(TEXT("Something was sent to UI.Message.Notice, and no feed shows it now"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
	const TStrongObjectPtr<UHadesTestListener> Listener(NewObject<UHadesTestListener>());
	UModularMessageSubsystem::GetForPlayer(Player->Controller)->OnMessageShown.AddDynamic(Listener.Get(), &UHadesTestListener::HearMessage);
	return Listener;
}

void FHadesMenusSpec::TestKnowsItsLayer(const TCHAR* What, const FGameplayTag& Layer)
{
	const UModularActivatableWidget* Opened = GetTop<UModularActivatableWidget>(Layer);
	if (TestNotNull(What, Opened))
	{
		GetUI().K2_PushWidgetToLayer(Layer, UHadesTestScreen::StaticClass());
		TestTrue(FString::Printf(TEXT("%s, once another screen opens over it on its layer, whether it's only covered"), What), Opened->IsCovered());
	}
}

void FHadesMenusSpec::Define()
{
	BeforeEach([this]()
	{
		// The containers of the item box and the hints are in the controller's Blueprint. Common UI says each time who gets the input that
		// there's no game window to change it in.
		AddExpectedMessagePlain(TEXT("ItemBoxInventory has no containers with a layout"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
		AddExpectedMessagePlain(TEXT("has Hint.CanHeal in its Show While, so nothing teaches the player the key that heals"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
		AddExpectedMessagePlain(TEXT("ViewportWidget was null"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, /*Occurrences*/ -1);
		Player = MakeUnique<THadesTestPlayer<AHadesPlayerController>>(*this);

		Root.Reset(CreateWidget<UCommonUserWidget>(Player->Controller, UCommonUserWidget::StaticClass()));
		UOverlay* Layers = Root->WidgetTree->ConstructWidget<UOverlay>();
		Root->WidgetTree->RootWidget = Layers;
		for (const FGameplayTag& Tag : { HadesGameplayTags::UI_Layer_Game.GetTag(), HadesGameplayTags::UI_Layer_GameMenu.GetTag(),
			HadesGameplayTags::UI_Layer_Menu.GetTag(), HadesGameplayTags::UI_Layer_Modal.GetTag() })
		{
			UCommonActivatableWidgetStack* Layer = Root->WidgetTree->ConstructWidget<UCommonActivatableWidgetStack>();
			Layer->SetTransitionDuration(0.0f);
			Layers->AddChildToOverlay(Layer);
			GetUI().RegisterLayer(Tag, Layer);
		}
		Screen = Root->TakeWidget();
	});

	AfterEach([this]()
	{
		// The widgets hold on to the world, so they go first.
		Screen.Reset();
		Root.Reset();
		Player.Reset();
	});

	It("opens the HUD so that it knows its layer", [this]()
	{
		SetWidgetClass(*Player->Controller, TEXT("HUDLayoutClass"), FSoftObjectPath(UHadesTestHUDLayout::StaticClass()));
		Player->Controller->ReceivedPlayer();
		TestKnowsItsLayer(TEXT("The HUD"), HadesGameplayTags::UI_Layer_Game);
	});

	It("opens an item box's screen so that it knows its layer", [this]()
	{
		APawn* Hero = Player->GetWorld().SpawnActor<APawn>();
		Player->Controller->Possess(Hero);

		AddItemBox().FindComponentByClass<UHadesInteractableComponent>()->OnInteractionCompleted.Broadcast(Hero);
		TestKnowsItsLayer(TEXT("The item box's screen"), HadesGameplayTags::UI_Layer_GameMenu);
	});

	It("keeps the menus that the HUD opens loaded while the HUD is there", [this]()
	{
		TestFalse(TEXT("Before there's a HUD, whether the pause menu is"), IsKeptLoaded(UHadesTestPauseMenu::StaticClass()));
		UCommonActivatableWidget& HUD = OpenHUD();
		TestTrue(TEXT("The pause menu"), IsKeptLoaded(UHadesTestPauseMenu::StaticClass()));
		TestTrue(TEXT("The inventory"), IsKeptLoaded(UHadesTestScreen::StaticClass()));

		// The layer lets go of what closed on it at the end of the frame.
		HUD.DeactivateWidget();
		FTSTicker::GetCoreTicker().Tick(0.0f);
		TestFalse(TEXT("Once the HUD has gone, whether the pause menu is"), IsKeptLoaded(UHadesTestPauseMenu::StaticClass()));
		TestFalse(TEXT("Once the HUD has gone, whether the inventory is"), IsKeptLoaded(UHadesTestScreen::StaticClass()));
	});

	It("opens the pause menu when another window takes the keyboard, and not when the game has it again", [this]()
	{
		OpenHUD();
		GetCursor().OnGameWindowActiveChangedNative.Broadcast(true);
		TestEqual(TEXT("Pause menus while the game has it"), CountPauseMenus(), 0);
		GetCursor().OnGameWindowActiveChangedNative.Broadcast(false);
		TestNotNull(TEXT("The pause menu"), GetTop<UHadesTestPauseMenu>(HadesGameplayTags::UI_Layer_Menu));
	});

	It("opens the pause menu in a level that has loaded behind another window", [this]()
	{
		OpenHUD();
		TestEqual(TEXT("Pause menus as the HUD opens"), CountPauseMenus(), 0);
		Player->PassFrame();
		TestNotNull(TEXT("The pause menu, a frame later"), GetTop<UHadesTestPauseMenu>(HadesGameplayTags::UI_Layer_Menu));
	});

	It("opens no pause menu in a level that has loaded in front", [this]()
	{
		const FHadesTestGameWindow InFront(*Player->GetLocalPlayer().ViewportClient);
		OpenHUD();
		Player->PassFrame();
		TestEqual(TEXT("Pause menus a frame later"), CountPauseMenus(), 0);
	});

	It("opens the pause menu when the gamepad in use is disconnected, and says why", [this]()
	{
		const TStrongObjectPtr<UHadesTestListener> Listener = ListenToNotices();
		OpenHUD();
		GetCursor().OnGamepadDisconnectedNative.Broadcast();
		TestNotNull(TEXT("The pause menu"), GetTop<UHadesTestPauseMenu>(HadesGameplayTags::UI_Layer_Menu));
		TestEqual(TEXT("What the player is told"), FString::Join(Listener->Heard, TEXT(" ")), TEXT("The controller is disconnected."));

		GetCursor().OnGamepadDisconnectedNative.Broadcast();
		GetCursor().OnGameWindowActiveChangedNative.Broadcast(false);
		TestEqual(TEXT("Pause menus, whatever else comes then"), CountPauseMenus(), 1);
		TestEqual(TEXT("How often the player is told"), Listener->Heard.Num(), 1);
	});

	It("opens the pause menu once while it's still loading, and again when it couldn't be loaded", [this]()
	{
		const TStrongObjectPtr<UHadesTestListener> Listener = ListenToNotices();
		UCommonActivatableWidget& HUD = OpenHUD();

		// There's a class to load, but it's no widget, so nothing opens in the end.
		SetWidgetClass(HUD, TEXT("PauseMenuClass"), FSoftObjectPath(TEXT("/Engine/EngineDamageTypes/DmgTypeBP_Environmental.DmgTypeBP_Environmental_C")));
		GetCursor().OnGamepadDisconnectedNative.Broadcast();
		GetCursor().OnGamepadDisconnectedNative.Broadcast();
		TestEqual(TEXT("How often it opens while it loads"), Listener->Heard.Num(), 1);

		// What has loaded is told of a frame later, as the engine ticks what belongs to no world.
		FlushAsyncLoading();
		FTickableGameObject::TickObjects(/*World*/ nullptr, LEVELTICK_All, /*bIsPaused*/ false, 0.0f);
		GetCursor().OnGamepadDisconnectedNative.Broadcast();
		TestEqual(TEXT("How often in all, asked for once more after that"), Listener->Heard.Num(), 2);
	});

	It("opens the pause menu for the gamepad alone while the game plays in the editor, where every click takes the keyboard from it", [this]()
	{
		const TStrongObjectPtr<UHadesTestListener> Listener = ListenToNotices();
		OpenHUD();
		TGuardValue<TEnumAsByte<EWorldType::Type>> InEditor(Player->GetWorld().WorldType, EWorldType::PIE);
		Player->PassFrame();
		TestEqual(TEXT("Pause menus in a level that has loaded while the editor has the keyboard"), CountPauseMenus(), 0);
		GetCursor().OnGameWindowActiveChangedNative.Broadcast(false);
		TestEqual(TEXT("Pause menus after a click into the editor"), CountPauseMenus(), 0);
		GetCursor().OnGamepadDisconnectedNative.Broadcast();
		TestEqual(TEXT("Pause menus once the gamepad is gone"), CountPauseMenus(), 1);
	});

	It("opens no pause menu by itself while another menu is open", [this]()
	{
		OpenHUD();
		for (const FGameplayTag& Layer : { HadesGameplayTags::UI_Layer_GameMenu.GetTag(), HadesGameplayTags::UI_Layer_Modal.GetTag() })
		{
			UCommonActivatableWidget* Menu = GetUI().K2_PushWidgetToLayer(Layer, UHadesTestScreen::StaticClass());
			GetCursor().OnGamepadDisconnectedNative.Broadcast();
			GetCursor().OnGameWindowActiveChangedNative.Broadcast(false);
			TestEqual(FString::Printf(TEXT("Pause menus with a menu on %s"), *Layer.ToString()), CountPauseMenus(), 0);
			Menu->DeactivateWidget();
		}
		GetCursor().OnGameWindowActiveChangedNative.Broadcast(false);
		TestEqual(TEXT("Pause menus once they've closed"), CountPauseMenus(), 1);
	});

	It("opens nothing with the HUD's keys while a menu is open, as they reach the HUD until the menu has been drawn", [this]()
	{
		const UCommonActivatableWidget& HUD = OpenHUD();
		for (int32 Time = 0; Time < 3; ++Time)
		{
			Press(HUD, TEXT("PauseInputAction"));
		}
		Press(HUD, TEXT("InventoryInputAction"));
		TestEqual(TEXT("Pause menus, however often their key is pressed"), CountPauseMenus(), 1);
		TestNull(TEXT("The inventory under the pause menu"), GetTop<UHadesTestScreen>(HadesGameplayTags::UI_Layer_GameMenu));

		GetTop<UHadesTestPauseMenu>(HadesGameplayTags::UI_Layer_Menu)->DeactivateWidget();
		Press(HUD, TEXT("InventoryInputAction"));
		Press(HUD, TEXT("PauseInputAction"));
		TestNotNull(TEXT("The inventory once the pause menu has closed"), GetTop<UHadesTestScreen>(HadesGameplayTags::UI_Layer_GameMenu));
		TestEqual(TEXT("Pause menus over the inventory"), CountPauseMenus(), 0);
	});

	It("keeps an item box's screen loaded once the player has come near the box", [this]()
	{
		UHadesInteractableComponent* Interactable = AddItemBox().FindComponentByClass<UHadesInteractableComponent>();
		TestFalse(TEXT("Before the player comes near"), IsKeptLoaded(UHadesTestScreen::StaticClass()));
		Interactable->OnNearbyBegin();
		TestTrue(TEXT("As the player comes near"), IsKeptLoaded(UHadesTestScreen::StaticClass()));
		Interactable->OnNearbyEnd();
		TestTrue(TEXT("Once the player has gone away again"), IsKeptLoaded(UHadesTestScreen::StaticClass()));
	});

	It("starts the inventory and the item box with one way to move items, which their Blueprints share", [this]()
	{
		const FInventoryInteractionStyle& Style = GetInventoryDefault<FInventoryInteractionStyle>(TEXT("InteractionStyle"));
		TestTrue(TEXT("The items that another is put down on make room"), Style.PutOnAnotherItem == EInventoryPutOnItem::MakeRoom);
		TestTrue(TEXT("They do so anywhere in the grid"), Style.bMakeRoomAnywhereInGrid);
		TestTrue(TEXT("Split does nothing while no item is held"), GetInventoryDefault<EInventorySplitWhileBrowsing>(TEXT("SplitWhileBrowsing")) == EInventorySplitWhileBrowsing::Off);
		TestFalse(TEXT("The highlight starts where it was last"), GetInventoryDefault<bool>(TEXT("bStartOnLastHighlight")));
		TestEqual(TEXT("The page they open on"), GetInventoryDefault<int32>(TEXT("OpeningPage")), 0);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
