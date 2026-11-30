#include "InventoryWidgetHelpers.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

BEGIN_DEFINE_SPEC(FInventoryUISpec, "ModularInventory.UI", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	/** Compares cells by their text, so a failure says which cell it got. */
	void TestCell(const TCHAR* What, const FIntPoint& Actual, const FIntPoint& Expected)
	{
		TestEqual(What, Actual.ToString(), Expected.ToString());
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

	Describe("The mouse taking over from the keyboard", [this]()
	{
		It("waits until the cursor has moved two pixels", [this]()
		{
			const FVector2D Aimed(100.0, 100.0);
			TestFalse(TEXT("Still"), InventoryWidgets::HasMouseMoved(Aimed, Aimed));
			TestFalse(TEXT("One pixel"), InventoryWidgets::HasMouseMoved(Aimed, FVector2D(101.0, 100.0)));
			TestFalse(TEXT("One pixel each way"), InventoryWidgets::HasMouseMoved(Aimed, FVector2D(101.0, 101.0)));
			TestTrue(TEXT("Two pixels"), InventoryWidgets::HasMouseMoved(Aimed, FVector2D(100.0, 102.0)));
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
