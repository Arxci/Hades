#include "ModularActivatableWidget.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/CheckBox.h"
#include "Components/DynamicEntryBox.h"
#include "Components/EditableTextBox.h"
#include "Components/ScrollBox.h"
#include "Components/SpinBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/WidgetSwitcher.h"
#include "Engine/World.h"
#include "EnhancedInputSubsystems.h"
#include "InputMappingContext.h"
#include "Misc/AutomationTest.h"
#include "UObject/StrongObjectPtr.h"

#include "Actions/AsyncAction_ShowModularPrompt.h"
#include "ModularUICursorSubsystem.h"
#include "ModularUIFocus.h"
#include "ModularUISettings.h"
#include "Tests/ModularUITestMenus.h"
#include "Widgets/ModularBoundActionButton.h"

BEGIN_DEFINE_SPEC(FModularUIMenusSpec, "ModularUI.Menus", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FModularUITestMenus> Menus;

	/** What the player does for as long as they hold a key, such as walk, also through a menu. */
	TStrongObjectPtr<UInputAction> Walk;

	/** Puts it on W, as a game maps its keys. */
	void MapWalk();

	/** Asks a question, or the next one on the same dialog, and binds who hears its answer. */
	UModularUITestPrompt& Ask(UModularUITestAsker& Asker, const FModularPromptRequest& Request = FModularPromptRequest());

	/** A question that lists its answers, called by their names. */
	static FModularPromptRequest ListAnswers(const TArray<FName>& Names, FName CancelAnswer = NAME_None);

	/** Steps to a button, as the arrow keys do. */
	void StepTo(UWidget& Widget);

	/** One more button on a menu, as small as it is, at the left edge. */
	static UModularUITestButton& AddSmallButton(UModularUITestMenu& To);

	/** Opens a context menu over the menus, beside a widget, or beside what's lit without one. */
	UModularUITestContextMenu& OpenBeside(UWidget* Anchor);

	/** How far a context menu is from the right edge of what it opened beside, as both were drawn last. */
	static int32 GetGap(const UModularUITestContextMenu& Menu, const UWidget& Anchor);

	/** Clicks an action bar's button for one of a menu's actions, by the action's name. */
	void ClickAction(const UModularUITestMenu& Of, const FText& ActionName);
END_DEFINE_SPEC(FModularUIMenusSpec)

void FModularUIMenusSpec::MapWalk()
{
	UInputMappingContext* Keys = NewObject<UInputMappingContext>(Walk.Get());
	Keys->MapKey(Walk.Get(), EKeys::W);
	FModifyContextOptions AtOnce;
	AtOnce.bForceImmediately = true;
	Menus->GetLocalPlayer().GetSubsystem<UEnhancedInputLocalPlayerSubsystem>()->AddMappingContext(Keys, 0, AtOnce);
}

UModularUITestPrompt& FModularUIMenusSpec::Ask(UModularUITestAsker& Asker, const FModularPromptRequest& Request)
{
	return *Menus->GetSubsystem().PushWidgetToLayer<UModularUITestPrompt>(ModularUIGameplayTags::UI_Layer_Modal, UModularUITestPrompt::StaticClass(), [&Asker, &Request](UModularUITestPrompt& Dialog)
	{
		Dialog.SetRequest(Request);
		Dialog.OnAnswered.AddUniqueDynamic(&Asker, &UModularUITestAsker::HearAnswer);
	});
}

FModularPromptRequest FModularUIMenusSpec::ListAnswers(const TArray<FName>& Names, FName CancelAnswer)
{
	FModularPromptRequest Request;
	Request.CancelAnswer = CancelAnswer;
	for (const FName Name : Names)
	{
		Request.Answers.Add({ Name, FText::FromName(Name) });
	}
	return Request;
}

void FModularUIMenusSpec::StepTo(UWidget& Widget)
{
	TestTrue(TEXT("The player steps there"), UModularUICursorSubsystem::Get(&Menus->GetLocalPlayer())->StepTo(&Widget));
}

UModularUITestButton& FModularUIMenusSpec::AddSmallButton(UModularUITestMenu& To)
{
	UModularUITestButton& Button = To.MakeButton();
	CastChecked<UVerticalBox>(To.First->GetParent())->AddChildToVerticalBox(&Button)->SetHorizontalAlignment(HAlign_Left);
	return Button;
}

UModularUITestContextMenu& FModularUIMenusSpec::OpenBeside(UWidget* Anchor)
{
	return *Menus->GetSubsystem().PushWidgetToLayer<UModularUITestContextMenu>(ModularUIGameplayTags::UI_Layer_Modal, UModularUITestContextMenu::StaticClass(),
		[Anchor](UModularUITestContextMenu& Opened)
	{
		Opened.ClearEntries();
		Opened.AddEntry(FModularMenuEntry());
		if (Anchor)
		{
			Opened.SetAnchorWidget(Anchor);
		}
	});
}

int32 FModularUIMenusSpec::GetGap(const UModularUITestContextMenu& Menu, const UWidget& Anchor)
{
	const FGeometry& Beside = Anchor.GetCachedGeometry();
	return FMath::RoundToInt32(Menu.GetMenu().GetCachedGeometry().GetAbsolutePosition().X - Beside.LocalToAbsolute(Beside.GetLocalSize()).X);
}

void FModularUIMenusSpec::ClickAction(const UModularUITestMenu& Of, const FText& ActionName)
{
	const FUIActionBindingHandle* Action = Of.GetActionBindings().FindByPredicate([&ActionName](const FUIActionBindingHandle& Handle)
	{
		return Handle.GetDisplayName().EqualTo(ActionName);
	});
	if (!TestNotNull(TEXT("The menu has the action"), Action))
	{
		return;
	}

	// The class is only meant for a Blueprint to be made of it, so it's abstract.
	FScopedAllowAbstractClassAllocation AllowAbstract;
	const TStrongObjectPtr<UModularBoundActionButton> Button(NewObject<UModularBoundActionButton>(&Menus->GetLocalPlayer()));
	Button->SetPlayerContext(FLocalPlayerContext(&Menus->GetLocalPlayer()));
	Button->Initialize();
	Button->SetRepresentedAction(*Action);

	// What the button in it calls as it's clicked.
	Button->ProcessEvent(Button->FindFunctionChecked(TEXT("HandleButtonClicked")), nullptr);
}

void FModularUIMenusSpec::Define()
{
	using namespace ModularUIGameplayTags;

	BeforeEach([this]()
	{
		Menus = MakeUnique<FModularUITestMenus>(*this);
		Walk.Reset(NewObject<UInputAction>());
	});

	AfterEach([this]()
	{
		Walk.Reset();
		Menus.Reset();
	});

	Describe("A menu that closes", [this]()
	{
		It("lets go of the input as its close starts, and shows until its close transition has ended", [this]()
		{
			UModularUITestMenu& Closing = Menus->OpenFully(UI_Layer_Menu);
			TestTrue(TEXT("Open, it takes input"), Closing.IsTakingInput());
			TestEqual(TEXT("The HUD and the menu are drawn"), Menus->CountDrawn(), 2);

			Closing.CloseWidget();
			TestTrue(TEXT("It closes"), Closing.IsClosing());
			TestFalse(TEXT("It's still activated"), Closing.IsActivated());
			TestFalse(TEXT("It still takes input"), Closing.IsTakingInput());

			Menus->PassFrame();
			Menus->PassFrame();
			TestEqual(TEXT("Half way, the HUD and the menu are drawn"), Menus->CountDrawn(), 2);
			TestEqual(TEXT("How much of it shows"), Closing.GetRenderOpacity(), 0.5f, 0.01f);
			TestTrue(TEXT("The HUD has the input"), Menus->HUD->IsTakingInput());

			Menus->PassFrames(3);
			TestFalse(TEXT("In the end, it still closes"), Closing.IsClosing());
			TestEqual(TEXT("Only the HUD is drawn"), Menus->CountDrawn(), 1);
		});

		It("says so once for each close: as it starts, and once nothing of it shows any more", [this]()
		{
			UModularUITestMenu& Closing = Menus->OpenFully(UI_Layer_Menu);
			Closing.CloseWidget();
			Closing.CloseWidget();
			TestEqual(TEXT("As it starts"), Closing.Events.Take(), TEXT("OnCloseStarted, BP_OnDeactivated"));
			Menus->PassFrames(2);
			TestEqual(TEXT("Half way"), Closing.Events.Take(), TEXT(""));
			Menus->PassFrames(4);
			TestEqual(TEXT("In the end"), Closing.Events.Take(), TEXT("OnClosed"));

			UModularUITestMenu& Again = Menus->OpenFully(UI_Layer_Menu);
			Again.DeactivateWidget();
			TestEqual(TEXT("Closed at once, by something that only deactivates it"), Again.Events.Take(), TEXT("BP_OnDeactivated, OnClosed"));
			Menus->PassFrames(6);
			TestEqual(TEXT("After that"), Again.Events.Take(), TEXT(""));
			TestEqual(TEXT("Only the HUD is drawn"), Menus->CountDrawn(), 1);
		});

		It("does what was to happen after its close as the last of it goes, sooner when the close is cut short, or its screen goes", [this]()
		{
			UModularUITestMenu& Closing = Menus->OpenFully(UI_Layer_Menu);
			const auto CloseThen = [&Closing]()
			{
				Closing.CloseWidgetThen([&Closing]() { Closing.Events.Add(TEXT("After")); });
				Closing.Events.Take();
			};
			CloseThen();
			Menus->PassFrames(2);
			TestEqual(TEXT("Half way"), Closing.Events.Take(), TEXT(""));
			Menus->PassFrames(4);
			TestEqual(TEXT("In the end"), Closing.Events.Take(), TEXT("OnClosed, After"));

			TestTrue(TEXT("Common UI uses the same menu again"), &Menus->OpenFully(UI_Layer_Menu) == &Closing);
			CloseThen();
			Menus->PassFrame();
			Closing.CloseWidgetNow();
			TestEqual(TEXT("Cut short"), Closing.Events.Take(), TEXT("OnClosed, After"));
			Menus->PassFrames(6);
			TestEqual(TEXT("Once it was"), Closing.Events.Take(), TEXT(""));

			Menus->OpenFully(UI_Layer_Menu);
			CloseThen();
			Menus->PassFrame();
			Menus->GetSubsystem().RemoveWidgetFromLayers(&Closing);
			TestEqual(TEXT("Taken off its layer meanwhile"), Closing.Events.Take(), TEXT("OnClosed, After"));

			// As a layer does with a transition of its own, which lets go of the menu half way through.
			Menus->OpenFully(UI_Layer_Menu);
			CloseThen();
			Menus->PassFrame();
			Menus->LeaveScreen();
			TestEqual(TEXT("While its screen is taken apart"), Closing.Events.Take(), TEXT(""));
			Menus->PassFrame();
			TestEqual(TEXT("Once it's gone"), Closing.Events.Take(), TEXT("OnClosed, After"));
		});

		It("only says that it closed as its level goes, and does nothing any more", [this]()
		{
			UModularUITestMenu& Closing = Menus->OpenFully(UI_Layer_Menu);
			Closing.CloseWidgetThen([&Closing]() { Closing.Events.Add(TEXT("After")); });
			Menus->PassFrame();
			Closing.Events.Take();

			UWorld& Level = Menus->GetWorld();
			Level.bIsTearingDown = true;
			Menus->LeaveScreen();
			TestEqual(TEXT("As the level goes"), Closing.Events.Take(), TEXT("OnClosed"));
			Level.bIsTearingDown = false;
			Menus->PassFrame();
			TestEqual(TEXT("After that"), Closing.Events.Take(), TEXT(""));
		});

		It("keeps its page for as long as it shows, which says that it closed just before the menu does", [this]()
		{
			UModularUITestMenu& Closing = Menus->OpenFully(UI_Layer_Menu);
			UModularUITestMenu& Left = Closing.AddPage();
			UModularUITestMenu& Page = Closing.AddPage();
			Menus->PassFrames(8);
			TestTrue(TEXT("The first page is open"), Left.IsActivated());
			Closing.GetPages().SetActiveWidgetIndex(1);
			TestEqual(TEXT("What a page says as it's left for another"), Left.Events.Take(), TEXT("BP_OnDeactivated, OnClosed"));
			Menus->PassFrames(8);
			TestTrue(TEXT("The second page is open"), Page.IsActivated());

			Page.DoOnClosed = [&Closing]() { Closing.Events.Add(TEXT("The page's OnClosed")); };
			Closing.CloseWidget();
			TestTrue(TEXT("The page closes with the menu"), !Page.IsActivated() && Page.IsClosing());
			Menus->PassFrames(2);
			TestEqual(TEXT("What the page said half way"), Page.Events.Take(), TEXT("BP_OnDeactivated"));
			Menus->PassFrames(4);
			TestFalse(TEXT("In the end, the page still closes"), Page.IsClosing());
			TestEqual(TEXT("What the menu said"), Closing.Events.Take(), TEXT("OnCloseStarted, BP_OnDeactivated, The page's OnClosed, OnClosed"));
		});

		It("comes back from how it looks when it opens again meanwhile, and still says what the lit button does", [this]()
		{
			// The highlight itself only shows in the game's own window, which a test doesn't have.
			UModularUITestMenu& Closing = Menus->OpenFully(UI_Layer_Menu);
			Closing.HighlightForDescription(Closing.First);
			TestEqual(TEXT("What it says"), Closing.GetDescription(), TEXT("Does the first thing."));
			Closing.CloseWidget();
			Menus->PassFrames(2);
			TestEqual(TEXT("What it says as it goes"), Closing.GetDescription(), TEXT("Does the first thing."));
			Closing.Events.Take();

			TestTrue(TEXT("Common UI uses the same menu again"), &Menus->Open(UI_Layer_Menu) == &Closing);
			TestEqual(TEXT("That close is over"), Closing.Events.Take(), TEXT("OnClosed"));
			TestTrue(TEXT("It's open"), Closing.IsActivated() && !Closing.IsClosing());
			TestEqual(TEXT("How much of it shows"), Closing.GetRenderOpacity(), 0.5f, 0.01f);
			TestEqual(TEXT("What it says as it comes back"), Closing.GetDescription(), TEXT("Does the first thing."));

			Menus->PassFrames(3);
			TestEqual(TEXT("How much of it shows in the end"), Closing.GetRenderOpacity(), 1.0f, 0.01f);
			TestEqual(TEXT("What it says in the end"), Closing.GetDescription(), TEXT("Does the first thing."));
			TestTrue(TEXT("It takes input"), Closing.IsTakingInput());
			TestEqual(TEXT("The HUD and the menu are drawn"), Menus->CountDrawn(), 2);
			TestEqual(TEXT("Nothing else closed"), Closing.Events.Take(), TEXT(""));
		});

		It("turns its Close Animation round when it opens again meanwhile, and once more when it closes then", [this]()
		{
			UModularUITestMenu& Closing = Menus->OpenFully(UI_Layer_Menu);
			const UWidgetAnimation& Animation = Closing.AddCloseAnimation();
			Closing.CloseWidget();
			Menus->PassFrame();
			TestTrue(TEXT("As it closes, the animation plays"), Closing.IsAnimationPlaying(&Animation) && Closing.IsAnimationPlayingForward(&Animation));
			Menus->Open(UI_Layer_Menu);
			TestTrue(TEXT("As it opens again, it plays back"), Closing.IsAnimationPlaying(&Animation) && !Closing.IsAnimationPlayingForward(&Animation));
			Closing.CloseWidget();
			TestTrue(TEXT("As it closes again, it plays on"), Closing.IsAnimationPlaying(&Animation) && Closing.IsAnimationPlayingForward(&Animation));
		});

		It("stays closed when it's opened again, and whoever hears then that the last close is over closes it at once", [this]()
		{
			UModularUITestMenu& Closing = Menus->OpenFully(UI_Layer_Menu);
			Closing.CloseWidget();
			Menus->PassFrame();
			Closing.Events.Take();
			Closing.DoOnClosed = [&Closing]() { Closing.DeactivateWidget(); };
			Closing.ActivateWidget();
			TestFalse(TEXT("It's open"), Closing.IsActivated());
			TestFalse(TEXT("It still closes"), Closing.IsClosing());
			TestEqual(TEXT("What it said"), Closing.Events.Take(), TEXT("OnClosed, BP_OnDeactivated, OnClosed"));
		});

		It("keeps the look of what's on it, which is told apart from what's on an open menu", [this]()
		{
			UModularUITestMenu& Closing = Menus->OpenFully(UI_Layer_Menu);
			TestNull(TEXT("Open"), ModularUI::FindClosingMenu(*Closing.First));
			Closing.CloseWidget();
			TestTrue(TEXT("Closing"), ModularUI::FindClosingMenu(*Closing.First) == &Closing);
			Menus->PassFrames(6);
			TestNull(TEXT("Closed"), ModularUI::FindClosingMenu(*Closing.First));
		});

		It("leaves nothing in the pointer's way, neither itself nor its layer", [this]()
		{
			UModularUITestMenu& Closing = Menus->OpenFully(UI_Layer_Menu);
			const TSharedPtr<SWidget> Layer = Menus->GetSubsystem().GetLayer(UI_Layer_Menu)->GetCachedWidget();
			Closing.CloseWidget();
			TestTrue(TEXT("As it goes, the menu only shows"), Closing.GetVisibility() == ESlateVisibility::HitTestInvisible);
			TestTrue(TEXT("So does its layer, with nothing else on it"), Layer->GetVisibility() == EVisibility::HitTestInvisible);
			Menus->PassFrames(6);
			TestTrue(TEXT("Once it's gone, its layer is as Common UI leaves an empty one"), Layer->GetVisibility() == EVisibility::Collapsed);

			Menus->OpenFully(UI_Layer_Menu);
			TestTrue(TEXT("Open again, it can be clicked"), Closing.IsVisible() && Closing.GetVisibility() != ESlateVisibility::HitTestInvisible);
		});

		It("closes the same way on a layer that has a transition of its own", [this]()
		{
			UModularUITestMenu& Closing = Menus->OpenFully(UI_Layer_Menu);
			Menus->GetSubsystem().GetLayer(UI_Layer_Menu)->SetTransitionDuration(0.4f);
			Closing.CloseWidget();
			TestFalse(TEXT("It still takes input"), Closing.IsTakingInput());
			Menus->PassFrame();
			TestTrue(TEXT("It still closes"), Closing.IsClosing());
			TestTrue(TEXT("The HUD has the input"), Menus->HUD->IsTakingInput());
			Menus->PassFrames(4);
			TestFalse(TEXT("In the end, it still closes"), Closing.IsClosing());
			TestEqual(TEXT("What it said"), Closing.Events.Take(), TEXT("OnCloseStarted, BP_OnDeactivated, OnClosed"));
		});
	});

	Describe("What's under a menu that closes", [this]()
	{
		It("gets the input, with the highlight where it was, while the menu still shows", [this]()
		{
			UModularUITestMenu& Under = Menus->OpenFully(UI_Layer_Menu);
			StepTo(*Under.Second);
			UModularUITestMenu& Over = Menus->OpenFully(UI_Layer_Modal);
			TestTrue(TEXT("The dialog has focus"), Menus->HasFocus(*Over.First));

			Over.CloseWidget();
			Menus->Press(EKeys::Enter);
			Menus->Release(EKeys::Enter);
			TestEqual(TEXT("Clicks in the dialog in the rest of the frame it closes in"), Over.First->Clicks, 0);

			Menus->PassFrame();
			TestTrue(TEXT("The dialog still shows"), Over.IsClosing());
			TestTrue(TEXT("The menu takes input"), Under.IsTakingInput());
			TestTrue(TEXT("The highlight is where it was"), Menus->HasFocus(*Under.Second));
			Menus->Press(EKeys::Enter);
			Menus->Release(EKeys::Enter);
			TestEqual(TEXT("Clicks in the menu"), Under.Second->Clicks, 1);
			TestEqual(TEXT("Clicks in the dialog"), Over.First->Clicks, 0);
		});

		It("keeps the focus from a page that the menu's tabs bring in just as it closes", [this]()
		{
			UModularUITestMenu& Closing = Menus->OpenWithTabs([](UModularUITestMenu& Menu) { Menu.AddTabs({ { Menu.First }, { Menu.Second } }); });
			StepTo(*Closing.First);
			Menus->OpenPage(Closing, 1);
			TestFalse(TEXT("On the second page, the first is drawn"), ModularUI::IsWidgetDrawn(*Closing.First));

			Closing.GetTabs().OpenTabAtIndex(0);
			Closing.CloseWidget();
			Menus->FocusGame();
			Menus->PassFrame();
			TestTrue(TEXT("As the menu goes, the first page, where focus was, is drawn"), ModularUI::IsWidgetDrawn(*Closing.First));
			TestTrue(TEXT("Focus stays with what's under the menu"), Menus->HasFocus(*Menus->HUD->First));
		});
	});

	Describe("A menu with tabs", [this]()
	{
		BeforeEach([this]()
		{
			Menus->FocusGame();
		});

		It("links them to its pages by itself, and listens for the tab keys while nothing else needs them", [this]()
		{
			UModularUITestMenu& Open = Menus->OpenWithTabs([](UModularUITestMenu& Menu) { Menu.AddTabs({ { Menu.First }, { Menu.Second }, {} }).SetTabKeys(EKeys::E, EKeys::Q); });
			TestEqual(TEXT("Tabs"), Open.GetTabs().GetTabCount(), 3);
			Menus->TapBound(EKeys::E);
			TestEqual(TEXT("The page after Next"), Open.GetPages().GetActiveWidgetIndex(), 1);
			Menus->TapBound(EKeys::Q);
			TestEqual(TEXT("The page after Previous"), Open.GetPages().GetActiveWidgetIndex(), 0);

			// As an inventory does, whose tab keys turn an item while the player holds it.
			Open.GetTabs().SetListeningForInput(false);
			Menus->TapBound(EKeys::E);
			TestEqual(TEXT("The page after Next, while something else needs it"), Open.GetPages().GetActiveWidgetIndex(), 0);
			Open.GetTabs().SetListeningForInput(true);
			Menus->TapBound(EKeys::E);
			TestEqual(TEXT("The page after Next, once nothing does"), Open.GetPages().GetActiveWidgetIndex(), 1);
		});

		It("leaves tabs as they are that were linked before it opened", [this]()
		{
			UCommonAnimatedSwitcher* Linked = nullptr;
			UModularUITestMenu& Open = Menus->OpenWithTabs([&Linked](UModularUITestMenu& Menu)
			{
				Linked = Menu.WidgetTree->ConstructWidget<UModularPageSwitcher>();
				Linked->AddChild(&Menu.MakeButton());
				Menu.First->GetParent()->AddChild(Linked);
				Menu.AddTabs({ {} }).SetLinkedSwitcher(Linked);
			});
			TestTrue(TEXT("They open the pages they were linked to"), Open.GetTabs().GetLinkedSwitcher() == Linked);
		});

		It("links nothing that only has the name of its pages, and says so as it's compiled", [this]()
		{
			// Unreal gives a part that isn't a variable the place of its name, whatever it is.
			UModularUITestMenu& Open = Menus->OpenWithTabs([](UModularUITestMenu& Menu)
			{
				Menu.AddTabs({ {} });
				UWidgetSwitcher* Plain = Menu.WidgetTree->ConstructWidget<UWidgetSwitcher>();
				Plain->AddChild(&Menu.MakeButton());
				Menu.First->GetParent()->AddChild(Plain);
				FindFProperty<FObjectProperty>(Menu.GetClass(), TEXT("Pages"))->SetObjectPropertyValue_InContainer(&Menu, Plain);
			});
			TestNull(TEXT("What the tabs are linked to"), Open.GetTabs().GetLinkedSwitcher());

#if WITH_EDITOR
			const TSubclassOf<UWidget> Tabs = UModularUITestTabList::StaticClass();
			const TSubclassOf<UWidget> Pages = UModularPageSwitcher::StaticClass();
			const TSubclassOf<UWidget> Row = UHorizontalBox::StaticClass();
			const TSubclassOf<UWidget> Plain = UWidgetSwitcher::StaticClass();
			struct FCase { TSubclassOf<UWidget> TabList; TSubclassOf<UWidget> Pages; const TCHAR* Says; };
			for (const FCase& Case : { FCase{ Tabs, Pages, nullptr }, FCase{ nullptr, Plain, nullptr }, FCase{ Tabs, Plain, TEXT("Pages is a ") }, FCase{ Row, Pages, TEXT("TabList is a ") } })
			{
				const TStrongObjectPtr<UWidgetTree> Designer(NewObject<UWidgetTree>());
				UVerticalBox* Entries = Designer->ConstructWidget<UVerticalBox>();
				Designer->RootWidget = Entries;
				if (Case.TabList)
				{
					Entries->AddChild(Designer->ConstructWidget<UWidget>(Case.TabList, TEXT("TabList")));
				}
				Entries->AddChild(Designer->ConstructWidget<UWidget>(Case.Pages, TEXT("Pages")));

				FModularUITestCompilerLog Log;
				Open.ValidateCompiledWidgetTree(*Designer, Log);
				const FString* Said = Log.Said.FindByPredicate([](const FString& Message) { return Message.Contains(TEXT("TabList")); });
				TestEqual(FString::Printf(TEXT("Compile says: %s"), Said ? **Said : TEXT("nothing")), Said != nullptr, Case.Says != nullptr);
				TestTrue(TEXT("It names the wrong one"), !Said || !Case.Says || Said->StartsWith(Case.Says));
			}
#endif
		});

		It("lights the first button of a page, or the one lit there last, so a press never reaches the page that was left", [this]()
		{
			UModularUITestButton* Third = nullptr;
			UModularUITestMenu& Open = Menus->OpenWithTabs([&Third](UModularUITestMenu& Menu)
			{
				Third = &Menu.MakeButton();
				Menu.AddTabs({ { Menu.First }, { Menu.Second, Third } });
			});
			TestTrue(TEXT("On the page it opens on, the first button is lit"), Menus->HasFocus(*Open.First));

			Menus->OpenPage(Open, 1);
			TestTrue(TEXT("On the second page, its first button is lit"), Menus->HasFocus(*Open.Second));
			Menus->Press(EKeys::Enter);
			Menus->Release(EKeys::Enter);
			TestEqual(TEXT("Clicks on the first page"), Open.First->Clicks, 0);
			TestEqual(TEXT("Clicks on the second page"), Open.Second->Clicks, 1);

			StepTo(*Third);
			Menus->OpenPage(Open, 0);
			TestTrue(TEXT("Back on the first page, its button is lit"), Menus->HasFocus(*Open.First));
			Menus->OpenPage(Open, 1);
			TestTrue(TEXT("Back on the second page, the button lit last is"), Menus->HasFocus(*Third));
		});

		It("lights the first control of a page that isn't a button, too, but never a field to type in", [this]()
		{
			TArray<UWidget*> Starts;
			UModularUITestMenu& Open = Menus->OpenWithTabs([&Starts](UModularUITestMenu& Menu)
			{
				UWidgetTree& Designer = *Menu.WidgetTree;
				UDynamicEntryBox* Entries = Designer.ConstructWidget<UDynamicEntryBox>();
				Entries->CreateEntry<UModularUITestButton>(UModularUITestButton::StaticClass());
				UScrollBox* Scrolled = Designer.ConstructWidget<UScrollBox>();
				Scrolled->AddChild(Designer.ConstructWidget<UModularUITestText>());
				Scrolled->SetIsFocusable(true);
				Starts = { Designer.ConstructWidget<USlider>(), Designer.ConstructWidget<UCheckBox>(), Designer.ConstructWidget<UModularUITestRow>(), Entries, Scrolled };

				TArray<TArray<UWidget*>> OnPages{ { Menu.First } };
				for (UWidget* Start : Starts)
				{
					UModularUITestButton& Unlit = Menu.MakeButton();
					Unlit.SetIsFocusable(false);
					OnPages.Add({ Designer.ConstructWidget<UEditableTextBox>(), &Unlit, Start, &Menu.MakeButton() });
				}
				OnPages.Add({ Designer.ConstructWidget<UEditableTextBox>(), Designer.ConstructWidget<USpinBox>() });
				Menu.AddTabs(OnPages);
			});
			for (int32 Page = 0; Page < Starts.Num(); ++Page)
			{
				Menus->OpenPage(Open, 0);
				Open.HighlightForDescription(Open.First);
				Menus->OpenPage(Open, Page + 1);
				TestTrue(FString::Printf(TEXT("It's lit: %s"), *Starts[Page]->GetClass()->GetName()), Menus->HasFocus(*Starts[Page]));
				TestEqual(TEXT("The line of the page that was left"), Open.GetDescription(), TEXT(""));
			}
			Menus->OpenPage(Open, Starts.Num() + 1);
			TestTrue(TEXT("For a page with only fields to type in, the button beside the pages is lit"), Menus->HasFocus(*Open.Second));
		});

		It("steps from slider to slider, and lights the one again whose row was lit last", [this]()
		{
			UModularUITestRow* Upper = nullptr;
			UModularUITestRow* Lower = nullptr;
			UModularUITestMenu& Open = Menus->OpenWithTabs([&Upper, &Lower](UModularUITestMenu& Menu)
			{
				Upper = Menu.WidgetTree->ConstructWidget<UModularUITestRow>();
				Lower = Menu.WidgetTree->ConstructWidget<UModularUITestRow>();
				Menu.AddTabs({ { Menu.First, Menu.Second }, { Upper, Lower } });
			});
			Menus->OpenPage(Open, 1);
			TestTrue(TEXT("The upper one is lit"), Menus->HasFocus(*Upper->Slider));
			Menus->Press(EKeys::Down);
			Menus->Release(EKeys::Down);
			TestTrue(TEXT("After a step down, the lower one is"), Menus->HasFocus(*Lower->Slider));

			Menus->OpenPage(Open, 0);
			Menus->OpenPage(Open, 1);
			TestTrue(TEXT("Back on the page, the lower one is lit again"), Menus->HasFocus(*Lower->Slider));
		});

		It("starts where it says itself, too, on another page that's opened before any was on the screen", [this]()
		{
			const TGuardValue<TFunction<void(UModularUITestMenu&)>> LaidOut(UModularUITestMenu::LayOut, [](UModularUITestMenu& Menu)
			{
				Menu.AddTabs({ { &Menu.MakeButton() }, { &Menu.MakeButton() } });
			});
			UModularUITestMenu& Open = Menus->Open(UI_Layer_Menu);
			Open.GetTabs().OpenTabAtIndex(1);
			Menus->PassFrames(5);
			TestTrue(TEXT("Its own start is lit"), Menus->HasFocus(*Open.First));
		});

		It("lights the first control of the next page, too, when the first was on the screen without the tabs hearing of it", [this]()
		{
			// As with tabs on a page that only shows long after its screen has opened.
			UModularUITestButton* OnSecond = nullptr;
			UModularUITestMenu& Open = Menus->OpenWithTabs([&OnSecond](UModularUITestMenu& Menu)
			{
				OnSecond = &Menu.MakeButton();
				Menu.AddTabs({ { &Menu.MakeButton() }, { OnSecond } });
				Menu.GetPages().SetVisibility(ESlateVisibility::Collapsed);
			});
			Open.GetPages().SetVisibility(ESlateVisibility::Visible);
			Menus->PassFrame([&Open]() { Open.GetTabs().OpenTabAtIndex(1); });
			Menus->PassFrames(5);
			TestTrue(TEXT("Its button is lit"), Menus->HasFocus(*OnSecond));
		});

		It("does so while the highlight only shows where the pointer is, too", [this]()
		{
			const TGuardValue<bool> AlwaysShowHighlight(GetMutableDefault<UModularUISettings>()->bAlwaysShowHighlight, false);
			UModularUITestMenu& Open = Menus->OpenWithTabs([](UModularUITestMenu& Menu) { Menu.AddTabs({ { Menu.First }, { Menu.Second } }); });
			StepTo(*Open.First);
			Menus->OpenPage(Open, 1);
			TestTrue(TEXT("On the second page, its button has the focus"), Menus->HasFocus(*Open.Second));
		});

		It("leaves a button of a page lit that is already, such as one that its Blueprint gives the focus", [this]()
		{
			UModularUITestButton* Third = nullptr;
			UModularUITestMenu& Open = Menus->OpenWithTabs([&Third](UModularUITestMenu& Menu)
			{
				Third = &Menu.MakeButton();
				Menu.AddTabs({ { Menu.First }, { Menu.Second, Third } });
			});
			Open.GetTabs().OpenTabAtIndex(1);
			StepTo(*Third);
			Menus->PassFrames(5);
			TestTrue(TEXT("It's still lit"), Menus->HasFocus(*Third));
		});

		It("lights nothing for a page without a button, and says nothing of the page that was left", [this]()
		{
			UModularUITestMenu& Open = Menus->OpenWithTabs([](UModularUITestMenu& Menu) { Menu.AddTabs({ { Menu.First, Menu.Second }, {} }); });
			StepTo(*Open.Second);

			// As the button does itself in the game's own window, which a test doesn't have.
			Open.HighlightForDescription(Open.Second);
			TestEqual(TEXT("The line on the first page"), Open.GetDescription(), TEXT("Does the second thing."));

			Menus->OpenPage(Open, 1);
			TestFalse(TEXT("On the second page, the button of the first has the focus"), Menus->HasFocus(*Open.Second));
			TestEqual(TEXT("The line there"), Open.GetDescription(), TEXT(""));
			Menus->Press(EKeys::Enter);
			Menus->Release(EKeys::Enter);
			TestEqual(TEXT("Clicks on the first page"), Open.Second->Clicks, 0);

			Menus->OpenPage(Open, 0);
			TestTrue(TEXT("Back on the first page, the button lit last is"), Menus->HasFocus(*Open.Second));
		});

		It("lights a button beside its pages for a page without one, unless one is lit there already", [this]()
		{
			UModularUITestMenu& Open = Menus->OpenWithTabs([](UModularUITestMenu& Menu) { Menu.AddTabs({ { &Menu.MakeButton() }, {} }); });
			Menus->OpenPage(Open, 1);
			Menus->OpenPage(Open, 0);
			TestFalse(TEXT("On a page with a button, one beside it is lit"), Menus->HasFocus(*Open.First) || Menus->HasFocus(*Open.Second));

			Menus->OpenPage(Open, 1);
			TestTrue(TEXT("On a page without one, the first beside it is lit"), Menus->HasFocus(*Open.First));

			Menus->OpenPage(Open, 0);
			StepTo(*Open.Second);
			Menus->OpenPage(Open, 1);
			TestTrue(TEXT("The second one, when that was lit already"), Menus->HasFocus(*Open.Second));
		});

		It("opens where it says itself, beside its pages too, and the next time as well", [this]()
		{
			UModularUITestMenu& Open = Menus->OpenWithTabs([](UModularUITestMenu& Menu) { Menu.AddTabs({ { &Menu.MakeButton() }, { &Menu.MakeButton() } }); });
			TestTrue(TEXT("The first time"), Menus->HasFocus(*Open.First));
			Menus->OpenPage(Open, 1);
			TestFalse(TEXT("On another page"), Menus->HasFocus(*Open.First));

			Open.CloseWidgetNow();
			Menus->FocusGame();
			Menus->PassFrame();
			TestTrue(TEXT("Common UI uses the same menu again"), &Menus->OpenFully(UI_Layer_Menu) == &Open);
			TestTrue(TEXT("The next time"), Menus->HasFocus(*Open.First));
		});

		It("leaves the focus with a dialog over it", [this]()
		{
			UModularUITestMenu& Under = Menus->OpenWithTabs([](UModularUITestMenu& Menu) { Menu.AddTabs({ { Menu.First }, { Menu.Second } }); });
			UModularUITestMenu& Dialog = Menus->OpenFully(UI_Layer_Modal);
			StepTo(*Dialog.First);
			Menus->OpenPage(Under, 1);
			TestTrue(TEXT("The dialog has it"), Menus->HasFocus(*Dialog.First));
		});

		It("leaves the focus with the game where that has the input too", [this]()
		{
			for (const EModularUIInputMode Mode : { EModularUIInputMode::GameAndMenu, EModularUIInputMode::Menu })
			{
				UModularUITestMenu& Open = Menus->OpenWithTabs([](UModularUITestMenu& Menu) { Menu.AddTabs({ { Menu.First }, { Menu.Second } }); }, Mode);
				Menus->FocusGame();
				Menus->OpenPage(Open, 1);
				TestEqual(TEXT("Whether the page has it, with the input to the menu alone or not"), Menus->HasFocus(*Open.Second), Mode == EModularUIInputMode::Menu);
			}
		});
	});

	Describe("A menu that opens", [this]()
	{
		It("keeps every press from what's under it until it has the input", [this]()
		{
			UModularUITestMenu& Under = Menus->OpenFully(UI_Layer_Menu);
			StepTo(*Under.First);
			TestFalse(TEXT("With nothing opening, a click is kept"), Menus->Click());

			UModularUITestMenu& Over = Menus->Open(UI_Layer_Modal);
			TestTrue(TEXT("As the dialog opens, a click is kept"), Menus->Click());
			TestTrue(TEXT("So is a key"), Menus->Press(EKeys::Enter));
			Menus->Release(EKeys::Enter);
			TestEqual(TEXT("Clicks in the menu"), Under.First->Clicks, 0);
			TestEqual(TEXT("Clicks in the dialog"), Over.First->Clicks, 0);

			Menus->PassFrame();
			TestTrue(TEXT("Then the dialog has the input"), Over.IsTakingInput());
			TestFalse(TEXT("A click is still kept"), Menus->Click());
			StepTo(*Over.First);
			TestFalse(TEXT("So is a key"), Menus->Press(EKeys::Enter));
			Menus->Release(EKeys::Enter);
			TestEqual(TEXT("Clicks in the dialog"), Over.First->Clicks, 1);
			TestEqual(TEXT("Clicks in the menu"), Under.First->Clicks, 0);
		});

		It("keeps none once it has closed again before it had the input", [this]()
		{
			UModularUITestMenu& Over = Menus->Open(UI_Layer_Modal);
			TestTrue(TEXT("A click is kept"), Menus->Click());
			Over.CloseWidgetNow();
			TestFalse(TEXT("It still is"), Menus->Click());
		});
	});

	Describe("The second click of a click", [this]()
	{
		It("never reaches what's under the menu that the first one closed, and the next click does", [this]()
		{
			Menus->OpenFully(UI_Layer_Menu);
			UModularUITestMenu& Over = Menus->OpenFully(UI_Layer_Modal);
			Menus->Click();
			Over.CloseWidget();
			TestTrue(TEXT("The second click is kept"), Menus->PressMouse(/*bDoubleClick*/ true));
			Menus->ReleaseMouse();
			TestFalse(TEXT("So is the next one"), Menus->Click());
		});

		It("counts when the first was a press beside the menu, which closed it as the button went down", [this]()
		{
			Menus->OpenFully(UI_Layer_Menu);
			UModularUITestMenu& Over = Menus->OpenFully(UI_Layer_Modal);
			Menus->PressMouse();
			Over.CloseWidget();
			Menus->ReleaseMouse();
			TestFalse(TEXT("The second click is kept"), Menus->PressMouse(/*bDoubleClick*/ true));
			Menus->ReleaseMouse();
		});
	});

	Describe("A question", [this]()
	{
		BeforeEach([this]()
		{
			Menus->FocusGame();
		});

		It("tells its answer to whoever asked it, and not to whoever asks the next one as they hear it", [this]()
		{
			const TStrongObjectPtr<UModularUITestAsker> First(NewObject<UModularUITestAsker>());
			const TStrongObjectPtr<UModularUITestAsker> Next(NewObject<UModularUITestAsker>());
			UModularUITestPrompt& Dialog = Ask(*First);
			Dialog.SetOnAnswered([this, &Dialog, &Next](bool, int32, FName)
			{
				TestTrue(TEXT("Common UI uses the same dialog for the next question"), &Ask(*Next) == &Dialog);
			});
			Menus->PassFrames(2);
			Dialog.Confirm();
			TestEqual(TEXT("Who asked the first question heard"), First->Events.Take(), TEXT("Yes Confirm"));
			TestEqual(TEXT("Who asks the next one heard"), Next->Events.Take(), TEXT(""));
			TestTrue(TEXT("It's open for the next one"), Dialog.IsActivated());
		});

		It("has a button for each of the answers it lists, and says which one the player picked", [this]()
		{
			const TStrongObjectPtr<UModularUITestAsker> Asker(NewObject<UModularUITestAsker>());
			const TArray<FName> Names{ TEXT("Save"), TEXT("Quit"), TEXT("Restart"), TEXT("Stay") };
			for (int32 Count = 1; Count <= Names.Num(); ++Count)
			{
				const FModularPromptRequest Question = ListAnswers(TArray<FName>(Names.GetData(), Count));
				for (int32 Picked = 0; Picked < Count; ++Picked)
				{
					UModularUITestPrompt& Dialog = Ask(*Asker, Question);
					Menus->PassFrames(2);
					const TArray<UModularUITestButton*> Answers = Dialog.GetAnswers();
					if (!TestEqual(TEXT("Answers on the dialog"), Answers.Num(), Count))
					{
						return;
					}
					TestEqual(TEXT("What the button says"), Answers[Picked]->GetLabelText().ToString(), Names[Picked].ToString());

					StepTo(*Answers[Picked]);
					Menus->Press(EKeys::Enter);
					Menus->Release(EKeys::Enter);
					const bool bConfirms = Picked < Count - 1 || Count == 1;
					TestEqual(TEXT("Whoever asked heard"), Asker->Events.Take(), (bConfirms ? TEXT("Yes ") : TEXT("No ")) + Names[Picked].ToString());
					Menus->PassFrames(2);
				}
			}

			// The same dialog has its own two again for the next question that lists none.
			UModularUITestPrompt& Plain = Ask(*Asker);
			Menus->PassFrames(2);
			TestEqual(TEXT("Answers of a question that lists none"), Plain.GetAnswers().Num(), 2);
			Plain.Cancel();
			TestEqual(TEXT("Whoever asked it heard"), Asker->Events.Take(), TEXT("No Cancel"));
		});

		It("starts on the last answer it lists, which Back gives, or on the one it names for that", [this]()
		{
			const TStrongObjectPtr<UModularUITestAsker> Asker(NewObject<UModularUITestAsker>());
			for (const FName Named : { FName(), FName(TEXT("Stay")) })
			{
				UModularUITestPrompt& Dialog = Ask(*Asker, ListAnswers({ TEXT("Stay"), TEXT("Save"), TEXT("Quit") }, Named));
				Menus->PassFrames(2);
				TestTrue(TEXT("The answer is lit"), Menus->HasFocus(*Dialog.GetAnswers()[Named.IsNone() ? 2 : 0]));
				Dialog.Cancel();
				TestEqual(TEXT("Whoever asked heard"), Asker->Events.Take(), Named.IsNone() ? TEXT("No Quit") : TEXT("No Stay"));
				Menus->PassFrames(2);

				UModularUITestPrompt& Again = Ask(*Asker, ListAnswers({ TEXT("Stay"), TEXT("Save"), TEXT("Quit") }, Named));
				Menus->PassFrames(2);
				Again.Confirm();
				TestEqual(TEXT("With a yes, whoever asked heard"), Asker->Events.Take(), Named.IsNone() ? TEXT("Yes Stay") : TEXT("Yes Save"));
				Menus->FocusGame();
				Menus->PassFrames(2);
			}
		});

		It("keeps a click from the answers it lists, too, until the mouse has moved", [this]()
		{
			const TStrongObjectPtr<UModularUITestAsker> Asker(NewObject<UModularUITestAsker>());
			UModularUITestPrompt& Dialog = Ask(*Asker, ListAnswers({ TEXT("Save"), TEXT("Quit"), TEXT("Stay") }));
			Menus->PassFrames(2);
			for (const UModularUITestButton* Answer : Dialog.GetAnswers())
			{
				TestTrue(TEXT("Before, the click is kept"), Dialog.KeepsClickFrom(*Answer));
			}
			Dialog.PointAt(*Dialog.GetAnswers()[0]);
			for (const UModularUITestButton* Answer : Dialog.GetAnswers())
			{
				TestFalse(TEXT("After, the click is kept"), Dialog.KeepsClickFrom(*Answer));
			}
		});

		It("starts there straight from play, too, whatever lies where the engine shows the cursor, until the mouse has moved from there", [this]()
		{
			FModularUITestMouse Mouse(*Menus, FVector2D(200.0, 150.0));
			const TStrongObjectPtr<UModularUITestAsker> Asker(NewObject<UModularUITestAsker>());
			UModularUITestPrompt& Dialog = Ask(*Asker, ListAnswers({ TEXT("Save"), TEXT("Quit"), TEXT("Stay") }));
			Menus->PassFrames(2);

			const UModularUITestButton& First = *Dialog.GetAnswers()[0];
			const FVector2D OnFirst(First.GetCachedGeometry().GetAbsolutePositionAtCoordinates(FVector2D(0.5, 0.5)));
			Mouse.CaptureFor(Dialog);
			Mouse.ShowAt(OnFirst);
			for (const TCHAR* Moved : { TEXT("Where the engine put it"), TEXT("One pixel from there") })
			{
				TestTrue(FString::Printf(TEXT("%s, the last answer is lit"), Moved), Menus->HasFocus(*Dialog.GetAnswers()[2]));
				TestTrue(FString::Printf(TEXT("%s, a click on the first one is kept"), Moved), Dialog.KeepsPressOn(First));
				Mouse.MoveTo(OnFirst + FVector2D(1.0, 0.0));
			}
			Mouse.MoveTo(OnFirst + FVector2D(3.0, 0.0));
			TestTrue(TEXT("Three pixels from there, the first answer is lit"), Menus->HasFocus(First));
			TestFalse(TEXT("Three pixels from there, a click on it is kept"), Dialog.KeepsPressOn(First));
		});

		It("waits under the next one for an answer of its own, with its own answers", [this]()
		{
			const TStrongObjectPtr<UModularUITestAsker> First(NewObject<UModularUITestAsker>());
			const TStrongObjectPtr<UModularUITestAsker> Next(NewObject<UModularUITestAsker>());
			UModularUITestPrompt& Under = Ask(*First, ListAnswers({ TEXT("Save"), TEXT("Quit"), TEXT("Stay") }));
			Menus->PassFrames(2);
			UModularUITestPrompt& Over = Ask(*Next, ListAnswers({ TEXT("Overwrite"), TEXT("New"), TEXT("Rename"), TEXT("Back") }));
			Menus->PassFrames(2);
			TestTrue(TEXT("The next one has a dialog of its own"), &Over != &Under);
			Over.Cancel();
			Menus->PassFrames(2);
			TestEqual(TEXT("Who asked the next one heard"), Next->Events.Take(), TEXT("No Back"));
			TestEqual(TEXT("Who asked the first one heard"), First->Events.Take(), TEXT(""));

			TestTrue(TEXT("The first one is lit where it starts"), Menus->HasFocus(*Under.GetAnswers()[2]));
			StepTo(*Under.GetAnswers()[1]);
			Menus->Press(EKeys::Enter);
			Menus->Release(EKeys::Enter);
			TestEqual(TEXT("Who asked the first one heard then"), First->Events.Take(), TEXT("Yes Quit"));
		});

		It("answers no without a name when it's taken away", [this]()
		{
			const TStrongObjectPtr<UModularUITestAsker> Asker(NewObject<UModularUITestAsker>());
			UModularUITestPrompt& Dialog = Ask(*Asker, ListAnswers({ TEXT("Save"), TEXT("Quit"), TEXT("Stay") }));
			Menus->PassFrames(2);
			Dialog.CloseWidgetNow();
			TestEqual(TEXT("Whoever asked heard"), Asker->Events.Take(), TEXT("No None"));
		});

		It("starts again when it's changed for one with other answers while it's open", [this]()
		{
			const TStrongObjectPtr<UModularUITestAsker> Asker(NewObject<UModularUITestAsker>());
			const FModularPromptRequest Question = ListAnswers({ TEXT("Save"), TEXT("Quit"), TEXT("Stay") });
			UModularUITestPrompt& Dialog = Ask(*Asker, Question);
			Menus->PassFrames(2);
			StepTo(*Dialog.GetAnswers()[1]);
			Dialog.SetRequest(Question);
			Menus->PassFrames(2);
			TestTrue(TEXT("With the same answers, the lit one stays lit"), Menus->HasFocus(*Dialog.GetAnswers()[1]));

			// With fewer answers, the lit one is gone. With more, its button stands for another one.
			StepTo(*Dialog.GetAnswers()[2]);
			for (const FModularPromptRequest& Next : { ListAnswers({ TEXT("Overwrite"), TEXT("Back") }), Question })
			{
				Dialog.SetRequest(Next);
				Menus->PassFrames(2);
				TestTrue(TEXT("The way out of the next one is lit"), Menus->HasFocus(*Dialog.GetAnswers().Last()));
			}
			Menus->Press(EKeys::Enter);
			Menus->Release(EKeys::Enter);
			TestEqual(TEXT("Whoever asked heard"), Asker->Events.Take(), TEXT("No Stay"));
		});

		It("starts again, too, when it's changed under the next one", [this]()
		{
			const TStrongObjectPtr<UModularUITestAsker> Asker(NewObject<UModularUITestAsker>());
			UModularUITestPrompt& Under = Ask(*Asker, ListAnswers({ TEXT("Save"), TEXT("Quit"), TEXT("Stay") }));
			Menus->PassFrames(2);
			StepTo(*Under.GetAnswers()[1]);
			UModularUITestPrompt& Over = Ask(*Asker);
			Menus->PassFrames(2);
			Under.SetRequest(ListAnswers({ TEXT("Overwrite"), TEXT("New"), TEXT("Rename"), TEXT("Back") }));
			Over.Cancel();
			Menus->PassFrames(2);
			TestTrue(TEXT("Once it shows again, its way out is lit"), Menus->HasFocus(*Under.GetAnswers().Last()));
		});

		It("tells a Blueprint that asked with the node, too", [this]()
		{
			const TStrongObjectPtr<UModularUITestAsker> Asker(NewObject<UModularUITestAsker>());
			for (const bool bConfirms : { true, false })
			{
				UAsyncAction_ShowModularPrompt* Node = UAsyncAction_ShowModularPrompt::ShowModularPrompt(Menus->GetLocalPlayer().PlayerController, UModularUITestPrompt::StaticClass(),
					ModularUIGameplayTags::UI_Layer_Modal, ListAnswers({ TEXT("Save"), TEXT("Quit"), TEXT("Stay") }));
				Node->Confirmed.AddDynamic(Asker.Get(), &UModularUITestAsker::HearConfirmed);
				Node->Cancelled.AddDynamic(Asker.Get(), &UModularUITestAsker::HearCancelled);
				Node->Activate();
				Menus->PassFrames(2);

				UModularUITestPrompt* Dialog = Cast<UModularUITestPrompt>(Menus->GetSubsystem().GetLayer(ModularUIGameplayTags::UI_Layer_Modal)->GetActiveWidget());
				if (TestNotNull(TEXT("The dialog"), Dialog))
				{
					StepTo(*Dialog->GetAnswers()[bConfirms ? 1 : 2]);
					Menus->Press(EKeys::Enter);
					Menus->Release(EKeys::Enter);
					TestEqual(TEXT("The node says"), Asker->Events.Take(), bConfirms ? TEXT("Yes Quit") : TEXT("No Stay"));
					Menus->PassFrames(2);
				}
			}
		});

		It("lists its answers in a context menu, too, which says which one an entry was picked with", [this]()
		{
			const TStrongObjectPtr<UModularUITestAsker> Asker(NewObject<UModularUITestAsker>());
			for (const int32 Picked : { 0, 1, 2 })
			{
				UModularUITestButton* Entry = nullptr;
				UModularUITestContextMenu& Menu = *Menus->GetSubsystem().PushWidgetToLayer<UModularUITestContextMenu>(ModularUIGameplayTags::UI_Layer_Menu, UModularUITestContextMenu::StaticClass(),
					[&Asker, &Entry](UModularUITestContextMenu& Opened)
				{
					Opened.OnEntryChosen.AddUniqueDynamic(Asker.Get(), &UModularUITestAsker::HearEntry);
					Opened.ClearEntries();
					FModularMenuEntry Drop;
					Drop.Id = TEXT("Drop");
					Drop.bAskFirst = true;
					Drop.ConfirmStyle = EModularEntryConfirmStyle::Hold;
					Drop.Prompt = ListAnswers({ TEXT("One"), TEXT("All"), TEXT("None of them") });
					Entry = CastChecked<UModularUITestButton>(Opened.AddEntry(Drop));
				});
				Menus->PassFrames(2);
				StepTo(*Entry);
				Menus->Press(EKeys::Enter);
				Menus->Release(EKeys::Enter);
				Menus->PassFrames(2);
				if (!TestTrue(TEXT("It asks"), Menu.IsPrompting()) || !TestEqual(TEXT("Answers in the menu"), Menu.GetAnswers().Num(), 3))
				{
					return;
				}
				TestTrue(TEXT("The last one is lit"), Menus->HasFocus(*Menu.GetAnswers()[2]));

				StepTo(*Menu.GetAnswers()[Picked]);
				Menus->Press(EKeys::Enter);
				Menus->Release(EKeys::Enter);
				TestEqual(TEXT("The menu says"), Asker->Events.Take(), Picked == 0 ? TEXT("Drop One") : Picked == 1 ? TEXT("Drop All") : TEXT(""));
				TestEqual(TEXT("Whether it's still open"), Menu.IsActivated() && !Menu.IsClosing(), Picked == 2);
				Menu.CloseMenuNow();
				Menus->PassFrame();
			}
		});
	});

	Describe("A context menu", [this]()
	{
		It("goes along with what it opens beside until that stands still, such as on a screen that slides in, and not again after that", [this]()
		{
			UModularUITestMenu& Sliding = Menus->OpenFully(UI_Layer_Menu);
			UModularUITestButton& Anchor = AddSmallButton(Sliding);
			for (const bool bSaysBesideWhat : { true, false })
			{
				// In from the right, where the menu has room beside it all the way.
				Sliding.SetRenderTranslation(FVector2D(40.0, 0.0));
				Menus->PassFrame();
				StepTo(Anchor);
				UModularUITestContextMenu& Menu = OpenBeside(bSaysBesideWhat ? &Anchor : nullptr);

				// It only knows where it is itself once it has been drawn.
				Menus->PassFrame([&Sliding]() { Sliding.SetRenderTranslation(FVector2D(30.0, 0.0)); });
				FString Gaps;
				for (const double Next : { 20.0, 10.0, 5.0, 0.0, 0.0, 100.0, 100.0 })
				{
					Menus->PassFrame([&]()
					{
						Gaps.Appendf(TEXT("%d "), GetGap(Menu, Anchor));
						Sliding.SetRenderTranslation(FVector2D(Next, 0.0));
					});
				}
				TestEqual(FString::Printf(TEXT("How far it is from %s in each picture"), bSaysBesideWhat ? TEXT("what it was told to open beside") : TEXT("what was lit")),
					Gaps, TEXT("0 0 0 0 0 0 -100 "));
				Menu.CloseMenuNow();
				Menus->PassFrame();
			}
		});

		It("opens beside where that is as the menu shows, a while after it was told, such as on a layer that first fades out what it showed before", [this]()
		{
			UModularUITestMenu& Under = Menus->OpenFully(UI_Layer_Menu);
			UModularUITestButton& Anchor = AddSmallButton(Under);
			Menus->PassFrame();
			UModularUITestContextMenu& Menu = *CreateWidget<UModularUITestContextMenu>(&Under, UModularUITestContextMenu::StaticClass());
			Menu.AddEntry(FModularMenuEntry());
			Menu.SetAnchorWidget(&Anchor);
			Menus->PassFrames(3);
			Under.SetRenderTranslation(FVector2D(30.0, 0.0));
			Menus->PassFrame();
			Menus->GetSubsystem().GetLayer(UI_Layer_Modal)->AddWidgetInstance(Menu);
			Menus->PassFrames(2);
			TestEqual(TEXT("How far it is from what it opened beside"), GetGap(Menu, Anchor), 0);
		});

		It("comes to rest beside something that never stands still, such as a button that pulses", [this]()
		{
			UModularUITestMenu& Under = Menus->OpenFully(UI_Layer_Menu);
			UModularUITestButton& Anchor = AddSmallButton(Under);
			Menus->PassFrame();
			UModularUITestContextMenu& Menu = OpenBeside(&Anchor);
			TSet<int32> Places;
			for (int32 Frame = 0; Frame < 50; ++Frame)
			{
				Menus->PassFrame([&]()
				{
					if (Frame >= 45)
					{
						Places.Add(FMath::RoundToInt32(Menu.GetMenu().GetCachedGeometry().GetAbsolutePosition().X));
					}
					Anchor.SetRenderTranslation(FVector2D(Frame % 2 ? 0.0 : 10.0, 0.0));
				});
			}
			TestEqual(TEXT("Places it's drawn at after more than a second"), Places.Num(), 1);
		});

#if WITH_EDITOR
		It("says as it's compiled that it can't ask, when it has some of what a question takes but not all, such as a misspelled button", [this]()
		{
			struct FCase { TArray<FName> Parts; bool bInDialog; FName Missing; };
			const FName Panel = TEXT("PromptPanel");
			const FName Confirm = TEXT("ConfirmButton");
			const FName Cancel = TEXT("CancelButton");
			const FName Answers = TEXT("AnswerPanel");
			const TArray<FCase> Cases =
			{
				{ {}, false, NAME_None },
				{ { Panel, Confirm, Cancel }, false, NAME_None },
				{ { Panel, Confirm }, false, NAME_None },
				{ { Panel, Answers }, false, NAME_None },
				{ { Panel, Cancel, TEXT("ConfirmButon") }, false, Confirm },
				{ { Panel, Cancel, Answers }, false, Confirm },
				{ { Panel, TEXT("QuantitySlider") }, false, Confirm },
				{ { Confirm, Cancel, TEXT("PromptPanle") }, false, Panel },
				{ { TEXT("PromptText") }, false, Panel },
				{ { Cancel }, true, NAME_None },
			};
			for (const FCase& Case : Cases)
			{
				const TStrongObjectPtr<UWidgetTree> Designer(NewObject<UWidgetTree>());
				UVerticalBox* Root = Designer->ConstructWidget<UVerticalBox>();
				Designer->RootWidget = Root;
				FString Parts;
				for (const FName Part : Case.Parts)
				{
					Root->AddChild(Designer->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass(), Part));
					Parts += Part.ToString() + TEXT(" ");
				}

				const TStrongObjectPtr<UModularUITestContextMenu> Menu(NewObject<UModularUITestContextMenu>());
				if (Case.bInDialog)
				{
					Menu->AskInDialog();
				}
				FModularUITestCompilerLog Log;
				Menu->ValidateCompiledWidgetTree(*Designer, Log);
				const FString* Said = Log.Said.FindByPredicate([](const FString& Message) { return Message.Contains(TEXT("can't ask")); });
				const FString What = FString::Printf(TEXT("With %s%s, it says: %s"), Parts.IsEmpty() ? TEXT("nothing") : *Parts.TrimEnd(), Case.bInDialog ? TEXT(", asking in a dialog") : TEXT(""),
					Said ? **Said : TEXT("nothing"));
				TestEqual(What, Said != nullptr, !Case.Missing.IsNone());
				TestTrue(What + TEXT(". It names the one that's missing"), !Said || Said->Contains(FString::Printf(TEXT("none named %s,"), *Case.Missing.ToString())));
			}
		});
#endif
	});

	Describe("The game", [this]()
	{
		It("gets a key pressed once the menu has closed, even before it has the input back, and not the one that closed it", [this]()
		{
			UModularUITestMenu& Closing = Menus->OpenFully(UI_Layer_Menu);
			Menus->Press(EKeys::Q);
			Closing.CloseWidget();
			Menus->Press(EKeys::R);
			TestFalse(TEXT("Before it has the input, the key is down in the game"), Menus->IsDownInGame(EKeys::R));
			Menus->PassFrames(2);
			TestTrue(TEXT("With the input, the key is down in the game"), Menus->IsDownInGame(EKeys::R));
			TestFalse(TEXT("The one that closed the menu is"), Menus->IsDownInGame(EKeys::Q));
			Menus->Release(EKeys::Q);
			Menus->Release(EKeys::R);
		});

		It("gets a key that's let go again before that, too, and has it down for a frame", [this]()
		{
			UModularUITestMenu& Closing = Menus->OpenFully(UI_Layer_Menu);
			Closing.CloseWidget();
			Menus->Press(EKeys::R);
			Menus->Release(EKeys::R);
			int32 FramesDown = 0;
			for (int32 Frame = 0; Frame < 6; ++Frame)
			{
				Menus->PassFrame();
				FramesDown += Menus->IsDownInGame(EKeys::R) ? 1 : 0;
			}
			TestEqual(TEXT("Frames with the key down in the game"), FramesDown, 1);
			TestFalse(TEXT("After them, it still is"), Menus->IsDownInGame(EKeys::R));
		});

		It("gets a gamepad's Accept as itself, and not as the click that Common UI makes of it", [this]()
		{
			UModularUITestMenu& Closing = Menus->OpenFully(UI_Layer_Menu);
			Closing.CloseWidget();
			Menus->Press(EKeys::Gamepad_FaceButton_Bottom);
			Menus->GetInput().SetIsGamepadSimulatedClick(true);
			Menus->PressMouse();
			Menus->GetInput().SetIsGamepadSimulatedClick(false);
			Menus->PassFrames(2);
			TestTrue(TEXT("Accept is down in the game"), Menus->IsDownInGame(EKeys::Gamepad_FaceButton_Bottom));
			TestFalse(TEXT("The left mouse button is"), Menus->IsDownInGame(EKeys::LeftMouseButton));
			Menus->ReleaseMouse();
			Menus->Release(EKeys::Gamepad_FaceButton_Bottom);
		});

		It("goes on with a key held through the menu only for an action that's held through menus", [this]()
		{
			MapWalk();
			const TGuardValue<TArray<TSoftObjectPtr<UInputAction>>> HeldThroughMenus(GetMutableDefault<UModularUISettings>()->ActionsHeldThroughMenus, { Walk.Get() });

			Menus->Press(EKeys::W);
			Menus->Press(EKeys::R);
			UModularUITestMenu& Closing = Menus->OpenFully(UI_Layer_Menu);
			Closing.CloseWidget();
			Menus->PassFrames(2);
			TestTrue(TEXT("W is down in the game"), Menus->IsDownInGame(EKeys::W));
			TestFalse(TEXT("R is"), Menus->IsDownInGame(EKeys::R));
			TestTrue(TEXT("As the system repeats it, R is kept from the game"), Menus->Press(EKeys::R, /*bIsRepeat*/ true));
			Menus->Release(EKeys::R);
			TestFalse(TEXT("Let go and pressed again, it still is"), Menus->Press(EKeys::R));
			Menus->Release(EKeys::R);
			Menus->Release(EKeys::W);
		});

		It("goes on with such a key when it maps its keys again only after it has the input back, too", [this]()
		{
			const TGuardValue<TArray<TSoftObjectPtr<UInputAction>>> HeldThroughMenus(GetMutableDefault<UModularUISettings>()->ActionsHeldThroughMenus, { Walk.Get() });
			Menus->Press(EKeys::W);
			UModularUITestMenu& Closing = Menus->OpenFully(UI_Layer_Menu);
			Closing.CloseWidget();
			Menus->PassFrames(4);
			TestFalse(TEXT("Before, W is down in the game"), Menus->IsDownInGame(EKeys::W));
			MapWalk();
			Menus->PassFrame();
			TestTrue(TEXT("After, W is down in the game"), Menus->IsDownInGame(EKeys::W));
			Menus->Release(EKeys::W);
		});

		It("goes on with such a key after a menu that paused it, too, which has it forget its keys only once that menu has closed", [this]()
		{
			MapWalk();
			const TGuardValue<TArray<TSoftObjectPtr<UInputAction>>> HeldThroughMenus(GetMutableDefault<UModularUISettings>()->ActionsHeldThroughMenus, { Walk.Get() });
			Menus->Press(EKeys::W);
			UModularUITestMenu& Closing = Menus->Open(UI_Layer_Menu, EModularUIInputMode::Menu, /*bPausesGame*/ true);
			Menus->PassFrames(5);
			TestTrue(TEXT("The game is paused"), Menus->GetWorld().IsPaused());

			Closing.CloseWidget();
			Menus->PassFrames(4);
			TestFalse(TEXT("The game is still paused"), Menus->GetWorld().IsPaused());
			TestTrue(TEXT("W is down in the game"), Menus->IsDownInGame(EKeys::W));
			Menus->Release(EKeys::W);
			TestFalse(TEXT("Let go, it still is"), Menus->IsDownInGame(EKeys::W));
		});

		It("goes on with such a key let go and pressed again around when it forgets its keys, too, which it gets by itself", [this]()
		{
			MapWalk();
			const TGuardValue<TArray<TSoftObjectPtr<UInputAction>>> HeldThroughMenus(GetMutableDefault<UModularUISettings>()->ActionsHeldThroughMenus, { Walk.Get() });
			Menus->Press(EKeys::W);
			for (const bool bHasForgotten : { false, true })
			{
				UModularUITestMenu& Closing = Menus->Open(UI_Layer_Menu, EModularUIInputMode::Menu, /*bPausesGame*/ true);
				Menus->PassFrames(5);
				if (bHasForgotten)
				{
					Closing.CloseWidget();
					Menus->PassFrame();
				}
				else
				{
					// Closed after the world has moved on, such as by a key held long enough, so the game has the input before it forgets its keys.
					Menus->PassFrame([&Closing]() { Closing.CloseWidget(); });
				}
				Menus->Release(EKeys::W);
				Menus->Press(EKeys::W);
				Menus->PassFrames(4);
				TestTrue(bHasForgotten ? TEXT("Pressed again after, W is down in the game") : TEXT("Pressed again before, W is down in the game"), Menus->IsDownInGame(EKeys::W));
			}
			Menus->Release(EKeys::W);
		});
	});

	Describe("A player who picks up a gamepad", [this]()
	{
		It("presses what's highlighted, as the cursor belongs on its middle, where Accept clicks", [this]()
		{
			// Where it belongs, that is: it's only moved there in the game's own window, which a test doesn't have.
			UModularUITestMenu& Open = Menus->OpenFully(UI_Layer_Menu);
			for (UModularUITestButton* Button : { Open.Second.Get(), Open.First.Get() })
			{
				StepTo(*Button);
				TSharedPtr<SWidget> Target;
				FVector2D Center = FVector2D::ZeroVector;
				TestTrue(TEXT("There's a place for the cursor"), ModularUI::FindCursorTarget(&Menus->GetLocalPlayer(), Target, Center));
				TestTrue(TEXT("It's on the highlighted button"), Button->GetCachedGeometry().IsUnderLocation(Center));
			}
		});

		It("finds the highlight where it was, rather than where the menu starts", [this]()
		{
			UModularUITestMenu& Open = Menus->OpenFully(UI_Layer_Menu);
			StepTo(*Open.Second);
			Menus->PassFrame();

			Menus->GetInput().SetCurrentInputType(ECommonInputType::Gamepad);
			TestTrue(TEXT("Common UI, which asks then where focus goes, is told that it stays where it is"), Open.GetDesiredFocusTarget() == Open.Second);

			Menus->PassFrame();
			TestTrue(TEXT("A Blueprint that asks later on purpose, such as once it changed what it shows, is told where the menu starts"),
				Open.GetDesiredFocusTarget() == Open.First);
		});

		It("finds it there after a change back in the same frame, too, such as one that a key pressed for the player makes", [this]()
		{
			UModularUITestMenu& Open = Menus->OpenFully(UI_Layer_Menu);
			StepTo(*Open.Second);
			Menus->PassFrame();
			Menus->GetInput().SetCurrentInputType(ECommonInputType::Gamepad);
			Menus->GetInput().SetCurrentInputType(ECommonInputType::MouseAndKeyboard);
			TestTrue(TEXT("Common UI is told that focus stays where it is"), Open.GetDesiredFocusTarget() == Open.Second);
		});

		It("finds it there beside a page, too, which is what Common UI asks then", [this]()
		{
			UModularUITestMenu& Open = Menus->OpenFully(UI_Layer_Menu);
			UModularUITestMenu& Page = Open.AddPage();
			UModularUITestMenu& Next = Open.AddPage();
			Menus->PassFrames(8);
			StepTo(*Open.Second);
			Menus->PassFrame();
			Menus->GetInput().SetCurrentInputType(ECommonInputType::Gamepad);
			TestTrue(TEXT("The page says that focus stays where it is"), Page.GetDesiredFocusTarget() == Open.Second);
			TestTrue(TEXT("Asked for its own start, such as by a tab list, it says that"), Page.FindFocusTarget() == Page.First);

			// The press that changed the input method can be the one that turns the page.
			Menus->PassFrame();
			StepTo(*Page.Second);
			Menus->PassFrame();
			Menus->GetInput().SetCurrentInputType(ECommonInputType::MouseAndKeyboard);
			TestTrue(TEXT("Focus on the page stays there"), Page.GetDesiredFocusTarget() == Page.Second);
			Open.GetPages().SetActiveWidgetIndex(1);
			TestTrue(TEXT("Focus on a page left for another doesn't"), Next.GetDesiredFocusTarget() == Next.First);
		});
	});

	Describe("The gamepad in use", [this]()
	{
		BeforeEach([this]()
		{
			Menus->GetInput().SetCurrentInputType(ECommonInputType::Gamepad);
			Menus->TapGamepad(FInputDeviceId::CreateFromInternalId(7), EKeys::Gamepad_LeftStick_Up);
		});

		It("is missed by every open menu and the HUD when it's disconnected, once, until the player uses it again", [this]()
		{
			UModularUITestMenu& Open = Menus->OpenFully(UI_Layer_Menu);
			const FInputDeviceId Gamepad = FInputDeviceId::CreateFromInternalId(7);
			Menus->DisconnectGamepad(Gamepad);
			TestEqual(TEXT("What the HUD hears"), Menus->HUD->Events.Take(), TEXT("NativeOnGamepadDisconnected"));
			TestEqual(TEXT("What the menu hears"), Open.Events.Take(), TEXT("NativeOnGamepadDisconnected"));

			Menus->DisconnectGamepad(Gamepad);
			TestEqual(TEXT("When the system says so again"), Menus->HUD->Events.Take(), TEXT(""));
			Menus->TapGamepad(Gamepad, EKeys::Gamepad_FaceButton_Bottom);
			Menus->DisconnectGamepad(Gamepad);
			TestEqual(TEXT("Used again since, and disconnected again"), Menus->HUD->Events.Take(), TEXT("NativeOnGamepadDisconnected"));
		});

		It("is the one that this player pressed something on last", [this]()
		{
			const FInputDeviceId Other = FInputDeviceId::CreateFromInternalId(8);
			Menus->DisconnectGamepad(Other);
			TestEqual(TEXT("When one goes that nobody has used"), Menus->HUD->Events.Take(), TEXT(""));

			Menus->TapGamepad(Other, EKeys::Gamepad_FaceButton_Bottom, /*UserIndex*/ 1);
			Menus->DisconnectGamepad(Other);
			TestEqual(TEXT("When another player's goes"), Menus->HUD->Events.Take(), TEXT(""));

			Menus->TapGamepad(Other, EKeys::Gamepad_FaceButton_Bottom);
			Menus->DisconnectGamepad(FInputDeviceId::CreateFromInternalId(7));
			TestEqual(TEXT("When the one goes that the player has changed for another"), Menus->HUD->Events.Take(), TEXT(""));
			Menus->DisconnectGamepad(Other);
			TestEqual(TEXT("When that other one goes"), Menus->HUD->Events.Take(), TEXT("NativeOnGamepadDisconnected"));
		});

		It("isn't missed by a player who uses the mouse and keyboard by then", [this]()
		{
			Menus->GetInput().SetCurrentInputType(ECommonInputType::MouseAndKeyboard);
			Menus->DisconnectGamepad(FInputDeviceId::CreateFromInternalId(7));
			TestEqual(TEXT("What the HUD hears"), Menus->HUD->Events.Take(), TEXT(""));
		});
	});

	Describe("An action bar's button", [this]()
	{
		It("presses what's highlighted for an Accept that goes to the highlighted button, such as Select", [this]()
		{
			UModularUITestMenu& Open = Menus->OpenFully(UI_Layer_Menu);
			StepTo(*Open.Second);
			ClickAction(Open, INVTEXT("Select"));
			TestEqual(TEXT("Clicks on the highlighted button"), Open.Second->Clicks, 1);
			TestEqual(TEXT("Clicks on the other"), Open.First->Clicks, 0);
		});

		It("does so even when the click took focus off the menu", [this]()
		{
			UModularUITestMenu& Open = Menus->OpenFully(UI_Layer_Menu);
			StepTo(*Open.Second);
			Menus->FocusGame();
			ClickAction(Open, INVTEXT("Select"));
			TestEqual(TEXT("Clicks on the highlighted button"), Open.Second->Clicks, 1);
			TestEqual(TEXT("Clicks under the menu"), Menus->HUD->First->Clicks, 0);
		});

		It("leaves what the player plays with as it is, though it presses Enter for them", [this]()
		{
			UModularUITestMenu& Open = Menus->OpenFully(UI_Layer_Menu);
			StepTo(*Open.Second);
			Menus->GetInput().SetCurrentInputType(ECommonInputType::Gamepad);

			// In the game, Common UI takes the key for the player's own. In the editor, it only goes by keys pressed in the game's viewport.
			Open.Second->OnClicked().AddWeakLambda(Open.Second.Get(), [this]() { Menus->GetInput().SetCurrentInputType(ECommonInputType::MouseAndKeyboard); });
			ClickAction(Open, INVTEXT("Select"));
			TestEqual(TEXT("Clicks on the highlighted button"), Open.Second->Clicks, 1);
			TestTrue(TEXT("They still play with the gamepad"), Menus->GetInput().GetCurrentInputType() == ECommonInputType::Gamepad);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
