#include "Widgets/InventoryDragDropOperation.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/Overlay.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"
#include "Input/DragAndDrop.h"
#include "InputCoreTypes.h"
#include "Misc/AutomationTest.h"

#include "InventorySubsystem.h"
#include "InventoryUISubsystem.h"
#include "Tests/InventoryUITestPlayer.h"
#include "Tests/InventoryUITestTypes.h"
#include "Widgets/InventoryGridWidget.h"
#include "Widgets/InventorySlotWidget.h"

BEGIN_DEFINE_SPEC(FInventoryItemDragSpec, "ModularInventory.ItemDrag", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FInventoryUITestPlayer> Player;
	UInventoryUISubsystem* Interaction = nullptr;
	TStrongObjectPtr<UInventoryUITestListener> Listener;

	/** Shows what's in the bag, and is what the mouse lets go over. */
	UUserWidget* Bag = nullptr;

	/** A player whose left click opens an item's menu, and what they see of their bag: a grid with its cells 64 pixels wide, or its first slot. */
	void ShowBag(EInventoryContainerType BagType);

	/** Takes it away again, and the player. */
	void HideBag();

	/** What a left click on an item does from now on, and whether a dragged item is drawn on the cells it would land on, or else under the cursor. */
	void SetStyle(EInventoryItemPress LeftClick, bool bSnapHeldItem);

	/** The widget of an item in the bag. */
	UInventoryItemWidget& FindWidget(FInventoryItemHandle Item) const;

	/** Whether the bag draws the held item on the cells, or in the slot, it would land on. */
	bool ShowsHeldItem() const;

	/**
	 * Presses an item, moves the mouse along Path, and lets go at its end, as Slate tells the widgets of it: from the second spot on, the press is
	 * a drag, if the item starts one. Then runs just before it's let go.
	 */
	void Drag(FInventoryItemHandle Item, const TArray<FVector2D>& Path, bool bShift = false, TFunctionRef<void()> Then = []() {});

	FIntPoint GetCell(FInventoryItemHandle Item) const { return UInventorySubsystem::Get(Player->Controller)->GetItemPlacement(Item).Cell; }
END_DEFINE_SPEC(FInventoryItemDragSpec)

void FInventoryItemDragSpec::ShowBag(EInventoryContainerType BagType)
{
	HideBag();
	Player = MakeUnique<FInventoryUITestPlayer>(*this, BagType);
	Interaction = UInventoryUISubsystem::Get(&Player->GetLocalPlayer());
	SetStyle(EInventoryItemPress::OpenItemMenu, /*bSnapHeldItem*/ false);

	Listener.Reset(NewObject<UInventoryUITestListener>());
	Interaction->OnHoldEvent.AddDynamic(Listener.Get(), &UInventoryUITestListener::HandleHoldEvent);
	Interaction->OnItemMenuRequested.AddDynamic(Listener.Get(), &UInventoryUITestListener::HandleItemMenuRequested);
	Interaction->OnItemChosen.AddDynamic(Listener.Get(), &UInventoryUITestListener::HandleItemChosen);

	// These classes are only meant for a Blueprint to be made of them, so they're abstract.
	FScopedAllowAbstractClassAllocation AllowAbstract;
	if (BagType == EInventoryContainerType::Grid)
	{
		UInventoryGridWidget* Grid = NewObject<UInventoryGridWidget>(&Player->GetWorld());
		Grid->WidgetTree = NewObject<UWidgetTree>(Grid);
		Grid->WidgetTree->RootWidget = NewObject<UCanvasPanel>(Grid->WidgetTree);
		SetInventoryUITestObject(*Grid, TEXT("GridCanvas"), Grid->WidgetTree->RootWidget);
		SetInventoryUITestObject(*Grid, TEXT("ItemClass"), UInventoryUITestItemWidget::StaticClass());
		Bag = Grid;
	}
	else
	{
		UInventorySlotWidget* Slot = NewObject<UInventorySlotWidget>(&Player->GetWorld());
		Slot->WidgetTree = NewObject<UWidgetTree>(Slot);
		UOverlay* Both = NewObject<UOverlay>(Slot->WidgetTree);
		Slot->WidgetTree->RootWidget = Both;
		for (const TCHAR* Name : { TEXT("ItemWidget"), TEXT("HeldItemWidget") })
		{
			UInventoryUITestItemWidget* ItemWidget = NewObject<UInventoryUITestItemWidget>(Slot->WidgetTree);
			Both->AddChild(ItemWidget);
			SetInventoryUITestObject(*Slot, Name, ItemWidget);
		}
		Bag = Slot;
	}

	// It shows what goes into the bag from now on.
	Player->Show(*Bag);
	const FInventoryContainerHandle Container = Player->Inventory->GetContainers()[0];
	if (UInventoryGridWidget* Grid = Cast<UInventoryGridWidget>(Bag))
	{
		Grid->SetContainer(Container);
	}
	else
	{
		CastChecked<UInventorySlotWidget>(Bag)->SetContainerPlacement(Container, FInventoryPlacement::AtIndex(0));
	}
}

void FInventoryItemDragSpec::HideBag()
{
	Bag = nullptr;
	Interaction = nullptr;
	Listener.Reset();
	Player.Reset();
}

void FInventoryItemDragSpec::SetStyle(EInventoryItemPress LeftClick, bool bSnapHeldItem)
{
	FInventoryInteractionStyle Style;
	Style.LeftClick = LeftClick;
	Style.bSnapHeldItem = bSnapHeldItem;
	Interaction->SetStyle(Style);
}

UInventoryItemWidget& FInventoryItemDragSpec::FindWidget(FInventoryItemHandle Item) const
{
	const UInventoryGridWidget* Grid = Cast<UInventoryGridWidget>(Bag);
	return Grid ? *Grid->GetItemWidget(Item) : *CastChecked<UInventorySlotWidget>(Bag)->GetItemWidget(Item);
}

bool FInventoryItemDragSpec::ShowsHeldItem() const
{
	bool bShows = false;
	Bag->WidgetTree->ForEachWidget([&bShows](const UWidget* Widget)
	{
		const UInventoryItemWidget* ItemWidget = Cast<UInventoryItemWidget>(Widget);
		bShows |= ItemWidget && ItemWidget->IsDragVisual() && ItemWidget->IsVisible();
	});
	return bShows;
}

void FInventoryItemDragSpec::Drag(FInventoryItemHandle Item, const TArray<FVector2D>& Path, bool bShift, TFunctionRef<void()> Then)
{
	const TSharedRef<FSlateUser> User = Player->GetLocalPlayer().GetSlateUser().ToSharedRef();
	const auto MoveTo = [&User, &Path, bShift](int32 Spot)
	{
		User->SetCursorPosition(Path[Spot]);
		const TSet<FKey> Down{ EKeys::LeftMouseButton };
		return FPointerEvent(static_cast<uint32>(User->GetUserIndex()), FSlateApplicationBase::CursorPointerIndex, Path[Spot], Path[FMath::Max(0, Spot - 1)], Down,
			EKeys::LeftMouseButton, /*WheelDelta*/ 0.0f, FModifierKeysState(bShift, false, false, false, false, false, false, false, false));
	};

	const TSharedRef<SWidget> Pressed = FindWidget(Item).TakeWidget();
	Pressed->OnMouseButtonDown(FGeometry(), MoveTo(0));
	const TSharedPtr<FDragDropOperation> Dragged = Pressed->OnDragDetected(FGeometry(), MoveTo(1)).GetDragDropContent();
	const TSharedRef<SWidget> Under = Bag->TakeWidget();
	if (Dragged)
	{
		// As a drag begins, the mouse leaves everything it was on, and the drag comes onto it in its place.
		const FPointerEvent Start = MoveTo(1);
		for (const TSharedRef<SWidget>& Widget : { Pressed, Under })
		{
			Widget->OnMouseLeave(Start);
		}
		for (const TSharedRef<SWidget>& Widget : { Pressed, Under })
		{
			Widget->OnDragEnter(FGeometry(), FDragDropEvent(Start, Dragged));
		}
	}
	for (int32 Spot = 1; Spot < Path.Num(); ++Spot)
	{
		const FPointerEvent Move = MoveTo(Spot);
		if (Dragged)
		{
			Under->OnDragOver(FGeometry(), FDragDropEvent(Move, Dragged));
		}
	}
	Then();

	const FPointerEvent Release = MoveTo(Path.Num() - 1);
	if (Dragged)
	{
		Dragged->OnDrop(Under->OnDrop(FGeometry(), FDragDropEvent(Release, Dragged)).IsEventHandled(), Release);
	}
	else
	{
		Pressed->OnMouseButtonUp(FGeometry(), Release);
	}
}

void FInventoryItemDragSpec::Define()
{
	// The mouse of whoever runs the test stays where it is.
	BeforeEach([]() { FSlateApplication::Get().UsePlatformCursorForCursorUser(false); });

	AfterEach([this]()
	{
		TestFalse(TEXT("An item is still held at the end"), Interaction->IsHolding());
		HideBag();
		FSlateApplication::Get().UsePlatformCursorForCursorUser(true);
	});

	Describe("A press on an item that moves before it's let go", [this]()
	{
		It("is a click while the item stays where it lies, and moves it from a cell's width on", [this]()
		{
			ShowBag(EInventoryContainerType::Grid);
			const FInventoryItemHandle Rifle = Player->Give(TEXT("Rifle"), FIntPoint(2, 1));

			for (const bool bSnapHeldItem : { false, true })
			{
				SetStyle(EInventoryItemPress::OpenItemMenu, bSnapHeldItem);
				for (const double X : { 16.0, 26.0, 50.0 })
				{
					Drag(Rifle, { FVector2D(10.0, 10.0), FVector2D(16.0, 10.0), FVector2D(X, 10.0) });
					TestEqual(*FString::Printf(TEXT("Let go at %.0f, on the cell pressed%s"), X, bSnapHeldItem ? TEXT(", with the item drawn on its cells") : TEXT("")),
						Listener->Take(), TEXT("PickedUp, Menu"));
				}
			}

			// It's held by the cell the mouse is on as the drag starts, and lies there.
			Drag(Rifle, { FVector2D(62.0, 10.0), FVector2D(68.0, 10.0) });
			TestEqual(TEXT("From one of its cells onto the other"), Listener->Take(), TEXT("PickedUp, Menu"));
			TestEqual(TEXT("It lies at"), GetCell(Rifle), FIntPoint(0, 0));

			// Turned, it covers the cell below instead of the one beside it.
			Drag(Rifle, { FVector2D(10.0, 10.0), FVector2D(16.0, 10.0) }, /*bShift*/ false, [this]() { Interaction->RotateHeld(); });
			TestEqual(TEXT("Turned where it lies"), Listener->Take(), TEXT("PickedUp, Rotated, Placed"));
			Drag(Rifle, { FVector2D(10.0, 74.0), FVector2D(16.0, 74.0) });
			TestEqual(TEXT("On its lower cell, now that it lies turned"), Listener->Take(), TEXT("PickedUp, Menu"));

			Drag(Rifle, { FVector2D(10.0, 10.0), FVector2D(16.0, 10.0), FVector2D(70.0, 10.0) });
			TestEqual(TEXT("A cell further, with the mouse still on it"), Listener->Take(), TEXT("PickedUp, Placed"));
			TestEqual(TEXT("It lies at"), GetCell(Rifle), FIntPoint(1, 0));
		});

		It("is a drag once the item was aimed somewhere else, turned or split, even if it goes back where it lay", [this]()
		{
			ShowBag(EInventoryContainerType::Grid);
			const FInventoryItemHandle Rifle = Player->Give(TEXT("Rifle"), FIntPoint(2, 1));

			Drag(Rifle, { FVector2D(10.0, 10.0), FVector2D(16.0, 10.0), FVector2D(70.0, 80.0), FVector2D(16.0, 10.0) });
			TestEqual(TEXT("There and back"), Listener->Take(), TEXT("PickedUp, Placed"));

			Drag(Rifle, { FVector2D(10.0, 10.0), FVector2D(16.0, 10.0) }, /*bShift*/ false, [this]()
			{
				Interaction->RotateHeld();
				Interaction->RotateHeld();
			});
			TestEqual(TEXT("Turned, and turned back"), Listener->Take(), TEXT("PickedUp, Rotated, Rotated, Placed"));
			TestEqual(TEXT("It lies at"), GetCell(Rifle), FIntPoint(0, 0));

			const FInventoryItemHandle Shells = Player->Give(TEXT("Shells"), FIntPoint(1, 1), 6);
			const FVector2D OnShells = FVector2D(GetCell(Shells)) * 64.0 + FVector2D(10.0, 10.0);
			Drag(Shells, { OnShells, OnShells + FVector2D(6.0, 0.0) }, /*bShift*/ false, [this]() { Interaction->SetHeldCount(3); });
			TestEqual(TEXT("With only part of it left in hand"), Listener->Take(), TEXT("PickedUp, Split, Merged"));
		});

		It("clicks the whole stack with Shift down too, as a press that stays still does, and takes half of it along from a cell's width on", [this]()
		{
			ShowBag(EInventoryContainerType::Grid);
			const FInventoryItemHandle Shells = Player->Give(TEXT("Shells"), FIntPoint(1, 1), 6);
			const UInventorySubsystem* Inventory = UInventorySubsystem::Get(Player->Controller);

			Drag(Shells, { FVector2D(10.0, 10.0), FVector2D(16.0, 10.0) }, /*bShift*/ true);
			TestEqual(TEXT("On its cell"), Listener->Take(), TEXT("PickedUp, Menu"));
			TestEqual(TEXT("Shells in the stack"), Inventory->GetItemCount(Shells), 6);

			Drag(Shells, { FVector2D(10.0, 10.0), FVector2D(16.0, 10.0), FVector2D(70.0, 10.0) }, /*bShift*/ true);
			TestEqual(TEXT("A cell further"), Listener->Take(), TEXT("PickedUp, Placed"));
			TestEqual(TEXT("Shells left in the stack"), Inventory->GetItemCount(Shells), 3);
		});

		It("puts down what's in hand, and clicks nothing else: not the item it began on, nor the one that item's widget shows by now", [this]()
		{
			ShowBag(EInventoryContainerType::Grid);
			const FInventoryItemHandle Herb = Player->Give(TEXT("Herb"));
			const FInventoryItemHandle Other = Player->Give(TEXT("Other herb"));

			Interaction->BeginHold(Herb);
			Drag(Herb, { FVector2D(10.0, 10.0), FVector2D(16.0, 10.0) });
			TestEqual(TEXT("With the herb in hand already"), Listener->Take(), TEXT("PickedUp, Placed"));

			Drag(Herb, { FVector2D(10.0, 10.0), FVector2D(16.0, 10.0) }, /*bShift*/ false, [this, Herb, Other]() { FindWidget(Herb).SetItem(Other); });
			TestEqual(TEXT("With its widget used for the other herb meanwhile"), Listener->Take(), TEXT("PickedUp, Placed"));
		});

		It("is a click where nothing can be picked up, such as while an item is being chosen", [this]()
		{
			ShowBag(EInventoryContainerType::Grid);
			const FInventoryItemHandle Herb = Player->Give(TEXT("Herb"));
			const FInventoryItemHandle Other = Player->Give(TEXT("Other herb"));

			Interaction->BeginChoosingItem(Other);
			Drag(Herb, { FVector2D(10.0, 10.0), FVector2D(16.0, 10.0) });
			TestEqual(TEXT("While choosing"), Listener->Take(), TEXT("Chosen"));

			Player->Layout->PlayerAccess = EInventoryPlayerAccess::ReadOnly;
			Drag(Herb, { FVector2D(10.0, 10.0), FVector2D(16.0, 10.0) });
			TestEqual(TEXT("In a bag the player can only look into"), Listener->Take(), TEXT("Menu"));
		});

		It("is a click in a slot too", [this]()
		{
			ShowBag(EInventoryContainerType::Slots);
			const FInventoryItemHandle Herb = Player->Give(TEXT("Herb"));

			for (const bool bSnapHeldItem : { false, true })
			{
				SetStyle(EInventoryItemPress::OpenItemMenu, bSnapHeldItem);
				Drag(Herb, { FVector2D(10.0, 10.0), FVector2D(16.0, 10.0) });
				TestEqual(bSnapHeldItem ? TEXT("Let go in the slot, with the item drawn in it") : TEXT("Let go in the slot"), Listener->Take(), TEXT("PickedUp, Menu"));
			}
		});

		It("does what a click does: it leaves the item in hand where that picks it up, and puts it down where that does nothing", [this]()
		{
			for (const EInventoryContainerType BagType : { EInventoryContainerType::Grid, EInventoryContainerType::Slots })
			{
				const auto In = [BagType](const TCHAR* What) { return FString::Printf(TEXT("In a %s: %s"), BagType == EInventoryContainerType::Grid ? TEXT("grid") : TEXT("slot"), What); };
				ShowBag(BagType);
				const FInventoryItemHandle Shells = Player->Give(TEXT("Shells"), FIntPoint(1, 1), 6);
				const TArray<FVector2D> Path{ FVector2D(10.0, 10.0), FVector2D(16.0, 10.0) };

				SetStyle(EInventoryItemPress::PickUp, /*bSnapHeldItem*/ false);
				Drag(Shells, Path);
				TestEqual(*In(TEXT("What a click that picks up does")), Listener->Take(), TEXT("PickedUp"));
				TestTrue(*In(TEXT("It's in hand")), Interaction->GetHeldItem() == Shells && Interaction->GetHeldCount() == 6);
				TestFalse(*In(TEXT("The drag still carries it")), Interaction->IsHeldByDrag());
				TestTrue(*In(TEXT("It's drawn where it lies")), Interaction->IsHeldWhereItLies() && ShowsHeldItem());
				Interaction->CancelHold();

				// With Shift, the drag takes half of them along, and a click doesn't.
				Drag(Shells, Path, /*bShift*/ true);
				TestTrue(*In(TEXT("With Shift, all of them are in hand")), Interaction->GetHeldItem() == Shells && Interaction->GetHeldCount() == 6);
				Interaction->CancelHold();
				Listener->Take();

				SetStyle(EInventoryItemPress::None, /*bSnapHeldItem*/ false);
				Drag(Shells, Path);
				TestEqual(*In(TEXT("Where a click does nothing")), Listener->Take(), TEXT("PickedUp, Placed"));
			}
		});

		It("is aimed where the item lies from the start, so that's where focus goes back to from a menu that closes as the drag begins", [this]()
		{
			for (const EInventoryContainerType BagType : { EInventoryContainerType::Grid, EInventoryContainerType::Slots })
			{
				ShowBag(BagType);
				const FInventoryItemHandle Herb = Player->Give(TEXT("Herb"));
				TestFalse(TEXT("Something is aimed at before"), Interaction->GetTargetContainer().IsSet());
				TestNotNull(TEXT("The drag"), FindWidget(Herb).BeginDrag());
				TestTrue(BagType == EInventoryContainerType::Grid ? TEXT("It's aimed where it lies in a grid") : TEXT("It's aimed where it lies in a slot"), Interaction->IsHeldWhereItLies());
				Interaction->CancelHold();
			}
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
