#include "Widgets/ModularPageSwitcher.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Blueprint/WidgetTree.h"
#include "CommonUserWidget.h"
#include "Components/Button.h"
#include "Components/VerticalBox.h"
#include "Containers/Ticker.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"
#include "Input/Events.h"
#include "InputCoreTypes.h"
#include "Misc/AutomationTest.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/SPanel.h"

#include "ModularUICursorSubsystem.h"
#include "Tests/ModularUITestPlayer.h"
#include "Tests/ModularUITestScreen.h"

BEGIN_DEFINE_SPEC(FModularPageSwitcherSpec, "ModularUI.PageSwitcher", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FModularUITestPlayer> Player;

	/** What the switcher is on, which says whose it is. */
	TStrongObjectPtr<UCommonUserWidget> Owner;
	UModularPageSwitcher* Switcher = nullptr;

	/** A button above the switcher, and one on each of its two pages. */
	UButton* Above = nullptr;
	UButton* First = nullptr;
	UButton* Second = nullptr;
	TUniquePtr<FModularUITestScreen> Screen;

	/** What had the keyboard before the test, such as the editor's own window. It gets it back. */
	TSharedPtr<SWidget> FocusBefore;

	/** Whether the pages can't be hit, as Common UI's guard lies over them, once the screen is drawn again: Slate looks at the guard then. */
	bool IsGuarded() const;
END_DEFINE_SPEC(FModularPageSwitcherSpec)

bool FModularPageSwitcherSpec::IsGuarded() const
{
	Screen->Draw(0.0f);
	const TSharedPtr<SWidget> Slate = Switcher->GetCachedWidget();
	return Slate->GetChildren()->GetChildAt(1)->GetVisibility().IsHitTestVisible();
}

void FModularPageSwitcherSpec::Define()
{
	BeforeEach([this]()
	{
		Player = MakeUnique<FModularUITestPlayer>(*this);
		Owner.Reset(CreateWidget<UCommonUserWidget>(Player->Controller, UCommonUserWidget::StaticClass()));
		UVerticalBox* Column = Owner->WidgetTree->ConstructWidget<UVerticalBox>();
		Owner->WidgetTree->RootWidget = Column;
		Above = Owner->WidgetTree->ConstructWidget<UButton>();
		Switcher = Owner->WidgetTree->ConstructWidget<UModularPageSwitcher>();
		Column->AddChild(Above);
		Column->AddChild(Switcher);
		First = Owner->WidgetTree->ConstructWidget<UButton>();
		Second = Owner->WidgetTree->ConstructWidget<UButton>();
		Switcher->AddChild(First);
		Switcher->AddChild(Second);
		Screen = MakeUnique<FModularUITestScreen>(Owner->TakeWidget());
		FSlateApplication::Get().RegisterVirtualWindow(Screen->GetWindow());
		Screen->Draw(0.0f);
		FocusBefore = Player->GetLocalPlayer().GetSlateUser()->GetFocusedWidget();
	});

	AfterEach([this]()
	{
		FSlateApplication::Get().UnregisterVirtualWindow(Screen->GetWindow());
		if (FocusBefore)
		{
			FSlateApplication::Get().SetUserFocus(0, FocusBefore);
		}
		FocusBefore.Reset();
		Screen.Reset();
		Above = nullptr;
		First = nullptr;
		Second = nullptr;
		Switcher = nullptr;
		Owner.Reset();
		Player.Reset();
	});

	It("keeps the pointer off a page that's still coming in, and never the arrow keys or a gamepad", [this]()
	{
		UModularUICursorSubsystem* Cursor = UModularUICursorSubsystem::Get(&Player->GetLocalPlayer());
		TestFalse(TEXT("With nothing coming in, the pages are guarded"), IsGuarded());

		Switcher->SetActiveWidgetIndex(1);
		TestTrue(TEXT("The second page comes in"), Switcher->IsPageTransitionPlaying());
		TestTrue(TEXT("The player points"), Cursor->IsPointing());
		TestTrue(TEXT("While they do, the pages are guarded"), IsGuarded());

		TestTrue(TEXT("The player steps onto the page"), Cursor->StepTo(Second));
		TestTrue(TEXT("It still comes in"), Switcher->IsPageTransitionPlaying());
		TestFalse(TEXT("While the player steps, the pages are guarded"), IsGuarded());

		FTSTicker::GetCoreTicker().Tick(1.0f);
		TestFalse(TEXT("It still comes in"), Switcher->IsPageTransitionPlaying());
		TestFalse(TEXT("Once it's in, the pages are guarded"), IsGuarded());
	});

	It("lets an arrow key onto a page as soon as it comes in", [this]()
	{
		FSlateApplication& Slate = FSlateApplication::Get();
		Slate.SetUserFocus(0, Above->GetCachedWidget());
		Switcher->SetActiveWidgetIndex(1);
		TestTrue(TEXT("While the player points, the pages are guarded"), IsGuarded());

		const FKeyEvent Down(EKeys::Down, FModifierKeysState(), 0u, /*bIsRepeat*/ false, 0, 0);
		Slate.ProcessKeyDownEvent(Down);
		Slate.ProcessKeyUpEvent(Down);
		TestTrue(TEXT("The second page still comes in"), Switcher->IsPageTransitionPlaying());
		TestTrue(TEXT("Down goes to its button"), Player->GetLocalPlayer().GetSlateUser()->HasFocus(Second->GetCachedWidget()).IsSet());
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
