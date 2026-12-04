#include "InventoryWidgetHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/Image.h"
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"

BEGIN_DEFINE_SPEC(FInventoryUISpec, "ModularInventory.UI", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	/** Compares cells by their text, so a failure says which cell it got. */
	void TestCell(const TCHAR* What, const FIntPoint& Actual, const FIntPoint& Expected)
	{
		TestEqual(What, Actual.ToString(), Expected.ToString());
	}

	/** Compares vectors within a ten-thousandth, so a failure says which vector it got. */
	void TestVector(const TCHAR* What, const FVector2D& Actual, const FVector2D& Expected)
	{
		TestTrue(*FString::Printf(TEXT("%s: got %s, expected %s"), What, *Actual.ToString(), *Expected.ToString()), Actual.Equals(Expected, 0.0001));
	}

	/**
	 * A held item, by its number, Count of it, turned or not, aimed at Cell of a container, by its number, as an inventory screen sees it.
	 * INDEX_NONE for no item held, or nothing aimed at.
	 */
	static InventoryWidgets::FInventoryHeldStep MakeStep(int32 Item, int32 Count, bool bRotated, int32 Container, const FIntPoint& Cell)
	{
		InventoryWidgets::FInventoryHeldStep Step;
		Step.Item = Item != INDEX_NONE ? FInventoryItemHandle(Item, 1) : FInventoryItemHandle();
		Step.Count = Count;
		Step.bRotated = bRotated;
		Step.Container = Container != INDEX_NONE ? FInventoryContainerHandle(Container, 1) : FInventoryContainerHandle();
		Step.Landing = FInventoryPlacement::AtCell(Cell, bRotated);
		return Step;
	}

	/**
	 * A spot the highlight can be on, such as a cell, for the tests of whether the spot with focus shows the highlight. Any object does, as
	 * only which one it is counts. Nothing holds it: garbage collection doesn't run in the middle of these tests, as each runs straight through.
	 */
	static UObject& MakeSpot()
	{
		return *NewObject<UImage>(GetTransientPackage());
	}

	/** The grid the pointer tests use: cells 64 wide, 8 apart, so the first spans 0 to 64, the second 72 to 136, and the third 144 to 208. */
	static constexpr float CellSize = 64.0f;
	static constexpr float CellGap = 8.0f;
END_DEFINE_SPEC(FInventoryUISpec)

void FInventoryUISpec::Define()
{
	Describe("Navigating over an item", [this]()
	{
		It("leaves an item wider than one cell from its far edge, in one press", [this]()
		{
			// A 2 x 1 item, such as a shotgun, on cells (1, 1) and (2, 1).
			const FIntPoint Origin(1, 1);
			const FIntPoint Size(2, 1);
			TestCell(TEXT("Right, from its left cell"), InventoryWidgets::GetItemExitCell(FIntPoint(1, 1), Origin, Size, EUINavigation::Right), FIntPoint(2, 1));
			TestCell(TEXT("Left, from its right cell"), InventoryWidgets::GetItemExitCell(FIntPoint(2, 1), Origin, Size, EUINavigation::Left), FIntPoint(1, 1));
			TestCell(TEXT("Right, from its right cell, already at the edge"), InventoryWidgets::GetItemExitCell(FIntPoint(2, 1), Origin, Size, EUINavigation::Right), FIntPoint(2, 1));
			TestCell(TEXT("Up, one cell tall"), InventoryWidgets::GetItemExitCell(FIntPoint(2, 1), Origin, Size, EUINavigation::Up), FIntPoint(2, 1));
			TestCell(TEXT("Down, one cell tall"), InventoryWidgets::GetItemExitCell(FIntPoint(1, 1), Origin, Size, EUINavigation::Down), FIntPoint(1, 1));
		});

		It("stays in the row or column focus is in, across a big item", [this]()
		{
			// A 2 x 2 item on cells (0, 0) to (1, 1).
			const FIntPoint Origin(0, 0);
			const FIntPoint Size(2, 2);
			TestCell(TEXT("Right, from its lower left cell"), InventoryWidgets::GetItemExitCell(FIntPoint(0, 1), Origin, Size, EUINavigation::Right), FIntPoint(1, 1));
			TestCell(TEXT("Down, from its upper right cell"), InventoryWidgets::GetItemExitCell(FIntPoint(1, 0), Origin, Size, EUINavigation::Down), FIntPoint(1, 1));
			TestCell(TEXT("Up, from its lower left cell"), InventoryWidgets::GetItemExitCell(FIntPoint(0, 1), Origin, Size, EUINavigation::Up), FIntPoint(0, 0));
			TestCell(TEXT("Left, from its upper right cell"), InventoryWidgets::GetItemExitCell(FIntPoint(1, 0), Origin, Size, EUINavigation::Left), FIntPoint(0, 0));
		});

		It("goes on with Tab from the item's last cell in the row, and with Shift+Tab from its first", [this]()
		{
			// A 3 x 2 item on cells (2, 0) to (4, 1).
			const FIntPoint Origin(2, 0);
			const FIntPoint Size(3, 2);
			TestCell(TEXT("Next, from its middle cell"), InventoryWidgets::GetItemExitCell(FIntPoint(3, 1), Origin, Size, EUINavigation::Next), FIntPoint(4, 1));
			TestCell(TEXT("Previous, from its middle cell"), InventoryWidgets::GetItemExitCell(FIntPoint(3, 1), Origin, Size, EUINavigation::Previous), FIntPoint(2, 1));
		});

		It("leaves anything but a direction or Tab as it is", [this]()
		{
			TestCell(TEXT("Invalid"), InventoryWidgets::GetItemExitCell(FIntPoint(1, 0), FIntPoint(0, 0), FIntPoint(2, 2), EUINavigation::Invalid), FIntPoint(1, 0));
		});
	});

	Describe("What a spot shows while its stack is held", [this]()
	{
		It("shows what's left while part of the stack is held", [this]()
		{
			TestEqual(TEXT("12, holding 6"), InventoryWidgets::GetCountLeftInSpot(12, 6), 6);
			TestEqual(TEXT("12, holding 3"), InventoryWidgets::GetCountLeftInSpot(12, 3), 9);
			TestEqual(TEXT("12, holding 1"), InventoryWidgets::GetCountLeftInSpot(12, 1), 11);
		});

		It("shows the whole stack while all of it, or none of it, is held", [this]()
		{
			TestEqual(TEXT("12, holding all 12"), InventoryWidgets::GetCountLeftInSpot(12, 12), 12);
			TestEqual(TEXT("12, holding none"), InventoryWidgets::GetCountLeftInSpot(12, 0), 12);
		});
	});

	Describe("A left press on an item", [this]()
	{
		It("does what Accept says while a gamepad is in use, and what Left Click says otherwise", [this]()
		{
			FInventoryInteractionStyle Style;
			Style.LeftClick = EInventoryItemPress::OpenItemMenu;
			Style.Accept = EInventoryItemPress::PickUp;
			TestTrue(TEXT("A gamepad's Accept picks it up"), InventoryWidgets::GetLeftPress(Style, true) == EInventoryItemPress::PickUp);
			TestTrue(TEXT("A mouse click opens its menu"), InventoryWidgets::GetLeftPress(Style, false) == EInventoryItemPress::OpenItemMenu);
		});
	});

	Describe("The cell under the pointer", [this]()
	{
		It("is the cell the pointer is on", [this]()
		{
			TestCell(TEXT("The first cell's corner"), InventoryWidgets::GetCellAt(FVector2D(0.0, 0.0), CellSize, CellGap), FIntPoint(0, 0));
			TestCell(TEXT("The first cell's middle"), InventoryWidgets::GetCellAt(FVector2D(32.0, 32.0), CellSize, CellGap), FIntPoint(0, 0));
			TestCell(TEXT("The second cell's middle, in the second row"), InventoryWidgets::GetCellAt(FVector2D(104.0, 104.0), CellSize, CellGap), FIntPoint(1, 1));
			TestCell(TEXT("The third cell's middle"), InventoryWidgets::GetCellAt(FVector2D(176.0, 32.0), CellSize, CellGap), FIntPoint(2, 0));
		});

		It("splits the gap between two cells in half", [this]()
		{
			// The gap between the first and second cells spans 64 to 72; its middle is 68.
			TestCell(TEXT("The first half of the gap"), InventoryWidgets::GetCellAt(FVector2D(66.0, 32.0), CellSize, CellGap), FIntPoint(0, 0));
			TestCell(TEXT("Just before the gap's middle"), InventoryWidgets::GetCellAt(FVector2D(67.5, 32.0), CellSize, CellGap), FIntPoint(0, 0));
			TestCell(TEXT("The gap's middle"), InventoryWidgets::GetCellAt(FVector2D(68.0, 32.0), CellSize, CellGap), FIntPoint(1, 0));
			TestCell(TEXT("The second half of the gap"), InventoryWidgets::GetCellAt(FVector2D(70.0, 32.0), CellSize, CellGap), FIntPoint(1, 0));
			TestCell(TEXT("The same between rows"), InventoryWidgets::GetCellAt(FVector2D(32.0, 70.0), CellSize, CellGap), FIntPoint(0, 1));
		});

		It("splits the gaps at the corners between four cells in half both ways", [this]()
		{
			TestCell(TEXT("Upper left quarter"), InventoryWidgets::GetCellAt(FVector2D(67.0, 67.0), CellSize, CellGap), FIntPoint(0, 0));
			TestCell(TEXT("Upper right quarter"), InventoryWidgets::GetCellAt(FVector2D(69.0, 67.0), CellSize, CellGap), FIntPoint(1, 0));
			TestCell(TEXT("Lower left quarter"), InventoryWidgets::GetCellAt(FVector2D(67.0, 69.0), CellSize, CellGap), FIntPoint(0, 1));
			TestCell(TEXT("Lower right quarter"), InventoryWidgets::GetCellAt(FVector2D(69.0, 69.0), CellSize, CellGap), FIntPoint(1, 1));
		});

		It("gives the half gap at the grid's edges to the cells there, and cells outside the grid past it", [this]()
		{
			TestCell(TEXT("The half gap before the first cell"), InventoryWidgets::GetCellAt(FVector2D(-4.0, -4.0), CellSize, CellGap), FIntPoint(0, 0));
			TestCell(TEXT("Past the half gap before the first cell"), InventoryWidgets::GetCellAt(FVector2D(-5.0, 32.0), CellSize, CellGap), FIntPoint(-1, 0));
			TestCell(TEXT("The half gap after the third cell"), InventoryWidgets::GetCellAt(FVector2D(211.0, 32.0), CellSize, CellGap), FIntPoint(2, 0));
			TestCell(TEXT("Past the half gap after the third cell"), InventoryWidgets::GetCellAt(FVector2D(212.0, 32.0), CellSize, CellGap), FIntPoint(3, 0));
		});

		It("changes cell at a cell's edge when cells have no gap", [this]()
		{
			TestCell(TEXT("Just inside the first cell"), InventoryWidgets::GetCellAt(FVector2D(63.5, 0.0), CellSize, 0.0f), FIntPoint(0, 0));
			TestCell(TEXT("The second cell's edge"), InventoryWidgets::GetCellAt(FVector2D(64.0, 0.0), CellSize, 0.0f), FIntPoint(1, 0));
		});
	});

	Describe("A cell's look", [this]()
	{
		using InventoryWidgets::EInventoryCellLook;

		It("is Style, or Highlight Style while the cell is highlighted, while nothing is held", [this]()
		{
			TestTrue(TEXT("Not highlighted"), InventoryWidgets::GetCellLook(false, false, true, true) == EInventoryCellLook::Base);
			TestTrue(TEXT("Highlighted"), InventoryWidgets::GetCellLook(false, true, true, true) == EInventoryCellLook::Highlight);
			TestTrue(TEXT("Highlighted, without Highlight Style"), InventoryWidgets::GetCellLook(false, true, true, false) == EInventoryCellLook::Base);
		});

		It("is Holding Style while an item is held, highlighted or not", [this]()
		{
			TestTrue(TEXT("Held, not highlighted"), InventoryWidgets::GetCellLook(true, false, true, true) == EInventoryCellLook::Holding);
			TestTrue(TEXT("Held, highlighted"), InventoryWidgets::GetCellLook(true, true, true, true) == EInventoryCellLook::Holding);
			TestTrue(TEXT("Held, without Holding Style"), InventoryWidgets::GetCellLook(true, true, false, true) == EInventoryCellLook::Base);
		});

		It("is highlighted only while it shows the highlight, nothing is held, and it isn't a grid cell under an item", [this]()
		{
			TestTrue(TEXT("An empty cell showing the highlight"), InventoryWidgets::IsCellHighlighted(true, false, false));
			TestFalse(TEXT("A cell not showing the highlight"), InventoryWidgets::IsCellHighlighted(false, false, false));
			TestFalse(TEXT("A cell showing the highlight while an item is held"), InventoryWidgets::IsCellHighlighted(true, true, false));
			TestFalse(TEXT("A grid cell under an item, whose item shows the highlight"), InventoryWidgets::IsCellHighlighted(true, false, true));
		});
	});

	Describe("The highlight's sound", [this]()
	{
		using InventoryWidgets::EInventoryHighlightSound;

		It("plays Hover Item or Hover Empty Spot as the player moves the highlight to a new spot, for what's there", [this]()
		{
			TestTrue(TEXT("Onto an item"), InventoryWidgets::GetHighlightSound(true, false, false, true) == EInventoryHighlightSound::HoverItem);
			TestTrue(TEXT("Onto an empty spot"), InventoryWidgets::GetHighlightSound(true, false, false, false) == EInventoryHighlightSound::HoverEmptySpot);
		});

		It("plays nothing as the game places the highlight, such as as the screen opens", [this]()
		{
			TestTrue(TEXT("Onto an item"), InventoryWidgets::GetHighlightSound(false, false, false, true) == EInventoryHighlightSound::None);
			TestTrue(TEXT("Onto an empty spot"), InventoryWidgets::GetHighlightSound(false, false, false, false) == EInventoryHighlightSound::None);
		});

		It("plays nothing while an item is held", [this]()
		{
			TestTrue(TEXT("Onto an item"), InventoryWidgets::GetHighlightSound(true, true, false, true) == EInventoryHighlightSound::None);
			TestTrue(TEXT("Onto an empty spot"), InventoryWidgets::GetHighlightSound(true, true, false, false) == EInventoryHighlightSound::None);
		});

		It("plays nothing as the highlight stays on the same spot, such as from cell to cell of one item", [this]()
		{
			TestTrue(TEXT("The same item"), InventoryWidgets::GetHighlightSound(true, false, true, true) == EInventoryHighlightSound::None);
			TestTrue(TEXT("The same empty spot"), InventoryWidgets::GetHighlightSound(true, false, true, false) == EInventoryHighlightSound::None);
		});
	});

	Describe("Where the highlight starts", [this]()
	{
		using InventoryWidgets::EInventoryHighlightStart;

		It("starts on the spot highlighted when the screen last closed, with Start On Last Highlight, while it's there", [this]()
		{
			TestTrue(TEXT("An item, still there"), InventoryWidgets::GetHighlightStart(true, true, true) == EInventoryHighlightStart::LastItem);
			TestTrue(TEXT("An empty spot, still there"), InventoryWidgets::GetHighlightStart(true, false, true) == EInventoryHighlightStart::LastSpot);
		});

		It("starts on the first cell once that spot isn't there on the page that opens", [this]()
		{
			// Not shown covers an item used up since, a spot on another page than the one that opens, and a screen that kept nothing.
			TestTrue(TEXT("An item that went"), InventoryWidgets::GetHighlightStart(true, true, false) == EInventoryHighlightStart::FirstCell);
			TestTrue(TEXT("An empty spot on another page"), InventoryWidgets::GetHighlightStart(true, false, false) == EInventoryHighlightStart::FirstCell);
		});

		It("starts on the first cell without Start On Last Highlight", [this]()
		{
			TestTrue(TEXT("An item still there"), InventoryWidgets::GetHighlightStart(false, true, true) == EInventoryHighlightStart::FirstCell);
			TestTrue(TEXT("An empty spot still there"), InventoryWidgets::GetHighlightStart(false, false, true) == EInventoryHighlightStart::FirstCell);
		});
	});

	Describe("Whether the spot with focus shows the highlight", [this]()
	{
		using InventoryWidgets::FInventoryHighlightSpot;

		It("is off until a spot says it shows it, and changes only as that changes", [this]()
		{
			const UObject& Cell = MakeSpot();
			FInventoryHighlightSpot Spot;
			TestFalse(TEXT("At first"), Spot.IsShown());
			TestTrue(TEXT("Shown: a change"), Spot.Report(Cell, true));
			TestTrue(TEXT("Shown"), Spot.IsShown());
			TestFalse(TEXT("Shown again: no change"), Spot.Report(Cell, true));
			TestTrue(TEXT("Not shown, such as while an item is held: a change"), Spot.Report(Cell, false));
			TestFalse(TEXT("Not shown"), Spot.IsShown());
			TestFalse(TEXT("Not shown again: no change"), Spot.Report(Cell, false));
		});

		It("goes off as the spot with focus loses it, such as to the item's menu, and on as the next spot shows it", [this]()
		{
			// Slate tells the spot that had focus first, then the spot that has it.
			const UObject& First = MakeSpot();
			const UObject& Next = MakeSpot();
			FInventoryHighlightSpot Spot;
			Spot.Report(First, true);
			TestTrue(TEXT("The spot that had focus leaves: a change"), Spot.Leave(First));
			TestFalse(TEXT("Off"), Spot.IsShown());
			TestTrue(TEXT("The next spot shows it: a change"), Spot.Report(Next, true));
			TestTrue(TEXT("On"), Spot.IsShown());
		});

		It("ignores a leave from a spot that another spot took over from", [this]()
		{
			const UObject& First = MakeSpot();
			const UObject& Next = MakeSpot();
			FInventoryHighlightSpot Spot;
			Spot.Report(First, true);
			TestFalse(TEXT("The next spot shows it too: no change"), Spot.Report(Next, true));
			TestFalse(TEXT("The first spot leaves after: no change"), Spot.Leave(First));
			TestTrue(TEXT("Still on"), Spot.IsShown());
			TestTrue(TEXT("The next spot leaves: a change"), Spot.Leave(Next));
			TestFalse(TEXT("Off"), Spot.IsShown());
		});

		It("is whatever the spot that said last says, shown or not", [this]()
		{
			// Such as the pointer moving focus onto a cell and off the grid again, without Always Show Highlight.
			const UObject& First = MakeSpot();
			const UObject& Next = MakeSpot();
			FInventoryHighlightSpot Spot;
			Spot.Report(First, true);
			TestTrue(TEXT("The next spot doesn't show it: a change"), Spot.Report(Next, false));
			TestFalse(TEXT("Off"), Spot.IsShown());
			TestFalse(TEXT("The first spot leaves after: no change"), Spot.Leave(First));
			TestFalse(TEXT("Still off"), Spot.IsShown());
		});

		It("changes nothing for a leave while it's off", [this]()
		{
			const UObject& Cell = MakeSpot();
			FInventoryHighlightSpot Spot;
			TestFalse(TEXT("Before any spot said anything"), Spot.Leave(Cell));
			Spot.Report(Cell, true);
			Spot.Leave(Cell);
			TestFalse(TEXT("The same spot again, after it left"), Spot.Leave(Cell));
			TestFalse(TEXT("Another spot, after the first left"), Spot.Leave(MakeSpot()));
			TestFalse(TEXT("Off"), Spot.IsShown());
		});

		It("counts a leave from any spot once the spot that said last is gone", [this]()
		{
			UObject& Gone = MakeSpot();
			const UObject& Other = MakeSpot();
			FInventoryHighlightSpot Spot;
			Spot.Report(Gone, true);
			Gone.MarkAsGarbage();
			TestTrue(TEXT("Another spot leaves: a change"), Spot.Leave(Other));
			TestFalse(TEXT("Off"), Spot.IsShown());
		});
	});

	Describe("A step of the held item", [this]()
	{
		It("is the same held item aimed at another landing or another container", [this]()
		{
			// Item 0, a stack of 4 held whole, aimed at cell (1, 1) of container 0.
			const InventoryWidgets::FInventoryHeldStep Held = MakeStep(0, 4, false, 0, FIntPoint(1, 1));
			TestTrue(TEXT("To the next cell"), InventoryWidgets::IsHeldItemStep(Held, MakeStep(0, 4, false, 0, FIntPoint(2, 1))));
			TestTrue(TEXT("To another container"), InventoryWidgets::IsHeldItemStep(Held, MakeStep(0, 4, false, 1, FIntPoint(1, 1))));
			TestTrue(TEXT("Back onto the cells after its aim was lost"),
				InventoryWidgets::IsHeldItemStep(MakeStep(0, 4, false, INDEX_NONE, FIntPoint(0, 0)), Held));
		});

		It("isn't the held item staying where it would land", [this]()
		{
			const InventoryWidgets::FInventoryHeldStep Held = MakeStep(0, 4, false, 0, FIntPoint(1, 1));
			TestFalse(TEXT("The same landing"), InventoryWidgets::IsHeldItemStep(Held, Held));
		});

		It("isn't a pick-up, a turn, a split, a put-down, another item held or an aim lost", [this]()
		{
			const InventoryWidgets::FInventoryHeldStep Held = MakeStep(0, 4, false, 0, FIntPoint(1, 1));
			const InventoryWidgets::FInventoryHeldStep Nothing = MakeStep(INDEX_NONE, 0, false, INDEX_NONE, FIntPoint(0, 0));
			TestFalse(TEXT("Picked up"), InventoryWidgets::IsHeldItemStep(Nothing, Held));
			TestFalse(TEXT("Turned, landing on other cells"), InventoryWidgets::IsHeldItemStep(Held, MakeStep(0, 4, true, 0, FIntPoint(0, 1))));
			TestFalse(TEXT("Split"), InventoryWidgets::IsHeldItemStep(Held, MakeStep(0, 2, false, 0, FIntPoint(1, 1))));
			TestFalse(TEXT("Put down"), InventoryWidgets::IsHeldItemStep(Held, Nothing));
			TestFalse(TEXT("The other item of a swap held"), InventoryWidgets::IsHeldItemStep(Held, MakeStep(1, 1, false, 0, FIntPoint(1, 1))));
			TestFalse(TEXT("Its aim lost"), InventoryWidgets::IsHeldItemStep(Held, MakeStep(0, 4, false, INDEX_NONE, FIntPoint(1, 1))));
		});
	});

	Describe("A drag of the held item that no inventory widget took", [this]()
	{
		using InventoryWidgets::EInventoryDragCancel;

		It("puts the held item back after a drop refused there, which said so once already", [this]()
		{
			TestTrue(TEXT("With Snap Held Item"), InventoryWidgets::GetDragCancel(true, true, true, true, true) == EInventoryDragCancel::PutBack);
			TestTrue(TEXT("Without Snap Held Item"), InventoryWidgets::GetDragCancel(true, true, true, false, true) == EInventoryDragCancel::PutBack);
		});

		It("puts the held item back for Escape, which ends the drag with the mouse button still down", [this]()
		{
			TestTrue(TEXT("With Snap Held Item, aimed"), InventoryWidgets::GetDragCancel(false, false, true, true, true) == EInventoryDragCancel::PutBack);
			TestTrue(TEXT("Without Snap Held Item, aimed at nothing"), InventoryWidgets::GetDragCancel(false, false, true, false, false) == EInventoryDragCancel::PutBack);
		});

		It("puts the held item back when the drag ends while the game's window isn't the active one", [this]()
		{
			TestTrue(TEXT("Let go, with Snap Held Item"), InventoryWidgets::GetDragCancel(false, true, false, true, true) == EInventoryDragCancel::PutBack);
			TestTrue(TEXT("Let go, without Snap Held Item"), InventoryWidgets::GetDragCancel(false, true, false, false, false) == EInventoryDragCancel::PutBack);
			TestTrue(TEXT("Ended by Slate"), InventoryWidgets::GetDragCancel(false, false, false, true, true) == EInventoryDragCancel::PutBack);
		});

		It("puts the held item down where it's drawn when let go outside with Snap Held Item", [this]()
		{
			TestTrue(TEXT("Aimed"), InventoryWidgets::GetDragCancel(false, true, true, true, true) == EInventoryDragCancel::PutDownWhereDrawn);
			TestTrue(TEXT("Aimed at nothing"), InventoryWidgets::GetDragCancel(false, true, true, true, false) == EInventoryDragCancel::DroppedOutside);
		});

		It("lets the held item go outside the inventory when let go over nothing without Snap Held Item", [this]()
		{
			TestTrue(TEXT("Aimed at nothing"), InventoryWidgets::GetDragCancel(false, true, true, false, false) == EInventoryDragCancel::DroppedOutside);
			TestTrue(TEXT("Still aimed, such as at a slot the keys stepped to"), InventoryWidgets::GetDragCancel(false, true, true, false, true) == EInventoryDragCancel::PutBack);
		});
	});

	Describe("Put On Another Item for a screen saved with Swap Items and Swap Picks Up Other", [this]()
	{
		// In the first two, the screen was saved against the plugin's own class, whose pair is Swap Items on alone. The last two say which pair
		// each check is against.
		It("is Refuse with Swap Items off, whatever Swap Picks Up Other says", [this]()
		{
			TestTrue(TEXT("Swap Picks Up Other off"), InventoryWidgets::GetPutOnAnotherItem(false, false, true, false, EInventoryPutOnItem::TradePlaces) == EInventoryPutOnItem::Refuse);
			TestTrue(TEXT("Swap Picks Up Other on"), InventoryWidgets::GetPutOnAnotherItem(false, true, true, false, EInventoryPutOnItem::TradePlaces) == EInventoryPutOnItem::Refuse);
		});

		It("is Pick Up Other with both on", [this]()
		{
			TestTrue(TEXT("Both on"), InventoryWidgets::GetPutOnAnotherItem(true, true, true, false, EInventoryPutOnItem::TradePlaces) == EInventoryPutOnItem::PickUpOther);
		});

		It("stays as it is with the pair as the class it was saved against has it", [this]()
		{
			TestTrue(TEXT("Swap Items on alone, as the plugin's class has it: Trade Places, the default"),
				InventoryWidgets::GetPutOnAnotherItem(true, false, true, false, EInventoryPutOnItem::TradePlaces) == EInventoryPutOnItem::TradePlaces);
			TestTrue(TEXT("Swap Items on alone, as the plugin's class has it: Pick Up Other, as a game's screen class sets it"),
				InventoryWidgets::GetPutOnAnotherItem(true, false, true, false, EInventoryPutOnItem::PickUpOther) == EInventoryPutOnItem::PickUpOther);
			TestTrue(TEXT("Both on, as a game's screen class had them"),
				InventoryWidgets::GetPutOnAnotherItem(true, true, true, true, EInventoryPutOnItem::PickUpOther) == EInventoryPutOnItem::PickUpOther);
		});

		It("is Trade Places for Swap Picks Up Other unticked, and Refuse for Swap Items unticked, on a screen whose class had both on", [this]()
		{
			TestTrue(TEXT("Swap Items on alone, against both on"),
				InventoryWidgets::GetPutOnAnotherItem(true, false, true, true, EInventoryPutOnItem::PickUpOther) == EInventoryPutOnItem::TradePlaces);
			TestTrue(TEXT("Swap Items off, against both on"),
				InventoryWidgets::GetPutOnAnotherItem(false, true, true, true, EInventoryPutOnItem::PickUpOther) == EInventoryPutOnItem::Refuse);
		});
	});

	Describe("Count Text for an item widget saved with Count Format and Hide Count Of One", [this]()
	{
		It("becomes a Stack Count display in Count Text, its Format the old one with {Count} given as {Value}", [this]()
		{
			const TOptional<FInventoryValueDisplay> Display = InventoryWidgets::MakeCountDisplay(TEXT("x{Count}"), false, false);
			TestTrue(TEXT("A display"), Display.IsSet());
			if (!Display.IsSet())
			{
				return;
			}
			const FInventoryValueDisplay& Made = Display.GetValue();
			TestTrue(TEXT("A Stack Count display"), Made.Source == EInventoryValueSource::StackCount);
			TestTrue(TEXT("In Count Text"), Made.TextWidget == FName(TEXT("CountText")));
			TestEqual(TEXT("Its Format"), Made.Format.ToString(), FString(TEXT("x{Value}")));
			TestFalse(TEXT("Showing a count of one"), Made.bHideSingle);
		});

		It("hides a count of one as Hide Count Of One did, keeping the display's own Format for a Count Format left as it was", [this]()
		{
			const TOptional<FInventoryValueDisplay> Display = InventoryWidgets::MakeCountDisplay(TEXT("{Count}"), true, false);
			TestTrue(TEXT("A display"), Display.IsSet());
			if (!Display.IsSet())
			{
				return;
			}
			const FInventoryValueDisplay& Made = Display.GetValue();
			TestEqual(TEXT("Its Format"), Made.Format.ToString(), FString(TEXT("{Value}")));
			TestTrue(TEXT("Hiding a count of one"), Made.bHideSingle);
		});

		It("needs no display while both are as they were by default, or while a display names Count Text already", [this]()
		{
			TestFalse(TEXT("Both as they were by default"), InventoryWidgets::MakeCountDisplay(TEXT("{Count}"), false, false).IsSet());
			TestFalse(TEXT("A display names Count Text already"), InventoryWidgets::MakeCountDisplay(TEXT("x{Count}"), true, true).IsSet());
		});
	});

	Describe("A drag visual's grab point", [this]()
	{
		It("puts the middle of the cell the held item is held by under the cursor", [this]()
		{
			// A 2 x 1 item on cells 64 wide and 8 apart is 136 by 64: the middle of its left cell is 32 across, and of its right cell 104.
			TestVector(TEXT("Held by its left cell"), InventoryWidgets::GetGrabOffset(FIntPoint(0, 0), FIntPoint(2, 1), CellSize, CellGap), FVector2D(-32.0 / 136.0, -0.5));
			TestVector(TEXT("Held by its right cell"), InventoryWidgets::GetGrabOffset(FIntPoint(1, 0), FIntPoint(2, 1), CellSize, CellGap), FVector2D(-104.0 / 136.0, -0.5));
		});

		It("keeps the cell the held item is held by under the cursor after a turn", [this]()
		{
			// Turned, it's 1 x 2, 64 by 136, and its right cell is its lower one now, 104 down.
			TestVector(TEXT("Held by its lower cell"), InventoryWidgets::GetGrabOffset(FIntPoint(0, 1), FIntPoint(1, 2), CellSize, CellGap), FVector2D(-0.5, -104.0 / 136.0));
		});
	});

	Describe("Gliding to new cells", [this]()
	{
		It("jumps at a speed of 0", [this]()
		{
			TestVector(TEXT("Speed 0"), InventoryWidgets::GlideToward(FVector2D(0.0, 0.0), FVector2D(136.0, 72.0), 1.0f / 60.0f, 0.0f), FVector2D(136.0, 72.0));
		});

		It("never goes past where it's going, nor back", [this]()
		{
			// Right and up at once, so both ways along each axis are checked, in frames of 1/30 s.
			const FVector2D Target(100.0, -40.0);
			FVector2D Drawn(0.0, 0.0);
			for (int32 Frame = 0; Frame < 30; ++Frame)
			{
				const FVector2D Next = InventoryWidgets::GlideToward(Drawn, Target, 1.0f / 30.0f, 50.0f);
				const bool bBetween = Next.X >= Drawn.X && Next.X <= Target.X && Next.Y <= Drawn.Y && Next.Y >= Target.Y;
				TestTrue(*FString::Printf(TEXT("Frame %d: from %s to %s"), Frame, *Drawn.ToString(), *Next.ToString()), bBetween);
				Drawn = Next;
			}

			// A frame much longer than the glide, such as after a hitch, arrives without passing it.
			TestVector(TEXT("A frame of 2 s"), InventoryWidgets::GlideToward(FVector2D(0.0, 0.0), Target, 2.0f, 50.0f), Target);
		});

		It("lands exactly on where it's going", [this]()
		{
			// The top-left corner of the third cell in the second row, on cells 64 wide and 8 apart.
			const FVector2D Target(144.0, 72.0);
			FVector2D Drawn(0.0, 0.0);
			for (int32 Frame = 0; Frame < 60; ++Frame)
			{
				Drawn = InventoryWidgets::GlideToward(Drawn, Target, 1.0f / 60.0f, 50.0f);
			}
			TestTrue(*FString::Printf(TEXT("Exactly on it after a second, at %s"), *Drawn.ToString()), Drawn == Target);
		});

		It("covers the same share of the way in a second at 30, 60 and 144 frames a second", [this]()
		{
			// At a speed of 3, 1 - e^(-3) of the way, about 95%, whatever the frame rate.
			for (const int32 FramesPerSecond : { 30, 60, 144 })
			{
				FVector2D Drawn(0.0, 0.0);
				for (int32 Frame = 0; Frame < FramesPerSecond; ++Frame)
				{
					Drawn = InventoryWidgets::GlideToward(Drawn, FVector2D(1000.0, 0.0), 1.0f / float(FramesPerSecond), 3.0f);
				}
				const double Covered = Drawn.X / 1000.0;
				TestTrue(*FString::Printf(TEXT("%d frames a second: %.4f of the way"), FramesPerSecond, Covered), FMath::IsNearlyEqual(Covered, 0.95, 0.01));
			}
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
