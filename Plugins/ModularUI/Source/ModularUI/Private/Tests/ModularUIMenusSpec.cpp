#include "ModularActivatableWidget.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/World.h"
#include "EnhancedInputSubsystems.h"
#include "InputMappingContext.h"
#include "Misc/AutomationTest.h"
#include "UObject/StrongObjectPtr.h"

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
	UModularUITestPrompt& Ask(UModularUITestAsker& Asker);

	/** Steps to a button, as the arrow keys do. */
	void StepTo(UWidget& Widget);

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

UModularUITestPrompt& FModularUIMenusSpec::Ask(UModularUITestAsker& Asker)
{
	return *Menus->GetSubsystem().PushWidgetToLayer<UModularUITestPrompt>(ModularUIGameplayTags::UI_Layer_Modal, UModularUITestPrompt::StaticClass(), [&Asker](UModularUITestPrompt& Dialog)
	{
		Dialog.OnAnswered.AddUniqueDynamic(&Asker, &UModularUITestAsker::HearAnswer);
	});
}

void FModularUIMenusSpec::StepTo(UWidget& Widget)
{
	TestTrue(TEXT("The player steps there"), UModularUICursorSubsystem::Get(&Menus->GetLocalPlayer())->StepTo(&Widget));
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
			UModularUITestMenu& Closing = Menus->OpenFully(UI_Layer_Menu);
			UModularTabListWidget& Tabs = Closing.AddTabs();
			Menus->PassFrame();
			StepTo(*Closing.First);
			Tabs.OpenTabAtIndex(1);
			Menus->PassFrames(5);
			TestFalse(TEXT("On the second page, the first is drawn"), ModularUI::IsWidgetDrawn(*Closing.First));

			// In a game, Common UI gives the focus to what's under the menu.
			Tabs.OpenTabAtIndex(0);
			Closing.CloseWidget();
			FSlateApplication::Get().SetUserFocus(0, Menus->HUD->First->GetCachedWidget());
			Menus->PassFrame();
			TestTrue(TEXT("As the menu goes, the first page, where focus was, is drawn"), ModularUI::IsWidgetDrawn(*Closing.First));
			TestTrue(TEXT("Focus stays with what's under the menu"), Menus->HasFocus(*Menus->HUD->First));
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
		It("tells its answer to whoever asked it, and not to whoever asks the next one as they hear it", [this]()
		{
			const TStrongObjectPtr<UModularUITestAsker> First(NewObject<UModularUITestAsker>());
			const TStrongObjectPtr<UModularUITestAsker> Next(NewObject<UModularUITestAsker>());
			UModularUITestPrompt& Dialog = Ask(*First);
			Dialog.SetOnAnswered([this, &Dialog, &Next](bool, int32)
			{
				TestTrue(TEXT("Common UI uses the same dialog for the next question"), &Ask(*Next) == &Dialog);
			});
			Menus->PassFrames(2);
			Dialog.Confirm();
			TestEqual(TEXT("Who asked the first question heard"), First->Events.Take(), TEXT("Yes"));
			TestEqual(TEXT("Who asks the next one heard"), Next->Events.Take(), TEXT(""));
			TestTrue(TEXT("It's open for the next one"), Dialog.IsActivated());
		});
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
			FSlateApplication::Get().SetUserFocus(0, Menus->HUD->First->GetCachedWidget());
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
