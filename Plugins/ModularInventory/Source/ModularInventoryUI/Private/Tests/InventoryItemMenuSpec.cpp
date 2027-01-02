#include "Widgets/InventoryItemMenuWidget.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Blueprint/WidgetTree.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Engine/Texture2D.h"
#include "InputCoreTypes.h"
#include "Misc/AutomationTest.h"
#include "Slate/UMGDragDropOp.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UnrealType.h"

#include "Crafting/InventoryRecipe.h"
#include "InventoryUISubsystem.h"
#include "Tests/InventoryUITestPlayer.h"
#include "Tests/InventoryUITestTypes.h"
#include "Widgets/InventoryDragDropOperation.h"
#include "Widgets/ModularButton.h"

BEGIN_DEFINE_SPEC(FInventoryItemMenuSpec, "ModularInventory.ItemMenu", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FInventoryUITestPlayer> Player;

	/** What the menu offers: to use the item. */
	UInventoryUITestAction* Use = nullptr;

	// The parts of the menu, and of the action's button.
	UVerticalBox* Panel = nullptr;
	UTextBlock* Description = nullptr;
	UModularButton* Button = nullptr;
	UTextBlock* Label = nullptr;
	UImage* Icon = nullptr;

	/** A menu that lists nothing yet. */
	template<typename MenuType>
	MenuType* MakeEmptyMenu();

	/** A menu with a button placed for Use. */
	UInventoryItemMenuWidget* MakeMenu(const UClass* ButtonClass = UModularButton::StaticClass());

	/** A menu that makes its button for Use itself. */
	UInventoryItemMenuWidget* MakeMenuThatMakesIt();

	/** Opens a menu for an item, and finds its button for Use, as a menu that makes its buttons makes new ones each time. */
	void Open(UInventoryItemMenuWidget& Menu, FInventoryItemHandle Item);

	/** Clicks a button, as Common UI does once the mouse, the keys or a gamepad pressed it. */
	static void Press(UCommonButtonBase& Pressed) { Pressed.ProcessEvent(Pressed.FindFunctionChecked(TEXT("HandleButtonClicked")), nullptr); }
END_DEFINE_SPEC(FInventoryItemMenuSpec)

template<typename MenuType>
MenuType* FInventoryItemMenuSpec::MakeEmptyMenu()
{
	// These classes are only meant for a Blueprint to be made of them, so they're abstract.
	FScopedAllowAbstractClassAllocation AllowAbstract;
	MenuType* Menu = NewObject<MenuType>(&Player->GetWorld());

	// Back's input action is in the project's settings, which a test can't count on.
	FindFProperty<FBoolProperty>(Menu->GetClass(), TEXT("bIsBackHandler"))->SetPropertyValue_InContainer(Menu, false);

	Menu->WidgetTree = NewObject<UWidgetTree>(Menu);
	Panel = NewObject<UVerticalBox>(Menu->WidgetTree);
	Menu->WidgetTree->RootWidget = Panel;
	SetInventoryUITestObject(*Menu, TEXT("MenuPanel"), Panel);
	Description = NewObject<UTextBlock>(Menu->WidgetTree);
	Panel->AddChild(Description);
	SetInventoryUITestObject(*Menu, TEXT("DescriptionText"), Description);
	return Menu;
}

UInventoryItemMenuWidget* FInventoryItemMenuSpec::MakeMenu(const UClass* ButtonClass)
{
	UInventoryItemMenuWidget* Menu = MakeEmptyMenu<UInventoryItemMenuWidget>();
	FScopedAllowAbstractClassAllocation AllowAbstract;
	Button = NewObject<UModularButton>(Menu->WidgetTree, ButtonClass, TEXT("UseButton"));
	Panel->AddChild(Button);
	Button->WidgetTree = NewObject<UWidgetTree>(Button);
	UVerticalBox* Row = NewObject<UVerticalBox>(Button->WidgetTree);
	Button->WidgetTree->RootWidget = Row;
	Label = NewObject<UTextBlock>(Button->WidgetTree);
	Icon = NewObject<UImage>(Button->WidgetTree);
	Row->AddChild(Label);
	Row->AddChild(Icon);
	SetInventoryUITestObject(*Button, TEXT("Label"), Label);
	SetInventoryUITestObject(*Button, TEXT("Icon"), Icon);

	Use = NewObject<UInventoryUITestAction>(Menu);
	Use->ButtonName = Button->GetFName();
	Use->DisplayName = INVTEXT("Use");
	Use->Description = INVTEXT("Heals you.");
	Use->WhenUnavailable = EInventoryActionUnavailable::ShowDisabled;
	FindFProperty<FArrayProperty>(UInventoryItemMenuWidget::StaticClass(), TEXT("Actions"))->ContainerPtrToValuePtr<TArray<TObjectPtr<UInventoryItemAction>>>(Menu)->Add(Use);
	return Menu;
}

UInventoryItemMenuWidget* FInventoryItemMenuSpec::MakeMenuThatMakesIt()
{
	UInventoryItemMenuWidget* Menu = MakeMenu();
	Use->ButtonName = NAME_None;
	Button->RemoveFromParent();
	SetInventoryUITestObject(*Menu, TEXT("ActionPanel"), Panel);
	SetInventoryUITestObject(*Menu, TEXT("ActionButtonClass"), UInventoryUITestActionButton::StaticClass());
	return Menu;
}

void FInventoryItemMenuSpec::Open(UInventoryItemMenuWidget& Menu, FInventoryItemHandle Item)
{
	Menu.SetItem(Item, nullptr);
	Menu.ActivateWidget();
	Button = CastChecked<UModularButton>(Panel->GetChildAt(Panel->GetChildrenCount() - 1));
}

void FInventoryItemMenuSpec::Define()
{
	BeforeEach([this]()
	{
		Player = MakeUnique<FInventoryUITestPlayer>(*this);
	});

	AfterEach([this]()
	{
		Use = nullptr;
		Panel = nullptr;
		Description = nullptr;
		Button = nullptr;
		Label = nullptr;
		Icon = nullptr;
		Player.Reset();
	});

	Describe("The button of an action", [this]()
	{
		It("is locked while the action can't run: it says why as it's lit and as it's pressed, and runs nothing", [this]()
		{
			const FInventoryItemHandle Herb = Player->Give(TEXT("Herb"));
			for (const bool bPlaced : { true, false })
			{
				const auto Of = [bPlaced](const TCHAR* What) { return FString::Printf(TEXT("%s: %s"), bPlaced ? TEXT("A placed one") : TEXT("One the menu makes"), What); };
				UInventoryItemMenuWidget* Menu = bPlaced ? MakeMenu() : MakeMenuThatMakesIt();
				Player->Show(*Menu);

				// It opens on the first action, whether it can run or not.
				Use->bCanRun = false;
				Open(*Menu, Herb);
				TestTrue(Of(TEXT("It's listed")), Button->IsVisible());
				TestTrue(Of(TEXT("It's locked")), Button->GetLocked());
				TestTrue(Of(TEXT("The player can still go there")), Button->GetIsEnabled() && Button->IsInteractionEnabled());
				TestEqual(Of(TEXT("Lit, it says")), Description->GetText().ToString(), TEXT("You aren't hurt."));
				Description->SetText(FText::GetEmpty());
				Press(*Button);
				TestEqual(Of(TEXT("Pressed, it says")), Description->GetText().ToString(), TEXT("You aren't hurt."));
				TestEqual(Of(TEXT("Times it ran")), Use->Runs, 0);
				TestTrue(Of(TEXT("The menu stays open")), Menu->IsActivated());
				Menu->DeactivateWidget();

				Use->bCanRun = true;
				Open(*Menu, Herb);
				TestFalse(Of(TEXT("It's still locked once the action can run")), Button->GetLocked());
				TestEqual(Of(TEXT("Lit, it says")), Description->GetText().ToString(), TEXT("Heals you."));
				Press(*Button);
				TestEqual(Of(TEXT("Times it ran")), Use->Runs, 1);

				Use->bCanRun = false;
				Open(*Menu, Herb);
				TestTrue(Of(TEXT("It's locked again for the next item it can't run for")), Button->GetLocked());
				Menu->DeactivateWidget();
			}
		});

#if WITH_EDITOR
		It("shows the action's name and picture in the designer, as in the game, when it's placed there, and its own where the action has none", [this]()
		{
			const FInventoryItemHandle Herb = Player->Give(TEXT("Herb"));
			UTexture2D* Picture = UTexture2D::CreateTransient(4, 4);
			UTexture2D* OwnPicture = UTexture2D::CreateTransient(4, 4);
			for (const UClass* ButtonClass : { UModularButton::StaticClass(), UInventoryUITestActionButton::StaticClass() })
			{
				for (const bool bNamed : { true, false })
				{
					for (const bool bInDesigner : { true, false })
					{
						UInventoryItemMenuWidget* Menu = MakeMenu(ButtonClass);
						Button->SetLabelText(INVTEXT("Button"));
						Button->SetIconTexture(OwnPicture);
						Use->DisplayName = bNamed ? INVTEXT("Use") : FText::GetEmpty();
						Use->Icon = bNamed ? Picture : nullptr;
						if (bInDesigner)
						{
							Menu->SetDesignerFlags(EWidgetDesignFlags::Designing | EWidgetDesignFlags::ExecutePreConstruct);
						}
						Player->Show(*Menu);
						if (!bInDesigner)
						{
							Open(*Menu, Herb);
						}
						const FString Where = FString::Printf(TEXT("%s, in the %s"), *ButtonClass->GetName(), bInDesigner ? TEXT("designer") : TEXT("game"));
						TestEqual(*(Where + TEXT(": its name")), Label->GetText().ToString(), bNamed ? TEXT("Use") : TEXT("Button"));
						TestTrue(*(Where + TEXT(": the right picture shows")), Icon->IsVisible() && Icon->GetBrush().GetResourceObject() == (bNamed ? Picture : OwnPicture));
						Menu->DeactivateWidget();
					}
				}
			}
		});
#endif

		It("shows nothing but what the action has when the menu makes it, not the name and the picture its class has to lay it out with", [this]()
		{
			const FInventoryItemHandle Herb = Player->Give(TEXT("Herb"));
			UInventoryItemMenuWidget* Menu = MakeMenuThatMakesIt();
			Player->Show(*Menu);
			for (const TCHAR* Name : { TEXT("Use"), TEXT("") })
			{
				Use->DisplayName = FText::FromString(Name);
				Open(*Menu, Herb);
				TestEqual(TEXT("Its name"), Button->GetLabelText().ToString(), Name);
				TestNull(TEXT("Its picture"), CastChecked<UInventoryUITestActionButton>(Button)->GetIconTexture());
				Menu->DeactivateWidget();
			}
		});
	});

	Describe("A recipe", [this]()
	{
		It("is locked while there's too little for it: it says why as it's lit and as it's pressed, and can be made once there's enough", [this]()
		{
			// Two herbs make a medkit.
			UInventoryItemDefinition* Herb = Player->Define(TEXT("Herb"));
			UInventoryItemDefinition* Medkit = Player->Define(TEXT("Medkit"));
			UInventoryRecipe* Recipe = NewObject<UInventoryRecipe>(Player->Inventory);
			FInventoryRecipeIngredient& Herbs = Recipe->Ingredients.AddDefaulted_GetRef();
			Herbs.Query.Definitions.Add(Herb);
			Herbs.Count = 2;
			Recipe->Outputs.Emplace(Medkit, 1);
			UInventoryRecipeBook* Book = NewObject<UInventoryRecipeBook>(Player->Inventory);
			Book->Recipes.Add(Recipe);

			UInventoryRecipeMenuWidget* Menu = MakeEmptyMenu<UInventoryRecipeMenuWidget>();
			UVerticalBox* Recipes = NewObject<UVerticalBox>(Menu->WidgetTree);
			Panel->AddChild(Recipes);
			SetInventoryUITestObject(*Menu, TEXT("RecipePanel"), Recipes);
			SetInventoryUITestObject(*Menu, TEXT("RecipeEntryClass"), UInventoryUITestRecipeEntry::StaticClass());
			Player->Show(*Menu);
			Menu->SetRecipeSource(Book, FGameplayTagContainer());
			Menu->SetItem(Player->Give(*Herb), nullptr);
			Menu->ActivateWidget();

			UInventoryRecipeMenuEntry* Entry = Recipes->HasAnyChildren() ? Cast<UInventoryRecipeMenuEntry>(Recipes->GetChildAt(0)) : nullptr;
			if (!TestNotNull(TEXT("The recipe's entry"), Entry))
			{
				return;
			}
			const FString Why = Entry->GetRecipeView().Reason.ToString();
			TestFalse(TEXT("It has no reason to say"), Why.IsEmpty());
			TestTrue(TEXT("It's locked"), Entry->GetLocked());
			TestTrue(TEXT("The player can still go there"), Entry->GetIsEnabled() && Entry->IsInteractionEnabled());
			TestEqual(TEXT("Lit, it says"), Description->GetText().ToString(), Why);
			Description->SetText(FText::GetEmpty());
			Press(*Entry);
			TestEqual(TEXT("Pressed, it says"), Description->GetText().ToString(), Why);

			Player->Give(*Herb);
			TestFalse(TEXT("It's still locked with enough for it"), Entry->GetLocked());
			Press(*Entry);
			FInventoryItemQuery Medkits;
			Medkits.Definitions.Add(Medkit);
			TestEqual(TEXT("Medkits made"), Player->Inventory->CountItems(Medkits), 1);
		});
	});

	Describe("A press passed on to the menu's own item", [this]()
	{
		It("only closes the menu, whether the mouse moves before it's let go or not", [this]()
		{
			const FInventoryItemHandle Herb = Player->Give(TEXT("Herb"));
			UInventoryUITestItemWidget* ItemWidget = NewObject<UInventoryUITestItemWidget>(&Player->GetWorld());
			ItemWidget->WidgetTree = NewObject<UWidgetTree>(ItemWidget);
			USizeBox* Box = NewObject<USizeBox>(ItemWidget->WidgetTree);
			Box->SetWidthOverride(64.0f);
			Box->SetHeightOverride(64.0f);
			ItemWidget->WidgetTree->RootWidget = Box;
			const TSharedRef<SWidget> Item = Player->Show(*ItemWidget);
			ItemWidget->SetItem(Herb);
			FInventoryUITestPlayer::Draw(Item);

			UInventoryItemMenuWidget* Menu = MakeMenu();
			*FindFProperty<FEnumProperty>(Menu->GetClass(), TEXT("OutsideClick"))->ContainerPtrToValuePtr<EModularMenuOutsideClick>(Menu) = EModularMenuOutsideClick::PassThrough;
			const TSharedRef<SWidget> Screen = Player->Show(*Menu);
			UInventoryUISubsystem* Interaction = UInventoryUISubsystem::Get(&Player->GetLocalPlayer());
			FInventoryInteractionStyle Style;
			Style.LeftClick = EInventoryItemPress::OpenItemMenu;
			Interaction->SetStyle(Style);
			Interaction->SetTarget(Player->Inventory->GetContainers()[0], FInventoryPlacement::AtIndex(0));

			const FVector2D OnItem(10.0, 10.0);
			const FPointerEvent Mouse(0u, FSlateApplicationBase::CursorPointerIndex, OnItem, OnItem, TSet<FKey>{ EKeys::LeftMouseButton }, EKeys::LeftMouseButton,
				/*WheelDelta*/ 0.0f, FModifierKeysState());
			const auto Press = [Menu, Herb, ItemWidget, Screen, Mouse]()
			{
				Menu->SetItem(Herb, ItemWidget);
				Menu->ActivateWidget();
				Screen->OnMouseButtonDown(FGeometry(), Mouse);
			};

			// The item is picked up, and its drag would be a click on it otherwise, as it never leaves its place.
			Press();
			const TSharedPtr<FDragDropOperation> Dragged = Screen->OnDragDetected(FGeometry(), Mouse).GetDragDropContent();
			UInventoryDragDropOperation* Operation = Dragged ? Cast<UInventoryDragDropOperation>(StaticCastSharedPtr<FUMGDragDropOp>(Dragged)->GetOperation()) : nullptr;
			if (TestNotNull(TEXT("What the moving mouse drags"), Operation))
			{
				TestFalse(TEXT("The menu is still open"), Menu->IsActivated());
				TestTrue(TEXT("The item lies where it did"), Interaction->IsHeldWhereItLies());
				TestFalse(TEXT("It's a click, which would open the menu again"), Operation->DropAsClick(Mouse));
			}
			Interaction->CancelHold();

			// One that can't be picked up is never dragged, and the press goes on until it's let go.
			Player->Layout->PlayerAccess = EInventoryPlayerAccess::ReadOnly;
			Press();
			TestFalse(TEXT("The mouse drags an item it can't pick up"), Screen->OnDragDetected(FGeometry(), Mouse).GetDragDropContent().IsValid());
			TestTrue(TEXT("The menu is open until the press is let go"), Menu->IsActivated());
			Screen->OnMouseButtonUp(FGeometry(), Mouse);
			TestFalse(TEXT("The menu is open after it"), Menu->IsActivated());
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
