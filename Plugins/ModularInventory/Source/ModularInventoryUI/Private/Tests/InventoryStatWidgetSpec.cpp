#include "Widgets/InventoryStatWidget.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Blueprint/WidgetTree.h"
#include "Components/TextBlock.h"
#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UnrealType.h"

#include "Data/InventoryContainerLayout.h"
#include "Data/InventoryItemDefinition.h"
#include "Data/InventoryStackRules.h"
#include "InventorySubsystem.h"

BEGIN_DEFINE_SPEC(FInventoryStatWidgetSpec, "ModularInventory.StatWidget", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FTestWorldWrapper> World;
	UInventorySubsystem* Inventory = nullptr;
	FInventoryContainerHandle Bag;

	/** Up to 30 in a stack. */
	TStrongObjectPtr<UInventoryItemDefinition> Bullets;

	TStrongObjectPtr<UInventoryStatWidget> StatWidget;
	TSharedPtr<SWidget> Screen;
	UTextBlock* ValueText = nullptr;

	/** The color its designer gave Value Text. */
	const FSlateColor Placed = FLinearColor(0.1f, 0.2f, 0.3f);

	FInventoryItemHandle AddBullets(int32 Count)
	{
		TArray<FInventoryItemHandle> Added;
		EInventoryError Error = EInventoryError::None;
		Inventory->AddItem(FInventoryItemSpec(Bullets.Get(), Count), Bag, /*bAllowPartial*/ false, Added, Error);
		TestTrue(TEXT("The bullets fit"), Error == EInventoryError::None && !Added.IsEmpty());
		return Added.IsEmpty() ? FInventoryItemHandle() : Added.Last();
	}

	/** Puts the stat widget on the screen, where it follows the stack. */
	void Show(FInventoryItemHandle Stack)
	{
		StatWidget->Initialize();
		Screen = StatWidget->TakeWidget();
		StatWidget->SetItem(Stack);
	}

	/** What the stat widget says, and the color it says it in. */
	void TestSays(const TCHAR* When, const TCHAR* Words, const FSlateColor& Color)
	{
		TestEqual(FString::Printf(TEXT("%s, what it says"), When), ValueText->GetText().ToString(), Words);
		TestTrue(FString::Printf(TEXT("%s, its color is the one expected"), When), ValueText->GetColorAndOpacity() == Color);
	}
END_DEFINE_SPEC(FInventoryStatWidgetSpec)

void FInventoryStatWidgetSpec::Define()
{
	BeforeEach([this]()
	{
		World = MakeUnique<FTestWorldWrapper>();
		if (!TestTrue(TEXT("The test has a world"), World->CreateTestWorld(EWorldType::Game) && World->BeginPlayInTestWorld()))
		{
			return;
		}
		Inventory = UInventorySubsystem::Get(World->GetTestWorld());

		UInventoryContainerLayout* Layout = NewObject<UInventoryContainerLayout>(World->GetTestWorld());
		Layout->Type = EInventoryContainerType::List;
		Bag = Inventory->CreateContainer(Layout, FGameplayTag(), nullptr);

		Bullets.Reset(NewObject<UInventoryItemDefinition>());
		Bullets->StackRules = NewObject<UInventoryStackRules>(Bullets.Get());
		Bullets->StackRules->MaxStackSize = 30;

		{
			// The class is only meant for a Blueprint to be made of it, so it's abstract.
			FScopedAllowAbstractClassAllocation AllowAbstract;
			StatWidget.Reset(NewObject<UInventoryStatWidget>(World->GetTestWorld()));
		}
		StatWidget->WidgetTree = NewObject<UWidgetTree>(StatWidget.Get());
		ValueText = NewObject<UTextBlock>(StatWidget->WidgetTree);
		ValueText->SetColorAndOpacity(Placed);
		StatWidget->WidgetTree->RootWidget = ValueText;
		FindFProperty<FObjectProperty>(UInventoryStatWidget::StaticClass(), TEXT("ValueText"))->SetObjectPropertyValue_InContainer(StatWidget.Get(), ValueText);
	});

	AfterEach([this]()
	{
		// The widget holds on to the world, so it goes first.
		Screen.Reset();
		StatWidget.Reset();
		ValueText = nullptr;
		Bullets.Reset();
		Inventory = nullptr;
		World->DestroyTestWorld(true);
		World->ForwardErrorMessages(this);
		World.Reset();
	});

	Describe("A stack's count", [this]()
	{
		BeforeEach([this]()
		{
			// Just the count, although it knows what's full.
			FInventoryStatDisplay Count;
			Count.Source = EInventoryValueSource::StackCount;
			Count.Format = INVTEXT("{Value}");
			Count.bShowMax = true;
			Count.bTintByFullness = true;
			Count.Colors.Full = FLinearColor::Green;
			Count.Colors.Partly = FLinearColor::White;
			FindFProperty<FArrayProperty>(UInventoryStatWidget::StaticClass(), TEXT("Stats"))->ContainerPtrToValuePtr<TArray<FInventoryStatDisplay>>(StatWidget.Get())->Add(Count);
		});

		It("has the color of a full one only while the stack is full", [this]()
		{
			const FInventoryItemHandle Stack = AddBullets(29);
			Show(Stack);
			TestSays(TEXT("One short of full"), TEXT("29"), FLinearColor::White);

			AddBullets(1);
			TestSays(TEXT("Full"), TEXT("30"), FLinearColor::Green);

			Inventory->RemoveItem(Stack, 1);
			TestSays(TEXT("One used"), TEXT("29"), FLinearColor::White);
		});

		It("is full at what the stack holds where it is", [this]()
		{
			// As an upgrade for more ammo in a stack does.
			EInventoryError Error = EInventoryError::None;
			Inventory->AddStackBonus(Bag, FInventoryItemQuery(), 10, Error);
			TestTrue(TEXT("The bag takes the bonus"), Error == EInventoryError::None);

			const FInventoryItemHandle Stack = AddBullets(30);
			Show(Stack);
			TestSays(TEXT("30 of 40"), TEXT("30"), FLinearColor::White);

			AddBullets(10);
			TestSays(TEXT("40 of 40"), TEXT("40"), FLinearColor::Green);
		});

		It("keeps the designer's color without Tint By Fullness", [this]()
		{
			(*FindFProperty<FArrayProperty>(UInventoryStatWidget::StaticClass(), TEXT("Stats"))->ContainerPtrToValuePtr<TArray<FInventoryStatDisplay>>(StatWidget.Get()))[0].bTintByFullness = false;
			const FInventoryItemHandle Stack = AddBullets(30);
			Show(Stack);
			TestSays(TEXT("Full"), TEXT("30"), Placed);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
