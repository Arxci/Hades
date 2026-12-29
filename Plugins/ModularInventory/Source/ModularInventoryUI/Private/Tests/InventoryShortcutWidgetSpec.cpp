#include "Widgets/InventoryShortcutWidget.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Blueprint/WidgetTree.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Input/UIActionBinding.h"
#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UnrealType.h"
#include "Widgets/SVirtualWindow.h"

#include "Data/InventoryContainerLayout.h"
#include "Data/InventoryItemDefinition.h"
#include "InputAction.h"
#include "InventoryComponent.h"
#include "ModularUIInput.h"
#include "Shortcuts/InventoryShortcutComponent.h"
#include "Widgets/InventoryShortcutMenuWidget.h"
#include "Widgets/ModularInputKeyWidget.h"

BEGIN_DEFINE_SPEC(FInventoryShortcutWidgetSpec, "ModularInventory.ShortcutWidgets", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FTestWorldWrapper> World;
	TStrongObjectPtr<ULocalPlayer> LocalPlayer;
	APlayerController* Controller = nullptr;
	UInventoryComponent* Inventory = nullptr;

	/** Three slots, each with an input action. */
	UInventoryShortcutComponent* Shortcuts = nullptr;
	TArray<TStrongObjectPtr<UInputAction>> SlotActions;

	/** What's on the screen. */
	TStrongObjectPtr<UUserWidget> Shown;
	TSharedPtr<SWidget> Screen;
	UTextBlock* Description = nullptr;

	/** A window Slate knows, for a test that needs focus, and what had it before, such as the editor's own window. It gets it back. */
	TSharedPtr<SVirtualWindow> Window;
	TSharedPtr<SWidget> FocusBefore;

	template<typename ObjectType>
	static void Set(ObjectType& Object, const TCHAR* Name, UObject* Value)
	{
		FindFProperty<FObjectProperty>(Object.GetClass(), Name)->SetObjectPropertyValue_InContainer(&Object, Value);
	}
	static void SetHint(UObject& Menu, const TCHAR* Name, const FText& Hint)
	{
		FindFProperty<FTextProperty>(Menu.GetClass(), Name)->SetPropertyValue_InContainer(&Menu, Hint);
	}

	FInventoryItemHandle Give(const TCHAR* Name);

	/** Puts a widget on the player's screen. */
	void Show(UUserWidget& Widget);

	/** A shortcut menu with an entry for each slot, all but the last of which show their slot's key. */
	UInventoryShortcutMenuWidget* MakeMenu();

	/** Those of the menu's bound keys that are one slot's. */
	static TArray<TSharedRef<FUIActionBinding>> FindKeysOf(const UInventoryShortcutMenuWidget& Menu, const UInputAction& SlotAction);
END_DEFINE_SPEC(FInventoryShortcutWidgetSpec)

FInventoryItemHandle FInventoryShortcutWidgetSpec::Give(const TCHAR* Name)
{
	UInventoryItemDefinition* Definition = NewObject<UInventoryItemDefinition>(Inventory);
	Definition->DisplayName = FText::FromString(Name);
	TArray<FInventoryItemHandle> Added;
	TestEqual(FString::Printf(TEXT("The %s fits"), Name), Inventory->AddItem(FInventoryItemSpec(Definition, 1), /*bAllowPartial*/ false, Added), 1);
	return Added.IsEmpty() ? FInventoryItemHandle() : Added.Last();
}

void FInventoryShortcutWidgetSpec::Show(UUserWidget& Widget)
{
	Shown.Reset(&Widget);
	Widget.SetPlayerContext(FLocalPlayerContext(Controller));
	Widget.Initialize();
	Screen = Widget.TakeWidget();
}

UInventoryShortcutMenuWidget* FInventoryShortcutWidgetSpec::MakeMenu()
{
	// These classes are only meant for a Blueprint to be made of them, so they're abstract.
	FScopedAllowAbstractClassAllocation AllowAbstract;
	UInventoryShortcutMenuWidget* Menu = NewObject<UInventoryShortcutMenuWidget>(World->GetTestWorld());

	// Back's input action is in the project's settings, which a test can't count on.
	FindFProperty<FBoolProperty>(Menu->GetClass(), TEXT("bIsBackHandler"))->SetPropertyValue_InContainer(Menu, false);

	Menu->WidgetTree = NewObject<UWidgetTree>(Menu);
	UVerticalBox* Panel = NewObject<UVerticalBox>(Menu->WidgetTree);
	Menu->WidgetTree->RootWidget = Panel;
	Set(*Menu, TEXT("MenuPanel"), Panel);
	Description = NewObject<UTextBlock>(Menu->WidgetTree);
	Panel->AddChild(Description);
	Set(*Menu, TEXT("DescriptionText"), Description);

	for (int32 SlotIndex = 0; SlotIndex < SlotActions.Num(); ++SlotIndex)
	{
		UInventoryShortcutMenuEntry* Entry = NewObject<UInventoryShortcutMenuEntry>(Menu->WidgetTree);
		Entry->WidgetTree = NewObject<UWidgetTree>(Entry);
		if (SlotIndex + 1 < SlotActions.Num())
		{
			UModularInputKeyWidget* Key = NewObject<UModularInputKeyWidget>(Entry->WidgetTree);
			Entry->WidgetTree->RootWidget = Key;
			Set(*Entry, TEXT("KeyWidget"), Key);
		}
		FindFProperty<FIntProperty>(Entry->GetClass(), TEXT("SlotIndex"))->SetPropertyValue_InContainer(Entry, SlotIndex);
		Panel->AddChild(Entry);
	}
	return Menu;
}

TArray<TSharedRef<FUIActionBinding>> FInventoryShortcutWidgetSpec::FindKeysOf(const UInventoryShortcutMenuWidget& Menu, const UInputAction& SlotAction)
{
	TArray<TSharedRef<FUIActionBinding>> Found;
	for (const FUIActionBindingHandle& Handle : Menu.GetActionBindings())
	{
		const TSharedPtr<FUIActionBinding> Binding = FUIActionBinding::FindBinding(Handle);
		if (Binding && Binding->InputAction.Get() == &SlotAction)
		{
			Found.Add(Binding.ToSharedRef());
		}
	}
	return Found;
}

void FInventoryShortcutWidgetSpec::Define()
{
	BeforeEach([this]()
	{
		World = MakeUnique<FTestWorldWrapper>();
		if (!TestTrue(TEXT("The test has a world"), World->CreateTestWorld(EWorldType::Game) && World->BeginPlayInTestWorld()))
		{
			return;
		}

		// The first player on the machine, who has the keyboard. The game counts them among its own, and through the viewport they find the game.
		// Common UI binds actions only for one who does.
		UGameInstance* Game = World->GetTestWorld()->GetGameInstance();
		UGameViewportClient* Viewport = NewObject<UGameViewportClient>(GEngine);
		Viewport->Init(GEngine->GetWorldContextFromWorldChecked(World->GetTestWorld()), Game);
		LocalPlayer.Reset(NewObject<ULocalPlayer>(GEngine));
		Game->AddLocalPlayer(LocalPlayer.Get(), FPlatformUserId::CreateFromInternalId(0));
		LocalPlayer->ViewportClient = Viewport;

		// Nothing shows in the viewport, so the controller's tick, which reads input from there, stays off.
		Controller = World->GetTestWorld()->SpawnActor<APlayerController>();
		Controller->SetActorTickEnabled(false);
		Controller->SetPlayer(LocalPlayer.Get());

		// A pawn with a bag and three shortcut slots.
		APawn* Pawn = World->GetTestWorld()->SpawnActor<APawn>();
		Inventory = NewObject<UInventoryComponent>(Pawn);
		UInventoryContainerLayout* Layout = NewObject<UInventoryContainerLayout>(Pawn);
		Layout->Type = EInventoryContainerType::List;
		FindFProperty<FArrayProperty>(UInventoryComponent::StaticClass(), TEXT("Containers"))->ContainerPtrToValuePtr<TArray<FInventoryContainerConfig>>(Inventory)
			->AddDefaulted_GetRef().Layout = Layout;
		Inventory->RegisterComponent();

		Shortcuts = NewObject<UInventoryShortcutComponent>(Pawn);
		TArray<FInventoryShortcutSlotDefinition>& Slots = FindFProperty<FStructProperty>(UInventoryShortcutComponent::StaticClass(), TEXT("Rules"))
			->ContainerPtrToValuePtr<FInventoryShortcutRules>(Shortcuts)->Slots;
		Slots.SetNum(3);
		for (FInventoryShortcutSlotDefinition& Slot : Slots)
		{
			SlotActions.Emplace(NewObject<UInputAction>());
			Slot.InputAction = SlotActions.Last().Get();
		}
		Shortcuts->RegisterComponent();
		Controller->Possess(Pawn);
	});

	AfterEach([this]()
	{
		if (Window)
		{
			FSlateApplication::Get().UnregisterVirtualWindow(Window.ToSharedRef());
		}
		if (FocusBefore)
		{
			FSlateApplication::Get().SetUserFocus(0, FocusBefore);
		}
		FocusBefore.Reset();
		Window.Reset();

		// A widget holds on to the world, so it goes first.
		Screen.Reset();
		Shown.Reset();
		Description = nullptr;
		SlotActions.Reset();
		Shortcuts = nullptr;
		Inventory = nullptr;
		Controller = nullptr;
		if (LocalPlayer)
		{
			World->GetTestWorld()->GetGameInstance()->RemoveLocalPlayer(LocalPlayer.Get());
		}
		LocalPlayer.Reset();
		World->DestroyTestWorld(true);
		World->ForwardErrorMessages(this);
		World.Reset();
	});

	Describe("A slot on the HUD", [this]()
	{
		It("says the name of the item on it, and nothing while it's empty", [this]()
		{
			UInventoryShortcutWidget* Slot = nullptr;
			{
				FScopedAllowAbstractClassAllocation AllowAbstract;
				Slot = NewObject<UInventoryShortcutWidget>(World->GetTestWorld());
			}
			Slot->WidgetTree = NewObject<UWidgetTree>(Slot);
			UTextBlock* Name = NewObject<UTextBlock>(Slot->WidgetTree);
			Slot->WidgetTree->RootWidget = Name;
			Set(*Slot, TEXT("NameText"), Name);
			Show(*Slot);
			TestEqual(TEXT("Empty"), Name->GetText().ToString(), TEXT(""));

			const FInventoryItemHandle Handgun = Give(TEXT("Handgun"));
			Shortcuts->AssignItem(0, Handgun);
			TestEqual(TEXT("With the handgun"), Name->GetText().ToString(), TEXT("Handgun"));
			Shortcuts->AssignItem(0, Give(TEXT("Shotgun")));
			TestEqual(TEXT("With the shotgun in its place"), Name->GetText().ToString(), TEXT("Shotgun"));
			Shortcuts->ClearSlot(0);
			TestEqual(TEXT("Taken off again"), Name->GetText().ToString(), TEXT(""));
		});
	});

	Describe("A shortcut menu", [this]()
	{
		It("says what picking the lit slot does, with the name of the item on it", [this]()
		{
			UInventoryShortcutMenuWidget* Menu = MakeMenu();
			SetHint(*Menu, TEXT("AssignHint"), INVTEXT("Put it here."));
			SetHint(*Menu, TEXT("ClearHint"), INVTEXT("Take the {Item} off."));
			SetHint(*Menu, TEXT("SwapHint"), INVTEXT("Swap with the {Item}."));
			SetHint(*Menu, TEXT("ReplaceHint"), INVTEXT("Replace the {Item}."));
			const FInventoryItemHandle Handgun = Give(TEXT("Handgun"));
			const FInventoryItemHandle Shotgun = Give(TEXT("Shotgun"));
			Shortcuts->AssignItem(0, Handgun);
			Show(*Menu);

			// The menu opens on the slot its item is on, or on the first one.
			const auto TestSays = [this, Menu](const TCHAR* When, FInventoryItemHandle Item, const TCHAR* Words)
			{
				Menu->SetItem(Item, nullptr);
				Menu->ActivateWidget();
				TestEqual(When, Description->GetText().ToString(), Words);
				Menu->DeactivateWidget();
			};
			TestSays(TEXT("On the slot its item is on"), Handgun, TEXT("Take the Handgun off."));
			TestSays(TEXT("On a slot another item has, for an item on none"), Shotgun, TEXT("Replace the Handgun."));

			SetHint(*Menu, TEXT("ReplaceHint"), FText::GetEmpty());
			TestSays(TEXT("Without a Replace Hint, as before there was one"), Shotgun, TEXT("Put it here."));
			Shortcuts->ClearSlot(0);
			TestSays(TEXT("On an empty slot"), Shotgun, TEXT("Put it here."));
		});

		It("listens to the keys its entries show, each once, however often it opens", [this]()
		{
			// Common UI only takes an input action for a key with its Enhanced Input support on.
			const int32 Bound = ModularUI::IsEnhancedInputSupportEnabled() ? 1 : 0;
			UInventoryShortcutMenuWidget* Menu = MakeMenu();
			const FInventoryItemHandle Handgun = Give(TEXT("Handgun"));
			Show(*Menu);
			for (int32 Opening = 1; Opening <= 3; ++Opening)
			{
				Menu->SetItem(Handgun, nullptr);
				Menu->ActivateWidget();
				TestEqual(FString::Printf(TEXT("Opening %d, the first slot's key"), Opening), FindKeysOf(*Menu, *SlotActions[0]).Num(), Bound);
				TestEqual(FString::Printf(TEXT("Opening %d, the second slot's key"), Opening), FindKeysOf(*Menu, *SlotActions[1]).Num(), Bound);
				TestEqual(FString::Printf(TEXT("Opening %d, the key of the entry that shows none"), Opening), FindKeysOf(*Menu, *SlotActions[2]).Num(), 0);
				Menu->DeactivateWidget();
			}
		});

		It("moves to a slot as the player presses its key", [this]()
		{
			UInventoryShortcutMenuWidget* Menu = MakeMenu();
			SetHint(*Menu, TEXT("AssignHint"), INVTEXT("Put it here."));
			SetHint(*Menu, TEXT("ClearHint"), INVTEXT("Take the {Item} off."));
			const FInventoryItemHandle Handgun = Give(TEXT("Handgun"));
			Shortcuts->AssignItem(0, Handgun);
			Show(*Menu);

			Window = SNew(SVirtualWindow).Size(FVector2D(400.0, 300.0));
			Window->SetContent(Screen.ToSharedRef());
			FSlateApplication::Get().RegisterVirtualWindow(Window.ToSharedRef());
			Window->SlatePrepass(1.0f);
			FocusBefore = LocalPlayer->GetSlateUser()->GetFocusedWidget();

			Menu->SetItem(Handgun, nullptr);
			Menu->ActivateWidget();
			TestEqual(TEXT("It opens on the slot its item is on"), Description->GetText().ToString(), TEXT("Take the Handgun off."));

			// There's no key to press without Common UI's Enhanced Input support.
			for (const TSharedRef<FUIActionBinding>& Key : FindKeysOf(*Menu, *SlotActions[1]))
			{
				Key->OnExecuteAction.ExecuteIfBound();
				TestEqual(TEXT("The second slot's key"), Description->GetText().ToString(), TEXT("Put it here."));
			}
			Menu->DeactivateWidget();
		});

		It("leaves a key alone that the menu uses itself", [this]()
		{
			UInventoryShortcutMenuWidget* Menu = MakeMenu();
			FindFProperty<FArrayProperty>(UInventoryShortcutMenuWidget::StaticClass(), TEXT("CloseInputActions"))
				->ContainerPtrToValuePtr<TArray<TObjectPtr<UInputAction>>>(Menu)->Add(SlotActions[0].Get());
			Show(*Menu);
			Menu->SetItem(Give(TEXT("Handgun")), nullptr);
			Menu->ActivateWidget();
			TestEqual(TEXT("The first slot's key closes the menu and nothing else"), FindKeysOf(*Menu, *SlotActions[0]).Num(), ModularUI::IsEnhancedInputSupportEnabled() ? 1 : 0);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
