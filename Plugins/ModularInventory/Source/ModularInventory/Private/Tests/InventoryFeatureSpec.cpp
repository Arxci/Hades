#include "Tests/InventoryTestData.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Crafting/InventoryRecipe.h"
#include "Data/InventoryContainerLayout.h"
#include "Data/InventoryEquipRules.h"
#include "Data/InventoryItemDefinition.h"
#include "Loot/InventoryLootTable.h"

using namespace InventoryTests;

BEGIN_DEFINE_SPEC(FInventoryFeatureSpec, "ModularInventory.Features", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FTestData> Data;
	TUniquePtr<FInventoryRegistry> Registry;
	FInventoryContainerHandle Grid;
	FInventoryContainerHandle Hands;

	int32 Count(UInventoryItemDefinition* Definition) const
	{
		FInventoryItemQuery Query;
		Query.Definitions.Add(Definition);
		return Registry->CountItems(MakeArrayView(&Grid, 1), Query, true);
	}

	UInventoryRecipe* MakeMedkitRecipe(int32 HerbsNeeded) const
	{
		UInventoryRecipe* Recipe = Data->Make<UInventoryRecipe>();
		FInventoryRecipeIngredient& Ingredient = Recipe->Ingredients.AddDefaulted_GetRef();
		Ingredient.Query.Definitions.Add(Data->Herb);
		Ingredient.Count = HerbsNeeded;
		Recipe->Outputs.Emplace(Data->Medkit, 1);
		return Recipe;
	}

	static void AddLootEntry(FInventoryLootPool& Pool, UInventoryItemDefinition* Item, int32 MinCount = 1, int32 MaxCount = 1)
	{
		FInventoryLootEntry& Entry = Pool.Entries.AddDefaulted_GetRef();
		Entry.Item = Item;
		Entry.MinCount = MinCount;
		Entry.MaxCount = MaxCount;
	}

	/**
	 * Resident Evil 7's 4 x 2 item area as a recorded clip starts: the bolt cutters (the knife turned, 2 x 1) on the top row's first two
	 * cells, an ID card and a tape after them, and a chem fluid and a photo on the bottom row's first two cells. The last two are free.
	 */
	struct FClipItems
	{
		FInventoryContainerHandle Area;
		FInventoryItemHandle Cutters;
		FInventoryItemHandle Card;
		FInventoryItemHandle Tape;
		FInventoryItemHandle Chem;
		FInventoryItemHandle Photo;
	};

	FClipItems MakeClipItems()
	{
		FClipItems Clip;
		Clip.Area = Registry->CreateContainer(Data->Grid4x2, FGameplayTag(), nullptr);
		Clip.Cutters = AddTestItem(*Registry, Data->Knife, Clip.Area, 1, FInventoryPlacement::AtCell(FIntPoint(0, 0), true));
		Clip.Card = AddTestItem(*Registry, Data->Stone, Clip.Area, 1, FInventoryPlacement::AtCell(FIntPoint(2, 0)));
		Clip.Tape = AddTestItem(*Registry, Data->Medkit, Clip.Area, 1, FInventoryPlacement::AtCell(FIntPoint(3, 0)));
		Clip.Chem = AddTestItem(*Registry, Data->Stone, Clip.Area, 1, FInventoryPlacement::AtCell(FIntPoint(0, 1)));
		Clip.Photo = AddTestItem(*Registry, Data->Medkit, Clip.Area, 1, FInventoryPlacement::AtCell(FIntPoint(1, 1)));
		return Clip;
	}

	/** Puts a medkit on every free cell of the grid's Grid Size but those in Keep Free, and returns them in reading order. */
	TArray<FInventoryItemHandle> FillWithMedkits(FInventoryContainerHandle Container, const TArray<FIntPoint>& KeepFree)
	{
		TArray<FInventoryItemHandle> Medkits;
		const FIntPoint Size = Registry->FindContainer(Container)->Layout->GridSize;
		for (int32 Y = 0; Y < Size.Y; ++Y)
		{
			for (int32 X = 0; X < Size.X; ++X)
			{
				const FInventoryPlacement Spot = FInventoryPlacement::AtCell(FIntPoint(X, Y));
				if (!KeepFree.Contains(Spot.Cell) && !Registry->GetItemAt(Container, Spot).IsSet())
				{
					Medkits.Add(AddTestItem(*Registry, Data->Medkit, Container, 1, Spot));
				}
			}
		}
		return Medkits;
	}

	/** Where each item is now, for Test Unmoved to compare with later. */
	TArray<FInventoryPlacement> GetPlacements(const TArray<FInventoryItemHandle>& Handles) const
	{
		TArray<FInventoryPlacement> Placements;
		for (const FInventoryItemHandle& Handle : Handles)
		{
			Placements.Add(Registry->GetItemPlacement(Handle));
		}
		return Placements;
	}

	/** Fails unless every item still exists, at the placement Get Placements gave for it. */
	void TestUnmoved(const TCHAR* What, const TArray<FInventoryItemHandle>& Handles, const TArray<FInventoryPlacement>& Placements)
	{
		bool bUnmoved = Handles.Num() == Placements.Num();
		for (int32 Index = 0; bUnmoved && Index < Handles.Num(); ++Index)
		{
			bUnmoved = Registry->IsValid(Handles[Index]) && Registry->GetItemPlacement(Handles[Index]) == Placements[Index];
		}
		TestTrue(What, bUnmoved);
	}

	/** Fails unless the item is in Container with its top-left on Cell, turned or not as bRotated says. */
	void TestItemAt(const TCHAR* What, FInventoryItemHandle Item, FInventoryContainerHandle Container, FIntPoint Cell, bool bRotated = false)
	{
		const FInventoryItemRecord* Record = Registry->FindItem(Item);
		const bool bThere = Record && Record->Container == Container && Record->Placement.Cell == Cell && Record->Placement.bRotated == bRotated;
		TestTrue(*FString::Printf(TEXT("%s on (%d, %d)"), What, Cell.X, Cell.Y), bThere);
	}

	/** Fails, naming both errors, unless Actual is Expected. */
	void TestErrorIs(const TCHAR* What, EInventoryError Actual, EInventoryError Expected)
	{
		TestTrue(*DescribeErrors(What, Actual, Expected), Actual == Expected);
	}

	/** An item and the top-left cell a move that makes room should report for it. */
	struct FExpectedMove
	{
		FInventoryItemHandle Item;
		FIntPoint Cell;
	};

	/** Fails unless Moves sends exactly the expected items, in the same order, each into Container with its top-left on the cell given. */
	void TestMovesAre(const TCHAR* What, const TArray<FInventoryItemMove>& Moves, FInventoryContainerHandle Container, const TArray<FExpectedMove>& Expected)
	{
		bool bSame = Moves.Num() == Expected.Num();
		for (int32 Index = 0; bSame && Index < Moves.Num(); ++Index)
		{
			bSame = Moves[Index].Item == Expected[Index].Item && Moves[Index].Container == Container && Moves[Index].Placement.Cell == Expected[Index].Cell;
		}

		FString Reported;
		for (const FInventoryItemMove& ItemMove : Moves)
		{
			Reported += FString::Printf(TEXT(" %s to (%d, %d)"), *ItemMove.Item.ToString(), ItemMove.Placement.Cell.X, ItemMove.Placement.Cell.Y);
		}
		TestTrue(*FString::Printf(TEXT("%s, reported:%s"), What, Reported.IsEmpty() ? TEXT(" nothing") : *Reported), bSame);
	}

	/** Fails unless each of the clip's items is in its area on the cell given, the bolt cutters still turned. */
	void TestClipLayout(const FClipItems& Clip, FIntPoint CuttersCell, FIntPoint CardCell, FIntPoint TapeCell, FIntPoint ChemCell, FIntPoint PhotoCell)
	{
		TestItemAt(TEXT("Bolt cutters"), Clip.Cutters, Clip.Area, CuttersCell, true);
		TestItemAt(TEXT("ID card"), Clip.Card, Clip.Area, CardCell);
		TestItemAt(TEXT("Tape"), Clip.Tape, Clip.Area, TapeCell);
		TestItemAt(TEXT("Chem fluid"), Clip.Chem, Clip.Area, ChemCell);
		TestItemAt(TEXT("Photo"), Clip.Photo, Clip.Area, PhotoCell);
	}
END_DEFINE_SPEC(FInventoryFeatureSpec)

void FInventoryFeatureSpec::Define()
{
	BeforeEach([this]()
	{
		Data = MakeUnique<FTestData>();
		Registry = MakeUnique<FInventoryRegistry>();
		Grid = Registry->CreateContainer(Data->Grid4x4, FGameplayTag(), nullptr);
		Hands = Registry->CreateContainer(Data->Hands, FGameplayTag(), nullptr);
	});

	AfterEach([this]()
	{
		Registry.Reset();
		Data.Reset();
	});

	Describe("Equipment", [this]()
	{
		It("only accepts items whose rules allow the slot", [this]()
		{
			const FInventoryItemHandle Stone = AddTestItem(*Registry, Data->Stone, Grid);
			const EInventoryError Error = Registry->EquipItem(Stone, Hands, Slot_MainHand);
			TestTrue(*DescribeErrors(TEXT("Equipping a stone"), Error, EInventoryError::NotEquippable), Error == EInventoryError::NotEquippable);

			const FInventoryItemHandle Knife = AddTestItem(*Registry, Data->Knife, Grid);
			TestTrue(TEXT("Knife equipped"), Registry->EquipItem(Knife, Hands, Slot_MainHand) == EInventoryError::None);
			TestTrue(TEXT("Knife in the main hand"), Registry->GetItemAt(Hands, FInventoryPlacement::AtIndex(0)) == Knife);
		});

		It("keeps the off hand free for two-handed items", [this]()
		{
			const FInventoryItemHandle Knife = AddTestItem(*Registry, Data->Knife, Grid);
			const FInventoryItemHandle Rifle = AddTestItem(*Registry, Data->Rifle, Grid);

			Registry->EquipItem(Knife, Hands, Slot_OffHand);
			const EInventoryError RifleBlocked = Registry->EquipItem(Rifle, Hands, Slot_MainHand);
			TestTrue(*DescribeErrors(TEXT("Rifle with a full off hand"), RifleBlocked, EInventoryError::NotEquippable), RifleBlocked == EInventoryError::NotEquippable);

			TestTrue(TEXT("Knife unequipped"), Registry->UnequipItem(Knife, Grid) == EInventoryError::None);
			TestTrue(TEXT("Rifle equipped"), Registry->EquipItem(Rifle, Hands, Slot_MainHand) == EInventoryError::None);

			const EInventoryError KnifeBlocked = Registry->EquipItem(Knife, Hands, Slot_OffHand);
			TestTrue(*DescribeErrors(TEXT("Knife beside the rifle"), KnifeBlocked, EInventoryError::NotEquippable), KnifeBlocked == EInventoryError::NotEquippable);
		});

		It("moves what blocks a two-handed item to storage", [this]()
		{
			const FInventoryItemHandle Knife = AddTestItem(*Registry, Data->Knife, Grid);
			const FInventoryItemHandle Rifle = AddTestItem(*Registry, Data->Rifle, Grid);
			Registry->EquipItem(Knife, Hands, Slot_OffHand);

			const EInventoryError Error = Registry->EquipItem(Rifle, Hands, Slot_MainHand, MakeArrayView(&Grid, 1));
			TestTrue(*DescribeErrors(TEXT("Equipping the rifle"), Error, EInventoryError::None), Error == EInventoryError::None);
			TestTrue(TEXT("Rifle in the main hand"), Registry->GetItemAt(Hands, FInventoryPlacement::AtIndex(0)) == Rifle);
			TestTrue(TEXT("Knife back in the grid"), Registry->FindItem(Knife)->Container == Grid);
		});

		It("lets what makes way use the space the item leaves", [this]()
		{
			UInventoryContainerLayout* RifleSized = Data->Make<UInventoryContainerLayout>();
			RifleSized->GridSize = FIntPoint(1, 3);
			const FInventoryContainerHandle Full = Registry->CreateContainer(RifleSized, FGameplayTag(), nullptr);
			const FInventoryItemHandle Rifle = AddTestItem(*Registry, Data->Rifle, Full);
			const FInventoryItemHandle Knife = AddTestItem(*Registry, Data->Knife, Grid);
			Registry->EquipItem(Knife, Hands, Slot_MainHand);

			const EInventoryError Error = Registry->EquipItem(Rifle, Hands, Slot_MainHand, MakeArrayView(&Full, 1));
			TestTrue(*DescribeErrors(TEXT("Swapping into a full grid"), Error, EInventoryError::None), Error == EInventoryError::None);
			TestTrue(TEXT("Knife where the rifle was"), Registry->FindItem(Knife)->Container == Full);
		});
	});

	Describe("Containers", [this]()
	{
		It("keep their items when given a bigger layout", [this]()
		{
			const FInventoryItemHandle Knife = AddTestItem(*Registry, Data->Knife, Grid, 1, FInventoryPlacement::AtCell(FIntPoint(3, 2)));

			UInventoryContainerLayout* Bigger = Data->Make<UInventoryContainerLayout>();
			Bigger->GridSize = FIntPoint(6, 6);
			TestTrue(TEXT("Grown"), Registry->SetContainerLayout(Grid, Bigger) == EInventoryError::None);
			TestTrue(TEXT("Knife in place"), Registry->GetItemPlacement(Knife).Cell == FIntPoint(3, 2));
			TestTrue(TEXT("New cells usable"), Registry->CanPlace(Knife, Grid, FInventoryPlacement::AtCell(FIntPoint(5, 4))) == EInventoryError::None);
		});

		It("refuse a layout that would cut an item off", [this]()
		{
			AddTestItem(*Registry, Data->Knife, Grid, 1, FInventoryPlacement::AtCell(FIntPoint(3, 2)));

			const EInventoryError Error = Registry->SetContainerLayout(Grid, Data->Grid2x2);
			TestTrue(*DescribeErrors(TEXT("Shrinking under the knife"), Error, EInventoryError::OutOfBounds), Error == EInventoryError::OutOfBounds);
			TestTrue(TEXT("Old layout kept"), Registry->FindContainer(Grid)->Layout.Get() == Data->Grid4x4);
		});

		It("never put items on locked cells", [this]()
		{
			// 4 x 2 starting with six usable cells: the last two cells of the bottom row are locked.
			const FInventoryContainerHandle Inventory = Registry->CreateContainer(Data->Grid4x2, FGameplayTag(), nullptr, 6);
			TestEqual(TEXT("Starting capacity"), Registry->GetCapacity(Inventory), 6);
			TestEqual(TEXT("Max capacity"), Registry->GetMaxCapacity(Inventory), 8);
			TestTrue(TEXT("Last usable cell"), Registry->IsPlacementUsable(Inventory, FInventoryPlacement::AtCell(FIntPoint(1, 1))));
			TestFalse(TEXT("First locked cell"), Registry->IsPlacementUsable(Inventory, FInventoryPlacement::AtCell(FIntPoint(2, 1))));

			const FInventoryItemHandle Stone = AddTestItem(*Registry, Data->Stone, Inventory);
			const EInventoryError OntoLocked = Registry->CanPlace(Stone, Inventory, FInventoryPlacement::AtCell(FIntPoint(3, 1)));
			TestTrue(*DescribeErrors(TEXT("Stone onto a locked cell"), OntoLocked, EInventoryError::OutOfBounds), OntoLocked == EInventoryError::OutOfBounds);

			// Standing up at (2, 0), the knife would reach down into a locked cell.
			const FInventoryItemHandle Knife = AddTestItem(*Registry, Data->Knife, Grid);
			const EInventoryError KnifeOverLocked = Registry->CanPlace(Knife, Inventory, FInventoryPlacement::AtCell(FIntPoint(2, 0)));
			TestTrue(*DescribeErrors(TEXT("Knife over a locked cell"), KnifeOverLocked, EInventoryError::OutOfBounds), KnifeOverLocked == EInventoryError::OutOfBounds);

			for (int32 Index = 1; Index < 6; ++Index)
			{
				TestTrue(*FString::Printf(TEXT("Stone %d added"), Index + 1), AddTestItem(*Registry, Data->Stone, Inventory).IsSet());
			}
			TestFalse(TEXT("No room for a seventh stone"), AddTestItem(*Registry, Data->Stone, Inventory).IsSet());
		});

		It("take a new layout's capacity when given one", [this]()
		{
			const FInventoryContainerHandle Inventory = Registry->CreateContainer(Data->Grid4x2, FGameplayTag(), nullptr, 6);
			const FInventoryItemHandle Stone = AddTestItem(*Registry, Data->Stone, Inventory, 1, FInventoryPlacement::AtCell(FIntPoint(1, 1)));

			TestTrue(TEXT("Given a bigger layout"), Registry->SetContainerLayout(Inventory, Data->Grid4x4) == EInventoryError::None);
			TestEqual(TEXT("The new layout's capacity"), Registry->GetCapacity(Inventory), 16);
			TestTrue(TEXT("Stone in place"), Registry->GetItemPlacement(Stone).Cell == FIntPoint(1, 1));
			TestTrue(TEXT("Moved onto a cell that was locked"), Registry->MoveItem(Stone, Inventory, FInventoryPlacement::AtCell(FIntPoint(3, 1))) == EInventoryError::None);
		});

		It("unlock cells at runtime, row by row, within one layout", [this]()
		{
			// 4 x 2 starting with four usable cells: the whole bottom row is locked.
			const FInventoryContainerHandle Inventory = Registry->CreateContainer(Data->Grid4x2, FGameplayTag(), nullptr, 4);
			TestEqual(TEXT("Usable cells to start with"), Registry->GetCapacity(Inventory), 4);
			TestFalse(TEXT("Bottom row locked"), Registry->IsPlacementUsable(Inventory, FInventoryPlacement::AtCell(FIntPoint(0, 1))));

			TestTrue(TEXT("Two more unlocked"), Registry->AddCapacity(Inventory, 2) == EInventoryError::None);
			TestEqual(TEXT("Usable cells after unlocking"), Registry->GetCapacity(Inventory), 6);
			TestTrue(TEXT("Second cell of the bottom row usable"), Registry->IsPlacementUsable(Inventory, FInventoryPlacement::AtCell(FIntPoint(1, 1))));
			TestFalse(TEXT("Third cell of the bottom row still locked"), Registry->IsPlacementUsable(Inventory, FInventoryPlacement::AtCell(FIntPoint(2, 1))));
			TestEqual(TEXT("The layout is unchanged"), Data->Grid4x2->GetStartingCapacity(), 8);

			const FInventoryItemHandle Stone = AddTestItem(*Registry, Data->Stone, Inventory, 1, FInventoryPlacement::AtCell(FIntPoint(1, 1)));
			TestTrue(TEXT("Stone on a newly unlocked cell"), Stone.IsSet());

			TestTrue(TEXT("More than the grid unlocks every cell"), Registry->SetCapacity(Inventory, 100) == EInventoryError::None);
			TestEqual(TEXT("Every cell usable"), Registry->GetCapacity(Inventory), 8);
		});

		It("stop growing once every cell is unlocked", [this]()
		{
			const FInventoryContainerHandle Inventory = Registry->CreateContainer(Data->Grid4x2, FGameplayTag(), nullptr, 7);

			TestTrue(TEXT("Two asked for, the last one unlocked"), Registry->AddCapacity(Inventory, 2) == EInventoryError::None);
			TestEqual(TEXT("Every cell usable"), Registry->GetCapacity(Inventory), 8);

			const EInventoryError Full = Registry->AddCapacity(Inventory, 1);
			TestTrue(*DescribeErrors(TEXT("Growing a full grid"), Full, EInventoryError::AtMaxCapacity), Full == EInventoryError::AtMaxCapacity);

			// A list without a limit has nothing left to unlock, and a list that holds nothing has nothing left to lock.
			UInventoryContainerLayout* OpenList = Data->Make<UInventoryContainerLayout>();
			OpenList->Type = EInventoryContainerType::List;
			const FInventoryContainerHandle Unlimited = Registry->CreateContainer(OpenList, FGameplayTag(), nullptr);
			const EInventoryError GrowUnlimited = Registry->AddCapacity(Unlimited, 1);
			TestTrue(*DescribeErrors(TEXT("Growing a list without a limit"), GrowUnlimited, EInventoryError::AtMaxCapacity), GrowUnlimited == EInventoryError::AtMaxCapacity);

			const FInventoryContainerHandle Closed = Registry->CreateContainer(Data->SmallList, FGameplayTag(), nullptr, 0);
			const EInventoryError ShrinkClosed = Registry->AddCapacity(Closed, -1);
			TestTrue(*DescribeErrors(TEXT("Locking a list that holds nothing"), ShrinkClosed, EInventoryError::InvalidCount), ShrinkClosed == EInventoryError::InvalidCount);
		});

		It("grow with upgrades a whole row at a time, up to Max Rows", [this]()
		{
			// Starts as 4 x 2, and can grow to 4 x 4.
			UInventoryContainerLayout* Growing = Data->Make<UInventoryContainerLayout>();
			Growing->GridSize = FIntPoint(4, 2);
			Growing->GridGrowth = EInventoryGridGrowth::WithUpgrades;
			Growing->MaxRows = 4;
			const FInventoryContainerHandle Inventory = Registry->CreateContainer(Growing, FGameplayTag(), nullptr);
			TestEqual(TEXT("Starts with Grid Size's cells"), Registry->GetCapacity(Inventory), 8);
			TestEqual(TEXT("Can grow to Max Rows"), Registry->GetMaxCapacity(Inventory), 16);
			TestEqual(TEXT("Has Grid Size's rows"), Registry->GetGridRows(Inventory), 2);
			TestFalse(TEXT("No third row yet"), Registry->IsPlacementUsable(Inventory, FInventoryPlacement::AtCell(FIntPoint(0, 2))));

			// Two more cells reach into a third row, which comes whole, its last two cells locked.
			TestTrue(TEXT("Two more cells"), Registry->AddCapacity(Inventory, 2) == EInventoryError::None);
			TestEqual(TEXT("A third row"), Registry->GetGridRows(Inventory), 3);
			TestTrue(TEXT("Its second cell usable"), Registry->IsPlacementUsable(Inventory, FInventoryPlacement::AtCell(FIntPoint(1, 2))));
			TestFalse(TEXT("Its third cell locked"), Registry->IsPlacementUsable(Inventory, FInventoryPlacement::AtCell(FIntPoint(2, 2))));

			// New items fill the grid it started with, then the new cells.
			for (int32 Index = 0; Index < 10; ++Index)
			{
				TestTrue(*FString::Printf(TEXT("Stone %d added"), Index + 1), AddTestItem(*Registry, Data->Stone, Inventory).IsSet());
			}
			TestFalse(TEXT("No room for an eleventh stone"), AddTestItem(*Registry, Data->Stone, Inventory).IsSet());
			TestTrue(TEXT("A stone on the new row"), Registry->GetItemAt(Inventory, FInventoryPlacement::AtCell(FIntPoint(1, 2))).IsSet());

			// It stops at Max Rows.
			TestTrue(TEXT("Grown to the end"), Registry->AddCapacity(Inventory, 100) == EInventoryError::None);
			TestEqual(TEXT("Every cell of 4 x 4"), Registry->GetCapacity(Inventory), 16);
			TestEqual(TEXT("Four rows"), Registry->GetGridRows(Inventory), 4);
			const EInventoryError Full = Registry->AddCapacity(Inventory, 1);
			TestTrue(*DescribeErrors(TEXT("Growing past Max Rows"), Full, EInventoryError::AtMaxCapacity), Full == EInventoryError::AtMaxCapacity);

			// Grid Size's rows always count, however few cells are usable, and a container can start grown.
			TestEqual(TEXT("Grid Size's rows with nothing usable"), Growing->GetGridRowsAtCapacity(0), 2);
			TestEqual(TEXT("Started with ten cells"), Registry->GetGridRows(Registry->CreateContainer(Growing, FGameplayTag(), nullptr, 10)), 3);

			// Max Rows below Grid Size's rows adds nothing, and nor does it without growth.
			UInventoryContainerLayout* Fixed = Data->Make<UInventoryContainerLayout>();
			Fixed->GridSize = FIntPoint(4, 2);
			Fixed->GridGrowth = EInventoryGridGrowth::WithUpgrades;
			Fixed->MaxRows = 1;
			TestEqual(TEXT("Max Rows below Grid Size"), Fixed->GetMaxCapacity(), 8);
			Fixed->GridGrowth = EInventoryGridGrowth::None;
			Fixed->MaxRows = 5;
			TestEqual(TEXT("Max Rows without growth"), Fixed->GetMaxCapacity(), 8);
		});

		It("grow with upgrades without a limit when Max Rows is 0", [this]()
		{
			UInventoryContainerLayout* Endless = Data->Make<UInventoryContainerLayout>();
			Endless->GridSize = FIntPoint(4, 2);
			Endless->GridGrowth = EInventoryGridGrowth::WithUpgrades;
			const FInventoryContainerHandle Inventory = Registry->CreateContainer(Endless, FGameplayTag(), nullptr);
			TestEqual(TEXT("No most"), Registry->GetMaxCapacity(Inventory), INDEX_NONE);

			TestTrue(TEXT("A thousand more cells"), Registry->AddCapacity(Inventory, 1000) == EInventoryError::None);
			TestEqual(TEXT("All of them usable"), Registry->GetCapacity(Inventory), 1008);
			TestEqual(TEXT("Rows for all of them"), Registry->GetGridRows(Inventory), 252);
			TestTrue(TEXT("The last cell usable"), Registry->IsPlacementUsable(Inventory, FInventoryPlacement::AtCell(FIntPoint(3, 251))));
			TestFalse(TEXT("None past it"), Registry->IsPlacementUsable(Inventory, FInventoryPlacement::AtCell(FIntPoint(0, 252))));
			TestTrue(TEXT("A stone at the bottom"), AddTestItem(*Registry, Data->Stone, Inventory, 1, FInventoryPlacement::AtCell(FIntPoint(3, 251))).IsSet());
		});

		It("grow to fit their items, and lose empty rows again", [this]()
		{
			UInventoryContainerLayout* Bag = Data->Make<UInventoryContainerLayout>();
			Bag->GridSize = FIntPoint(4, 2);
			Bag->GridGrowth = EInventoryGridGrowth::ToFitItems;
			const FInventoryContainerHandle Inventory = Registry->CreateContainer(Bag, FGameplayTag(), nullptr);
			TestEqual(TEXT("No limit"), Registry->GetCapacity(Inventory), INDEX_NONE);
			TestEqual(TEXT("Starts at Grid Size"), Registry->GetGridRows(Inventory), 2);

			// The ninth stone doesn't fit 4 x 2, so the grid adds a row for it.
			TArray<FInventoryItemHandle> Stones;
			for (int32 Index = 0; Index < 9; ++Index)
			{
				const FInventoryItemHandle Stone = AddTestItem(*Registry, Data->Stone, Inventory);
				TestTrue(*FString::Printf(TEXT("Stone %d added"), Index + 1), Stone.IsSet());
				Stones.Add(Stone);
			}
			TestEqual(TEXT("A third row"), Registry->GetGridRows(Inventory), 3);
			TestTrue(TEXT("The ninth stone on it"), Registry->GetItemPlacement(Stones.Last()).Cell == FIntPoint(0, 2));

			// Put far below, the grid grows down to it; brought back, the empty rows go again.
			TestTrue(TEXT("Moved far down"), Registry->MoveItem(Stones[0], Inventory, FInventoryPlacement::AtCell(FIntPoint(3, 9))) == EInventoryError::None);
			TestEqual(TEXT("Grown to ten rows"), Registry->GetGridRows(Inventory), 10);
			TestTrue(TEXT("Moved back up"), Registry->MoveItem(Stones[0], Inventory, FInventoryPlacement::AtCell(FIntPoint(0, 0))) == EInventoryError::None);
			TestEqual(TEXT("Back to three rows"), Registry->GetGridRows(Inventory), 3);

			// Never fewer rows than Grid Size.
			Registry->RemoveItem(Stones.Last());
			TestEqual(TEXT("Back to Grid Size"), Registry->GetGridRows(Inventory), 2);
		});

		It("stop growing to fit at Max Rows", [this]()
		{
			UInventoryContainerLayout* Bag = Data->Make<UInventoryContainerLayout>();
			Bag->GridSize = FIntPoint(4, 2);
			Bag->GridGrowth = EInventoryGridGrowth::ToFitItems;
			Bag->MaxRows = 3;
			const FInventoryContainerHandle Inventory = Registry->CreateContainer(Bag, FGameplayTag(), nullptr);
			TestEqual(TEXT("Holds three rows"), Registry->GetCapacity(Inventory), 12);
			for (int32 Index = 0; Index < 12; ++Index)
			{
				TestTrue(*FString::Printf(TEXT("Stone %d added"), Index + 1), AddTestItem(*Registry, Data->Stone, Inventory).IsSet());
			}
			TestFalse(TEXT("No thirteenth stone"), AddTestItem(*Registry, Data->Stone, Inventory).IsSet());
			TestFalse(TEXT("Nothing past Max Rows"), Registry->IsPlacementUsable(Inventory, FInventoryPlacement::AtCell(FIntPoint(0, 3))));
		});

		It("let items stack higher with a stack bonus", [this]()
		{
			const int32 BaseStack = Data->Ammo->GetMaxStackSize();
			const FInventoryContainerHandle Inventory = Registry->CreateContainer(Data->Grid4x2, FGameplayTag(), nullptr);
			FInventoryItemQuery AmmoOnly;
			AmmoOnly.Definitions.Add(Data->Ammo);
			TestTrue(TEXT("Bonus added"), Registry->AddStackBonus(Inventory, AmmoOnly, 5) == EInventoryError::None);
			TestTrue(TEXT("A bonus of nothing refused"), Registry->AddStackBonus(Inventory, AmmoOnly, 0) == EInventoryError::InvalidCount);

			// One stack holds five more here.
			TArray<FInventoryItemHandle> Added;
			TestEqual(TEXT("All added"), Registry->AddItemToContainers(FInventoryItemSpec(Data->Ammo, BaseStack + 5), MakeArrayView(&Inventory, 1), false, &Added), BaseStack + 5);
			TestEqual(TEXT("In one stack"), Added.Num(), 1);
			if (Added.Num() != 1)
			{
				return;
			}
			TestEqual(TEXT("Its limit here"), Registry->GetMaxStackSize(Added[0]), BaseStack + 5);
			TestEqual(TEXT("Other items don't stack higher"), Registry->GetMaxStackSize(AddTestItem(*Registry, Data->Herb, Inventory)), Data->Herb->GetMaxStackSize());

			// Moved to a container without the bonus, the stack stays whole, but takes no more there.
			TestTrue(TEXT("Moved whole"), Registry->MoveItem(Added[0], Grid, TOptional<FInventoryPlacement>()) == EInventoryError::None);
			TestEqual(TEXT("Still one stack"), Registry->FindItem(Added[0])->Count, BaseStack + 5);
			TestEqual(TEXT("Its limit there"), Registry->GetMaxStackSize(Added[0]), BaseStack);
		});

		It("weigh items, and what's inside them, for a carry limit", [this]()
		{
			UInventoryItemDefinition* Brick = Data->Make<UInventoryItemDefinition>();
			Brick->TagValues.Emplace(Stat_Weight, 2.0f);

			const FInventoryItemHandle Loose = AddTestItem(*Registry, Brick, Grid);
			TestEqual(TEXT("A brick weighs its value"), Registry->GetCarriedValue(*Registry->FindItem(Loose), Stat_Weight), 2.0f);

			const FInventoryItemHandle Backpack = AddTestItem(*Registry, Data->Backpack, Grid);
			const FInventoryItemRecord* BackpackRecord = Registry->FindItem(Backpack);
			TestTrue(TEXT("Backpack made"), BackpackRecord && BackpackRecord->Containers.Num() == 1);
			if (!BackpackRecord || BackpackRecord->Containers.Num() != 1)
			{
				return;
			}
			AddTestItem(*Registry, Brick, BackpackRecord->Containers[0]);
			TestEqual(TEXT("A backpack weighs what's inside it"), Registry->GetCarriedValue(*Registry->FindItem(Backpack), Stat_Weight), 2.0f);

			// The Inventory Subsystem gives the registry an entry check like this one for each Inventory Component's carry limit.
			const FInventoryContainerHandle Carried = Registry->CreateContainer(Data->Grid4x4, FGameplayTag(), nullptr);
			Registry->CanEnterHook = [Carried](const FInventoryRegistry& InRegistry, const FInventoryItemRecord& Item, FInventoryContainerHandle Container)
			{
				const float Total = InRegistry.GetTotalTagValue(MakeArrayView(&Carried, 1), Stat_Weight, true);
				const bool bTooHeavy = Container == Carried && Total + InRegistry.GetCarriedValue(Item, Stat_Weight) > 5.0f;
				return bTooHeavy ? EInventoryError::OverCarryLimit : EInventoryError::None;
			};
			TestTrue(TEXT("A first brick"), AddTestItem(*Registry, Brick, Carried).IsSet());
			TestTrue(TEXT("A second brick"), AddTestItem(*Registry, Brick, Carried).IsSet());
			TestFalse(TEXT("A third is too heavy"), AddTestItem(*Registry, Brick, Carried).IsSet());
			const EInventoryError MoveError = Registry->MoveItem(Loose, Carried, TOptional<FInventoryPlacement>());
			TestTrue(*DescribeErrors(TEXT("Moving one in is too"), MoveError, EInventoryError::OverCarryLimit), MoveError == EInventoryError::OverCarryLimit);
			Registry->CanEnterHook = nullptr;
		});

		It("go back to the layout's capacity with a negative count", [this]()
		{
			const FInventoryContainerHandle Inventory = Registry->CreateContainer(Data->Grid4x2, FGameplayTag(), nullptr, 4);

			Registry->SetCapacity(Inventory, 6);
			TestTrue(TEXT("Back to the layout's"), Registry->SetCapacity(Inventory, -1) == EInventoryError::None);
			TestEqual(TEXT("The layout's capacity"), Registry->GetCapacity(Inventory), 8);
		});

		It("refuse to lock a cell an item sits on", [this]()
		{
			const FInventoryContainerHandle Inventory = Registry->CreateContainer(Data->Grid4x2, FGameplayTag(), nullptr);
			AddTestItem(*Registry, Data->Stone, Inventory, 1, FInventoryPlacement::AtCell(FIntPoint(3, 1)));

			const EInventoryError Error = Registry->SetCapacity(Inventory, 6);
			TestTrue(*DescribeErrors(TEXT("Locking the stone's cell"), Error, EInventoryError::OutOfBounds), Error == EInventoryError::OutOfBounds);
			TestEqual(TEXT("Nothing locked"), Registry->GetCapacity(Inventory), 8);
		});

		It("start with a capacity of their own", [this]()
		{
			UInventoryContainerLayout* Whole = Data->Make<UInventoryContainerLayout>();
			Whole->GridSize = FIntPoint(4, 3);
			const FInventoryContainerHandle Smaller = Registry->CreateContainer(Whole, FGameplayTag(), nullptr, 8);
			const FInventoryContainerHandle Default = Registry->CreateContainer(Whole, FGameplayTag(), nullptr);
			TestEqual(TEXT("Starting capacity given"), Registry->GetCapacity(Smaller), 8);
			TestEqual(TEXT("The layout's otherwise"), Registry->GetCapacity(Default), 12);
			TestEqual(TEXT("More than the grid has is all of it"), Registry->GetCapacity(Registry->CreateContainer(Whole, FGameplayTag(), nullptr, 50)), 12);

			// Items carrying containers can start them smaller than their layout, per item kind.
			UInventoryItemDefinition* Bag = Data->Make<UInventoryItemDefinition>();
			FInventoryItemContainer& BagSpace = Bag->Containers.AddDefaulted_GetRef();
			BagSpace.Layout = Whole;
			BagSpace.bOverrideStartingCapacity = true;
			BagSpace.StartingCapacity = 4;
			const FInventoryItemHandle BagItem = AddTestItem(*Registry, Bag, Grid);
			const FInventoryItemRecord* BagRecord = Registry->FindItem(BagItem);
			TestTrue(TEXT("Bag made"), BagRecord && BagRecord->Containers.Num() == 1);
			if (BagRecord && BagRecord->Containers.Num() == 1)
			{
				TestEqual(TEXT("Bag starts with one row"), Registry->GetCapacity(BagRecord->Containers[0]), 4);
			}
		});

		It("lock slots past Usable Slots, and unlock them at runtime", [this]()
		{
			// Two plain slots, only the first usable to start with.
			UInventoryContainerLayout* Belt = Data->Make<UInventoryContainerLayout>();
			Belt->Type = EInventoryContainerType::Slots;
			for (const FGameplayTag& SlotTag : { FGameplayTag(Slot_MainHand), FGameplayTag(Slot_OffHand) })
			{
				Belt->Slots.AddDefaulted_GetRef().Tag = SlotTag;
			}
			Belt->UsableSlots = 1;
			const FInventoryContainerHandle Slots = Registry->CreateContainer(Belt, FGameplayTag(), nullptr);
			TestEqual(TEXT("Usable slots from the layout"), Registry->GetCapacity(Slots), 1);
			TestFalse(TEXT("Second slot locked"), Registry->IsPlacementUsable(Slots, FInventoryPlacement::AtIndex(1)));

			TestTrue(TEXT("First stone in the first slot"), AddTestItem(*Registry, Data->Stone, Slots).IsSet());
			TestFalse(TEXT("No room for a second stone"), AddTestItem(*Registry, Data->Stone, Slots).IsSet());
			const FInventoryItemHandle Loose = AddTestItem(*Registry, Data->Stone, Grid);
			const EInventoryError IntoLocked = Registry->CanPlace(Loose, Slots, FInventoryPlacement::AtIndex(1));
			TestTrue(*DescribeErrors(TEXT("Stone into a locked slot"), IntoLocked, EInventoryError::OutOfBounds), IntoLocked == EInventoryError::OutOfBounds);

			TestTrue(TEXT("Second slot unlocked"), Registry->SetCapacity(Slots, 2) == EInventoryError::None);
			TestTrue(TEXT("Second stone in the second slot"), Registry->MoveItem(Loose, Slots, FInventoryPlacement::AtIndex(1)) == EInventoryError::None);

			const EInventoryError Relock = Registry->SetCapacity(Slots, 1);
			TestTrue(*DescribeErrors(TEXT("Locking the second stone's slot"), Relock, EInventoryError::OutOfBounds), Relock == EInventoryError::OutOfBounds);
			TestEqual(TEXT("Still two usable slots"), Registry->GetCapacity(Slots), 2);
		});

		It("grow and shrink a list's capacity at runtime", [this]()
		{
			const FInventoryContainerHandle List = Registry->CreateContainer(Data->SmallList, FGameplayTag(), nullptr);
			TestEqual(TEXT("The layout's capacity"), Registry->GetCapacity(List), 2);
			AddTestItem(*Registry, Data->Stone, List);
			AddTestItem(*Registry, Data->Stone, List);
			TestFalse(TEXT("No room for a third stone"), AddTestItem(*Registry, Data->Stone, List).IsSet());

			TestTrue(TEXT("Grown"), Registry->SetCapacity(List, 3) == EInventoryError::None);
			const FInventoryItemHandle Third = AddTestItem(*Registry, Data->Stone, List);
			TestTrue(TEXT("Third stone added"), Third.IsSet());

			const EInventoryError Shrink = Registry->SetCapacity(List, 2);
			TestTrue(*DescribeErrors(TEXT("Shrinking under three stones"), Shrink, EInventoryError::NoSpace), Shrink == EInventoryError::NoSpace);
			TestEqual(TEXT("Still three"), Registry->GetCapacity(List), 3);

			Registry->RemoveItem(Third);
			TestTrue(TEXT("Back to the layout's"), Registry->SetCapacity(List, -1) == EInventoryError::None);
			TestEqual(TEXT("The layout's capacity again"), Registry->GetCapacity(List), 2);
		});

		It("report a list without a limit", [this]()
		{
			UInventoryContainerLayout* Open = Data->Make<UInventoryContainerLayout>();
			Open->Type = EInventoryContainerType::List;
			const FInventoryContainerHandle List = Registry->CreateContainer(Open, FGameplayTag(), nullptr);
			TestEqual(TEXT("No limit"), Registry->GetCapacity(List), static_cast<int32>(INDEX_NONE));
			TestTrue(TEXT("Any position usable"), Registry->IsPlacementUsable(List, FInventoryPlacement::AtIndex(50)));
		});

		It("sort biggest first and merge partial stacks", [this]()
		{
			const FInventoryItemHandle Knife = AddTestItem(*Registry, Data->Knife, Grid, 1, FInventoryPlacement::AtCell(FIntPoint(3, 2)));
			AddTestItem(*Registry, Data->Ammo, Grid, 10, FInventoryPlacement::AtCell(FIntPoint(0, 3)));
			AddTestItem(*Registry, Data->Ammo, Grid, 5, FInventoryPlacement::AtCell(FIntPoint(2, 3)));

			TestTrue(TEXT("Sorted"), Registry->SortContainer(Grid) == EInventoryError::None);
			TestTrue(TEXT("Knife in the corner"), Registry->GetItemPlacement(Knife).Cell == FIntPoint(0, 0));

			FInventoryItemQuery AmmoQuery;
			AmmoQuery.Definitions.Add(Data->Ammo);
			TArray<FInventoryItemHandle> AmmoStacks;
			Registry->FindItems(MakeArrayView(&Grid, 1), AmmoQuery, false, AmmoStacks);
			TestEqual(TEXT("One ammo stack"), AmmoStacks.Num(), 1);
			TestEqual(TEXT("All the ammo"), Count(Data->Ammo), 15);
		});

		It("sort lists by name and merge partial stacks", [this]()
		{
			Data->Stone->DisplayName = FText::FromString(TEXT("Stone"));
			Data->Ammo->DisplayName = FText::FromString(TEXT("Ammo"));
			UInventoryContainerLayout* ListLayout = Data->Make<UInventoryContainerLayout>();
			ListLayout->Type = EInventoryContainerType::List;
			const FInventoryContainerHandle List = Registry->CreateContainer(ListLayout, FGameplayTag(), nullptr);

			const FInventoryItemHandle Stone = AddTestItem(*Registry, Data->Stone, List);
			AddTestItem(*Registry, Data->Ammo, List, 10, FInventoryPlacement::AtIndex(1));
			AddTestItem(*Registry, Data->Ammo, List, 5, FInventoryPlacement::AtIndex(2));

			TestTrue(TEXT("Sorted"), Registry->SortContainer(List) == EInventoryError::None);
			const TArray<FInventoryItemHandle>& Sorted = Registry->FindContainer(List)->Items;
			TestEqual(TEXT("The ammo merged"), Sorted.Num(), 2);
			TestTrue(TEXT("Ammo first"), Sorted.Num() == 2 && Registry->FindItem(Sorted[0])->Definition.Get() == Data->Ammo);
			TestTrue(TEXT("Stone last"), Sorted.Num() == 2 && Sorted[1] == Stone);
		});

		It("sort by the keys and order its settings give", [this]()
		{
			Data->Stone->DisplayName = FText::FromString(TEXT("Stone"));
			Data->Ammo->DisplayName = FText::FromString(TEXT("Ammo"));
			UInventoryContainerLayout* ListLayout = Data->Make<UInventoryContainerLayout>();
			ListLayout->Type = EInventoryContainerType::List;
			const FInventoryContainerHandle List = Registry->CreateContainer(ListLayout, FGameplayTag(), nullptr);

			const FInventoryItemHandle Ammo = AddTestItem(*Registry, Data->Ammo, List, 10);
			const FInventoryItemHandle MoreAmmo = AddTestItem(*Registry, Data->Ammo, List, 5, FInventoryPlacement::AtIndex(1));
			const FInventoryItemHandle Stone = AddTestItem(*Registry, Data->Stone, List, 1, FInventoryPlacement::AtIndex(2));

			// Reversed and unmerged: Z to A, the two ammo stacks kept apart in their order.
			FInventorySortSettings Settings;
			Settings.Keys = { EInventorySortKey::Name };
			Settings.bReverse = true;
			Settings.bMergeStacks = false;
			TestTrue(TEXT("Sorted Z to A"), Registry->SortContainer(List, Settings) == EInventoryError::None);
			const TArray<FInventoryItemHandle>& Reversed = Registry->FindContainer(List)->Items;
			TestEqual(TEXT("Nothing merged"), Reversed.Num(), 3);
			TestTrue(TEXT("Stone first"), Reversed.Num() == 3 && Reversed[0] == Stone);
			TestTrue(TEXT("Ammo stacks after, in their order"), Reversed.Num() == 3 && Reversed[1] == Ammo && Reversed[2] == MoreAmmo);

			// By count, biggest stack first, as the names tie.
			Settings.Keys = { EInventorySortKey::Name, EInventorySortKey::Count };
			Settings.bReverse = false;
			TestTrue(TEXT("Sorted by name, then count"), Registry->SortContainer(List, Settings) == EInventoryError::None);
			const TArray<FInventoryItemHandle>& ByCount = Registry->FindContainer(List)->Items;
			TestTrue(TEXT("Bigger ammo stack first"), ByCount.Num() == 3 && ByCount[0] == Ammo && ByCount[1] == MoreAmmo && ByCount[2] == Stone);
		});

		It("keep items without the sort key's tag or value last, reversed too", [this]()
		{
			UInventoryContainerLayout* ListLayout = Data->Make<UInventoryContainerLayout>();
			ListLayout->Type = EInventoryContainerType::List;
			const FInventoryContainerHandle List = Registry->CreateContainer(ListLayout, FGameplayTag(), nullptr);

			// A stone has no durability; a new knife has 100, and a worn one 40.
			const FInventoryItemHandle Stone = AddTestItem(*Registry, Data->Stone, List);
			const FInventoryItemHandle WornKnife = AddTestItem(*Registry, Data->Knife, List, 1, FInventoryPlacement::AtIndex(1));
			const FInventoryItemHandle NewKnife = AddTestItem(*Registry, Data->Knife, List, 1, FInventoryPlacement::AtIndex(2));
			Registry->SetTagValue(WornKnife, Stat_Durability, 40.0f);

			FInventorySortSettings Settings;
			Settings.Keys = { EInventorySortKey::TagValue };
			Settings.ValueTag = FGameplayTag(Stat_Durability);
			TestTrue(TEXT("Sorted highest first"), Registry->SortContainer(List, Settings) == EInventoryError::None);
			const TArray<FInventoryItemHandle>& Highest = Registry->FindContainer(List)->Items;
			TestTrue(TEXT("The new knife, the worn one, then the stone without a durability"),
				Highest.Num() == 3 && Highest[0] == NewKnife && Highest[1] == WornKnife && Highest[2] == Stone);

			Settings.bReverse = true;
			TestTrue(TEXT("Sorted lowest first"), Registry->SortContainer(List, Settings) == EInventoryError::None);
			const TArray<FInventoryItemHandle>& Lowest = Registry->FindContainer(List)->Items;
			TestTrue(TEXT("The worn knife, the new one, then the stone still last"),
				Lowest.Num() == 3 && Lowest[0] == WornKnife && Lowest[1] == NewKnife && Lowest[2] == Stone);

			// Only the herb has a tag in Tag Order, so it goes first, and the rest after it in their order, reversed or not.
			const FInventoryItemHandle Herb = AddTestItem(*Registry, Data->Herb, List, 1, FInventoryPlacement::AtIndex(3));
			Settings.Keys = { EInventorySortKey::TagOrder };
			Settings.TagOrder = { FGameplayTag(Type_Herb) };
			TestTrue(TEXT("Sorted by Tag Order, reversed"), Registry->SortContainer(List, Settings) == EInventoryError::None);
			const TArray<FInventoryItemHandle>& ByTag = Registry->FindContainer(List)->Items;
			TestTrue(TEXT("The herb first, the rest after it in their order"),
				ByTag.Num() == 4 && ByTag[0] == Herb && ByTag[1] == WornKnife && ByTag[2] == NewKnife && ByTag[3] == Stone);
		});
	});

	Describe("Batches", [this]()
	{
		It("undo every operation when one fails", [this]()
		{
			const FInventoryItemHandle Knife = AddTestItem(*Registry, Data->Knife, Grid, 1, FInventoryPlacement::AtCell(FIntPoint(0, 0)));

			FInventoryOperation AddStone = FInventoryOperation::MakeAdd(FInventoryItemSpec(Data->Stone), Grid);
			AddStone.bAutoPlace = false;
			AddStone.Placement = FInventoryPlacement::AtCell(FIntPoint(1, 0));

			const TArray<FInventoryOperation> Operations =
			{
				FInventoryOperation::MakeMoveTo(Knife, Grid, FInventoryPlacement::AtCell(FIntPoint(1, 0))),
				AddStone
			};
			const FInventoryBatchResult Result = Registry->ExecuteBatch(Operations);

			TestTrue(*DescribeErrors(TEXT("Adding onto the moved knife"), Result.Error, EInventoryError::Occupied), Result.Error == EInventoryError::Occupied);
			TestEqual(TEXT("Failed operation"), Result.FailedOperation, 1);
			TestTrue(TEXT("Knife back where it started"), Registry->GetItemPlacement(Knife).Cell == FIntPoint(0, 0));
			TestEqual(TEXT("No stone"), Count(Data->Stone), 0);
		});

		It("bring destroyed items back with their contents and handles", [this]()
		{
			const FInventoryItemHandle Backpack = AddTestItem(*Registry, Data->Backpack, Grid);
			const FInventoryContainerHandle Storage = Registry->FindItemContainer(Backpack, Container_Main);
			const FInventoryItemHandle Stone = AddTestItem(*Registry, Data->Stone, Storage);

			const TArray<FInventoryOperation> Operations = { FInventoryOperation::MakeRemove(Backpack), FInventoryOperation::MakeRotate(FInventoryItemHandle()) };
			Registry->ExecuteBatch(Operations);

			TestTrue(TEXT("Backpack restored"), Registry->IsValid(Backpack));
			TestTrue(TEXT("Storage restored"), Registry->IsValid(Storage));
			TestTrue(TEXT("Stone restored inside it"), Registry->IsValid(Stone) && Registry->FindItem(Stone)->Container == Storage);
		});

		It("only undo the inner part of a nested failure", [this]()
		{
			const EInventoryError Error = Registry->RunTransaction([this]()
			{
				AddTestItem(*Registry, Data->Stone, Grid);
				Registry->RunTransaction([this]()
				{
					AddTestItem(*Registry, Data->Stone, Grid);
					return EInventoryError::NoSpace;
				});
				return EInventoryError::None;
			});

			TestTrue(TEXT("Outer transaction committed"), Error == EInventoryError::None);
			TestEqual(TEXT("Only the outer stone exists"), Count(Data->Stone), 1);
		});

		It("report changes once, after committing", [this]()
		{
			const FInventoryItemHandle Knife = AddTestItem(*Registry, Data->Knife, Grid, 1, FInventoryPlacement::AtCell(FIntPoint(0, 0)));

			int32 Broadcasts = 0;
			const FDelegateHandle Listener = Registry->OnChanged.AddLambda([&Broadcasts](const FInventoryChangeSet&) { ++Broadcasts; });

			const TArray<FInventoryOperation> Moves =
			{
				FInventoryOperation::MakeMoveTo(Knife, Grid, FInventoryPlacement::AtCell(FIntPoint(1, 0))),
				FInventoryOperation::MakeMoveTo(Knife, Grid, FInventoryPlacement::AtCell(FIntPoint(2, 0)))
			};
			Registry->ExecuteBatch(Moves);
			TestEqual(TEXT("One broadcast for the batch"), Broadcasts, 1);

			const TArray<FInventoryOperation> Failing = { FInventoryOperation::MakeRotate(FInventoryItemHandle()) };
			Registry->ExecuteBatch(Failing);
			TestEqual(TEXT("None for a failed batch"), Broadcasts, 1);

			Registry->OnChanged.Remove(Listener);
		});

		It("dry run to the real result without changing anything", [this]()
		{
			const FInventoryItemHandle Knife = AddTestItem(*Registry, Data->Knife, Grid, 1, FInventoryPlacement::AtCell(FIntPoint(0, 0)));

			int32 Broadcasts = 0;
			const FDelegateHandle Listener = Registry->OnChanged.AddLambda([&Broadcasts](const FInventoryChangeSet&) { ++Broadcasts; });

			const EInventoryError Error = Registry->DryRun([this, Knife]()
			{
				return Registry->MoveItem(Knife, Grid, FInventoryPlacement::AtCell(FIntPoint(1, 0)));
			});

			TestTrue(TEXT("The move would succeed"), Error == EInventoryError::None);
			TestTrue(TEXT("The knife didn't move"), Registry->GetItemPlacement(Knife).Cell == FIntPoint(0, 0));
			TestEqual(TEXT("Nobody heard about it"), Broadcasts, 0);

			Registry->OnChanged.Remove(Listener);
		});
	});

	Describe("Sockets", [this]()
	{
		It("buff the item in the socket's cell", [this]()
		{
			AddTestItem(*Registry, Data->Torch, Grid, 1, FInventoryPlacement::AtCell(FIntPoint(1, 1)));
			const FInventoryItemHandle Above = AddTestItem(*Registry, Data->Stone, Grid, 1, FInventoryPlacement::AtCell(FIntPoint(1, 0)));
			const FInventoryItemHandle Beside = AddTestItem(*Registry, Data->Stone, Grid, 1, FInventoryPlacement::AtCell(FIntPoint(2, 0)));

			TestEqual(TEXT("Stone above the torch"), Registry->GetEffectiveTagValue(Above, Stat_Fire), 5.0f);
			TestEqual(TEXT("Its own value is untouched"), Registry->GetTagValue(Above, Stat_Fire), 0.0f);
			TestEqual(TEXT("Stone beside it"), Registry->GetEffectiveTagValue(Beside, Stat_Fire), 0.0f);
			TestEqual(TEXT("One source"), Registry->GetSocketSources(Above).Num(), 1);
		});

		It("turn with their item", [this]()
		{
			AddTestItem(*Registry, Data->Torch, Grid, 1, FInventoryPlacement::AtCell(FIntPoint(1, 1), true));
			const FInventoryItemHandle Right = AddTestItem(*Registry, Data->Stone, Grid, 1, FInventoryPlacement::AtCell(FIntPoint(2, 1)));
			const FInventoryItemHandle Above = AddTestItem(*Registry, Data->Stone, Grid, 1, FInventoryPlacement::AtCell(FIntPoint(1, 0)));

			TestEqual(TEXT("Stone right of the turned torch"), Registry->GetEffectiveTagValue(Right, Stat_Fire), 5.0f);
			TestEqual(TEXT("Stone above it"), Registry->GetEffectiveTagValue(Above, Stat_Fire), 0.0f);
		});
	});

	Describe("Attachments", [this]()
	{
		It("add their modifiers and tags to the item they're attached to", [this]()
		{
			UInventoryContainerLayout* Mounts = Data->Make<UInventoryContainerLayout>();
			Mounts->Type = EInventoryContainerType::Slots;
			Mounts->bEquipment = true;
			Mounts->Slots.AddDefaulted_GetRef().Tag = Slot_MainHand;

			UInventoryItemDefinition* Gun = Data->Make<UInventoryItemDefinition>();
			Gun->TagValues.Emplace(Stat_Fire, 10.0f);
			FInventoryItemContainer& GunMounts = Gun->Containers.AddDefaulted_GetRef();
			GunMounts.Tag = Container_Main;
			GunMounts.Layout = Mounts;

			UInventoryItemDefinition* Scope = Data->Make<UInventoryItemDefinition>();
			Scope->EquipRules = Data->Make<UInventoryEquipRules>();
			Scope->EquipRules->Slots.AddTag(Slot_MainHand);
			Scope->AttachmentValueModifiers.Emplace(Stat_Fire, 3.0f);
			Scope->AttachmentGrantedTags.AddTag(Type_Herb);

			const FInventoryItemHandle GunItem = AddTestItem(*Registry, Gun, Grid);
			const FInventoryItemHandle ScopeItem = AddTestItem(*Registry, Scope, Registry->FindItemContainer(GunItem, Container_Main), 1, FInventoryPlacement::AtIndex(0));

			TestTrue(TEXT("Scope attached"), ScopeItem.IsSet());
			TestEqual(TEXT("Plain value untouched"), Registry->GetTagValue(GunItem, Stat_Fire), 10.0f);
			TestEqual(TEXT("Effective value with the scope"), Registry->GetEffectiveTagValue(GunItem, Stat_Fire), 13.0f);
			TestTrue(TEXT("Tag from the scope"), Registry->GetEffectiveTags(GunItem).HasTag(Type_Herb));
			TestEqual(TEXT("One attachment"), Registry->GetAttachments(GunItem).Num(), 1);
		});
	});

	Describe("Tag value maximums", [this]()
	{
		It("come from the max tag, or else from the starting value", [this]()
		{
			const FInventoryItemHandle Knife = AddTestItem(*Registry, Data->Knife, Grid);
			Registry->SetTagValue(Knife, Stat_Durability, 40.0f);
			TestEqual(TEXT("Starting durability"), Registry->GetTagValueMax(Knife, Stat_Durability, Stat_Fire), 100.0f);

			Registry->SetTagValue(Knife, Stat_Fire, 50.0f);
			TestEqual(TEXT("The max tag's value"), Registry->GetTagValueMax(Knife, Stat_Durability, Stat_Fire), 50.0f);
			TestEqual(TEXT("No starting value"), Registry->GetTagValueMax(Knife, Type_Herb, FGameplayTag()), 0.0f);
		});
	});

	Describe("Totals", [this]()
	{
		It("add up a tag value over stacks and nested items", [this]()
		{
			Data->Ammo->TagValues.Emplace(Stat_Durability, 2.0f);
			AddTestItem(*Registry, Data->Ammo, Grid, 10);
			const FInventoryItemHandle Backpack = AddTestItem(*Registry, Data->Backpack, Grid);
			AddTestItem(*Registry, Data->Knife, Registry->FindItemContainer(Backpack, Container_Main));

			TestEqual(TEXT("Each round, and the knife in the backpack"), Registry->GetTotalTagValue(MakeArrayView(&Grid, 1), Stat_Durability, true), 120.0f);
			TestEqual(TEXT("Only the top level"), Registry->GetTotalTagValue(MakeArrayView(&Grid, 1), Stat_Durability, false), 20.0f);
		});
	});

	Describe("Loot", [this]()
	{
		It("rolls the same items for the same seed", [this]()
		{
			UInventoryLootTable* Table = Data->Make<UInventoryLootTable>();
			FInventoryLootPool& Pool = Table->Pools.AddDefaulted_GetRef();
			Pool.MinRolls = 3;
			Pool.MaxRolls = 3;
			AddLootEntry(Pool, Data->Ammo, 1, 10);
			AddLootEntry(Pool, Data->Stone);

			TArray<FInventoryItemSpec> First;
			TArray<FInventoryItemSpec> Second;
			FRandomStream FirstStream(42);
			FRandomStream SecondStream(42);
			Table->Roll(FirstStream, FGameplayTagContainer(), First);
			Table->Roll(SecondStream, FGameplayTagContainer(), Second);

			bool bSame = First.Num() == 3 && Second.Num() == 3;
			for (int32 Index = 0; bSame && Index < First.Num(); ++Index)
			{
				bSame = First[Index].Definition == Second[Index].Definition && First[Index].Count == Second[Index].Count;
			}
			TestTrue(TEXT("Same seed, same loot"), bSame);
		});

		It("rolls injected pools until they are removed", [this]()
		{
			UInventoryLootTable* Table = Data->Make<UInventoryLootTable>();
			TArray<FInventoryLootPool> Injected;
			AddLootEntry(Injected.AddDefaulted_GetRef(), Data->Stone);

			FRandomStream Stream(7);
			TArray<FInventoryItemSpec> Rolled;
			Table->AddInjectedPools(Data->Stone, Injected);
			Table->Roll(Stream, FGameplayTagContainer(), Rolled);
			TestEqual(TEXT("Injected pool rolled"), Rolled.Num(), 1);

			Rolled.Reset();
			Table->RemoveInjectedPools(Data->Stone);
			Table->Roll(Stream, FGameplayTagContainer(), Rolled);
			TestEqual(TEXT("Nothing after removal"), Rolled.Num(), 0);
		});

		It("skips entries whose condition fails", [this]()
		{
			UInventoryLootTable* Table = Data->Make<UInventoryLootTable>();
			FInventoryLootPool& Pool = Table->Pools.AddDefaulted_GetRef();
			AddLootEntry(Pool, Data->Medkit);
			Pool.Entries[0].Condition = FGameplayTagQuery::MakeQuery_MatchAnyTags(FGameplayTagContainer(Type_Herb.GetTag()));

			FRandomStream Stream(7);
			TArray<FInventoryItemSpec> Rolled;
			Table->Roll(Stream, FGameplayTagContainer(), Rolled);
			TestEqual(TEXT("Without the context tag"), Rolled.Num(), 0);

			Table->Roll(Stream, FGameplayTagContainer(Type_Herb.GetTag()), Rolled);
			TestEqual(TEXT("With the context tag"), Rolled.Num(), 1);
		});
	});

	Describe("Crafting", [this]()
	{
		It("consumes ingredients and adds the results", [this]()
		{
			AddTestItem(*Registry, Data->Herb, Grid, 3);
			FRandomStream Stream(1);

			const EInventoryError Error = Registry->Craft(*MakeMedkitRecipe(2), MakeArrayView(&Grid, 1), MakeArrayView(&Grid, 1), FGameplayTagContainer(), 1, Stream);
			TestTrue(*DescribeErrors(TEXT("Crafting"), Error, EInventoryError::None), Error == EInventoryError::None);
			TestEqual(TEXT("Herbs left"), Count(Data->Herb), 1);
			TestEqual(TEXT("Medkits made"), Count(Data->Medkit), 1);
		});

		It("keeps the ingredients when the results don't fit", [this]()
		{
			AddTestItem(*Registry, Data->Herb, Grid, 2);
			const FInventoryContainerHandle Full = Registry->CreateContainer(Data->Grid1x1, FGameplayTag(), nullptr);
			AddTestItem(*Registry, Data->Stone, Full);
			FRandomStream Stream(1);

			const EInventoryError Error = Registry->Craft(*MakeMedkitRecipe(2), MakeArrayView(&Grid, 1), MakeArrayView(&Full, 1), FGameplayTagContainer(), 1, Stream);
			TestTrue(*DescribeErrors(TEXT("Crafting into a full container"), Error, EInventoryError::NoSpace), Error == EInventoryError::NoSpace);
			TestEqual(TEXT("Herbs kept"), Count(Data->Herb), 2);
		});

		It("never counts one item toward two ingredients", [this]()
		{
			UInventoryRecipe* Recipe = MakeMedkitRecipe(2);
			FInventoryRecipeIngredient& Second = Recipe->Ingredients.AddDefaulted_GetRef();
			Second.Query.Definitions.Add(Data->Herb);
			Second.Count = 2;

			AddTestItem(*Registry, Data->Herb, Grid, 3);
			const EInventoryError Short = Registry->CanCraft(*Recipe, MakeArrayView(&Grid, 1), FGameplayTagContainer());
			TestTrue(*DescribeErrors(TEXT("Three herbs for four"), Short, EInventoryError::MissingIngredients), Short == EInventoryError::MissingIngredients);

			AddTestItem(*Registry, Data->Herb, Grid, 1);
			TestTrue(TEXT("Four herbs for four"), Registry->CanCraft(*Recipe, MakeArrayView(&Grid, 1), FGameplayTagContainer()) == EInventoryError::None);
		});

		It("keeps tools", [this]()
		{
			UInventoryRecipe* Recipe = MakeMedkitRecipe(1);
			FInventoryRecipeIngredient& Tool = Recipe->Ingredients.AddDefaulted_GetRef();
			Tool.Query.Definitions.Add(Data->Knife);
			Tool.bConsume = false;

			const FInventoryItemHandle Knife = AddTestItem(*Registry, Data->Knife, Grid);
			AddTestItem(*Registry, Data->Herb, Grid, 1);
			FRandomStream Stream(1);

			TestTrue(TEXT("Crafted"), Registry->Craft(*Recipe, MakeArrayView(&Grid, 1), MakeArrayView(&Grid, 1), FGameplayTagContainer(), 1, Stream) == EInventoryError::None);
			TestTrue(TEXT("Knife kept"), Registry->IsValid(Knife));
		});

		It("uses only the chosen items", [this]()
		{
			const FInventoryItemHandle First = AddTestItem(*Registry, Data->Herb, Grid, 1, FInventoryPlacement::AtCell(FIntPoint(0, 0)));
			const FInventoryItemHandle Second = AddTestItem(*Registry, Data->Herb, Grid, 1, FInventoryPlacement::AtCell(FIntPoint(1, 0)));
			const FInventoryItemHandle Third = AddTestItem(*Registry, Data->Herb, Grid, 1, FInventoryPlacement::AtCell(FIntPoint(2, 0)));
			const TArray<FInventoryItemHandle> Chosen = { Second, Third };
			FRandomStream Stream(1);

			const EInventoryError Error = Registry->CraftFromItems(*MakeMedkitRecipe(2), Chosen, MakeArrayView(&Grid, 1), FGameplayTagContainer(), 1, Stream);
			TestTrue(*DescribeErrors(TEXT("Crafting from two chosen herbs"), Error, EInventoryError::None), Error == EInventoryError::None);
			TestTrue(TEXT("The herb not chosen is kept"), Registry->IsValid(First));
			TestFalse(TEXT("The chosen herbs are used up"), Registry->IsValid(Second) || Registry->IsValid(Third));
		});

		It("is made from items only when every one of them is used", [this]()
		{
			const FInventoryItemHandle First = AddTestItem(*Registry, Data->Herb, Grid, 1, FInventoryPlacement::AtCell(FIntPoint(0, 0)));
			const FInventoryItemHandle Second = AddTestItem(*Registry, Data->Herb, Grid, 1, FInventoryPlacement::AtCell(FIntPoint(1, 0)));
			const TArray<FInventoryItemHandle> Both = { First, Second };
			const TArray<FInventoryItemHandle> One = { First };

			TestTrue(TEXT("Two herbs for two"), Registry->IsMadeFrom(*MakeMedkitRecipe(2), Both, FGameplayTagContainer()));
			TestFalse(TEXT("One herb for two"), Registry->IsMadeFrom(*MakeMedkitRecipe(2), One, FGameplayTagContainer()));
			TestFalse(TEXT("Two herbs for one, one left over"), Registry->IsMadeFrom(*MakeMedkitRecipe(1), Both, FGameplayTagContainer()));
		});
	});

	Describe("Rules and growth", [this]()
	{
		It("check merging into another container like any other way in", [this]()
		{
			const FInventoryContainerHandle Other = Registry->CreateContainer(Data->Grid4x2, FGameplayTag(), nullptr);
			const FInventoryItemHandle Source = AddTestItem(*Registry, Data->Ammo, Grid, 10);
			const FInventoryItemHandle Target = AddTestItem(*Registry, Data->Ammo, Other, 5);

			// Such as a carry limit on whoever holds the other container.
			Registry->CanEnterHook = [Other](const FInventoryRegistry& InRegistry, const FInventoryItemRecord& Item, FInventoryContainerHandle Container)
			{
				return Container == Other ? EInventoryError::OverCarryLimit : EInventoryError::None;
			};
			const EInventoryError Refused = Registry->MergeStacks(Source, Target, 0);
			TestTrue(*DescribeErrors(TEXT("Merging past the check"), Refused, EInventoryError::OverCarryLimit), Refused == EInventoryError::OverCarryLimit);
			TestEqual(TEXT("Nothing moved"), Registry->FindItem(Target)->Count, 5);

			Registry->CanEnterHook = nullptr;
			TestTrue(TEXT("Merged without it"), Registry->MergeStacks(Source, Target, 0) == EInventoryError::None);
			TestEqual(TEXT("Topped up"), Registry->FindItem(Target)->Count, 15);
		});

		It("say why an item was turned away when no container would take it", [this]()
		{
			Registry->CanEnterHook = [](const FInventoryRegistry& InRegistry, const FInventoryItemRecord& Item, FInventoryContainerHandle Container)
			{
				return EInventoryError::OverCarryLimit;
			};
			EInventoryError Error = EInventoryError::None;
			Registry->AddItemToContainers(FInventoryItemSpec(Data->Stone), MakeArrayView(&Grid, 1), false, nullptr, &Error);
			TestTrue(*DescribeErrors(TEXT("Adding past the check"), Error, EInventoryError::OverCarryLimit), Error == EInventoryError::OverCarryLimit);
			Registry->CanEnterHook = nullptr;

			// A container that would take it but has no room still says No Space.
			const FInventoryContainerHandle Tiny = Registry->CreateContainer(Data->Grid1x1, FGameplayTag(), nullptr);
			AddTestItem(*Registry, Data->Stone, Tiny);
			Registry->AddItemToContainers(FInventoryItemSpec(Data->Stone), MakeArrayView(&Tiny, 1), false, nullptr, &Error);
			TestTrue(*DescribeErrors(TEXT("Adding to a full grid"), Error, EInventoryError::NoSpace), Error == EInventoryError::NoSpace);
		});

		It("refuse placements once their layout's columns change, until given it again", [this]()
		{
			UInventoryContainerLayout* Changing = Data->Make<UInventoryContainerLayout>();
			Changing->GridSize = FIntPoint(4, 2);
			const FInventoryContainerHandle Inventory = Registry->CreateContainer(Changing, FGameplayTag(), nullptr);
			const FInventoryItemHandle Stone = AddTestItem(*Registry, Data->Stone, Inventory);

			// Such as the asset edited while playing.
			Changing->GridSize = FIntPoint(5, 2);
			const EInventoryError Stale = Registry->CanPlace(Stone, Inventory, FInventoryPlacement::AtCell(FIntPoint(4, 0)));
			TestTrue(*DescribeErrors(TEXT("Placing with the old cells"), Stale, EInventoryError::OutOfBounds), Stale == EInventoryError::OutOfBounds);

			TestTrue(TEXT("Given its layout again"), Registry->SetContainerLayout(Inventory, Changing) == EInventoryError::None);
			TestTrue(TEXT("The new column usable"), Registry->CanPlace(Stone, Inventory, FInventoryPlacement::AtCell(FIntPoint(4, 0))) == EInventoryError::None);
		});

		It("undo a grid's growth with the change that grew it", [this]()
		{
			UInventoryContainerLayout* Bag = Data->Make<UInventoryContainerLayout>();
			Bag->GridSize = FIntPoint(4, 2);
			Bag->GridGrowth = EInventoryGridGrowth::ToFitItems;
			const FInventoryContainerHandle Inventory = Registry->CreateContainer(Bag, FGameplayTag(), nullptr);
			for (int32 Index = 0; Index < 8; ++Index)
			{
				AddTestItem(*Registry, Data->Stone, Inventory);
			}

			const EInventoryError Preview = Registry->DryRun([&]()
			{
				EInventoryError AddError = EInventoryError::None;
				Registry->AddItemToContainers(FInventoryItemSpec(Data->Stone), MakeArrayView(&Inventory, 1), false, nullptr, &AddError);
				return AddError;
			});
			TestTrue(TEXT("A ninth stone would fit"), Preview == EInventoryError::None);
			TestEqual(TEXT("Still two rows"), Registry->GetGridRows(Inventory), 2);
			TestEqual(TEXT("And two rows of cells"), Registry->FindContainer(Inventory)->Cells.Num(), 8);
		});

		It("pack a grid that grows to fit when it's sorted", [this]()
		{
			UInventoryContainerLayout* Bag = Data->Make<UInventoryContainerLayout>();
			Bag->GridSize = FIntPoint(4, 2);
			Bag->GridGrowth = EInventoryGridGrowth::ToFitItems;
			const FInventoryContainerHandle Inventory = Registry->CreateContainer(Bag, FGameplayTag(), nullptr);
			TArray<FInventoryItemHandle> Stones;
			for (int32 Index = 0; Index < 9; ++Index)
			{
				Stones.Add(AddTestItem(*Registry, Data->Stone, Inventory));
			}

			// The first row emptied leaves the ninth stone alone on the third.
			for (int32 Index = 0; Index < 4; ++Index)
			{
				Registry->RemoveItem(Stones[Index]);
			}
			TestEqual(TEXT("Three rows before"), Registry->GetGridRows(Inventory), 3);
			TestTrue(TEXT("Sorted"), Registry->SortContainer(Inventory) == EInventoryError::None);
			TestEqual(TEXT("Grid Size's two after"), Registry->GetGridRows(Inventory), 2);
		});

		It("take a stack bigger than its definition allows where a bonus lets it", [this]()
		{
			const int32 BaseStack = Data->Ammo->GetMaxStackSize();
			const FInventoryContainerHandle Inventory = Registry->CreateContainer(Data->Grid4x2, FGameplayTag(), nullptr);
			TestFalse(TEXT("Too big without a bonus"), AddTestItem(*Registry, Data->Ammo, Inventory, BaseStack + 1, FInventoryPlacement::AtCell(FIntPoint(0, 0))).IsSet());

			FInventoryItemQuery Anything;
			TestTrue(TEXT("A bonus for every item"), Registry->AddStackBonus(Inventory, Anything, 5) == EInventoryError::None);
			TestTrue(TEXT("Five more fit"), AddTestItem(*Registry, Data->Ammo, Inventory, BaseStack + 5, FInventoryPlacement::AtCell(FIntPoint(0, 0))).IsSet());
			TestFalse(TEXT("Six more don't"), AddTestItem(*Registry, Data->Ammo, Inventory, BaseStack + 6, FInventoryPlacement::AtCell(FIntPoint(1, 0))).IsSet());
			TestEqual(TEXT("Items that don't stack never do"), Registry->GetMaxStackSize(AddTestItem(*Registry, Data->Stone, Inventory)), 1);
		});

		It("weigh a stack by its count", [this]()
		{
			UInventoryItemDefinition* Brick = Data->Make<UInventoryItemDefinition>();
			Brick->TagValues.Emplace(Stat_Weight, 2.0f);
			Brick->StackRules = Data->Ammo->StackRules;
			const FInventoryItemHandle Bricks = AddTestItem(*Registry, Brick, Grid, 3);
			TestEqual(TEXT("Three bricks"), Registry->GetCarriedValue(*Registry->FindItem(Bricks), Stat_Weight), 6.0f);
			TestEqual(TEXT("In the total"), Registry->GetTotalTagValue(MakeArrayView(&Grid, 1), Stat_Weight, true), 6.0f);
		});
	});

	// Cells are (column, row) from the top left.
	Describe("Making room", [this]()
	{
		It("moves the items under a long item into the cells it leaves, in the same arrangement", [this]()
		{
			// The clip's first move: the bolt cutters down a row, onto the chem fluid and the photo.
			const FClipItems Clip = MakeClipItems();
			TArray<FInventoryItemMove> Moves;
			const EInventoryError Error = Registry->MoveItemMakingRoom(Clip.Cutters, Clip.Area, FInventoryPlacement::AtCell(FIntPoint(0, 1), true), 0, false, &Moves);
			TestErrorIs(TEXT("The bolt cutters down a row"), Error, EInventoryError::None);
			TestClipLayout(Clip, FIntPoint(0, 1), FIntPoint(2, 0), FIntPoint(3, 0), FIntPoint(0, 0), FIntPoint(1, 0));
			TestMovesAre(TEXT("The chem fluid and the photo up a row"), Moves, Clip.Area, { { Clip.Chem, FIntPoint(0, 0) }, { Clip.Photo, FIntPoint(1, 0) } });
		});

		It("carries an item over the moved item into the one cell it frees", [this]()
		{
			// The clip's second move: the bolt cutters one cell right, onto the ID card, which goes past them into the cell they free.
			const FClipItems Clip = MakeClipItems();
			TArray<FInventoryItemMove> Moves;
			const EInventoryError Error = Registry->MoveItemMakingRoom(Clip.Cutters, Clip.Area, FInventoryPlacement::AtCell(FIntPoint(1, 0), true), 0, false, &Moves);
			TestErrorIs(TEXT("The bolt cutters one cell right"), Error, EInventoryError::None);
			TestClipLayout(Clip, FIntPoint(1, 0), FIntPoint(0, 0), FIntPoint(3, 0), FIntPoint(0, 1), FIntPoint(1, 1));
			TestMovesAre(TEXT("The ID card to the first cell"), Moves, Clip.Area, { { Clip.Card, FIntPoint(0, 0) } });
		});

		It("moves the two items a long item covers into the two cells it leaves", [this]()
		{
			// The clip's third move: the bolt cutters two cells right, onto the ID card and the tape.
			const FClipItems Clip = MakeClipItems();
			TArray<FInventoryItemMove> Moves;
			const EInventoryError Error = Registry->MoveItemMakingRoom(Clip.Cutters, Clip.Area, FInventoryPlacement::AtCell(FIntPoint(2, 0), true), 0, false, &Moves);
			TestErrorIs(TEXT("The bolt cutters two cells right"), Error, EInventoryError::None);
			TestClipLayout(Clip, FIntPoint(2, 0), FIntPoint(0, 0), FIntPoint(1, 0), FIntPoint(0, 1), FIntPoint(1, 1));
			TestMovesAre(TEXT("The ID card and the tape to the first two cells"), Moves, Clip.Area, { { Clip.Card, FIntPoint(0, 0) }, { Clip.Tape, FIntPoint(1, 0) } });
		});

		It("moves an item diagonally into the cell left", [this]()
		{
			// The clip's fifth move: the bolt cutters one cell right and one down, onto the photo, which goes one cell left and one up.
			const FClipItems Clip = MakeClipItems();
			TArray<FInventoryItemMove> Moves;
			const EInventoryError Error = Registry->MoveItemMakingRoom(Clip.Cutters, Clip.Area, FInventoryPlacement::AtCell(FIntPoint(1, 1), true), 0, false, &Moves);
			TestErrorIs(TEXT("The bolt cutters right and down"), Error, EInventoryError::None);
			TestClipLayout(Clip, FIntPoint(1, 1), FIntPoint(2, 0), FIntPoint(3, 0), FIntPoint(0, 1), FIntPoint(0, 0));
			TestMovesAre(TEXT("The photo to the first cell"), Moves, Clip.Area, { { Clip.Photo, FIntPoint(0, 0) } });
		});

		It("moves nothing aside on free cells, and reports no moves", [this]()
		{
			// The clip's fourth move: the bolt cutters onto the two free cells.
			const FClipItems Clip = MakeClipItems();
			TArray<FInventoryItemMove> Moves;
			Moves.AddDefaulted();
			const EInventoryError Error = Registry->MoveItemMakingRoom(Clip.Cutters, Clip.Area, FInventoryPlacement::AtCell(FIntPoint(2, 1), true), 0, false, &Moves);
			TestErrorIs(TEXT("The bolt cutters onto free cells"), Error, EInventoryError::None);
			TestClipLayout(Clip, FIntPoint(2, 1), FIntPoint(2, 0), FIntPoint(3, 0), FIntPoint(0, 1), FIntPoint(1, 1));
			TestMovesAre(TEXT("No moves, the list emptied first"), Moves, Clip.Area, {});
		});

		It("keeps the order of the items a long item passes over", [this]()
		{
			// Moving each item by the opposite of the move would put the medkit under the rifle, and the two would swap places.
			UInventoryContainerLayout* Shelf = Data->Make<UInventoryContainerLayout>();
			Shelf->GridSize = FIntPoint(6, 2);
			const FInventoryContainerHandle Area = Registry->CreateContainer(Shelf, FGameplayTag(), nullptr);
			const FInventoryItemHandle Rifle = AddTestItem(*Registry, Data->Rifle, Area, 1, FInventoryPlacement::AtCell(FIntPoint(0, 0), true));
			const FInventoryItemHandle Stone = AddTestItem(*Registry, Data->Stone, Area, 1, FInventoryPlacement::AtCell(FIntPoint(3, 0)));
			const FInventoryItemHandle Medkit = AddTestItem(*Registry, Data->Medkit, Area, 1, FInventoryPlacement::AtCell(FIntPoint(4, 0)));

			TArray<FInventoryItemMove> Moves;
			const EInventoryError Error = Registry->MoveItemMakingRoom(Rifle, Area, FInventoryPlacement::AtCell(FIntPoint(2, 0), true), 0, false, &Moves);
			TestErrorIs(TEXT("The turned rifle two cells right"), Error, EInventoryError::None);
			TestItemAt(TEXT("Rifle"), Rifle, Area, FIntPoint(2, 0), true);
			TestItemAt(TEXT("Stone, still first"), Stone, Area, FIntPoint(0, 0));
			TestItemAt(TEXT("Medkit, still second"), Medkit, Area, FIntPoint(1, 0));
			TestMovesAre(TEXT("The stone and the medkit in their order"), Moves, Area, { { Stone, FIntPoint(0, 0) }, { Medkit, FIntPoint(1, 0) } });
		});

		It("lets a bigger item in the way take the cell left and a cell it frees, so a small item can take its far half", [this]()
		{
			// Every cell full: a stone on (0, 0), the knife turned on (1, 0) and (2, 0), medkits on the rest.
			const FInventoryContainerHandle Area = Registry->CreateContainer(Data->Grid4x2, FGameplayTag(), nullptr);
			const FInventoryItemHandle Stone = AddTestItem(*Registry, Data->Stone, Area, 1, FInventoryPlacement::AtCell(FIntPoint(0, 0)));
			const FInventoryItemHandle Knife = AddTestItem(*Registry, Data->Knife, Area, 1, FInventoryPlacement::AtCell(FIntPoint(1, 0), true));
			const TArray<FInventoryItemHandle> Medkits = FillWithMedkits(Area, {});
			const TArray<FInventoryPlacement> MedkitPlacements = GetPlacements(Medkits);

			TArray<FInventoryItemMove> Moves;
			const EInventoryError Error = Registry->MoveItemMakingRoom(Stone, Area, FInventoryPlacement::AtCell(FIntPoint(2, 0)), 0, false, &Moves);
			TestErrorIs(TEXT("The stone onto the knife's far half"), Error, EInventoryError::None);
			TestItemAt(TEXT("Stone"), Stone, Area, FIntPoint(2, 0));
			TestItemAt(TEXT("Knife, still turned"), Knife, Area, FIntPoint(0, 0), true);
			TestUnmoved(TEXT("The medkits where they were"), Medkits, MedkitPlacements);
			TestMovesAre(TEXT("The knife where the stone was and beside it"), Moves, Area, { { Knife, FIntPoint(0, 0) } });
		});

		It("refuses a small item on the near half of a bigger one with no room for it, and changes nothing", [this]()
		{
			const FInventoryContainerHandle Area = Registry->CreateContainer(Data->Grid4x2, FGameplayTag(), nullptr);
			const FInventoryItemHandle Stone = AddTestItem(*Registry, Data->Stone, Area, 1, FInventoryPlacement::AtCell(FIntPoint(0, 0)));
			const FInventoryItemHandle Knife = AddTestItem(*Registry, Data->Knife, Area, 1, FInventoryPlacement::AtCell(FIntPoint(1, 0), true));
			TArray<FInventoryItemHandle> Everything = FillWithMedkits(Area, {});
			Everything.Add(Stone);
			Everything.Add(Knife);
			const TArray<FInventoryPlacement> Placements = GetPlacements(Everything);

			int32 Broadcasts = 0;
			const FDelegateHandle Listener = Registry->OnChanged.AddLambda([&Broadcasts](const FInventoryChangeSet&) { ++Broadcasts; });

			// The only spot for the knife covering the cell the stone leaves is under the stone.
			TArray<FInventoryItemMove> Moves;
			Moves.AddDefaulted();
			const EInventoryError Error = Registry->MoveItemMakingRoom(Stone, Area, FInventoryPlacement::AtCell(FIntPoint(1, 0)), 0, false, &Moves);
			TestErrorIs(TEXT("The stone onto the knife's near half"), Error, EInventoryError::NoSpace);
			TestUnmoved(TEXT("Every item where it was"), Everything, Placements);
			TestEqual(TEXT("Nobody heard about it"), Broadcasts, 0);
			TestMovesAre(TEXT("No moves, the list emptied first"), Moves, Area, {});

			Registry->OnChanged.Remove(Listener);
		});

		It("puts items that don't fit the space left on the nearest free spot with Anywhere In Grid", [this]()
		{
			// As the near half's case, with (2, 1) and (3, 1) free.
			const FInventoryContainerHandle Area = Registry->CreateContainer(Data->Grid4x2, FGameplayTag(), nullptr);
			const FInventoryItemHandle Stone = AddTestItem(*Registry, Data->Stone, Area, 1, FInventoryPlacement::AtCell(FIntPoint(0, 0)));
			const FInventoryItemHandle Knife = AddTestItem(*Registry, Data->Knife, Area, 1, FInventoryPlacement::AtCell(FIntPoint(1, 0), true));
			const TArray<FInventoryItemHandle> Medkits = FillWithMedkits(Area, { FIntPoint(2, 1), FIntPoint(3, 1) });
			const TArray<FInventoryPlacement> MedkitPlacements = GetPlacements(Medkits);

			TArray<FInventoryItemMove> Moves;
			const EInventoryError Refused = Registry->MoveItemMakingRoom(Stone, Area, FInventoryPlacement::AtCell(FIntPoint(1, 0)), 0, false, &Moves);
			TestErrorIs(TEXT("Without Anywhere In Grid"), Refused, EInventoryError::NoSpace);
			TestItemAt(TEXT("Stone, not moved"), Stone, Area, FIntPoint(0, 0));
			TestItemAt(TEXT("Knife, not moved"), Knife, Area, FIntPoint(1, 0), true);

			const EInventoryError Error = Registry->MoveItemMakingRoom(Stone, Area, FInventoryPlacement::AtCell(FIntPoint(1, 0)), 0, true, &Moves);
			TestErrorIs(TEXT("With Anywhere In Grid"), Error, EInventoryError::None);
			TestItemAt(TEXT("Stone"), Stone, Area, FIntPoint(1, 0));
			TestItemAt(TEXT("Knife, on the nearest free spot"), Knife, Area, FIntPoint(2, 1), true);
			TestUnmoved(TEXT("The medkits where they were"), Medkits, MedkitPlacements);
			TestMovesAre(TEXT("The knife to the free cells"), Moves, Area, { { Knife, FIntPoint(2, 1) } });
		});

		It("places the biggest item in the way first", [this]()
		{
			// The backpack (2 x 2) moved one cell right and one down, over a stone and the knife turned. The cells it leaves, (0, 0), (1, 0)
			// and (0, 1), aren't the shape of those it newly covers. In reading order the stone would take (0, 0), leaving the knife no room.
			const FInventoryItemHandle Backpack = AddTestItem(*Registry, Data->Backpack, Grid, 1, FInventoryPlacement::AtCell(FIntPoint(0, 0)));
			const FInventoryItemHandle Medkit = AddTestItem(*Registry, Data->Medkit, Grid, 1, FInventoryPlacement::AtCell(FIntPoint(2, 0)));
			const FInventoryItemHandle Stone = AddTestItem(*Registry, Data->Stone, Grid, 1, FInventoryPlacement::AtCell(FIntPoint(2, 1)));
			const FInventoryItemHandle Knife = AddTestItem(*Registry, Data->Knife, Grid, 1, FInventoryPlacement::AtCell(FIntPoint(1, 2), true));

			TArray<FInventoryItemMove> Moves;
			const EInventoryError Error = Registry->MoveItemMakingRoom(Backpack, Grid, FInventoryPlacement::AtCell(FIntPoint(1, 1)), 0, false, &Moves);
			TestErrorIs(TEXT("The backpack right and down"), Error, EInventoryError::None);
			TestItemAt(TEXT("Backpack"), Backpack, Grid, FIntPoint(1, 1));
			TestItemAt(TEXT("Knife, placed first"), Knife, Grid, FIntPoint(0, 0), true);
			TestItemAt(TEXT("Stone, placed after it"), Stone, Grid, FIntPoint(0, 1));
			TestItemAt(TEXT("Medkit, not in the way"), Medkit, Grid, FIntPoint(2, 0));
			TestMovesAre(TEXT("The stone and the knife, top row first"), Moves, Grid, { { Stone, FIntPoint(0, 1) }, { Knife, FIntPoint(0, 0) } });
		});

		It("never puts an item in the way on a locked cell, and refuses the moved item on one with Out Of Bounds", [this]()
		{
			// 4 x 2 with six usable cells: (2, 1) and (3, 1) are locked.
			const FInventoryContainerHandle Area = Registry->CreateContainer(Data->Grid4x2, FGameplayTag(), nullptr, 6);
			const FInventoryItemHandle Medkit = AddTestItem(*Registry, Data->Medkit, Area, 1, FInventoryPlacement::AtCell(FIntPoint(0, 0)));
			const FInventoryItemHandle Stone = AddTestItem(*Registry, Data->Stone, Area, 1, FInventoryPlacement::AtCell(FIntPoint(1, 0)));
			const FInventoryItemHandle Knife = AddTestItem(*Registry, Data->Knife, Area, 1, FInventoryPlacement::AtCell(FIntPoint(2, 0), true));

			TArray<FInventoryItemMove> Moves;
			const EInventoryError OntoLocked = Registry->MoveItemMakingRoom(Stone, Area, FInventoryPlacement::AtCell(FIntPoint(3, 1)), 0, true, &Moves);
			TestErrorIs(TEXT("The stone onto a locked cell"), OntoLocked, EInventoryError::OutOfBounds);
			TestItemAt(TEXT("Stone, not moved"), Stone, Area, FIntPoint(1, 0));
			TestMovesAre(TEXT("Nothing reported for the locked cell"), Moves, Area, {});

			// The knife's nearest spots reach onto the locked cells, so it goes to the usable free spot past them.
			const EInventoryError Error = Registry->MoveItemMakingRoom(Stone, Area, FInventoryPlacement::AtCell(FIntPoint(2, 0)), 0, true, &Moves);
			TestErrorIs(TEXT("The stone onto the knife"), Error, EInventoryError::None);
			TestItemAt(TEXT("Stone"), Stone, Area, FIntPoint(2, 0));
			TestItemAt(TEXT("Knife, on the usable cells below"), Knife, Area, FIntPoint(0, 1), true);
			TestItemAt(TEXT("Medkit, not in the way"), Medkit, Area, FIntPoint(0, 0));
			TestMovesAre(TEXT("The knife to the usable free cells"), Moves, Area, { { Knife, FIntPoint(0, 1) } });
		});

		It("returns Out Of Bounds, not Occupied, when the landing covers an item and a locked cell", [this]()
		{
			// 4 x 2 with six usable cells. Aimed at (1, 1), the knife would cover the stone, then the locked (2, 1).
			const FInventoryContainerHandle Area = Registry->CreateContainer(Data->Grid4x2, FGameplayTag(), nullptr, 6);
			const FInventoryItemHandle Knife = AddTestItem(*Registry, Data->Knife, Area, 1, FInventoryPlacement::AtCell(FIntPoint(0, 0), true));
			const FInventoryItemHandle Stone = AddTestItem(*Registry, Data->Stone, Area, 1, FInventoryPlacement::AtCell(FIntPoint(1, 1)));

			const EInventoryError Plain = Registry->MoveItem(Knife, Area, FInventoryPlacement::AtCell(FIntPoint(1, 1), true));
			TestErrorIs(TEXT("A plain move meets the stone first"), Plain, EInventoryError::Occupied);

			for (const bool bAnywhere : { false, true })
			{
				TArray<FInventoryItemMove> Moves;
				const EInventoryError Error = Registry->MoveItemMakingRoom(Knife, Area, FInventoryPlacement::AtCell(FIntPoint(1, 1), true), 0, bAnywhere, &Moves);
				TestErrorIs(bAnywhere ? TEXT("Making room anywhere in the grid") : TEXT("Making room"), Error, EInventoryError::OutOfBounds);
				TestItemAt(TEXT("Knife, not moved"), Knife, Area, FIntPoint(0, 0), true);
				TestItemAt(TEXT("Stone, not moved"), Stone, Area, FIntPoint(1, 1));
				TestMovesAre(TEXT("Nothing reported"), Moves, Area, {});
			}
		});

		It("keeps items in the way within the rows a grid that grows to fit draws", [this]()
		{
			// A grid that grows to fit draws as many free rows below its last as the held item is tall. Both grids here start 4 x 2 and full.
			UInventoryContainerLayout* Bag = Data->Make<UInventoryContainerLayout>();
			Bag->GridSize = FIntPoint(4, 2);
			Bag->GridGrowth = EInventoryGridGrowth::ToFitItems;

			// A stone held over the backpack's bottom-left cell: one free row is drawn, and the backpack is two tall.
			const FInventoryContainerHandle ShortHold = Registry->CreateContainer(Bag, FGameplayTag(), nullptr);
			const FInventoryItemHandle Stone = AddTestItem(*Registry, Data->Stone, ShortHold, 1, FInventoryPlacement::AtCell(FIntPoint(0, 0)));
			const FInventoryItemHandle Backpack = AddTestItem(*Registry, Data->Backpack, ShortHold, 1, FInventoryPlacement::AtCell(FIntPoint(1, 0)));
			const TArray<FInventoryItemHandle> Medkits = FillWithMedkits(ShortHold, {});
			const TArray<FInventoryPlacement> MedkitPlacements = GetPlacements(Medkits);

			TArray<FInventoryItemMove> Moves;
			const EInventoryError Refused = Registry->MoveItemMakingRoom(Stone, ShortHold, FInventoryPlacement::AtCell(FIntPoint(1, 1)), 0, true, &Moves);
			TestErrorIs(TEXT("A 1 x 1 held over the backpack"), Refused, EInventoryError::NoSpace);
			TestItemAt(TEXT("Stone, not moved"), Stone, ShortHold, FIntPoint(0, 0));
			TestItemAt(TEXT("Backpack, not moved"), Backpack, ShortHold, FIntPoint(1, 0));
			TestUnmoved(TEXT("The medkits where they were"), Medkits, MedkitPlacements);
			TestEqual(TEXT("Still two rows"), Registry->GetGridRows(ShortHold), 2);
			TestMovesAre(TEXT("Nothing reported"), Moves, ShortHold, {});

			// The knife held upright over the backpack's top-left cell: two free rows are drawn, so the backpack goes down into them.
			const FInventoryContainerHandle TallHold = Registry->CreateContainer(Bag, FGameplayTag(), nullptr);
			const FInventoryItemHandle Knife = AddTestItem(*Registry, Data->Knife, TallHold, 1, FInventoryPlacement::AtCell(FIntPoint(0, 0)));
			const FInventoryItemHandle OtherBackpack = AddTestItem(*Registry, Data->Backpack, TallHold, 1, FInventoryPlacement::AtCell(FIntPoint(1, 0)));
			const TArray<FInventoryItemHandle> OtherMedkits = FillWithMedkits(TallHold, {});
			const TArray<FInventoryPlacement> OtherMedkitPlacements = GetPlacements(OtherMedkits);

			const EInventoryError Error = Registry->MoveItemMakingRoom(Knife, TallHold, FInventoryPlacement::AtCell(FIntPoint(1, 0)), 0, true, &Moves);
			TestErrorIs(TEXT("A 1 x 2 held over the backpack"), Error, EInventoryError::None);
			TestItemAt(TEXT("Knife"), Knife, TallHold, FIntPoint(1, 0));
			TestItemAt(TEXT("Backpack, in the rows below"), OtherBackpack, TallHold, FIntPoint(1, 2));
			TestUnmoved(TEXT("The medkits where they were"), OtherMedkits, OtherMedkitPlacements);
			TestEqual(TEXT("Grown to four rows"), Registry->GetGridRows(TallHold), 4);
			TestMovesAre(TEXT("The backpack down two rows"), Moves, TallHold, { { OtherBackpack, FIntPoint(1, 2) } });
		});

		It("never turns an item in the way", [this]()
		{
			// The upright knife would fit the two cells the turned one leaves only if it were turned too.
			const FInventoryContainerHandle Area = Registry->CreateContainer(Data->Grid4x2, FGameplayTag(), nullptr);
			const FInventoryItemHandle TurnedKnife = AddTestItem(*Registry, Data->Knife, Area, 1, FInventoryPlacement::AtCell(FIntPoint(0, 0), true));
			const FInventoryItemHandle UprightKnife = AddTestItem(*Registry, Data->Knife, Area, 1, FInventoryPlacement::AtCell(FIntPoint(2, 0)));
			const TArray<FInventoryItemHandle> Medkits = FillWithMedkits(Area, { FIntPoint(3, 0) });
			const TArray<FInventoryPlacement> MedkitPlacements = GetPlacements(Medkits);

			TArray<FInventoryItemMove> Moves;
			const EInventoryError Error = Registry->MoveItemMakingRoom(TurnedKnife, Area, FInventoryPlacement::AtCell(FIntPoint(2, 0), true), 0, false, &Moves);
			TestErrorIs(TEXT("The turned knife onto the upright one"), Error, EInventoryError::NoSpace);
			TestItemAt(TEXT("Turned knife, not moved"), TurnedKnife, Area, FIntPoint(0, 0), true);
			TestItemAt(TEXT("Upright knife, not moved or turned"), UprightKnife, Area, FIntPoint(2, 0));
			TestUnmoved(TEXT("The medkits where they were"), Medkits, MedkitPlacements);
			TestMovesAre(TEXT("Nothing reported"), Moves, Area, {});
		});

		It("returns Occupied for part of a stack without Anywhere In Grid, and moves the item in the way with it", [this]()
		{
			const FInventoryContainerHandle Area = Registry->CreateContainer(Data->Grid4x2, FGameplayTag(), nullptr);
			const FInventoryItemHandle Ammo = AddTestItem(*Registry, Data->Ammo, Area, 10, FInventoryPlacement::AtCell(FIntPoint(0, 0)));
			const FInventoryItemHandle Stone = AddTestItem(*Registry, Data->Stone, Area, 1, FInventoryPlacement::AtCell(FIntPoint(1, 0)));

			// Part of a stack leaves no cells for the stone: the rest of the ammo stays where it is.
			TArray<FInventoryItemMove> Moves;
			const EInventoryError Refused = Registry->MoveItemMakingRoom(Ammo, Area, FInventoryPlacement::AtCell(FIntPoint(1, 0)), 5, false, &Moves);
			TestErrorIs(TEXT("Five rounds onto the stone"), Refused, EInventoryError::Occupied);
			TestEqual(TEXT("Still ten rounds"), Registry->FindItem(Ammo)->Count, 10);
			TestItemAt(TEXT("Ammo, not moved"), Ammo, Area, FIntPoint(0, 0));
			TestItemAt(TEXT("Stone, not moved"), Stone, Area, FIntPoint(1, 0));
			TestMovesAre(TEXT("Nothing reported"), Moves, Area, {});

			const EInventoryError Error = Registry->MoveItemMakingRoom(Ammo, Area, FInventoryPlacement::AtCell(FIntPoint(1, 0)), 5, true, &Moves);
			TestErrorIs(TEXT("Five rounds onto the stone, anywhere in the grid"), Error, EInventoryError::None);
			const FInventoryItemHandle Part = Registry->GetItemAt(Area, FInventoryPlacement::AtCell(FIntPoint(1, 0)));
			const FInventoryItemRecord* PartRecord = Registry->FindItem(Part);
			TestTrue(TEXT("A new stack of five on the stone's cell"), Part != Ammo && PartRecord && PartRecord->Definition.Get() == Data->Ammo && PartRecord->Count == 5);
			TestEqual(TEXT("Five rounds left"), Registry->FindItem(Ammo)->Count, 5);
			TestItemAt(TEXT("The rest of the ammo where it was"), Ammo, Area, FIntPoint(0, 0));
			TestItemAt(TEXT("Stone, on the nearest free cell"), Stone, Area, FIntPoint(2, 0));
			TestMovesAre(TEXT("Only the stone reported"), Moves, Area, { { Stone, FIntPoint(2, 0) } });
		});

		It("never moves aside the rest of the stack a part came from", [this]()
		{
			// Bolts: 1 x 2, and they stack.
			UInventoryItemDefinition* Bolts = Data->Make<UInventoryItemDefinition>();
			Bolts->Size = FIntPoint(1, 2);
			Bolts->StackRules = Data->Ammo->StackRules;
			const FInventoryItemHandle BoltStack = AddTestItem(*Registry, Bolts, Grid, 6, FInventoryPlacement::AtCell(FIntPoint(0, 1)));
			const FInventoryItemHandle Stone = AddTestItem(*Registry, Data->Stone, Grid, 1, FInventoryPlacement::AtCell(FIntPoint(0, 0)));

			// Three aimed at (0, 0) cover the stone and the top of their own stack. The stone could go anywhere in the grid, the stack can't.
			TArray<FInventoryItemMove> Moves;
			const EInventoryError Refused = Registry->MoveItemMakingRoom(BoltStack, Grid, FInventoryPlacement::AtCell(FIntPoint(0, 0)), 3, true, &Moves);
			TestErrorIs(TEXT("Three bolts partly over their own stack"), Refused, EInventoryError::Occupied);
			TestEqual(TEXT("Still six bolts"), Registry->FindItem(BoltStack)->Count, 6);
			TestItemAt(TEXT("Bolts, not moved"), BoltStack, Grid, FIntPoint(0, 1));
			TestItemAt(TEXT("Stone, not moved"), Stone, Grid, FIntPoint(0, 0));
			TestMovesAre(TEXT("Nothing reported"), Moves, Grid, {});

			// With their top-left cell on their own stack, the three join it again.
			const EInventoryError Rejoined = Registry->MoveItemMakingRoom(BoltStack, Grid, FInventoryPlacement::AtCell(FIntPoint(0, 2)), 3, true, &Moves);
			TestErrorIs(TEXT("Three bolts onto their own stack"), Rejoined, EInventoryError::None);
			TestEqual(TEXT("Six bolts again"), Registry->FindItem(BoltStack)->Count, 6);
			TestItemAt(TEXT("Bolts, not moved"), BoltStack, Grid, FIntPoint(0, 1));
			TestItemAt(TEXT("Stone, not moved"), Stone, Grid, FIntPoint(0, 0));
			TestMovesAre(TEXT("Nothing moved aside"), Moves, Grid, {});
		});

		It("joins a stack first, and refuses a full one with Cannot Stack", [this]()
		{
			const FInventoryContainerHandle Area = Registry->CreateContainer(Data->Grid4x2, FGameplayTag(), nullptr);
			const FInventoryItemHandle Ammo = AddTestItem(*Registry, Data->Ammo, Area, 10, FInventoryPlacement::AtCell(FIntPoint(0, 0)));
			const FInventoryItemHandle MoreAmmo = AddTestItem(*Registry, Data->Ammo, Area, 25, FInventoryPlacement::AtCell(FIntPoint(1, 0)));
			const FInventoryItemHandle Stone = AddTestItem(*Registry, Data->Stone, Area, 1, FInventoryPlacement::AtCell(FIntPoint(2, 0)));

			// Ammo stacks to 30, so ten more don't fit on 25: refused, and the stack isn't moved aside instead.
			TArray<FInventoryItemMove> Moves;
			const EInventoryError Refused = Registry->MoveItemMakingRoom(Ammo, Area, FInventoryPlacement::AtCell(FIntPoint(1, 0)), 0, true, &Moves);
			TestErrorIs(TEXT("Ten rounds onto 25"), Refused, EInventoryError::CannotStack);
			TestEqual(TEXT("Still ten"), Registry->FindItem(Ammo)->Count, 10);
			TestEqual(TEXT("Still 25"), Registry->FindItem(MoreAmmo)->Count, 25);
			TestItemAt(TEXT("Ammo, not moved"), Ammo, Area, FIntPoint(0, 0));
			TestItemAt(TEXT("More ammo, not moved"), MoreAmmo, Area, FIntPoint(1, 0));
			TestItemAt(TEXT("Stone, not moved"), Stone, Area, FIntPoint(2, 0));
			TestMovesAre(TEXT("Nothing reported"), Moves, Area, {});

			// Five fit: they join the stack.
			const EInventoryError Joined = Registry->MoveItemMakingRoom(Ammo, Area, FInventoryPlacement::AtCell(FIntPoint(1, 0)), 5, true, &Moves);
			TestErrorIs(TEXT("Five rounds onto 25"), Joined, EInventoryError::None);
			TestEqual(TEXT("Five left"), Registry->FindItem(Ammo)->Count, 5);
			TestEqual(TEXT("A full stack"), Registry->FindItem(MoreAmmo)->Count, 30);
			TestItemAt(TEXT("Ammo, not moved"), Ammo, Area, FIntPoint(0, 0));
			TestItemAt(TEXT("More ammo, not moved"), MoreAmmo, Area, FIntPoint(1, 0));
			TestItemAt(TEXT("Stone, not moved"), Stone, Area, FIntPoint(2, 0));
			TestMovesAre(TEXT("Nothing moved aside"), Moves, Area, {});
		});

		It("gives the same moves in a dry run as for real, and broadcasts once", [this]()
		{
			const FClipItems Clip = MakeClipItems();
			const FInventoryPlacement Landing = FInventoryPlacement::AtCell(FIntPoint(2, 0), true);
			int32 Broadcasts = 0;
			const FDelegateHandle Listener = Registry->OnChanged.AddLambda([&Broadcasts](const FInventoryChangeSet&) { ++Broadcasts; });

			TArray<FInventoryItemMove> Planned;
			const EInventoryError Preview = Registry->DryRun([&]()
			{
				return Registry->MoveItemMakingRoom(Clip.Cutters, Clip.Area, Landing, 0, false, &Planned);
			});
			TestErrorIs(TEXT("The dry run"), Preview, EInventoryError::None);
			TestClipLayout(Clip, FIntPoint(0, 0), FIntPoint(2, 0), FIntPoint(3, 0), FIntPoint(0, 1), FIntPoint(1, 1));
			TestEqual(TEXT("Nobody heard about the dry run"), Broadcasts, 0);
			TestMovesAre(TEXT("The dry run's moves"), Planned, Clip.Area, { { Clip.Card, FIntPoint(0, 0) }, { Clip.Tape, FIntPoint(1, 0) } });

			TArray<FInventoryItemMove> Made;
			const EInventoryError Error = Registry->MoveItemMakingRoom(Clip.Cutters, Clip.Area, Landing, 0, false, &Made);
			TestErrorIs(TEXT("The real move"), Error, EInventoryError::None);
			TestEqual(TEXT("One broadcast"), Broadcasts, 1);
			TestClipLayout(Clip, FIntPoint(2, 0), FIntPoint(0, 0), FIntPoint(1, 0), FIntPoint(0, 1), FIntPoint(1, 1));

			bool bSame = Planned.Num() == Made.Num();
			for (int32 Index = 0; bSame && Index < Made.Num(); ++Index)
			{
				bSame = Planned[Index].Item == Made[Index].Item && Planned[Index].Container == Made[Index].Container
					&& Planned[Index].Placement == Made[Index].Placement && Registry->GetItemPlacement(Made[Index].Item) == Made[Index].Placement;
			}
			TestTrue(TEXT("The same moves, each item where they say"), bSame);

			Registry->OnChanged.Remove(Listener);
		});

		It("moves items aside inside the target only, for an item from another container", [this]()
		{
			const FInventoryContainerHandle Area = Registry->CreateContainer(Data->Grid4x2, FGameplayTag(), nullptr);
			const FInventoryItemHandle Knife = AddTestItem(*Registry, Data->Knife, Area, 1, FInventoryPlacement::AtCell(FIntPoint(0, 0), true));
			const FInventoryItemHandle Stone = AddTestItem(*Registry, Data->Stone, Grid, 1, FInventoryPlacement::AtCell(FIntPoint(0, 0)));

			// The stone leaves no cells in the grid it's aimed at, so nothing can move aside without Anywhere In Grid.
			TArray<FInventoryItemMove> Moves;
			const EInventoryError Refused = Registry->MoveItemMakingRoom(Stone, Area, FInventoryPlacement::AtCell(FIntPoint(0, 0)), 0, false, &Moves);
			TestErrorIs(TEXT("Without Anywhere In Grid"), Refused, EInventoryError::Occupied);
			TestItemAt(TEXT("Stone, not moved"), Stone, Grid, FIntPoint(0, 0));
			TestItemAt(TEXT("Knife, not moved"), Knife, Area, FIntPoint(0, 0), true);
			TestMovesAre(TEXT("Nothing reported"), Moves, Area, {});

			// With it, the knife refits in its own grid, never in the grid the stone came from.
			const EInventoryError Error = Registry->MoveItemMakingRoom(Stone, Area, FInventoryPlacement::AtCell(FIntPoint(0, 0)), 0, true, &Moves);
			TestErrorIs(TEXT("With Anywhere In Grid"), Error, EInventoryError::None);
			TestItemAt(TEXT("Stone, in the other grid"), Stone, Area, FIntPoint(0, 0));
			TestItemAt(TEXT("Knife, on the nearest free spot in its grid"), Knife, Area, FIntPoint(1, 0), true);
			TestFalse(TEXT("Nothing where the stone was"), Registry->GetItemAt(Grid, FInventoryPlacement::AtCell(FIntPoint(0, 0))).IsSet());
			TestMovesAre(TEXT("The knife moved inside its grid"), Moves, Area, { { Knife, FIntPoint(1, 0) } });
		});

		It("moves a backpack aside with its contents and handles", [this]()
		{
			const FInventoryContainerHandle Area = Registry->CreateContainer(Data->Grid4x2, FGameplayTag(), nullptr);
			const FInventoryItemHandle Moved = AddTestItem(*Registry, Data->Backpack, Area, 1, FInventoryPlacement::AtCell(FIntPoint(0, 0)));
			const FInventoryItemHandle InTheWay = AddTestItem(*Registry, Data->Backpack, Area, 1, FInventoryPlacement::AtCell(FIntPoint(2, 0)));
			const FInventoryContainerHandle Storage = Registry->FindItemContainer(InTheWay, Container_Main);
			const FInventoryItemHandle Stone = AddTestItem(*Registry, Data->Stone, Storage, 1, FInventoryPlacement::AtCell(FIntPoint(1, 1)));

			TArray<FInventoryItemMove> Moves;
			const EInventoryError Error = Registry->MoveItemMakingRoom(Moved, Area, FInventoryPlacement::AtCell(FIntPoint(2, 0)), 0, false, &Moves);
			TestErrorIs(TEXT("One backpack onto the other"), Error, EInventoryError::None);
			TestItemAt(TEXT("Backpack moved"), Moved, Area, FIntPoint(2, 0));
			TestItemAt(TEXT("Backpack moved aside"), InTheWay, Area, FIntPoint(0, 0));
			TestTrue(TEXT("Its storage kept"), Storage.IsSet() && Registry->IsValid(Storage) && Registry->FindItemContainer(InTheWay, Container_Main) == Storage);
			TestItemAt(TEXT("Stone, still inside it"), Stone, Storage, FIntPoint(1, 1));
			TestMovesAre(TEXT("The backpack in the way to where the other was"), Moves, Area, { { InTheWay, FIntPoint(0, 0) } });
		});

		It("rearranges inside a carried container for an owner over its carry limit", [this]()
		{
			UInventoryItemDefinition* Brick = Data->Make<UInventoryItemDefinition>();
			Brick->TagValues.Emplace(Stat_Weight, 2.0f);
			UInventoryItemDefinition* Plank = Data->Make<UInventoryItemDefinition>();
			Plank->Size = FIntPoint(2, 1);
			Plank->TagValues.Emplace(Stat_Weight, 2.0f);

			const FInventoryContainerHandle Carried = Registry->CreateContainer(Data->Grid4x2, FGameplayTag(), nullptr);
			const FInventoryItemHandle PlankItem = AddTestItem(*Registry, Plank, Carried, 1, FInventoryPlacement::AtCell(FIntPoint(0, 0)));
			const FInventoryItemHandle FirstBrick = AddTestItem(*Registry, Brick, Carried, 1, FInventoryPlacement::AtCell(FIntPoint(2, 0)));
			const FInventoryItemHandle SecondBrick = AddTestItem(*Registry, Brick, Carried, 1, FInventoryPlacement::AtCell(FIntPoint(3, 0)));
			const FInventoryItemHandle LooseBrick = AddTestItem(*Registry, Brick, Grid, 1, FInventoryPlacement::AtCell(FIntPoint(0, 0)));

			// An entry check like an Inventory Component's carry limit, lowered to 1 below the 6 carried: moving things around inside what it
			// holds weighs nothing more, and anything coming in is too heavy. The plank and the bricks would each be too heavy weighed again.
			Registry->CanEnterHook = [Carried](const FInventoryRegistry& InRegistry, const FInventoryItemRecord& Item, FInventoryContainerHandle Container) -> EInventoryError
			{
				const bool bAlreadyCarried = Item.Container.IsSet() && InRegistry.GetRootContainer(Item.Container) == Carried;
				if (InRegistry.GetRootContainer(Container) != Carried || bAlreadyCarried)
				{
					return EInventoryError::None;
				}
				const float Total = InRegistry.GetTotalTagValue(MakeArrayView(&Carried, 1), Stat_Weight, true);
				return Total + InRegistry.GetCarriedValue(Item, Stat_Weight) > 1.0f ? EInventoryError::OverCarryLimit : EInventoryError::None;
			};

			TArray<FInventoryItemMove> Moves;
			const EInventoryError Error = Registry->MoveItemMakingRoom(PlankItem, Carried, FInventoryPlacement::AtCell(FIntPoint(2, 0)), 0, false, &Moves);
			TestErrorIs(TEXT("The plank onto the bricks"), Error, EInventoryError::None);
			TestItemAt(TEXT("Plank"), PlankItem, Carried, FIntPoint(2, 0));
			TestItemAt(TEXT("First brick"), FirstBrick, Carried, FIntPoint(0, 0));
			TestItemAt(TEXT("Second brick"), SecondBrick, Carried, FIntPoint(1, 0));
			TestMovesAre(TEXT("The bricks where the plank was"), Moves, Carried, { { FirstBrick, FIntPoint(0, 0) }, { SecondBrick, FIntPoint(1, 0) } });

			// A brick from elsewhere is still too heavy, even where room could be made for it.
			const EInventoryError TooHeavy = Registry->MoveItemMakingRoom(LooseBrick, Carried, FInventoryPlacement::AtCell(FIntPoint(0, 0)), 0, true, &Moves);
			TestErrorIs(TEXT("A brick from outside"), TooHeavy, EInventoryError::OverCarryLimit);
			TestItemAt(TEXT("That brick, not moved"), LooseBrick, Grid, FIntPoint(0, 0));
			TestItemAt(TEXT("First brick, not moved"), FirstBrick, Carried, FIntPoint(0, 0));
			TestMovesAre(TEXT("Nothing reported"), Moves, Carried, {});

			Registry->CanEnterHook = nullptr;
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
