#include "Widgets/InventoryShortcutWidget.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Blueprint/WidgetTree.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"
#include "Input/UIActionBinding.h"
#include "Misc/AutomationTest.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UnrealType.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SVirtualWindow.h"

#include "InputAction.h"
#include "InventoryUISubsystem.h"
#include "ModularUICursorSubsystem.h"
#include "ModularUIInput.h"
#include "Shortcuts/InventoryShortcutComponent.h"
#include "Tests/InventoryUITestPlayer.h"
#include "Tests/InventoryUITestTypes.h"
#include "Widgets/InventoryDragDropOperation.h"
#include "Widgets/InventoryShortcutMenuWidget.h"
#include "Widgets/ModularInputKeyWidget.h"

BEGIN_DEFINE_SPEC(FInventoryShortcutWidgetSpec, "ModularInventory.ShortcutWidgets", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FInventoryUITestPlayer> Player;

	/** Three slots, each with an input action. */
	UInventoryShortcutComponent* Shortcuts = nullptr;
	TArray<TStrongObjectPtr<UInputAction>> SlotActions;

	/** A widget that shows a slot, with its parts, as a Blueprint of it has them. */
	struct FShownSlot
	{
		UInventoryShortcutWidget* Widget = nullptr;
		UTextBlock* Name = nullptr;
		UImage* Highlight = nullptr;
		UImage* EmptyHighlight = nullptr;

		FString GetName() const { return Name->GetText().ToString(); }

		/** What shows that it's lit, such as "Highlight", and nothing while it isn't. */
		FString GetLight() const
		{
			TArray<FString> Shown;
			if (Highlight->IsVisible())
			{
				Shown.Add(TEXT("Highlight"));
			}
			if (EmptyHighlight->IsVisible())
			{
				Shown.Add(TEXT("Empty Highlight"));
			}
			return FString::Join(Shown, TEXT(" and "));
		}
	};

	/** What a shortcut menu on the screen says, and its entries, each with what shows its slot. */
	UTextBlock* Description = nullptr;
	TArray<UInventoryShortcutMenuEntry*> Entries;
	TArray<FShownSlot> Rows;

	/** A window Slate knows, for a test that needs focus, and what had it before, such as the editor's own window. It gets it back. */
	TSharedPtr<SVirtualWindow> Window;
	TSharedPtr<SWidget> FocusBefore;

	static void SetHint(UObject& Menu, const TCHAR* Name, const FText& Hint)
	{
		FindFProperty<FTextProperty>(Menu.GetClass(), Name)->SetPropertyValue_InContainer(&Menu, Hint);
	}

	static FShownSlot MakeShownSlot(UObject& Outer, bool bShowsKey = false);

	/** A shortcut menu with an entry for each slot, all but the last of which show their slot's key. */
	UInventoryShortcutMenuWidget* MakeMenu();

	/** Puts what's on the player's screen into a window Slate knows, so it can have the focus. */
	void PutInWindow(const TSharedRef<SWidget>& Screen);

	/** Clicks a button, as Common UI does once the mouse, the keys or a gamepad pressed it. */
	static void Press(UCommonButtonBase& Button) { Button.ProcessEvent(Button.FindFunctionChecked(TEXT("HandleButtonClicked")), nullptr); }

	/** Those of the menu's bound keys that are one slot's. */
	static TArray<TSharedRef<FUIActionBinding>> FindKeysOf(const UInventoryShortcutMenuWidget& Menu, const UInputAction& SlotAction);
END_DEFINE_SPEC(FInventoryShortcutWidgetSpec)

FInventoryShortcutWidgetSpec::FShownSlot FInventoryShortcutWidgetSpec::MakeShownSlot(UObject& Outer, bool bShowsKey)
{
	// These classes are only meant for a Blueprint to be made of them, so they're abstract.
	FScopedAllowAbstractClassAllocation AllowAbstract;
	FShownSlot Slot;
	Slot.Widget = NewObject<UInventoryShortcutWidget>(&Outer);
	Slot.Widget->WidgetTree = NewObject<UWidgetTree>(Slot.Widget);
	UVerticalBox* Parts = NewObject<UVerticalBox>(Slot.Widget->WidgetTree);
	Slot.Widget->WidgetTree->RootWidget = Parts;
	const auto Place = [&Slot, Parts](UWidget* Part, const TCHAR* Name)
	{
		Parts->AddChild(Part);
		SetInventoryUITestObject(*Slot.Widget, Name, Part);
	};
	Slot.Name = NewObject<UTextBlock>(Slot.Widget->WidgetTree);
	Place(Slot.Name, TEXT("NameText"));
	Slot.Highlight = NewObject<UImage>(Slot.Widget->WidgetTree);
	Place(Slot.Highlight, TEXT("Highlight"));
	Slot.EmptyHighlight = NewObject<UImage>(Slot.Widget->WidgetTree);
	Place(Slot.EmptyHighlight, TEXT("EmptyHighlight"));
	if (bShowsKey)
	{
		Place(NewObject<UModularInputKeyWidget>(Slot.Widget->WidgetTree), TEXT("KeyWidget"));
	}
	FindFProperty<FTextProperty>(Slot.Widget->GetClass(), TEXT("EmptyText"))->SetPropertyValue_InContainer(Slot.Widget, INVTEXT("Nothing"));
	return Slot;
}

UInventoryShortcutMenuWidget* FInventoryShortcutWidgetSpec::MakeMenu()
{
	// These classes are only meant for a Blueprint to be made of them, so they're abstract.
	FScopedAllowAbstractClassAllocation AllowAbstract;
	UInventoryShortcutMenuWidget* Menu = NewObject<UInventoryShortcutMenuWidget>(&Player->GetWorld());

	// Back's input action is in the project's settings, which a test can't count on.
	FindFProperty<FBoolProperty>(Menu->GetClass(), TEXT("bIsBackHandler"))->SetPropertyValue_InContainer(Menu, false);

	Menu->WidgetTree = NewObject<UWidgetTree>(Menu);
	UVerticalBox* Panel = NewObject<UVerticalBox>(Menu->WidgetTree);
	Menu->WidgetTree->RootWidget = Panel;
	SetInventoryUITestObject(*Menu, TEXT("MenuPanel"), Panel);
	Description = NewObject<UTextBlock>(Menu->WidgetTree);
	Panel->AddChild(Description);
	SetInventoryUITestObject(*Menu, TEXT("DescriptionText"), Description);

	for (int32 SlotIndex = 0; SlotIndex < SlotActions.Num(); ++SlotIndex)
	{
		UInventoryShortcutMenuEntry* Entry = NewObject<UInventoryShortcutMenuEntry>(Menu->WidgetTree);
		Entry->WidgetTree = NewObject<UWidgetTree>(Entry);
		const FShownSlot Row = MakeShownSlot(*Entry->WidgetTree, /*bShowsKey*/ SlotIndex + 1 < SlotActions.Num());
		Entry->WidgetTree->RootWidget = Row.Widget;
		SetInventoryUITestObject(*Entry, TEXT("ShortcutWidget"), Row.Widget);
		FindFProperty<FIntProperty>(Entry->GetClass(), TEXT("SlotIndex"))->SetPropertyValue_InContainer(Entry, SlotIndex);
		Panel->AddChild(Entry);
		Entries.Add(Entry);
		Rows.Add(Row);
	}
	return Menu;
}

void FInventoryShortcutWidgetSpec::PutInWindow(const TSharedRef<SWidget>& Screen)
{
	Window = SNew(SVirtualWindow).Size(FVector2D(400.0, 300.0));
	Window->SetContent(Screen);
	FSlateApplication::Get().RegisterVirtualWindow(Window.ToSharedRef());
	Window->SlatePrepass(1.0f);
	FocusBefore = Player->GetLocalPlayer().GetSlateUser()->GetFocusedWidget();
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
		Player = MakeUnique<FInventoryUITestPlayer>(*this);
		Shortcuts = NewObject<UInventoryShortcutComponent>(Player->Pawn);
		TArray<FInventoryShortcutSlotDefinition>& Slots = FindFProperty<FStructProperty>(UInventoryShortcutComponent::StaticClass(), TEXT("Rules"))
			->ContainerPtrToValuePtr<FInventoryShortcutRules>(Shortcuts)->Slots;
		Slots.SetNum(3);
		for (FInventoryShortcutSlotDefinition& Slot : Slots)
		{
			SlotActions.Emplace(NewObject<UInputAction>());
			Slot.InputAction = SlotActions.Last().Get();
		}
		Shortcuts->RegisterComponent();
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
		Rows.Reset();
		Entries.Reset();
		Description = nullptr;
		SlotActions.Reset();
		Shortcuts = nullptr;
		Player.Reset();
	});

	Describe("A slot on the HUD", [this]()
	{
		It("says the name of the item on it, and Empty Text while it's empty", [this]()
		{
			const FShownSlot Slot = MakeShownSlot(Player->GetWorld());
			Player->Show(*Slot.Widget);
			TestEqual(TEXT("Empty"), Slot.GetName(), TEXT("Nothing"));

			const FInventoryItemHandle Handgun = Player->Give(TEXT("Handgun"));
			Shortcuts->AssignItem(0, Handgun);
			TestEqual(TEXT("With the handgun"), Slot.GetName(), TEXT("Handgun"));
			Shortcuts->AssignItem(0, Player->Give(TEXT("Shotgun")));
			TestEqual(TEXT("With the shotgun in its place"), Slot.GetName(), TEXT("Shotgun"));
			Shortcuts->ClearSlot(0);
			TestEqual(TEXT("Taken off again"), Slot.GetName(), TEXT("Nothing"));
		});

		It("is lit by what suits it, filled or empty, until it's put out or leaves the screen", [this]()
		{
			const FShownSlot Slot = MakeShownSlot(Player->GetWorld());
			Player->Show(*Slot.Widget);
			TestEqual(TEXT("At first, its light"), Slot.GetLight(), TEXT(""));
			Slot.Widget->SetHighlighted(true);
			TestEqual(TEXT("Lit while it's empty, its light"), Slot.GetLight(), TEXT("Empty Highlight"));
			Shortcuts->AssignItem(0, Player->Give(TEXT("Handgun")));
			TestEqual(TEXT("Once it's filled, its light"), Slot.GetLight(), TEXT("Highlight"));
			Shortcuts->ClearSlot(0);
			TestEqual(TEXT("Once it's empty again, its light"), Slot.GetLight(), TEXT("Empty Highlight"));
			Slot.Widget->SetHighlighted(false);
			TestEqual(TEXT("Put out, its light"), Slot.GetLight(), TEXT(""));

			Slot.Widget->SetHighlighted(true);
			Player->Show(*MakeShownSlot(Player->GetWorld()).Widget);
			TestFalse(TEXT("It's still lit once another slot shows in its place"), Slot.Widget->IsHighlighted());
		});
	});

	Describe("A slot the player fills and empties", [this]()
	{
		// Around what shows the second slot.
		const auto ShowButton = [this](FShownSlot& OutSlot)
		{
			UInventoryUITestShortcutButton* Button = NewObject<UInventoryUITestShortcutButton>(&Player->GetWorld());
			Button->WidgetTree = NewObject<UWidgetTree>(Button);
			OutSlot = MakeShownSlot(*Button->WidgetTree);
			Button->WidgetTree->RootWidget = OutSlot.Widget;
			SetInventoryUITestObject(*Button, TEXT("ShortcutWidget"), OutSlot.Widget);
			Button->SetSlotIndex(1);
			Player->Show(*Button);
			return Button;
		};

		It("takes the held item as it's pressed or the item is dropped on it, and the item goes back to where it was", [this, ShowButton]()
		{
			FShownSlot Slot;
			UInventoryUITestShortcutButton* Button = ShowButton(Slot);
			const FInventoryItemHandle Handgun = Player->Give(TEXT("Handgun"));
			UInventoryUISubsystem* Interaction = UInventoryUISubsystem::Get(&Player->GetLocalPlayer());
			Press(*Button);
			TestEqual(TEXT("With nothing held, the slot the handgun is on"), Shortcuts->FindSlotOfItem(Handgun), INDEX_NONE);

			TestTrue(TEXT("The handgun can be picked up"), Interaction->BeginHold(Handgun));
			Press(*Button);
			TestEqual(TEXT("The slot the handgun is on"), Shortcuts->FindSlotOfItem(Handgun), 1);
			TestEqual(TEXT("It says"), Slot.GetName(), TEXT("Handgun"));
			TestFalse(TEXT("The handgun is still held"), Interaction->IsHolding());
			TestEqual(TEXT("How many items were refused"), Button->Refused.Num(), 0);

			const FInventoryItemHandle Shotgun = Player->Give(TEXT("Shotgun"));
			UInventoryDragDropOperation* Drag = NewObject<UInventoryDragDropOperation>();
			Drag->Interaction = Interaction;
			TestTrue(TEXT("The shotgun can be dragged"), Interaction->BeginDragHold(Shotgun, 0));
			TestTrue(TEXT("It takes the shotgun dropped on it"), Button->Drop(*Drag));
			TestEqual(TEXT("The slot the shotgun is on"), Shortcuts->FindSlotOfItem(Shotgun), 1);
			TestFalse(TEXT("The shotgun is still held"), Interaction->IsHolding());
		});

		It("leaves an item it doesn't take in the player's hand, and says so", [this, ShowButton]()
		{
			const FInventoryItemHandle Herb = Player->Give(TEXT("Herb"));
			FindFProperty<FStructProperty>(UInventoryShortcutComponent::StaticClass(), TEXT("Rules"))->ContainerPtrToValuePtr<FInventoryShortcutRules>(Shortcuts)
				->Slots[1].Filter.Definitions.Add(NewObject<UInventoryItemDefinition>(Player->Pawn));
			FShownSlot Slot;
			UInventoryUITestShortcutButton* Button = ShowButton(Slot);
			UInventoryUISubsystem* Interaction = UInventoryUISubsystem::Get(&Player->GetLocalPlayer());
			TestTrue(TEXT("The herb can be picked up"), Interaction->BeginHold(Herb));
			Press(*Button);
			TestTrue(TEXT("It refused the herb, once"), Button->Refused.Num() == 1 && Button->Refused[0] == Herb);
			TestEqual(TEXT("The slot the herb is on"), Shortcuts->FindSlotOfItem(Herb), INDEX_NONE);
			TestTrue(TEXT("The herb is still held"), Interaction->GetHeldItem() == Herb);

			// Dropped on it, the herb goes back where it was rather than down wherever it was aimed last.
			UInventoryDragDropOperation* Drag = NewObject<UInventoryDragDropOperation>();
			Drag->Interaction = Interaction;
			TestTrue(TEXT("The herb can be dragged"), Interaction->BeginDragHold(Herb, 0));
			TestFalse(TEXT("It takes the herb dropped on it"), Button->Drop(*Drag));
			TestEqual(TEXT("How many items were refused"), Button->Refused.Num(), 2);
			TestTrue(TEXT("The drag hears that the herb was refused"), Drag->IsDropRefused());
			Interaction->CancelHold();
		});

		It("is emptied by a right-click, and lets one go on that finds it empty", [this, ShowButton]()
		{
			FShownSlot Slot;
			UInventoryUITestShortcutButton* Button = ShowButton(Slot);
			const FInventoryItemHandle Handgun = Player->Give(TEXT("Handgun"));
			Shortcuts->AssignItem(1, Handgun);
			TestEqual(TEXT("It says"), Slot.GetName(), TEXT("Handgun"));
			TestTrue(TEXT("The first right-click is taken"), Button->RightClick());
			TestEqual(TEXT("After it, the slot the handgun is on"), Shortcuts->FindSlotOfItem(Handgun), INDEX_NONE);
			TestEqual(TEXT("After it, it says"), Slot.GetName(), TEXT("Nothing"));
			TestFalse(TEXT("The second right-click is taken"), Button->RightClick());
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
			const FInventoryItemHandle Handgun = Player->Give(TEXT("Handgun"));
			const FInventoryItemHandle Shotgun = Player->Give(TEXT("Shotgun"));
			Shortcuts->AssignItem(0, Handgun);
			Player->Show(*Menu);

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

		It("stays as it was while it closes, whatever was picked, and shows the slots as they are as it opens again", [this]()
		{
			UInventoryShortcutMenuWidget* Menu = MakeMenu();
			const FInventoryItemHandle Handgun = Player->Give(TEXT("Handgun"));
			Shortcuts->AssignItem(0, Handgun);
			Player->Show(*Menu);
			const auto TestRows = [this](const TCHAR* When, const TCHAR* First, const TCHAR* Second)
			{
				TestEqual(FString::Printf(TEXT("%s, the first slot says"), When), Rows[0].GetName(), First);
				TestEqual(FString::Printf(TEXT("%s, the second slot says"), When), Rows[1].GetName(), Second);
			};
			Menu->SetItem(Handgun, nullptr);
			Menu->ActivateWidget();
			TestRows(TEXT("As it opens"), TEXT("Handgun"), TEXT("Nothing"));

			Press(*Entries[1]);
			TestFalse(TEXT("The menu is still open after a pick"), Menu->IsActivated());
			TestEqual(TEXT("The slot the handgun is on"), Shortcuts->FindSlotOfItem(Handgun), 1);
			TestRows(TEXT("As it closes"), TEXT("Handgun"), TEXT("Nothing"));

			FindFProperty<FBoolProperty>(Menu->GetClass(), TEXT("bCloseOnPick"))->SetPropertyValue_InContainer(Menu, false);
			Menu->SetItem(Handgun, nullptr);
			Menu->ActivateWidget();
			TestRows(TEXT("As it opens again"), TEXT("Nothing"), TEXT("Handgun"));
			Press(*Entries[0]);
			TestTrue(TEXT("The menu stays open after a pick"), Menu->IsActivated());
			TestRows(TEXT("After a pick that leaves it open"), TEXT("Handgun"), TEXT("Nothing"));
			Menu->DeactivateWidget();
		});

		It("lights the row of the slot the player is on, and no other", [this]()
		{
			UInventoryShortcutMenuWidget* Menu = MakeMenu();
			const FInventoryItemHandle Handgun = Player->Give(TEXT("Handgun"));
			Shortcuts->AssignItem(0, Handgun);
			PutInWindow(Player->Show(*Menu));

			FSlateApplication::Get().ProcessApplicationActivationEvent(true);
			Player->GetLocalPlayer().ViewportClient->SetViewportOverlayWidget(Window, SNew(SOverlay));
			Menu->SetItem(Handgun, nullptr);
			Menu->ActivateWidget();

			// Something is only lit while the game's window is the active one, and to Slate, that's the one that already has the focus in it.
			UModularUICursorSubsystem* Cursor = UModularUICursorSubsystem::Get(&Player->GetLocalPlayer());
			Cursor->StepTo(Entries.Last());
			const TCHAR* Lights[] = { TEXT("Highlight"), TEXT("Empty Highlight"), TEXT("Empty Highlight") };
			for (int32 On = 0; On < Entries.Num(); ++On)
			{
				Cursor->StepTo(Entries[On]);
				for (int32 Row = 0; Row < Rows.Num(); ++Row)
				{
					TestEqual(FString::Printf(TEXT("On slot %d, the light of slot %d"), On + 1, Row + 1), Rows[Row].GetLight(), Row == On ? Lights[Row] : TEXT(""));
				}
			}
			Menu->DeactivateWidget();
		});

		It("listens to the keys its entries show, each once, however often it opens", [this]()
		{
			// Common UI only takes an input action for a key with its Enhanced Input support on.
			const int32 Bound = ModularUI::IsEnhancedInputSupportEnabled() ? 1 : 0;
			UInventoryShortcutMenuWidget* Menu = MakeMenu();
			const FInventoryItemHandle Handgun = Player->Give(TEXT("Handgun"));
			Player->Show(*Menu);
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
			const FInventoryItemHandle Handgun = Player->Give(TEXT("Handgun"));
			Shortcuts->AssignItem(0, Handgun);
			PutInWindow(Player->Show(*Menu));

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
			Player->Show(*Menu);
			Menu->SetItem(Player->Give(TEXT("Handgun")), nullptr);
			Menu->ActivateWidget();
			TestEqual(TEXT("The first slot's key closes the menu and nothing else"), FindKeysOf(*Menu, *SlotActions[0]).Num(), ModularUI::IsEnhancedInputSupportEnabled() ? 1 : 0);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
