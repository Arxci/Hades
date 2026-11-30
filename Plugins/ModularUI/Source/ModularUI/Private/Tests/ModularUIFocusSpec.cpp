#include "ModularUIFocus.h"
#include "ModularUICursorSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

BEGIN_DEFINE_SPEC(FModularUIFocusSpec, "ModularUI.Focus", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FModularUIFocusSpec)

void FModularUIFocusSpec::Define()
{
	Describe("A menu keeping focus", [this]()
	{
		It("takes focus back from nothing, the game viewport and itself, where no key can reach anything on it", [this]()
		{
			TestTrue(TEXT("Nothing"), ModularUI::ShouldFocusReturn(ModularUI::EFocusPlace::Nothing, true));
			TestTrue(TEXT("The game viewport"), ModularUI::ShouldFocusReturn(ModularUI::EFocusPlace::GameViewport, true));
			TestTrue(TEXT("The menu itself"), ModularUI::ShouldFocusReturn(ModularUI::EFocusPlace::WidgetItself, true));
		});

		It("leaves focus that's on it, or that something else took", [this]()
		{
			TestFalse(TEXT("On one of its buttons"), ModularUI::ShouldFocusReturn(ModularUI::EFocusPlace::InsideWidget, true));
			TestFalse(TEXT("On a dialog over it, or another window"), ModularUI::ShouldFocusReturn(ModularUI::EFocusPlace::Elsewhere, true));
		});

		It("leaves nothing focused while the game's window isn't the active one", [this]()
		{
			TestFalse(TEXT("Another application in front"), ModularUI::ShouldFocusReturn(ModularUI::EFocusPlace::Nothing, false));
		});
	});

	Describe("A widget's navigation edge", [this]()
	{
		It("keeps the arrow keys and a gamepad on the widget, or wraps them, where nothing else set navigation", [this]()
		{
			const FNavigationReply Escape = FNavigationReply::Escape();
			TestTrue(TEXT("Stop"), ModularUI::MakeEdgeReply(EModularNavigationEdge::Stop, EUINavigation::Down, Escape).GetBoundaryRule() == EUINavigationRule::Stop);
			TestTrue(TEXT("Wrap"), ModularUI::MakeEdgeReply(EModularNavigationEdge::Wrap, EUINavigation::Left, Escape).GetBoundaryRule() == EUINavigationRule::Wrap);
			TestTrue(TEXT("Leave"), ModularUI::MakeEdgeReply(EModularNavigationEdge::Leave, EUINavigation::Up, Escape).GetBoundaryRule() == EUINavigationRule::Escape);
		});

		It("leaves navigation set in the designer, and Tab, as they are", [this]()
		{
			TestTrue(TEXT("Set to Stop in the designer"), ModularUI::MakeEdgeReply(EModularNavigationEdge::Wrap, EUINavigation::Right, FNavigationReply::Stop()).GetBoundaryRule() == EUINavigationRule::Stop);
			TestTrue(TEXT("Tab"), ModularUI::MakeEdgeReply(EModularNavigationEdge::Wrap, EUINavigation::Next, FNavigationReply::Escape()).GetBoundaryRule() == EUINavigationRule::Escape);
		});
	});

	Describe("The mouse taking over from the keyboard", [this]()
	{
		It("waits until the cursor has moved two pixels from where it rests", [this]()
		{
			const FVector2D Rest(100.0, 100.0);
			TestFalse(TEXT("Still"), ModularUI::HasMouseMoved(Rest, Rest));
			TestFalse(TEXT("One pixel each way, as a cursor moved onto a widget can land"), ModularUI::HasMouseMoved(Rest, FVector2D(101.0, 101.0)));
			TestTrue(TEXT("Two pixels"), ModularUI::HasMouseMoved(Rest, FVector2D(102.0, 100.0)));
		});
	});

	Describe("The first step after the mouse", [this]()
	{
		It("only shows where focus is for the first press while the player points with the mouse", [this]()
		{
			TestTrue(TEXT("First press after the mouse"), ModularUI::IsFirstStep(true, false, false));
			TestFalse(TEXT("Once stepping has begun"), ModularUI::IsFirstStep(true, true, false));
			TestFalse(TEXT("A held key repeating"), ModularUI::IsFirstStep(true, false, true));
		});

		It("always moves with First Press Shows Focus off", [this]()
		{
			TestFalse(TEXT("First press after the mouse"), ModularUI::IsFirstStep(false, false, false));
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
