#include "Icons/InventoryIconStudioHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

BEGIN_DEFINE_SPEC(FInventoryIconStudioSpec, "ModularInventory.Editor.Icons.Studio", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	/** Compares lists of rows by their text, such as "0, 2", so a failure says which rows it got. */
	void TestRows(const TCHAR* What, const TArray<int32>& Actual, const TArray<int32>& Expected)
	{
		auto ToText = [](const TArray<int32>& Rows)
		{
			TArray<FString> Parts;
			for (const int32 Row : Rows)
			{
				Parts.Add(FString::Printf(TEXT("%d"), Row));
			}
			return FString::Join(Parts, TEXT(", "));
		};
		TestEqual(What, ToText(Actual), ToText(Expected));
	}

	void TestState(const TCHAR* What, InventoryIconStudio::EItemState Actual, InventoryIconStudio::EItemState Expected)
	{
		TestEqual(What, static_cast<int32>(Actual), static_cast<int32>(Expected));
	}

	void TestMarker(const TCHAR* What, InventoryIconStudio::EItemMarker Actual, InventoryIconStudio::EItemMarker Expected)
	{
		TestEqual(What, static_cast<int32>(Actual), static_cast<int32>(Expected));
	}

	void TestPoint(const TCHAR* What, FIntPoint Actual, FIntPoint Expected)
	{
		TestEqual(What, FString::Printf(TEXT("%d x %d"), Actual.X, Actual.Y), FString::Printf(TEXT("%d x %d"), Expected.X, Expected.Y));
	}

	/** An item that exists and has a World Mesh, whose icon is Icon, which the studio has shown or not. */
	static InventoryIconStudio::FItemFacts MakeFacts(InventoryIconStudio::EIconKind Icon, bool bHasDraft = false, bool bMatchesSaved = true, bool bMatchesStart = true)
	{
		InventoryIconStudio::FItemFacts Facts;
		Facts.bExists = true;
		Facts.bHasMesh = true;
		Facts.Icon = Icon;
		Facts.bHasDraft = bHasDraft;
		Facts.bMatchesSaved = bMatchesSaved;
		Facts.bMatchesStart = bMatchesStart;
		return Facts;
	}

END_DEFINE_SPEC(FInventoryIconStudioSpec)

void FInventoryIconStudioSpec::Define()
{
	using namespace InventoryIconStudio;

	Describe("Searching the item list", [this]()
	{
		// An RPG's potion and sword, a shooter's ammo and a farming game's watering can.
		const TArray<FString> Names = { TEXT("DA_Potion_Small"), TEXT("DA_Sword_Long"), TEXT("DA_Rifle_Ammo"), TEXT("DA_Watering_Can") };

		It("splits what's typed into lower-case words", [this]()
		{
			const TArray<FString> Words = SplitWords(TEXT("  Sword   LONG "));
			TestEqual(TEXT("Words"), Words.Num(), 2);
			TestEqual(TEXT("First word"), Words.IsValidIndex(0) ? Words[0] : FString(), FString(TEXT("sword")));
			TestEqual(TEXT("Second word"), Words.IsValidIndex(1) ? Words[1] : FString(), FString(TEXT("long")));
			TestEqual(TEXT("Words in spaces only"), SplitWords(TEXT("   ")).Num(), 0);
		});

		It("shows every item while nothing is typed", [this, Names]()
		{
			const TArray<FString> NoWords;
			const TArray<bool> EveryItem;
			TestRows(TEXT("Shown"), FilterNames(Names, NoWords, EveryItem), { 0, 1, 2, 3 });
		});

		It("shows the items with every word, in any order, ignoring case", [this, Names]()
		{
			const TArray<bool> EveryItem;
			TestRows(TEXT("One word"), FilterNames(Names, SplitWords(TEXT("CAN")), EveryItem), { 3 });
			TestRows(TEXT("Two words, either order"), FilterNames(Names, SplitWords(TEXT("long sword")), EveryItem), { 1 });
			TestRows(TEXT("Words no one item has"), FilterNames(Names, SplitWords(TEXT("ammo potion")), EveryItem), {});
			TestRows(TEXT("Parts of words"), FilterNames(Names, SplitWords(TEXT("da_ wat")), EveryItem), { 3 });
		});

		It("shows only the opened items while the studio is opened on several", [this, Names]()
		{
			const TArray<FString> NoWords;
			const TArray<bool> Opened = { true, false, true, false };
			TestRows(TEXT("Opened only"), FilterNames(Names, NoWords, Opened), { 0, 2 });
			TestRows(TEXT("Opened and searched"), FilterNames(Names, SplitWords(TEXT("rifle")), Opened), { 2 });
			TestRows(TEXT("Searched for one that isn't opened"), FilterNames(Names, SplitWords(TEXT("sword")), Opened), {});
		});

		It("orders items by name ignoring case, then by path", [this]()
		{
			TestTrue(TEXT("apple before Banana"), IsBefore(TEXT("apple"), TEXT("/Game/B/apple"), TEXT("Banana"), TEXT("/Game/A/Banana")));
			TestFalse(TEXT("Banana not before apple"), IsBefore(TEXT("Banana"), TEXT("/Game/A/Banana"), TEXT("apple"), TEXT("/Game/B/apple")));
			TestTrue(TEXT("Names that differ in case only: the path decides"), IsBefore(TEXT("Key"), TEXT("/Game/A/Key"), TEXT("key"), TEXT("/Game/B/key")));
			TestFalse(TEXT("Not before itself"), IsBefore(TEXT("Key"), TEXT("/Game/A/Key"), TEXT("Key"), TEXT("/Game/A/Key")));
		});
	});

	Describe("Stepping through the list", [this]()
	{
		It("goes round past either end when it wraps", [this]()
		{
			TestEqual(TEXT("Next after the last"), StepIndex(4, 5, 1, true), 0);
			TestEqual(TEXT("Previous before the first"), StepIndex(0, 5, -1, true), 4);
			TestEqual(TEXT("Next in the middle"), StepIndex(2, 5, 1, true), 3);
			TestEqual(TEXT("Back past the start more than once"), StepIndex(1, 5, -7, true), 4);
		});

		It("stops at either end when it doesn't wrap", [this]()
		{
			TestEqual(TEXT("Down from the last"), StepIndex(4, 5, 1, false), 4);
			TestEqual(TEXT("Up from the first"), StepIndex(0, 5, -1, false), 0);
			TestEqual(TEXT("A page down near the end"), StepIndex(2, 5, 10, false), 4);
		});

		It("stays on a list's only item", [this]()
		{
			TestEqual(TEXT("Wrapping"), StepIndex(0, 1, 1, true), 0);
			TestEqual(TEXT("Not wrapping"), StepIndex(0, 1, -1, false), 0);
		});

		It("goes nowhere in an empty list", [this]()
		{
			TestEqual(TEXT("Empty"), StepIndex(INDEX_NONE, 0, 1, true), static_cast<int32>(INDEX_NONE));
		});

		It("starts from the first item when the item shown isn't in the list", [this]()
		{
			TestEqual(TEXT("Forward"), StepIndex(INDEX_NONE, 5, 1, true), 0);
			TestEqual(TEXT("Back"), StepIndex(INDEX_NONE, 5, -1, false), 0);
		});
	});

	Describe("An item's state", [this]()
	{
		It("is gone when the item no longer exists, whatever else is known", [this]()
		{
			FItemFacts Facts = MakeFacts(EIconKind::Generated, true, false);
			Facts.bExists = false;
			TestState(TEXT("State"), GetItemState(Facts), EItemState::Gone);
		});

		It("has no mesh before anything about its icon counts", [this]()
		{
			FItemFacts Facts = MakeFacts(EIconKind::None, true, false, false);
			Facts.bHasMesh = false;
			TestState(TEXT("State"), GetItemState(Facts), EItemState::NoMesh);
			TestMarker(TEXT("Marker without an icon"), GetItemMarker(EItemState::NoMesh, EIconKind::None), EItemMarker::NoIcon);
			TestMarker(TEXT("Marker with a generated icon"), GetItemMarker(EItemState::NoMesh, EIconKind::Generated), EItemMarker::None);
		});

		It("is unknown while its icon loads", [this]()
		{
			TestState(TEXT("State"), GetItemState(MakeFacts(EIconKind::Unknown, true, false, false)), EItemState::Unknown);
			TestMarker(TEXT("Marker"), GetItemMarker(EItemState::Unknown, EIconKind::Unknown), EItemMarker::None);
		});

		It("is up to date when its generated icon has the studio's settings, or the studio hasn't shown it", [this]()
		{
			TestState(TEXT("Not shown"), GetItemState(MakeFacts(EIconKind::Generated)), EItemState::UpToDate);
			TestState(TEXT("Shown, unchanged"), GetItemState(MakeFacts(EIconKind::Generated, true, true)), EItemState::UpToDate);
			TestMarker(TEXT("Marker"), GetItemMarker(EItemState::UpToDate, EIconKind::Generated), EItemMarker::None);
		});

		It("has changes when the studio's settings differ from its generated icon's", [this]()
		{
			TestState(TEXT("State"), GetItemState(MakeFacts(EIconKind::Generated, true, false)), EItemState::Changed);
			TestMarker(TEXT("Marker"), GetItemMarker(EItemState::Changed, EIconKind::Generated), EItemMarker::Changed);
		});

		It("compares a generated icon with the settings it was made with, not those the studio started with", [this]()
		{
			TestState(TEXT("Back to the saved settings"), GetItemState(MakeFacts(EIconKind::Generated, true, true, false)), EItemState::UpToDate);
		});

		It("isn't generated yet without an icon, until its settings change", [this]()
		{
			TestState(TEXT("Not shown"), GetItemState(MakeFacts(EIconKind::None)), EItemState::NotGenerated);
			TestState(TEXT("Shown, unchanged"), GetItemState(MakeFacts(EIconKind::None, true, false, true)), EItemState::NotGenerated);
			TestMarker(TEXT("Marker"), GetItemMarker(EItemState::NotGenerated, EIconKind::None), EItemMarker::NoIcon);
			TestState(TEXT("Changed"), GetItemState(MakeFacts(EIconKind::None, true, false, false)), EItemState::Changed);
			TestMarker(TEXT("Changed marker"), GetItemMarker(EItemState::Changed, EIconKind::None), EItemMarker::Changed);
		});

		It("keeps a hand-made icon until its settings change", [this]()
		{
			TestState(TEXT("Not shown"), GetItemState(MakeFacts(EIconKind::HandMade)), EItemState::HandMade);
			TestMarker(TEXT("Marker"), GetItemMarker(EItemState::HandMade, EIconKind::HandMade), EItemMarker::None);
			TestState(TEXT("Changed"), GetItemState(MakeFacts(EIconKind::HandMade, true, false, false)), EItemState::Changed);
		});
	});

	Describe("Comparing two icons", [this]()
	{
		It("makes room for the larger icon each way", [this]()
		{
			// An RPG's potion beside a sword, a shooter's rifle beside a tall launcher, and two items of one size.
			TestPoint(TEXT("1 x 1 with 2 x 1"), GetCompareFitCells(FIntPoint(1, 1), FIntPoint(2, 1)), FIntPoint(2, 1));
			TestPoint(TEXT("3 x 1 with 1 x 3"), GetCompareFitCells(FIntPoint(3, 1), FIntPoint(1, 3)), FIntPoint(3, 3));
			TestPoint(TEXT("2 x 2 with 2 x 2"), GetCompareFitCells(FIntPoint(2, 2), FIntPoint(2, 2)), FIntPoint(2, 2));
		});

		It("draws a cell the same size on both sides", [this]()
		{
			const FVector2D Area(400.0, 300.0);
			const FIntPoint Fit = GetCompareFitCells(FIntPoint(1, 1), FIntPoint(2, 1));
			FVector2D SmallPosition;
			FVector2D SmallSize;
			FVector2D LargePosition;
			FVector2D LargeSize;
			TestTrue(TEXT("The 1 x 1 fits"), GetCellRect(Area, FIntPoint(1, 1), Fit, SmallPosition, SmallSize));
			TestTrue(TEXT("The 2 x 1 fits"), GetCellRect(Area, FIntPoint(2, 1), Fit, LargePosition, LargeSize));
			TestEqual(TEXT("1 x 1 width"), SmallSize.X, 200.0);
			TestEqual(TEXT("1 x 1 height"), SmallSize.Y, 200.0);
			TestEqual(TEXT("2 x 1 width"), LargeSize.X, 400.0);
			TestEqual(TEXT("2 x 1 height"), LargeSize.Y, 200.0);
			TestEqual(TEXT("1 x 1 centered across"), SmallPosition.X, 100.0);
			TestEqual(TEXT("1 x 1 centered down"), SmallPosition.Y, 50.0);
		});

		It("draws an icon as large as it fits when there's nothing to make room for", [this]()
		{
			FVector2D Position;
			FVector2D Size;
			TestTrue(TEXT("Fits"), GetCellRect(FVector2D(300.0, 300.0), FIntPoint(1, 3), FIntPoint::ZeroValue, Position, Size));
			TestEqual(TEXT("Width"), Size.X, 100.0);
			TestEqual(TEXT("Height"), Size.Y, 300.0);
			TestFalse(TEXT("No room"), GetCellRect(FVector2D(0.0, 300.0), FIntPoint(1, 1), FIntPoint(1, 1), Position, Size));
			TestFalse(TEXT("No cells"), GetCellRect(FVector2D(300.0, 300.0), FIntPoint::ZeroValue, FIntPoint(1, 1), Position, Size));
		});

		It("puts one item on a grid with an empty cell all round", [this]()
		{
			const FGridLayout Layout = MakeItemGrid(FIntPoint(2, 1));
			TestPoint(TEXT("Grid"), Layout.GridSize, FIntPoint(4, 3));
			TestPoint(TEXT("Item"), Layout.ItemCell, FIntPoint(1, 1));
			TestPoint(TEXT("No reference"), Layout.ReferenceCell, FIntPoint(INDEX_NONE, INDEX_NONE));
		});

		It("puts the reference, an empty cell, then the item, with an empty cell all round", [this]()
		{
			const FGridLayout PotionAndSword = MakeCompareGrid(FIntPoint(1, 1), FIntPoint(2, 1));
			TestPoint(TEXT("1 x 1 + 2 x 1 grid"), PotionAndSword.GridSize, FIntPoint(6, 3));
			TestPoint(TEXT("1 x 1 + 2 x 1 reference"), PotionAndSword.ReferenceCell, FIntPoint(1, 1));
			TestPoint(TEXT("1 x 1 + 2 x 1 item"), PotionAndSword.ItemCell, FIntPoint(3, 1));

			const FGridLayout RifleAndAmmo = MakeCompareGrid(FIntPoint(3, 1), FIntPoint(1, 1));
			TestPoint(TEXT("3 x 1 + 1 x 1 grid"), RifleAndAmmo.GridSize, FIntPoint(7, 3));
			TestPoint(TEXT("3 x 1 + 1 x 1 item"), RifleAndAmmo.ItemCell, FIntPoint(5, 1));

			const FGridLayout CanAndRake = MakeCompareGrid(FIntPoint(2, 2), FIntPoint(1, 3));
			TestPoint(TEXT("2 x 2 + 1 x 3 grid"), CanAndRake.GridSize, FIntPoint(6, 5));
			TestPoint(TEXT("2 x 2 + 1 x 3 item"), CanAndRake.ItemCell, FIntPoint(4, 1));
		});
	});
}

#endif
