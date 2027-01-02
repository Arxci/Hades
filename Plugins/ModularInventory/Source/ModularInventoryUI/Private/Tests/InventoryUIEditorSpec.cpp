#include "Tests/ModularUITestBlueprint.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "GameplayTagContainer.h"
#include "Widgets/CommonActivatableWidgetContainer.h"

#include "Tests/InventoryUITestPlayer.h"
#include "Tests/InventoryUITestTypes.h"
#include "Widgets/InventoryCellWidget.h"
#include "Widgets/InventoryGridWidget.h"
#include "Widgets/InventoryItemDetailsWidget.h"
#include "Widgets/InventoryListWidget.h"
#include "Widgets/InventoryRecipeMenuWidget.h"
#include "Widgets/InventoryScreenWidget.h"
#include "Widgets/InventoryShortcutButton.h"
#include "Widgets/InventoryShortcutMenuWidget.h"
#include "Widgets/InventoryShortcutWidget.h"
#include "Widgets/InventorySlotWidget.h"
#include "Widgets/InventoryStatWidget.h"
#include "Widgets/ModularButton.h"

BEGIN_DEFINE_SPEC(FInventoryUIEditorSpec, "ModularInventory.Editor", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	using FBlueprint = FModularUITestBlueprint;
	using ESays = FModularUITestBlueprint::ESays;
END_DEFINE_SPEC(FInventoryUIEditorSpec)

void FInventoryUIEditorSpec::Define()
{
	Describe("Class Defaults", [this]()
	{
		It("only name groups that have a setting in them", [this]()
		{
			TestEqual(TEXT("The ones that don't"), FString::Join(FindModularUITestGroupsWithoutSettings(TEXT("/Script/ModularInventoryUI")), TEXT(", ")), FString());
		});

		It("start with what a widget adds itself", [this]()
		{
			const UClass* First[] =
			{
				UInventoryCellWidget::StaticClass(), UInventoryGridWidget::StaticClass(), UInventoryItemDetailsWidget::StaticClass(), UInventoryItemWidget::StaticClass(),
				UInventoryListWidget::StaticClass(), UInventoryRecipeIngredientWidget::StaticClass(), UInventoryShortcutButton::StaticClass(),
				UInventoryShortcutWidget::StaticClass(), UInventoryStatWidget::StaticClass()
			};
			TestEqual(TEXT("The ones that don't"), FString::Join(FindModularUITestClassesUnderOthers(TEXT("/Script/ModularInventoryUI"), First), TEXT(", ")), FString());
		});
	});

	Describe("Compile", [this]()
	{
		It("warns of a grid, a list or a slot without a container, and not where a graph gives it one", [this]()
		{
			const TCHAR* Words = TEXT("has no Container Tag");
			const FBlueprint::FSettings Tagged = { { TEXT("ContainerTag"), TEXT("(TagName=\"Inventory.Test.Container.Main\")") } };
			UClass* Screen = UInventoryScreenWidget::StaticClass();
			for (UClass* Class : { UInventoryGridWidget::StaticClass(), UInventoryListWidget::StaticClass(), UInventorySlotWidget::StaticClass() })
			{
				const FString Name = Class->GetName();
				const TStrongObjectPtr<UClass> Empty(FBlueprint(Class).MakeClass());
				const TStrongObjectPtr<UClass> Finding(FBlueprint(Class).Call(Class, TEXT("SetContainer")).MakeClass());
				FBlueprint(Screen).Place(Empty.Get(), TEXT("Chest")).TestSays(*this, Name, Words, ESays::Warning);
				FBlueprint(Screen).Place(Empty.Get(), TEXT("Chest"), Tagged).TestSays(*this, Name + TEXT(" with one"), Words, ESays::Nothing);
				FBlueprint(Screen).Place(Finding.Get(), TEXT("Chest")).TestSays(*this, Name + TEXT(" whose own graph gives it one"), Words, ESays::Nothing);

				// As a variable, another Blueprint can give it one, such as the chest's.
				FBlueprint(Screen).Place(Empty.Get(), TEXT("Chest")).MakeVariable(TEXT("Chest")).TestSays(*this, Name + TEXT(", a variable"), Words, ESays::Note);
				FBlueprint(Screen).Place(Empty.Get(), TEXT("Chest")).MakeVariable(TEXT("Chest")).Call(Class, TEXT("SetContainer"))
					.TestSays(*this, Name + TEXT(" that a graph gives one"), Words, ESays::Nothing);
				FBlueprint(Class).TestSays(*this, Name + TEXT("'s own Blueprint"), Words, ESays::Nothing);
			}
			const TStrongObjectPtr<UClass> Grid(FBlueprint(UInventoryGridWidget::StaticClass()).MakeClass());
			FBlueprint(Screen).Place(Grid.Get(), TEXT("MainGrid")).TestSays(*this, TEXT("The screen's own grid"), Words, ESays::Warning);
			FBlueprint(Screen).Place(UInventoryUITestListWidget::StaticClass(), TEXT("Chest")).TestSays(*this, TEXT("A list of a game's own class"), Words, ESays::Note);
		});

		It("warns of a cell without a look of its own, and of a stat that shows nowhere", [this]()
		{
			const TCHAR* NoLook = TEXT("Style is empty");
			for (UClass* Class : { UInventoryCellWidget::StaticClass(), UInventorySlotWidget::StaticClass() })
			{
				FBlueprint(Class).TestSays(*this, Class->GetName(), NoLook, ESays::Warning);
				FBlueprint(Class, {}, CLASS_Abstract).TestSays(*this, Class->GetName() + TEXT(", a base for others"), NoLook, ESays::Note);
			}
			FBlueprint(UInventoryStatWidget::StaticClass()).TestSays(*this, TEXT("A stat"), TEXT("shows nothing of a stat"), ESays::Warning);
		});

		It("warns of a grid whose items don't show which one is lit", [this]()
		{
			const TCHAR* Words = TEXT("has no widget named Highlight");
			UClass* Item = UInventoryItemWidget::StaticClass();
			const TPair<const TCHAR*, FString> Cells(TEXT("CellClass"), UInventoryCellWidget::StaticClass()->GetPathName());
			const auto TestGrid = [this, Words](const FString& What, const FBlueprint& ItemWidget, FBlueprint::FSettings Settings, ESays Expected)
			{
				const TStrongObjectPtr<UClass> ItemClass(ItemWidget.MakeClass());
				Settings.Emplace(TEXT("ItemClass"), ItemClass->GetPathName());
				FBlueprint(UInventoryGridWidget::StaticClass(), Settings).TestSays(*this, What, Words, Expected);
			};
			TestGrid(TEXT("Without Highlight"), FBlueprint(Item), { Cells }, ESays::Warning);
			TestGrid(TEXT("Without it, in a game's own class"), FBlueprint(UInventoryUITestItemWidget::StaticClass()), { Cells }, ESays::Note);
			TestGrid(TEXT("With it"), FBlueprint(Item).Place(UVerticalBox::StaticClass(), TEXT("Highlight")), { Cells }, ESays::Nothing);
			TestGrid(TEXT("With a graph that shows it"), FBlueprint(Item).Use(TEXT("OnHighlightChanged")), { Cells }, ESays::Nothing);
			TestGrid(TEXT("Without cells, where nothing is lit"), FBlueprint(Item), {}, ESays::Nothing);
		});

		It("warns of a list without entries", [this]()
		{
			const TCHAR* Words = TEXT("has no Entry Class");
			UClass* List = UInventoryListWidget::StaticClass();
			FBlueprint(List).TestSays(*this, TEXT("Without a class"), Words, ESays::Warning);
			FBlueprint(List, { { TEXT("EntryClass"), UInventorySlotWidget::StaticClass()->GetPathName() } }).TestSays(*this, TEXT("With one"), Words, ESays::Nothing);
		});

		It("warns of an item menu with nothing to pick, and not of one that lists something else", [this]()
		{
			const TCHAR* Words = TEXT("The menu has no actions");
			UClass* Menu = UInventoryItemMenuWidget::StaticClass();
			UClass* Button = UModularButton::StaticClass();
			FBlueprint(Menu).TestSays(*this, TEXT("Empty"), Words, ESays::Warning);
			FBlueprint(Menu).Place(UVerticalBox::StaticClass(), TEXT("PromptPanel")).Place(Button, TEXT("ConfirmButton"), {}, TEXT("PromptPanel"))
				.TestSays(*this, TEXT("With only a question's button"), Words, ESays::Warning);
			FBlueprint(Menu).Place(Button, TEXT("UseButton")).TestSays(*this, TEXT("With a button that does nothing"), Words, ESays::Warning);
			FBlueprint(Menu).Place(Button, TEXT("Close")).Hear(TEXT("Close")).TestSays(*this, TEXT("With one that a graph hears"), Words, ESays::Nothing);
			FBlueprint(Menu, { { TEXT("EntryButtonClass"), UInventoryUITestActionButton::StaticClass()->GetPathName() } })
				.TestSays(*this, TEXT("With a class for the entries that a graph adds"), Words, ESays::Nothing);
			FBlueprint(UInventoryShortcutMenuWidget::StaticClass()).TestSays(*this, TEXT("A menu of shortcut slots"), Words, ESays::Nothing);
			FBlueprint(UInventoryRecipeMenuWidget::StaticClass()).TestSays(*this, TEXT("A menu of recipes"), Words, ESays::Nothing);
		});

		It("warns of an item menu that has nowhere to open, and notes that there's none", [this]()
		{
			const TCHAR* Nowhere = TEXT("has nowhere to open");
			const TCHAR* NoMenu = TEXT("Item Menu Class is empty");
			UClass* Screen = UInventoryScreenWidget::StaticClass();
			const TPair<const TCHAR*, FString> Menu(TEXT("ItemMenuClass"), UInventoryItemMenuWidget::StaticClass()->GetPathName());
			FBlueprint(Screen, { Menu }).TestSays(*this, TEXT("With a menu"), Nowhere, ESays::Warning);
			FBlueprint(Screen, { Menu, { TEXT("ItemMenuLayer"), TEXT("(TagName=\"UI.Layer.Modal\")") } }).TestSays(*this, TEXT("With a layer for it"), Nowhere, ESays::Nothing);
			FBlueprint(Screen, { Menu }).Place(UCommonActivatableWidgetStack::StaticClass(), TEXT("ItemMenuStack"))
				.TestSays(*this, TEXT("With a stack for it"), Nowhere, ESays::Nothing);
			FBlueprint(Screen).Call(Screen, TEXT("OpenItemMenu")).TestSays(*this, TEXT("With a graph that opens one"), Nowhere, ESays::Warning);

			FBlueprint(Screen).TestSays(*this, TEXT("Without a menu"), NoMenu, ESays::Note);
			FBlueprint(Screen, { Menu }).TestSays(*this, TEXT("With a menu"), NoMenu, ESays::Nothing);
			FBlueprint(Screen).Use(TEXT("OnItemMenuRequested")).TestSays(*this, TEXT("With a graph that opens one of its own"), NoMenu, ESays::Nothing);
			FBlueprint(Screen, { { TEXT("InteractionStyle"), TEXT("(LeftClick=None,RightClick=None,Accept=None,DoubleClick=None,LongPress=None)") } })
				.TestSays(*this, TEXT("Where nothing asks for one"), NoMenu, ESays::Nothing);
		});

		It("warns of a recipe menu that lists nothing", [this]()
		{
			const TCHAR* NoPanel = TEXT("no panel named RecipePanel");
			const TCHAR* NoClass = TEXT("Recipe Entry Class is empty");
			UClass* Menu = UInventoryRecipeMenuWidget::StaticClass();
			FBlueprint(Menu).TestSays(*this, TEXT("Empty"), NoPanel, ESays::Warning);
			FBlueprint(Menu).TestSays(*this, TEXT("Empty"), NoClass, ESays::Warning);
			FBlueprint(Menu).Place(UVerticalBox::StaticClass(), TEXT("RecipePanel")).TestSays(*this, TEXT("With a panel"), NoPanel, ESays::Nothing);
			FBlueprint(Menu, { { TEXT("RecipeEntryClass"), UInventoryUITestRecipeEntry::StaticClass()->GetPathName() } }).TestSays(*this, TEXT("With a class"), NoClass, ESays::Nothing);
		});
	});

	Describe("The log", [this]()
	{
		It("names a grid, a list or a slot whose container the player doesn't have", [this]()
		{
			for (UClass* Class : { UInventoryGridWidget::StaticClass(), UInventoryListWidget::StaticClass(), UInventorySlotWidget::StaticClass() })
			{
				FInventoryUITestPlayer Player(*this);
				FScopedAllowAbstractClassAllocation AllowAbstract;
				UUserWidget* Widget = NewObject<UUserWidget>(&Player.GetWorld(), Class);
				const FGameplayTag Tag = FGameplayTag::RequestGameplayTag(TEXT("Inventory.Test.Container.Main"));
				FindFProperty<FStructProperty>(Class, TEXT("ContainerTag"))->SetValue_InContainer(Widget, &Tag);
				AddExpectedMessagePlain(FString::Printf(TEXT("%s shows nothing, as %s has no container tagged"), *GetPathNameSafe(Widget), *GetNameSafe(Player.Pawn)),
					ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
				Player.Show(*Widget);
			}
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
