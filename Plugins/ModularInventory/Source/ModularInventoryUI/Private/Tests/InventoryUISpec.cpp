#include "InventoryWidgetHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/Image.h"
#include "Engine/DataTable.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"

#include "InventoryUISubsystem.h"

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

	/** The interaction of a player with no inventory. A spot can stand for a screen that uses it, as only which one it is counts there too. */
	static UInventoryUISubsystem& MakeInteraction()
	{
		return *NewObject<UInventoryUISubsystem>(NewObject<ULocalPlayer>(GEngine));
	}

	/**
	 * A data table row handle, Row Name in Table, for the tests of whether two handles point at the same row; either can be empty. Make tables
	 * with New Object, as for MakeSpot: only which table it is counts.
	 */
	static FDataTableRowHandle MakeRow(const UDataTable* Table, FName RowName)
	{
		FDataTableRowHandle Row;
		Row.DataTable = Table;
		Row.RowName = RowName;
		return Row;
	}

	/** The grid the pointer tests use: cells 64 wide, 8 apart, so the first spans 0 to 64, the second 72 to 136, and the third 144 to 208. */
	static constexpr float CellSize = 64.0f;
	static constexpr float CellGap = 8.0f;

	/** What a grid's edge does, as its Horizontal Navigation Edge and Vertical Navigation Edge set it, for the tests of a held item's step. */
	enum class EModelEdge : uint8
	{
		Leave,
		Stop,
		Wrap
	};

	/**
	 * A grid as the tests of a held item's step see it: Slate's own search across its cells, which passes locked cells over, and where the held
	 * item lands aimed at each. Cells unlock row by row from the top left, as a container's capacity unlocks them, and a widget beside the grid
	 * takes focus on every side, for an edge that lets focus leave.
	 */
	struct FStepGrid
	{
		FIntPoint GridSize = FIntPoint(4, 3);

		/** How many cells are unlocked, from the top left. INDEX_NONE for all of them. */
		int32 UnlockedCells = INDEX_NONE;

		EModelEdge Edge = EModelEdge::Stop;
		FIntPoint HeldSize = FIntPoint(1, 1);
		FIntPoint GrabCell = FIntPoint::ZeroValue;

		/** The top-left cell of another item of the held item's size, which the held item lands exactly on, aimed even partly over it. */
		TOptional<FIntPoint> OtherItem;

		/** The cell with focus, when the pointer aimed the held item away from it. Unset for focus on the cell aimed at. */
		TOptional<FIntPoint> FocusedCell;

		bool Contains(const FIntPoint& Cell) const
		{
			return Cell.X >= 0 && Cell.Y >= 0 && Cell.X < GridSize.X && Cell.Y < GridSize.Y;
		}

		bool IsUnlocked(const FIntPoint& Cell) const
		{
			return Contains(Cell) && (UnlockedCells == INDEX_NONE || Cell.Y * GridSize.X + Cell.X < UnlockedCells);
		}

		/** The grid's columns, and its rows down to the last with an unlocked cell. */
		FIntPoint GetUsableSize() const
		{
			return FIntPoint(GridSize.X, UnlockedCells == INDEX_NONE ? GridSize.Y : FMath::Min(GridSize.Y, FMath::DivideAndRoundUp(UnlockedCells, GridSize.X)));
		}

		FInventoryPlacement GetLanding(const FIntPoint& Aimed) const
		{
			const FIntPoint Landing = InventoryWidgets::GetHeldItemLandingCell(Aimed, GrabCell, HeldSize, GetUsableSize());
			if (OtherItem.IsSet())
			{
				const FIntPoint& Other = OtherItem.GetValue();
				const bool bOverOther = Landing.X < Other.X + HeldSize.X && Other.X < Landing.X + HeldSize.X
					&& Landing.Y < Other.Y + HeldSize.Y && Other.Y < Landing.Y + HeldSize.Y;
				if (bOverOther)
				{
					return FInventoryPlacement::AtCell(Other);
				}
			}
			return FInventoryPlacement::AtCell(Landing);
		}

		/**
		 * Slate's own search from From: the nearest unlocked cell that way in its row or column; past the edge, the widget beside the grid with
		 * Leave, nothing with Stop, and with Wrap the nearest unlocked cell from the other end, as far as From itself.
		 */
		InventoryWidgets::EInventoryStepFind FindNext(const FIntPoint& From, EUINavigation Direction, FIntPoint& OutFound) const
		{
			const FIntPoint Delta = Direction == EUINavigation::Left ? FIntPoint(-1, 0)
				: Direction == EUINavigation::Right ? FIntPoint(1, 0)
				: Direction == EUINavigation::Up ? FIntPoint(0, -1)
				: FIntPoint(0, 1);
			for (FIntPoint Cell = From + Delta; Contains(Cell); Cell += Delta)
			{
				if (IsUnlocked(Cell))
				{
					OutFound = Cell;
					return InventoryWidgets::EInventoryStepFind::Cell;
				}
			}
			if (Edge == EModelEdge::Leave)
			{
				return InventoryWidgets::EInventoryStepFind::OtherWidget;
			}
			if (Edge == EModelEdge::Stop)
			{
				return InventoryWidgets::EInventoryStepFind::Nothing;
			}

			FIntPoint Wrapped = From;
			while (Contains(Wrapped - Delta))
			{
				Wrapped -= Delta;
			}
			for (;; Wrapped += Delta)
			{
				if (IsUnlocked(Wrapped))
				{
					OutFound = Wrapped;
					return InventoryWidgets::EInventoryStepFind::Cell;
				}
				if (Wrapped == From)
				{
					return InventoryWidgets::EInventoryStepFind::Nothing;
				}
			}
		}

		/** A press that way with the held item aimed at Aimed. Out Cell is the cell the step goes to, for a step to a cell. */
		InventoryWidgets::EInventoryHeldItemStep Step(const FIntPoint& Aimed, EUINavigation Direction, FIntPoint& OutCell) const
		{
			return InventoryWidgets::FindHeldItemStep(Aimed, FocusedCell.IsSet() ? FocusedCell.GetValue() : Aimed, GetLanding(Aimed),
				[this, Direction](const FIntPoint& From, FIntPoint& OutFound) { return FindNext(From, Direction, OutFound); },
				[this](const FIntPoint& Cell) { return GetLanding(Cell); },
				[this](const FInventoryPlacement& Spot)
				{
					return InventoryWidgets::CoversOnlyUsableCells(Spot.Cell, HeldSize, [this](const FIntPoint& Cell) { return IsUnlocked(Cell); });
				},
				OutCell);
		}
	};

	static const TCHAR* GetStepName(InventoryWidgets::EInventoryHeldItemStep Result)
	{
		switch (Result)
		{
		case InventoryWidgets::EInventoryHeldItemStep::Stop:
			return TEXT("Stop");
		case InventoryWidgets::EInventoryHeldItemStep::FocusCell:
			return TEXT("Focus Cell");
		case InventoryWidgets::EInventoryHeldItemStep::AimFocusedCell:
			return TEXT("Aim Focused Cell");
		case InventoryWidgets::EInventoryHeldItemStep::Leave:
			return TEXT("Leave");
		}
		return TEXT("Unknown");
	}

	/**
	 * Presses that way in Grid with the held item aimed at Aimed, and checks what the step comes to by its name, so a failure says what it got,
	 * and for a step to a cell, the cell it goes to.
	 */
	void TestStep(const TCHAR* What, const FStepGrid& Grid, const FIntPoint& Aimed, EUINavigation Direction, InventoryWidgets::EInventoryHeldItemStep ExpectedStep,
		const FIntPoint& ExpectedCell = FIntPoint::ZeroValue)
	{
		FIntPoint ActualCell = FIntPoint::ZeroValue;
		const InventoryWidgets::EInventoryHeldItemStep ActualStep = Grid.Step(Aimed, Direction, ActualCell);
		TestEqual(What, FString(GetStepName(ActualStep)), FString(GetStepName(ExpectedStep)));
		const bool bToCell = ExpectedStep == InventoryWidgets::EInventoryHeldItemStep::FocusCell || ExpectedStep == InventoryWidgets::EInventoryHeldItemStep::AimFocusedCell;
		if (bToCell && ActualStep == ExpectedStep)
		{
			TestCell(What, ActualCell, ExpectedCell);
		}
	}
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

	Describe("The spot the highlight was last on", [this]()
	{
		using InventoryWidgets::EInventoryHighlightSound;

		It("is the same item, whichever of its cells, while the highlight still shows", [this]()
		{
			// A 2 x 1 item on cells (1, 1) and (2, 1) of a grid.
			const FInventoryContainerHandle Grid(0, 1);
			const FInventoryItemHandle Item(0, 1);
			const FInventoryPlacement LeftCell = FInventoryPlacement::AtCell(FIntPoint(1, 1));
			const FInventoryPlacement RightCell = FInventoryPlacement::AtCell(FIntPoint(2, 1));
			TestTrue(TEXT("The same cell"), InventoryWidgets::IsSameHighlightSpot(true, Item, Grid, LeftCell, Item, Grid, LeftCell));
			TestTrue(TEXT("Its other cell"), InventoryWidgets::IsSameHighlightSpot(true, Item, Grid, LeftCell, Item, Grid, RightCell));
		});

		It("is the same empty spot, its container and placement, while the highlight still shows", [this]()
		{
			const FInventoryContainerHandle Grid(0, 1);
			const FInventoryContainerHandle Slots(1, 1);
			const FInventoryItemHandle NoItem = FInventoryItemHandle();
			const FInventoryPlacement EmptyCell = FInventoryPlacement::AtCell(FIntPoint(3, 1));
			const FInventoryPlacement EmptySlot = FInventoryPlacement::AtIndex(2);
			TestTrue(TEXT("The same empty cell"), InventoryWidgets::IsSameHighlightSpot(true, NoItem, Grid, EmptyCell, NoItem, Grid, EmptyCell));
			TestTrue(TEXT("The same empty slot"), InventoryWidgets::IsSameHighlightSpot(true, NoItem, Slots, EmptySlot, NoItem, Slots, EmptySlot));
		});

		It("is never the same once the highlight went out, so the player bringing it back hears it again", [this]()
		{
			// Such as the pointer leaving the item for nothing with Always Show Highlight off, or a menu taking the highlight.
			const FInventoryContainerHandle Grid(0, 1);
			const FInventoryItemHandle Item(0, 1);
			const FInventoryItemHandle NoItem = FInventoryItemHandle();
			const FInventoryPlacement LeftCell = FInventoryPlacement::AtCell(FIntPoint(1, 1));
			const FInventoryPlacement RightCell = FInventoryPlacement::AtCell(FIntPoint(2, 1));
			const FInventoryPlacement EmptyCell = FInventoryPlacement::AtCell(FIntPoint(3, 1));
			TestFalse(TEXT("The same item, the same cell"), InventoryWidgets::IsSameHighlightSpot(false, Item, Grid, LeftCell, Item, Grid, LeftCell));
			TestFalse(TEXT("The same item, its other cell"), InventoryWidgets::IsSameHighlightSpot(false, Item, Grid, LeftCell, Item, Grid, RightCell));
			TestFalse(TEXT("The same empty cell"), InventoryWidgets::IsSameHighlightSpot(false, NoItem, Grid, EmptyCell, NoItem, Grid, EmptyCell));
		});

		It("is another spot for another item, an empty spot after an item, or an item after an empty spot", [this]()
		{
			const FInventoryContainerHandle Grid(0, 1);
			const FInventoryContainerHandle Slots(1, 1);
			const FInventoryContainerHandle OtherSlots(2, 1);
			const FInventoryItemHandle Item(0, 1);
			const FInventoryItemHandle OtherItem(1, 1);
			const FInventoryItemHandle NoItem = FInventoryItemHandle();
			const FInventoryPlacement ItemCell = FInventoryPlacement::AtCell(FIntPoint(1, 1));
			const FInventoryPlacement OtherItemCell = FInventoryPlacement::AtCell(FIntPoint(5, 1));
			const FInventoryPlacement EmptyCell = FInventoryPlacement::AtCell(FIntPoint(3, 1));
			const FInventoryPlacement OtherEmptyCell = FInventoryPlacement::AtCell(FIntPoint(4, 1));
			const FInventoryPlacement EmptySlot = FInventoryPlacement::AtIndex(2);
			TestFalse(TEXT("Another item"), InventoryWidgets::IsSameHighlightSpot(true, Item, Grid, ItemCell, OtherItem, Grid, OtherItemCell));
			TestFalse(TEXT("The item's cell, empty now"), InventoryWidgets::IsSameHighlightSpot(true, Item, Grid, ItemCell, NoItem, Grid, ItemCell));
			TestFalse(TEXT("An item on the cell that was empty"), InventoryWidgets::IsSameHighlightSpot(true, NoItem, Grid, EmptyCell, Item, Grid, EmptyCell));
			TestFalse(TEXT("Another empty cell"), InventoryWidgets::IsSameHighlightSpot(true, NoItem, Grid, EmptyCell, NoItem, Grid, OtherEmptyCell));
			TestFalse(TEXT("The same slot of another container"), InventoryWidgets::IsSameHighlightSpot(true, NoItem, Slots, EmptySlot, NoItem, OtherSlots, EmptySlot));
		});

		It("lets Hover Item play again for an item the player comes back to, and not across its cells while it's lit", [this]()
		{
			const FInventoryContainerHandle Grid(0, 1);
			const FInventoryItemHandle Item(0, 1);
			const FInventoryPlacement LeftCell = FInventoryPlacement::AtCell(FIntPoint(1, 1));
			const FInventoryPlacement RightCell = FInventoryPlacement::AtCell(FIntPoint(2, 1));
			const bool bBack = InventoryWidgets::IsSameHighlightSpot(false, Item, Grid, LeftCell, Item, Grid, LeftCell);
			const bool bAcross = InventoryWidgets::IsSameHighlightSpot(true, Item, Grid, LeftCell, Item, Grid, RightCell);
			TestTrue(TEXT("Back on the item"), InventoryWidgets::GetHighlightSound(true, false, bBack, true) == EInventoryHighlightSound::HoverItem);
			TestTrue(TEXT("Across its cells"), InventoryWidgets::GetHighlightSound(true, false, bAcross, true) == EInventoryHighlightSound::None);
		});
	});

	Describe("Whether the pointer is on a grid cell", [this]()
	{
		It("is on the cell under the pointer, with an item or without", [this]()
		{
			const FInventoryItemHandle Item(0, 1);
			const FInventoryItemHandle NoItem = FInventoryItemHandle();
			TestTrue(TEXT("An empty cell"), InventoryWidgets::IsPointerOnGridCell(TOptional<FIntPoint>(FIntPoint(3, 1)), FIntPoint(3, 1), NoItem, NoItem));
			TestTrue(TEXT("A cell under an item"), InventoryWidgets::IsPointerOnGridCell(TOptional<FIntPoint>(FIntPoint(1, 1)), FIntPoint(1, 1), Item, Item));
		});

		It("is on every cell of the item under the pointer, as an item's cells are one place", [this]()
		{
			// A 2 x 2 item on cells (0, 0) to (1, 1), the pointer on its lower right cell.
			const FInventoryItemHandle Item(0, 1);
			const TOptional<FIntPoint> Pointed(FIntPoint(1, 1));
			TestTrue(TEXT("Its upper left cell"), InventoryWidgets::IsPointerOnGridCell(Pointed, FIntPoint(0, 0), Item, Item));
			TestTrue(TEXT("Its upper right cell"), InventoryWidgets::IsPointerOnGridCell(Pointed, FIntPoint(1, 0), Item, Item));
			TestTrue(TEXT("Its lower left cell"), InventoryWidgets::IsPointerOnGridCell(Pointed, FIntPoint(0, 1), Item, Item));
		});

		It("isn't on the cells beside the item under the pointer, empty or under another item", [this]()
		{
			const FInventoryItemHandle Item(0, 1);
			const FInventoryItemHandle OtherItem(1, 1);
			const FInventoryItemHandle NoItem = FInventoryItemHandle();
			const TOptional<FIntPoint> Pointed(FIntPoint(1, 1));
			TestFalse(TEXT("Another item's cell"), InventoryWidgets::IsPointerOnGridCell(Pointed, FIntPoint(2, 1), Item, OtherItem));
			TestFalse(TEXT("An empty cell"), InventoryWidgets::IsPointerOnGridCell(Pointed, FIntPoint(2, 1), Item, NoItem));
		});

		It("is only on the empty cell under the pointer, as empty cells share no item", [this]()
		{
			const FInventoryItemHandle Item(0, 1);
			const FInventoryItemHandle NoItem = FInventoryItemHandle();
			const TOptional<FIntPoint> Pointed(FIntPoint(3, 1));
			TestFalse(TEXT("Another empty cell"), InventoryWidgets::IsPointerOnGridCell(Pointed, FIntPoint(4, 1), NoItem, NoItem));
			TestFalse(TEXT("A cell under an item"), InventoryWidgets::IsPointerOnGridCell(Pointed, FIntPoint(1, 1), NoItem, Item));
		});

		It("is on no cell while the pointer is on none of the grid's cells", [this]()
		{
			const FInventoryItemHandle Item(0, 1);
			const FInventoryItemHandle NoItem = FInventoryItemHandle();
			TestFalse(TEXT("An empty cell"), InventoryWidgets::IsPointerOnGridCell(TOptional<FIntPoint>(), FIntPoint(3, 1), NoItem, NoItem));
			TestFalse(TEXT("A cell under an item, the same item given for both"), InventoryWidgets::IsPointerOnGridCell(TOptional<FIntPoint>(), FIntPoint(1, 1), Item, Item));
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

	// Move Held last played at 10 s, with Move Held Interval at its default, 0.06 s, unless a test says otherwise; frames are 1/60 s apart.
	Describe("When a step of the held item plays Move Held", [this]()
	{
		It("plays the first step of the item held at once, with any input", [this]()
		{
			TestTrue(TEXT("A press of the keys"), InventoryWidgets::IsMoveHeldSoundDue(10.0, TOptional<double>(), 0.06f, true, false));
			TestTrue(TEXT("The mouse or a gamepad"), InventoryWidgets::IsMoveHeldSoundDue(10.0, TOptional<double>(), 0.06f, false, false));
		});

		It("plays once a frame at most, with any input and any interval", [this]()
		{
			const TOptional<double> LastPlayed(10.0);
			TestFalse(TEXT("A press of the keys"), InventoryWidgets::IsMoveHeldSoundDue(10.0, LastPlayed, 0.06f, true, true));
			TestFalse(TEXT("The mouse or a gamepad"), InventoryWidgets::IsMoveHeldSoundDue(10.0, LastPlayed, 0.06f, false, true));
			TestFalse(TEXT("At an interval of 0"), InventoryWidgets::IsMoveHeldSoundDue(10.0, LastPlayed, 0.0f, false, true));
			TestFalse(TEXT("The first step of another item held in the same frame"), InventoryWidgets::IsMoveHeldSoundDue(10.0, TOptional<double>(), 0.06f, false, true));
		});

		It("plays a step with the mouse or a gamepad only once the interval has passed since the last", [this]()
		{
			const TOptional<double> LastPlayed(10.0);
			const double OneFrame = 1.0 / 60.0;
			TestFalse(TEXT("A frame later"), InventoryWidgets::IsMoveHeldSoundDue(10.0 + OneFrame, LastPlayed, 0.06f, false, false));
			TestFalse(TEXT("3 frames later, 0.05 s"), InventoryWidgets::IsMoveHeldSoundDue(10.0 + 3.0 * OneFrame, LastPlayed, 0.06f, false, false));
			TestTrue(TEXT("4 frames later, about 0.067 s"), InventoryWidgets::IsMoveHeldSoundDue(10.0 + 4.0 * OneFrame, LastPlayed, 0.06f, false, false));
			TestTrue(TEXT("A second later"), InventoryWidgets::IsMoveHeldSoundDue(11.0, LastPlayed, 0.06f, false, false));
			TestFalse(TEXT("0.1 s later, at an interval of 0.2"), InventoryWidgets::IsMoveHeldSoundDue(10.1, LastPlayed, 0.2f, false, false));
			TestTrue(TEXT("0.25 s later, at an interval of 0.2"), InventoryWidgets::IsMoveHeldSoundDue(10.25, LastPlayed, 0.2f, false, false));
		});

		It("plays each press of the keys, however soon after the last", [this]()
		{
			const TOptional<double> LastPlayed(10.0);
			TestTrue(TEXT("A frame later"), InventoryWidgets::IsMoveHeldSoundDue(10.0 + 1.0 / 60.0, LastPlayed, 0.06f, true, false));
			TestTrue(TEXT("A frame later, at an interval of 0.2"), InventoryWidgets::IsMoveHeldSoundDue(10.0 + 1.0 / 60.0, LastPlayed, 0.2f, true, false));
		});

		It("plays each step at an interval of 0, in a frame of its own", [this]()
		{
			const TOptional<double> LastPlayed(10.0);
			TestTrue(TEXT("A frame later"), InventoryWidgets::IsMoveHeldSoundDue(10.0 + 1.0 / 60.0, LastPlayed, 0.0f, false, false));
			TestTrue(TEXT("Another frame at the same time"), InventoryWidgets::IsMoveHeldSoundDue(10.0, LastPlayed, 0.0f, false, false));
		});

		It("plays a step timed before the last Move Held, as a clock set back gives", [this]()
		{
			const TOptional<double> LastPlayed(10.0);
			TestTrue(TEXT("The mouse or a gamepad"), InventoryWidgets::IsMoveHeldSoundDue(9.0, LastPlayed, 0.06f, false, false));
			TestTrue(TEXT("Just before"), InventoryWidgets::IsMoveHeldSoundDue(9.999, LastPlayed, 0.06f, false, false));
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

	Describe("Where the held item lands", [this]()
	{
		It("goes with the cell it's held by on the cell aimed at", [this]()
		{
			// A grid of 4 x 3.
			const FIntPoint Usable(4, 3);
			TestCell(TEXT("1 x 1"), InventoryWidgets::GetHeldItemLandingCell(FIntPoint(2, 1), FIntPoint(0, 0), FIntPoint(1, 1), Usable), FIntPoint(2, 1));
			TestCell(TEXT("2 x 2, held by its lower right cell"), InventoryWidgets::GetHeldItemLandingCell(FIntPoint(2, 2), FIntPoint(1, 1), FIntPoint(2, 2), Usable), FIntPoint(1, 1));
		});

		It("moves in from the edges, so the whole item is in the grid", [this]()
		{
			const FIntPoint Usable(4, 3);
			TestCell(TEXT("1 x 1, aimed past the right edge"), InventoryWidgets::GetHeldItemLandingCell(FIntPoint(5, 1), FIntPoint(0, 0), FIntPoint(1, 1), Usable), FIntPoint(3, 1));
			TestCell(TEXT("1 x 1, aimed past the left edge"), InventoryWidgets::GetHeldItemLandingCell(FIntPoint(-1, 0), FIntPoint(0, 0), FIntPoint(1, 1), Usable), FIntPoint(0, 0));
			TestCell(TEXT("2 x 1 held by its right cell, aimed at the first column"), InventoryWidgets::GetHeldItemLandingCell(FIntPoint(0, 1), FIntPoint(1, 0), FIntPoint(2, 1), Usable), FIntPoint(0, 1));
			TestCell(TEXT("2 x 1 held by its right cell, aimed at the last column"), InventoryWidgets::GetHeldItemLandingCell(FIntPoint(3, 1), FIntPoint(1, 0), FIntPoint(2, 1), Usable), FIntPoint(2, 1));
			TestCell(TEXT("2 x 2 held by its lower right cell, aimed at the top left"), InventoryWidgets::GetHeldItemLandingCell(FIntPoint(0, 0), FIntPoint(1, 1), FIntPoint(2, 2), Usable), FIntPoint(0, 0));
			TestCell(TEXT("2 x 2 held by its top left cell, aimed at the bottom right"), InventoryWidgets::GetHeldItemLandingCell(FIntPoint(3, 2), FIntPoint(0, 0), FIntPoint(2, 2), Usable), FIntPoint(2, 1));
		});

		It("counts rows wholly locked as past the edge", [this]()
		{
			// A grid of 4 x 3 with 6 cells unlocked: its last row is wholly locked, so 2 rows are usable.
			const FIntPoint Usable(4, 2);
			TestCell(TEXT("1 x 2, aimed at the last row"), InventoryWidgets::GetHeldItemLandingCell(FIntPoint(1, 2), FIntPoint(0, 0), FIntPoint(1, 2), Usable), FIntPoint(1, 0));
			TestCell(TEXT("1 x 1, aimed at the last row"), InventoryWidgets::GetHeldItemLandingCell(FIntPoint(3, 2), FIntPoint(0, 0), FIntPoint(1, 1), Usable), FIntPoint(3, 1));
		});

		It("starts at the grid's first cell along a side the item is longer than the grid", [this]()
		{
			TestCell(TEXT("5 x 1 in 4 columns"), InventoryWidgets::GetHeldItemLandingCell(FIntPoint(2, 1), FIntPoint(0, 0), FIntPoint(5, 1), FIntPoint(4, 3)), FIntPoint(0, 1));
		});

		It("covers only unlocked cells, or doesn't", [this]()
		{
			// A grid of 4 x 3 with 10 cells unlocked: (2, 2) and (3, 2) are locked.
			FStepGrid Grid;
			Grid.UnlockedCells = 10;
			const auto IsUnlocked = [&Grid](const FIntPoint& Cell) { return Grid.IsUnlocked(Cell); };
			TestTrue(TEXT("2 x 1 on the third row's unlocked cells"), InventoryWidgets::CoversOnlyUsableCells(FIntPoint(0, 2), FIntPoint(2, 1), IsUnlocked));
			TestFalse(TEXT("2 x 1 half over a locked cell"), InventoryWidgets::CoversOnlyUsableCells(FIntPoint(1, 2), FIntPoint(2, 1), IsUnlocked));
			TestFalse(TEXT("2 x 2 over both locked cells"), InventoryWidgets::CoversOnlyUsableCells(FIntPoint(2, 1), FIntPoint(2, 2), IsUnlocked));
			TestTrue(TEXT("4 x 2 over the first two rows"), InventoryWidgets::CoversOnlyUsableCells(FIntPoint(0, 0), FIntPoint(4, 2), IsUnlocked));
			TestFalse(TEXT("2 x 1 past the right edge"), InventoryWidgets::CoversOnlyUsableCells(FIntPoint(3, 0), FIntPoint(2, 1), IsUnlocked));
		});
	});

	Describe("Where a press of the keys or a gamepad takes the held item", [this]()
	{
		using InventoryWidgets::EInventoryHeldItemStep;

		It("moves a 1 x 1 item one cell, as focus moves", [this]()
		{
			FStepGrid Grid;
			TestStep(TEXT("Right"), Grid, FIntPoint(1, 1), EUINavigation::Right, EInventoryHeldItemStep::FocusCell, FIntPoint(2, 1));
			Grid.Edge = EModelEdge::Wrap;
			TestStep(TEXT("Right from the last column, Wrap"), Grid, FIntPoint(3, 1), EUINavigation::Right, EInventoryHeldItemStep::FocusCell, FIntPoint(0, 1));
		});

		It("goes past cells where the held item would stay where it's drawn, then does what the edge says", [this]()
		{
			// A 2 x 1 item held by its left cell, aimed at (2, 1): it covers (2, 1) and (3, 1), so no spot is left to its right.
			FStepGrid Grid;
			Grid.HeldSize = FIntPoint(2, 1);
			TestStep(TEXT("Right, Stop"), Grid, FIntPoint(2, 1), EUINavigation::Right, EInventoryHeldItemStep::Stop);
			Grid.Edge = EModelEdge::Leave;
			TestStep(TEXT("Right, Leave"), Grid, FIntPoint(2, 1), EUINavigation::Right, EInventoryHeldItemStep::Leave);
			Grid.Edge = EModelEdge::Wrap;
			TestStep(TEXT("Right, Wrap"), Grid, FIntPoint(2, 1), EUINavigation::Right, EInventoryHeldItemStep::FocusCell, FIntPoint(0, 1));

			// Held by its right cell, aimed at (1, 1): it covers (0, 1) and (1, 1), so no spot is left to its left.
			Grid.GrabCell = FIntPoint(1, 0);
			Grid.Edge = EModelEdge::Stop;
			TestStep(TEXT("Left, Stop, held by its right cell"), Grid, FIntPoint(1, 1), EUINavigation::Left, EInventoryHeldItemStep::Stop);
			Grid.Edge = EModelEdge::Leave;
			TestStep(TEXT("Left, Leave, held by its right cell"), Grid, FIntPoint(1, 1), EUINavigation::Left, EInventoryHeldItemStep::Leave);
			Grid.Edge = EModelEdge::Wrap;
			TestStep(TEXT("Left, Wrap, held by its right cell"), Grid, FIntPoint(1, 1), EUINavigation::Left, EInventoryHeldItemStep::FocusCell, FIntPoint(3, 1));
		});

		It("does the same up and down for a tall item", [this]()
		{
			// A 1 x 2 item held by its top cell, aimed at (1, 1): it covers (1, 1) and (1, 2).
			FStepGrid Grid;
			Grid.HeldSize = FIntPoint(1, 2);
			TestStep(TEXT("Down, Stop"), Grid, FIntPoint(1, 1), EUINavigation::Down, EInventoryHeldItemStep::Stop);
			Grid.Edge = EModelEdge::Wrap;
			TestStep(TEXT("Down, Wrap"), Grid, FIntPoint(1, 1), EUINavigation::Down, EInventoryHeldItemStep::FocusCell, FIntPoint(1, 0));

			// Held by its bottom cell, aimed at (1, 1): it covers (1, 0) and (1, 1).
			Grid.GrabCell = FIntPoint(0, 1);
			TestStep(TEXT("Up, Wrap, held by its bottom cell"), Grid, FIntPoint(1, 1), EUINavigation::Up, EInventoryHeldItemStep::FocusCell, FIntPoint(1, 2));
			Grid.Edge = EModelEdge::Stop;
			TestStep(TEXT("Up, Stop, held by its bottom cell"), Grid, FIntPoint(1, 1), EUINavigation::Up, EInventoryHeldItemStep::Stop);
		});

		It("keeps a big item at the grid's edges with Stop, and lets it leave with Leave", [this]()
		{
			// A 2 x 2 item held by its top left cell, aimed at (2, 1): it covers (2, 1) to (3, 2), the bottom right corner.
			FStepGrid Grid;
			Grid.HeldSize = FIntPoint(2, 2);
			TestStep(TEXT("2 x 2, Right at the bottom right"), Grid, FIntPoint(2, 1), EUINavigation::Right, EInventoryHeldItemStep::Stop);
			TestStep(TEXT("2 x 2, Down at the bottom right"), Grid, FIntPoint(2, 1), EUINavigation::Down, EInventoryHeldItemStep::Stop);

			// Held by its lower right cell, aimed at (1, 1): it covers (0, 0) to (1, 1), the top left corner.
			Grid.GrabCell = FIntPoint(1, 1);
			TestStep(TEXT("2 x 2, Left at the top left"), Grid, FIntPoint(1, 1), EUINavigation::Left, EInventoryHeldItemStep::Stop);
			TestStep(TEXT("2 x 2, Up at the top left"), Grid, FIntPoint(1, 1), EUINavigation::Up, EInventoryHeldItemStep::Stop);

			// A 3 x 1 item held by its middle cell, at either end of the row.
			Grid.HeldSize = FIntPoint(3, 1);
			Grid.GrabCell = FIntPoint(1, 0);
			TestStep(TEXT("3 x 1, Left at the left end"), Grid, FIntPoint(1, 0), EUINavigation::Left, EInventoryHeldItemStep::Stop);
			TestStep(TEXT("3 x 1, Right at the right end"), Grid, FIntPoint(2, 0), EUINavigation::Right, EInventoryHeldItemStep::Stop);
			Grid.Edge = EModelEdge::Leave;
			TestStep(TEXT("3 x 1, Left at the left end, Leave"), Grid, FIntPoint(1, 0), EUINavigation::Left, EInventoryHeldItemStep::Leave);
			TestStep(TEXT("3 x 1, Right at the right end, Leave"), Grid, FIntPoint(2, 0), EUINavigation::Right, EInventoryHeldItemStep::Leave);
		});

		It("moves the held item on the first press from a cell it was moved in from", [this]()
		{
			// A 2 x 1 item held by its left cell, aimed at (3, 1), lands on (2, 1): Left goes on to (1, 1).
			FStepGrid Grid;
			Grid.HeldSize = FIntPoint(2, 1);
			TestStep(TEXT("2 x 1, Left from the last column"), Grid, FIntPoint(3, 1), EUINavigation::Left, EInventoryHeldItemStep::FocusCell, FIntPoint(1, 1));

			// A 2 x 2 item aimed at (3, 2), the bottom right cell, lands on (2, 1): Up goes on to (3, 0), where it lands on (2, 0).
			Grid.HeldSize = FIntPoint(2, 2);
			TestStep(TEXT("2 x 2, Up from the bottom right"), Grid, FIntPoint(3, 2), EUINavigation::Up, EInventoryHeldItemStep::FocusCell, FIntPoint(3, 0));
		});

		It("goes onto an item of its size in one press, and off it in one more", [this]()
		{
			// A row of 8, a 2 x 1 item held by its left cell, and another 2 x 1 on (4, 0) and (5, 0), which it lands exactly on.
			FStepGrid Grid;
			Grid.GridSize = FIntPoint(8, 1);
			Grid.HeldSize = FIntPoint(2, 1);
			Grid.OtherItem = FIntPoint(4, 0);
			TestStep(TEXT("Right, onto it"), Grid, FIntPoint(2, 0), EUINavigation::Right, EInventoryHeldItemStep::FocusCell, FIntPoint(3, 0));
			TestStep(TEXT("Right, off it"), Grid, FIntPoint(3, 0), EUINavigation::Right, EInventoryHeldItemStep::FocusCell, FIntPoint(6, 0));
			TestStep(TEXT("Left, onto it"), Grid, FIntPoint(6, 0), EUINavigation::Left, EInventoryHeldItemStep::FocusCell, FIntPoint(5, 0));
			TestStep(TEXT("Left, off it"), Grid, FIntPoint(5, 0), EUINavigation::Left, EInventoryHeldItemStep::FocusCell, FIntPoint(2, 0));
		});

		It("never steps the held item onto a locked cell", [this]()
		{
			// A grid of 4 x 3 with 10 cells unlocked: (2, 2) and (3, 2) are locked.
			FStepGrid Grid;
			Grid.UnlockedCells = 10;
			Grid.HeldSize = FIntPoint(2, 1);
			TestStep(TEXT("2 x 1, Right along the third row, Stop"), Grid, FIntPoint(0, 2), EUINavigation::Right, EInventoryHeldItemStep::Stop);
			TestStep(TEXT("2 x 1, Down above a locked cell"), Grid, FIntPoint(1, 1), EUINavigation::Down, EInventoryHeldItemStep::Stop);
			TestStep(TEXT("2 x 1, Down onto the third row's unlocked cells"), Grid, FIntPoint(0, 1), EUINavigation::Down, EInventoryHeldItemStep::FocusCell, FIntPoint(0, 2));
			Grid.Edge = EModelEdge::Leave;
			TestStep(TEXT("2 x 1, Right along the third row, Leave"), Grid, FIntPoint(0, 2), EUINavigation::Right, EInventoryHeldItemStep::Leave);
			Grid.Edge = EModelEdge::Wrap;
			TestStep(TEXT("2 x 1, Right along the third row, Wrap"), Grid, FIntPoint(0, 2), EUINavigation::Right, EInventoryHeldItemStep::Stop);

			Grid.HeldSize = FIntPoint(2, 2);
			Grid.Edge = EModelEdge::Stop;
			TestStep(TEXT("2 x 2, Right along the second row, Stop"), Grid, FIntPoint(0, 1), EUINavigation::Right, EInventoryHeldItemStep::Stop);
			Grid.Edge = EModelEdge::Leave;
			TestStep(TEXT("2 x 2, Right along the second row, Leave"), Grid, FIntPoint(0, 1), EUINavigation::Right, EInventoryHeldItemStep::Leave);
			Grid.Edge = EModelEdge::Wrap;
			TestStep(TEXT("2 x 2, Right along the second row, Wrap"), Grid, FIntPoint(0, 1), EUINavigation::Right, EInventoryHeldItemStep::Stop);

			Grid.HeldSize = FIntPoint(1, 2);
			Grid.Edge = EModelEdge::Stop;
			TestStep(TEXT("1 x 2, Down the last column, Stop"), Grid, FIntPoint(3, 0), EUINavigation::Down, EInventoryHeldItemStep::Stop);
			Grid.Edge = EModelEdge::Wrap;
			TestStep(TEXT("1 x 2, Down the last column, Wrap"), Grid, FIntPoint(3, 0), EUINavigation::Down, EInventoryHeldItemStep::Stop);
		});

		It("steps a held item the pointer aimed over locked cells off them", [this]()
		{
			// A 2 x 1 item held by its left cell, aimed by the pointer at (2, 2), over both locked cells, while focus stayed on (2, 1).
			FStepGrid Grid;
			Grid.UnlockedCells = 10;
			Grid.HeldSize = FIntPoint(2, 1);
			Grid.FocusedCell = FIntPoint(2, 1);
			TestStep(TEXT("Left, past the spot half over a locked cell"), Grid, FIntPoint(2, 2), EUINavigation::Left, EInventoryHeldItemStep::FocusCell, FIntPoint(0, 2));
			TestStep(TEXT("Up, back to the cell with focus"), Grid, FIntPoint(2, 2), EUINavigation::Up, EInventoryHeldItemStep::AimFocusedCell, FIntPoint(2, 1));
			TestStep(TEXT("Down, Stop"), Grid, FIntPoint(2, 2), EUINavigation::Down, EInventoryHeldItemStep::Stop);
			Grid.Edge = EModelEdge::Wrap;
			TestStep(TEXT("Down, Wrap, round to the top"), Grid, FIntPoint(2, 2), EUINavigation::Down, EInventoryHeldItemStep::FocusCell, FIntPoint(2, 0));
		});

		It("aims at the cell with focus itself when the step comes back to it", [this]()
		{
			// The pointer aimed a 1 x 1 item at (2, 2) while focus stayed on (2, 1).
			FStepGrid Grid;
			Grid.FocusedCell = FIntPoint(2, 1);
			TestStep(TEXT("Up"), Grid, FIntPoint(2, 2), EUINavigation::Up, EInventoryHeldItemStep::AimFocusedCell, FIntPoint(2, 1));
			TestStep(TEXT("Left, to a cell without focus"), Grid, FIntPoint(2, 2), EUINavigation::Left, EInventoryHeldItemStep::FocusCell, FIntPoint(1, 2));
		});

		It("stops rather than going round for ever where no spot is left", [this]()
		{
			// A 2 x 1 item in a grid of 2 x 1, with Wrap: every cell lands it where it is.
			FStepGrid Grid;
			Grid.GridSize = FIntPoint(2, 1);
			Grid.HeldSize = FIntPoint(2, 1);
			Grid.Edge = EModelEdge::Wrap;
			TestStep(TEXT("Right"), Grid, FIntPoint(0, 0), EUINavigation::Right, EInventoryHeldItemStep::Stop);
			TestStep(TEXT("Left"), Grid, FIntPoint(0, 0), EUINavigation::Left, EInventoryHeldItemStep::Stop);
			TestStep(TEXT("Left, aimed at its right cell"), Grid, FIntPoint(1, 0), EUINavigation::Left, EInventoryHeldItemStep::Stop);
		});

		It("finds no spot in the grid for an item longer than the grid", [this]()
		{
			// A 5 x 1 item in 4 columns covers a cell past the right edge wherever it's aimed.
			FStepGrid Grid;
			Grid.HeldSize = FIntPoint(5, 1);
			TestStep(TEXT("Down, Stop"), Grid, FIntPoint(1, 1), EUINavigation::Down, EInventoryHeldItemStep::Stop);
			Grid.Edge = EModelEdge::Leave;
			TestStep(TEXT("Right, Leave"), Grid, FIntPoint(1, 1), EUINavigation::Right, EInventoryHeldItemStep::Leave);
		});
	});

	Describe("The interaction inventory screens share, such as the selected item", [this]()
	{
		It("is dropped once the screen that has it is done with it", [this]()
		{
			UInventoryUISubsystem& Interaction = MakeInteraction();
			const UObject& Bag = MakeSpot();
			Interaction.SetSelectedItem(FInventoryItemHandle(1, 1));
			Interaction.BeginInteraction(Bag);
			TestTrue(TEXT("As the bag opens, what the game selected before stays"), Interaction.GetSelectedItem() == FInventoryItemHandle(1, 1));
			Interaction.EndInteraction(Bag);
			TestFalse(TEXT("Once the bag is gone, an item is selected"), Interaction.GetSelectedItem().IsSet());
		});

		It("goes to a screen that opens while the one before it still shows, empty, and stays with it as that one goes", [this]()
		{
			UInventoryUISubsystem& Interaction = MakeInteraction();
			const UObject& Bag = MakeSpot();
			const UObject& Box = MakeSpot();
			Interaction.BeginInteraction(Bag);
			Interaction.SetSelectedItem(FInventoryItemHandle(1, 1));
			Interaction.BeginInteraction(Box);
			TestFalse(TEXT("As the box opens, the bag's item is still selected"), Interaction.GetSelectedItem().IsSet());
			Interaction.SetSelectedItem(FInventoryItemHandle(2, 1));
			Interaction.EndInteraction(Bag);
			TestTrue(TEXT("Once the bag is gone, the box's item stays selected"), Interaction.GetSelectedItem() == FInventoryItemHandle(2, 1));
		});

		It("stays as it is for a screen that has it already", [this]()
		{
			UInventoryUISubsystem& Interaction = MakeInteraction();
			const UObject& Bag = MakeSpot();
			Interaction.BeginInteraction(Bag);
			Interaction.SetSelectedItem(FInventoryItemHandle(1, 1));
			Interaction.BeginInteraction(Bag);
			TestTrue(TEXT("Its item stays selected"), Interaction.GetSelectedItem() == FInventoryItemHandle(1, 1));
		});

		It("is over again as a screen that had it last goes, such as after an action on it that ended late and chose an item", [this]()
		{
			UInventoryUISubsystem& Interaction = MakeInteraction();
			const UObject& Bag = MakeSpot();
			Interaction.BeginInteraction(Bag);
			Interaction.EndInteraction(Bag);
			Interaction.SetSelectedItem(FInventoryItemHandle(1, 1));
			Interaction.EndInteraction(Bag);
			TestFalse(TEXT("The item is still selected"), Interaction.GetSelectedItem().IsSet());
		});
	});

	Describe("Whether two data table row handles point at the same row", [this]()
	{
		It("matches the same row of the same table, such as a binding's row and Common UI's Default Back Action", [this]()
		{
			const UDataTable* Table = NewObject<UDataTable>(GetTransientPackage());
			TestTrue(TEXT("The same row of the same table"), InventoryWidgets::IsSameDataTableRow(MakeRow(Table, TEXT("Back")), MakeRow(Table, TEXT("Back"))));
		});

		It("doesn't match another row of the same table, or a row of the same name in another table", [this]()
		{
			const UDataTable* Table = NewObject<UDataTable>(GetTransientPackage());
			const UDataTable* OtherTable = NewObject<UDataTable>(GetTransientPackage());
			TestFalse(TEXT("Another row of the same table"), InventoryWidgets::IsSameDataTableRow(MakeRow(Table, TEXT("Back")), MakeRow(Table, TEXT("Confirm"))));
			TestFalse(TEXT("A row of the same name in another table"), InventoryWidgets::IsSameDataTableRow(MakeRow(Table, TEXT("Back")), MakeRow(OtherTable, TEXT("Back"))));
		});

		It("matches nothing without a table or a row name, not even another such handle", [this]()
		{
			const UDataTable* Table = NewObject<UDataTable>(GetTransientPackage());
			TestFalse(TEXT("Two empty handles"), InventoryWidgets::IsSameDataTableRow(FDataTableRowHandle(), FDataTableRowHandle()));
			TestFalse(TEXT("Two row names without a table"), InventoryWidgets::IsSameDataTableRow(MakeRow(nullptr, TEXT("Back")), MakeRow(nullptr, TEXT("Back"))));
			TestFalse(TEXT("Two tables without a row name"), InventoryWidgets::IsSameDataTableRow(MakeRow(Table, NAME_None), MakeRow(Table, NAME_None)));
			TestFalse(TEXT("An empty handle, such as an Enhanced Input action's binding has, and a row"),
				InventoryWidgets::IsSameDataTableRow(FDataTableRowHandle(), MakeRow(Table, TEXT("Back"))));
			TestFalse(TEXT("A row and an empty handle, such as a project without a Default Back Action has"),
				InventoryWidgets::IsSameDataTableRow(MakeRow(Table, TEXT("Back")), FDataTableRowHandle()));
		});
	});

	Describe("Whether a right-click on a quick slot empties it", [this]()
	{
		It("empties a slot with an item while nothing is held, with Right Click Clears", [this]()
		{
			TestTrue(TEXT("Nothing held, Held Right Click Put Back"),
				InventoryWidgets::DoesShortcutRightClickClear(true, true, false, EInventoryHeldRightClick::PutBack));
			TestTrue(TEXT("Nothing held, Held Right Click As Usual"),
				InventoryWidgets::DoesShortcutRightClickClear(true, true, false, EInventoryHeldRightClick::AsUsual));
		});

		It("leaves an empty slot, or one without Right Click Clears, so the right-click goes on", [this]()
		{
			TestFalse(TEXT("An empty slot"), InventoryWidgets::DoesShortcutRightClickClear(true, false, false, EInventoryHeldRightClick::AsUsual));
			TestFalse(TEXT("Right Click Clears off"), InventoryWidgets::DoesShortcutRightClickClear(false, true, false, EInventoryHeldRightClick::AsUsual));
			TestFalse(TEXT("An empty slot while an item is held"), InventoryWidgets::DoesShortcutRightClickClear(true, false, true, EInventoryHeldRightClick::AsUsual));
		});

		It("leaves the right-click to Held Right Click while an item is held, unless that's As Usual", [this]()
		{
			TestTrue(TEXT("As Usual"), InventoryWidgets::DoesShortcutRightClickClear(true, true, true, EInventoryHeldRightClick::AsUsual));
			TestFalse(TEXT("Put Back"), InventoryWidgets::DoesShortcutRightClickClear(true, true, true, EInventoryHeldRightClick::PutBack));
			TestFalse(TEXT("Rotate"), InventoryWidgets::DoesShortcutRightClickClear(true, true, true, EInventoryHeldRightClick::Rotate));
			TestFalse(TEXT("As Usual, Right Click Clears off"), InventoryWidgets::DoesShortcutRightClickClear(false, true, true, EInventoryHeldRightClick::AsUsual));
		});
	});

	Describe("Whether the item whose menu closed stays selected until the highlight shows again", [this]()
	{
		It("keeps it while focus comes back to it and shows the highlight there", [this]()
		{
			TestTrue(TEXT("Always Show Highlight on"), InventoryWidgets::KeepsSelectionUntilHighlightShows(true, true, false, false, false));
			TestTrue(TEXT("Stepping, Always Show Highlight off"), InventoryWidgets::KeepsSelectionUntilHighlightShows(true, false, true, false, false));
			TestTrue(TEXT("Pointing with the pointer resting on the item, Always Show Highlight off"),
				InventoryWidgets::KeepsSelectionUntilHighlightShows(true, false, false, true, false));
		});

		It("lets it go at once where coming back may show the highlight nowhere, where it shows already, or where focus doesn't come back to it", [this]()
		{
			TestFalse(TEXT("Pointing with the pointer off the item, Always Show Highlight off"),
				InventoryWidgets::KeepsSelectionUntilHighlightShows(true, false, false, false, false));
			TestFalse(TEXT("The highlight shown already"), InventoryWidgets::KeepsSelectionUntilHighlightShows(true, true, false, false, true));
			TestFalse(TEXT("The highlight shown already, with the pointer resting on the item"),
				InventoryWidgets::KeepsSelectionUntilHighlightShows(true, false, false, true, true));
			TestFalse(TEXT("Focus not coming back to it, such as while an item is held"),
				InventoryWidgets::KeepsSelectionUntilHighlightShows(false, true, true, true, false));
		});
	});

	Describe("Where a press puts the held item down", [this]()
	{
		It("puts it at the target while it's drawn there", [this]()
		{
			TestTrue(TEXT("Drawn at the target"), InventoryWidgets::PressPlacesAtTarget(true, true, false));
		});

		It("puts it on the spot pressed while nothing is aimed at, outside a mouse drag", [this]()
		{
			TestFalse(TEXT("No target"), InventoryWidgets::PressPlacesAtTarget(true, false, false));
		});

		It("puts it where a mouse drag aims, with or without Snap Held Item, as letting go there would", [this]()
		{
			TestTrue(TEXT("A drag with Snap Held Item"), InventoryWidgets::PressPlacesAtTarget(true, true, true));
			TestTrue(TEXT("A drag without Snap Held Item"), InventoryWidgets::PressPlacesAtTarget(false, true, true));
			TestTrue(TEXT("A drag aimed at nothing, refused at the target"), InventoryWidgets::PressPlacesAtTarget(false, false, true));
		});
	});

	Describe("An item laid out on cells", [this]()
	{
		// Cells 64 wide and 8 apart: one cell is 64 by 64, and two side by side are 136 by 64.
		const FIntPoint NoCap = FIntPoint::ZeroValue;
		const FIntPoint TwoByOne(2, 1);

		It("covers its own cells and the gaps between them without a cap, whatever its size", [this, NoCap]()
		{
			const InventoryWidgets::FItemCellLayout Small = InventoryWidgets::GetItemCellLayout(FIntPoint(1, 1), NoCap, CellSize, CellGap, false);
			TestVector(TEXT("1 x 1, its area"), Small.Area, FVector2D(64.0, 64.0));
			TestVector(TEXT("1 x 1, its icon"), Small.IconSize, FVector2D(64.0, 64.0));

			const InventoryWidgets::FItemCellLayout Big = InventoryWidgets::GetItemCellLayout(FIntPoint(3, 2), NoCap, CellSize, CellGap, false);
			TestVector(TEXT("3 x 2, its area"), Big.Area, FVector2D(208.0, 136.0));
			TestVector(TEXT("3 x 2, its icon, the cells without the gaps"), Big.IconSize, FVector2D(192.0, 128.0));
		});

		It("covers its turned cells while turned, with the icon sized as before the turn", [this, NoCap]()
		{
			const InventoryWidgets::FItemCellLayout Turned = InventoryWidgets::GetItemCellLayout(FIntPoint(1, 3), NoCap, CellSize, CellGap, true);
			TestVector(TEXT("1 x 3 turned, its area"), Turned.Area, FVector2D(208.0, 64.0));
			TestVector(TEXT("1 x 3 turned, its icon"), Turned.IconSize, FVector2D(64.0, 192.0));
		});

		It("keeps an item within the cap at its own size", [this, TwoByOne]()
		{
			const InventoryWidgets::FItemCellLayout OneByOne = InventoryWidgets::GetItemCellLayout(FIntPoint(1, 1), TwoByOne, CellSize, CellGap, false);
			TestVector(TEXT("1 x 1, its area"), OneByOne.Area, FVector2D(64.0, 64.0));
			TestVector(TEXT("1 x 1, its icon"), OneByOne.IconSize, FVector2D(64.0, 64.0));

			const InventoryWidgets::FItemCellLayout Wide = InventoryWidgets::GetItemCellLayout(FIntPoint(2, 1), TwoByOne, CellSize, CellGap, false);
			TestVector(TEXT("2 x 1, its area"), Wide.Area, FVector2D(136.0, 64.0));
			TestVector(TEXT("2 x 1, its icon"), Wide.IconSize, FVector2D(128.0, 64.0));
		});

		It("covers at most the cap's cells, and scales a bigger icon down to fit them, keeping its shape", [this, TwoByOne]()
		{
			const InventoryWidgets::FItemCellLayout Long = InventoryWidgets::GetItemCellLayout(FIntPoint(3, 1), TwoByOne, CellSize, CellGap, false);
			TestVector(TEXT("3 x 1, its area"), Long.Area, FVector2D(136.0, 64.0));
			TestVector(TEXT("3 x 1, its icon, as wide as the area"), Long.IconSize, FVector2D(136.0, 64.0 * 136.0 / 192.0));

			const InventoryWidgets::FItemCellLayout Square = InventoryWidgets::GetItemCellLayout(FIntPoint(2, 2), TwoByOne, CellSize, CellGap, false);
			TestVector(TEXT("2 x 2, its area"), Square.Area, FVector2D(136.0, 64.0));
			TestVector(TEXT("2 x 2, its icon, as tall as the area"), Square.IconSize, FVector2D(64.0, 64.0));

			const InventoryWidgets::FItemCellLayout Tall = InventoryWidgets::GetItemCellLayout(FIntPoint(1, 2), TwoByOne, CellSize, CellGap, false);
			TestVector(TEXT("1 x 2, its area, one cell"), Tall.Area, FVector2D(64.0, 64.0));
			TestVector(TEXT("1 x 2, its icon"), Tall.IconSize, FVector2D(32.0, 64.0));
		});

		It("caps only the way that has a limit", [this]()
		{
			const InventoryWidgets::FItemCellLayout WidthOnly = InventoryWidgets::GetItemCellLayout(FIntPoint(3, 2), FIntPoint(2, 0), CellSize, CellGap, false);
			TestVector(TEXT("3 x 2 capped at 2 wide, its area"), WidthOnly.Area, FVector2D(136.0, 136.0));
			TestVector(TEXT("3 x 2 capped at 2 wide, its icon"), WidthOnly.IconSize, FVector2D(136.0, 128.0 * 136.0 / 192.0));
		});

		It("caps the cells as they're turned", [this, TwoByOne]()
		{
			const InventoryWidgets::FItemCellLayout Turned = InventoryWidgets::GetItemCellLayout(FIntPoint(1, 3), TwoByOne, CellSize, CellGap, true);
			TestVector(TEXT("1 x 3 turned, its area"), Turned.Area, FVector2D(136.0, 64.0));
			TestVector(TEXT("1 x 3 turned, its icon, sized as before the turn"), Turned.IconSize, FVector2D(64.0 * 136.0 / 192.0, 136.0));
		});

		It("is one cell without an item, with or without a cap", [this, NoCap, TwoByOne]()
		{
			const InventoryWidgets::FItemCellLayout Capped = InventoryWidgets::GetItemCellLayout(FIntPoint::ZeroValue, TwoByOne, CellSize, CellGap, false);
			TestVector(TEXT("Capped, its area"), Capped.Area, FVector2D(64.0, 64.0));
			TestVector(TEXT("Capped, its icon"), Capped.IconSize, FVector2D(64.0, 64.0));

			const InventoryWidgets::FItemCellLayout Uncapped = InventoryWidgets::GetItemCellLayout(FIntPoint::ZeroValue, NoCap, CellSize, CellGap, false);
			TestVector(TEXT("Uncapped, its area"), Uncapped.Area, FVector2D(64.0, 64.0));
		});
	});

	Describe("What picking a slot of a shortcut menu does", [this]()
	{
		using InventoryWidgets::EInventoryShortcutPick;

		It("takes the item off the slot it's on", [this]()
		{
			TestTrue(TEXT("Its own slot"), InventoryWidgets::GetShortcutPick(1, 1, true, false, false) == EInventoryShortcutPick::Clear);
			TestTrue(TEXT("Its own slot, in a menu that trades"), InventoryWidgets::GetShortcutPick(1, 1, true, true, false) == EInventoryShortcutPick::Clear);
		});

		It("puts the item on an empty slot, in a menu that trades too", [this]()
		{
			TestTrue(TEXT("An item on no slot"), InventoryWidgets::GetShortcutPick(0, INDEX_NONE, false, false, false) == EInventoryShortcutPick::Assign);
			TestTrue(TEXT("An item on another slot, in a menu that trades"), InventoryWidgets::GetShortcutPick(0, 2, false, true, false) == EInventoryShortcutPick::Assign);
			TestTrue(TEXT("No slot picked"), InventoryWidgets::GetShortcutPick(INDEX_NONE, INDEX_NONE, false, true, false) == EInventoryShortcutPick::Assign);
		});

		It("puts the item in the place of another one, which is left without a slot, unless the two trade", [this]()
		{
			TestTrue(TEXT("In a menu that doesn't trade"), InventoryWidgets::GetShortcutPick(0, 2, true, false, true) == EInventoryShortcutPick::Replace);
			TestTrue(TEXT("In a menu that trades, a trade that isn't allowed"), InventoryWidgets::GetShortcutPick(0, 2, true, true, false) == EInventoryShortcutPick::Replace);
			TestTrue(TEXT("In a menu that trades, an item on no slot"), InventoryWidgets::GetShortcutPick(0, INDEX_NONE, true, true, false) == EInventoryShortcutPick::Replace);
		});

		It("trades the two items in a menu that trades, where the component says they would", [this]()
		{
			TestTrue(TEXT("Both on slots, and the trade allowed"), InventoryWidgets::GetShortcutPick(0, 2, true, true, true) == EInventoryShortcutPick::Swap);
		});
	});

	Describe("The widget that shows a shortcut menu entry is the highlight", [this]()
	{
		using InventoryWidgets::EInventoryShortcutEntryHighlight;

		It("is Highlight for a filled and an empty slot alike, in an entry without an Empty Highlight", [this]()
		{
			TestTrue(TEXT("A filled slot"), InventoryWidgets::GetShortcutEntryHighlight(true, true, false) == EInventoryShortcutEntryHighlight::Highlight);
			TestTrue(TEXT("An empty slot"), InventoryWidgets::GetShortcutEntryHighlight(true, false, false) == EInventoryShortcutEntryHighlight::Highlight);
		});

		It("is Empty Highlight for an empty slot and Highlight for a filled one, in an entry with both, never the two at once", [this]()
		{
			TestTrue(TEXT("An empty slot"), InventoryWidgets::GetShortcutEntryHighlight(true, false, true) == EInventoryShortcutEntryHighlight::EmptyHighlight);
			TestTrue(TEXT("A filled slot"), InventoryWidgets::GetShortcutEntryHighlight(true, true, true) == EInventoryShortcutEntryHighlight::Highlight);
		});

		It("is neither while the entry isn't the highlight, whatever its slot holds", [this]()
		{
			TestTrue(TEXT("A filled slot"), InventoryWidgets::GetShortcutEntryHighlight(false, true, true) == EInventoryShortcutEntryHighlight::None);
			TestTrue(TEXT("An empty slot"), InventoryWidgets::GetShortcutEntryHighlight(false, false, true) == EInventoryShortcutEntryHighlight::None);
			TestTrue(TEXT("An empty slot, without an Empty Highlight"), InventoryWidgets::GetShortcutEntryHighlight(false, false, false) == EInventoryShortcutEntryHighlight::None);
		});
	});

	Describe("Which items a Stack Count stat shows a count for", [this]()
	{
		It("shows one for every item that can stack, a single one included, with Count left at Items That Can Stack", [this]()
		{
			FInventoryStatDisplay Stat;
			TestTrue(TEXT("Items That Can Stack by default"), Stat.CountRule == EInventoryStatCount::ItemsThatStack);
			TestTrue(TEXT("One of an item that stacks to 20"), Stat.ShowsCount(1, 20));
			TestTrue(TEXT("Five of an item that stacks to 20"), Stat.ShowsCount(5, 20));
			TestFalse(TEXT("An item that can't stack"), Stat.ShowsCount(1, 1));
		});

		It("shows one only from two up with Count set to Stacks Above One", [this]()
		{
			FInventoryStatDisplay Stat;
			Stat.CountRule = EInventoryStatCount::StacksAboveOne;
			TestFalse(TEXT("One of an item that stacks to 20"), Stat.ShowsCount(1, 20));
			TestTrue(TEXT("Two of an item that stacks to 20"), Stat.ShowsCount(2, 20));
			TestFalse(TEXT("An item that can't stack"), Stat.ShowsCount(1, 1));
		});

		It("shows one for every item, one that can't stack included, with Count set to Every Item", [this]()
		{
			FInventoryStatDisplay Stat;
			Stat.CountRule = EInventoryStatCount::EveryItem;
			TestTrue(TEXT("An item that can't stack"), Stat.ShowsCount(1, 1));
			TestTrue(TEXT("One of an item that stacks to 20"), Stat.ShowsCount(1, 20));
			TestTrue(TEXT("Five of an item that stacks to 20"), Stat.ShowsCount(5, 20));
		});
	});

	Describe("Whether a stat is left out at a number", [this]()
	{
		It("never is with Hide When Zero and Hide When Full off, as they are by default", [this]()
		{
			FInventoryStatDisplay Stat;
			TestFalse(TEXT("At zero"), Stat.IsHiddenAt(0.0f, 10.0f));
			TestFalse(TEXT("While full"), Stat.IsHiddenAt(10.0f, 10.0f));
		});

		It("is at zero with Hide When Zero", [this]()
		{
			FInventoryStatDisplay Stat;
			Stat.bHideWhenZero = true;
			TestTrue(TEXT("At zero"), Stat.IsHiddenAt(0.0f, 0.0f));
			TestFalse(TEXT("Above zero"), Stat.IsHiddenAt(1.0f, 0.0f));
		});

		It("is while full with Hide When Full, and never without a maximum, as with Show Max off", [this]()
		{
			FInventoryStatDisplay Stat;
			Stat.bHideWhenFull = true;
			TestTrue(TEXT("Full"), Stat.IsHiddenAt(10.0f, 10.0f));
			TestTrue(TEXT("Above its maximum"), Stat.IsHiddenAt(12.0f, 10.0f));
			TestFalse(TEXT("Below its maximum"), Stat.IsHiddenAt(9.0f, 10.0f));
			TestFalse(TEXT("No maximum"), Stat.IsHiddenAt(10.0f, 0.0f));
		});
	});

	Describe("Whether a stat applies to every item, so that one listed after it in a stat widget never shows", [this]()
	{
		It("does for a Stack Count with Count set to Every Item, and nothing that leaves an item out", [this]()
		{
			FInventoryStatDisplay Stat;
			Stat.Source = EInventoryValueSource::StackCount;
			Stat.CountRule = EInventoryStatCount::EveryItem;
			TestTrue(TEXT("Every item"), Stat.ShowsForEveryItem());
			Stat.bHideWhenFull = true;
			TestTrue(TEXT("Hide When Full leaves nothing out while Show Max is off"), Stat.ShowsForEveryItem());
		});

		It("doesn't for a stat an item can be without", [this]()
		{
			FInventoryStatDisplay Stat;
			TestFalse(TEXT("A tag value"), Stat.ShowsForEveryItem());
			Stat.Source = EInventoryValueSource::Custom;
			TestFalse(TEXT("A Custom number"), Stat.ShowsForEveryItem());
			Stat.Source = EInventoryValueSource::StackCount;
			TestFalse(TEXT("A count only for items that can stack"), Stat.ShowsForEveryItem());
			Stat.CountRule = EInventoryStatCount::EveryItem;
			Stat.bShowMax = true;
			Stat.bHideWhenFull = true;
			TestFalse(TEXT("A count for every item, left out while the stack is full"), Stat.ShowsForEveryItem());
		});
	});

	Describe("Whether a stat's number can move when another item changes, so that it's worked out again on every change", [this]()
	{
		It("can for a Custom number, which a game may work out from other items, and can't for a tag value or a stack count", [this]()
		{
			FInventoryStatDisplay Stat;
			TestFalse(TEXT("A tag value"), Stat.MayChangeWithOtherItems());
			Stat.Source = EInventoryValueSource::StackCount;
			TestFalse(TEXT("A stack count"), Stat.MayChangeWithOtherItems());
			Stat.Source = EInventoryValueSource::Custom;
			TestTrue(TEXT("A Custom number"), Stat.MayChangeWithOtherItems());
		});
	});

	Describe("What a stat's Value Text says", [this]()
	{
		It("is the number alone for a stat without a maximum and without a Format", [this]()
		{
			FInventoryStatDisplay Stat;
			TestEqual(TEXT("12"), Stat.FormatText(12.0f, 0.0f, FText::FromString(TEXT("{Value} / {Max}"))).ToString(), FString(TEXT("12")));
		});

		It("is the stat widget's Max Format for a stat with a maximum and without a Format", [this]()
		{
			FInventoryStatDisplay Stat;
			TestEqual(TEXT("12 out of 15"), Stat.FormatText(12.0f, 15.0f, FText::FromString(TEXT("{Value} / {Max}"))).ToString(), FString(TEXT("12 / 15")));
		});

		It("is the stat's own Format, with {Value}, {Max} and {Percent} filled in, with a maximum or without", [this]()
		{
			FInventoryStatDisplay Stat;
			Stat.Format = FText::FromString(TEXT("{Value} of {Max}, {Percent}%"));
			TestEqual(TEXT("12 out of 15"), Stat.FormatText(12.0f, 15.0f, FText::FromString(TEXT("{Value} / {Max}"))).ToString(), FString(TEXT("12 of 15, 80%")));
			Stat.Format = FText::FromString(TEXT("x{Value}"));
			TestEqual(TEXT("3, without a maximum"), Stat.FormatText(3.0f, 0.0f, FText::FromString(TEXT("{Value} / {Max}"))).ToString(), FString(TEXT("x3")));
		});

		It("rounds a half away from zero, at no Fractional Digits", [this]()
		{
			FInventoryStatDisplay Stat;
			TestEqual(TEXT("2.5"), Stat.FormatText(2.5f, 0.0f, FText::FromString(TEXT("{Value} / {Max}"))).ToString(), FString(TEXT("3")));
			TestEqual(TEXT("3.5"), Stat.FormatText(3.5f, 0.0f, FText::FromString(TEXT("{Value} / {Max}"))).ToString(), FString(TEXT("4")));
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
