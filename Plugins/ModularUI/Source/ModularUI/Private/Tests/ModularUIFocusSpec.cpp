#include "ModularUIFocus.h"
#include "ModularUINavigationState.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

BEGIN_DEFINE_SPEC(FModularUIFocusSpec, "ModularUI.Focus", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	/** A widget as the search for where focus starts meets it, in designer order. */
	static ModularUI::FFocusStartCandidate MakeCandidate(int32 Depth, bool bFocusable, bool bVisible = true, bool bEnabled = true)
	{
		ModularUI::FFocusStartCandidate Candidate;
		Candidate.Depth = Depth;
		Candidate.bFocusable = bFocusable;
		Candidate.bVisible = bVisible;
		Candidate.bEnabled = bEnabled;
		return Candidate;
	}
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

		It("takes focus back from a widget under a menu that has the input, such as one Tab reached", [this]()
		{
			TestTrue(TEXT("Under a menu"), ModularUI::ShouldFocusReturn(ModularUI::EFocusPlace::UnderModal, true));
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

		It("keeps Tab and Shift+Tab on the widget, or wraps them, as it does the directions", [this]()
		{
			const FNavigationReply Escape = FNavigationReply::Escape();
			TestTrue(TEXT("Tab, Stop"), ModularUI::MakeEdgeReply(EModularNavigationEdge::Stop, EUINavigation::Next, Escape).GetBoundaryRule() == EUINavigationRule::Stop);
			TestTrue(TEXT("Shift+Tab, Stop"), ModularUI::MakeEdgeReply(EModularNavigationEdge::Stop, EUINavigation::Previous, Escape).GetBoundaryRule() == EUINavigationRule::Stop);
			TestTrue(TEXT("Tab, Wrap"), ModularUI::MakeEdgeReply(EModularNavigationEdge::Wrap, EUINavigation::Next, Escape).GetBoundaryRule() == EUINavigationRule::Wrap);
			TestTrue(TEXT("Shift+Tab, Wrap"), ModularUI::MakeEdgeReply(EModularNavigationEdge::Wrap, EUINavigation::Previous, Escape).GetBoundaryRule() == EUINavigationRule::Wrap);
			TestTrue(TEXT("Tab, Leave"), ModularUI::MakeEdgeReply(EModularNavigationEdge::Leave, EUINavigation::Next, Escape).GetBoundaryRule() == EUINavigationRule::Escape);
		});

		It("leaves navigation set in the designer, and anything but a direction or Tab, as they are", [this]()
		{
			TestTrue(TEXT("Set to Stop in the designer"), ModularUI::MakeEdgeReply(EModularNavigationEdge::Wrap, EUINavigation::Right, FNavigationReply::Stop()).GetBoundaryRule() == EUINavigationRule::Stop);
			TestTrue(TEXT("Tab set to Stop in the designer"), ModularUI::MakeEdgeReply(EModularNavigationEdge::Wrap, EUINavigation::Next, FNavigationReply::Stop()).GetBoundaryRule() == EUINavigationRule::Stop);
			TestTrue(TEXT("No direction"), ModularUI::MakeEdgeReply(EModularNavigationEdge::Wrap, EUINavigation::Invalid, FNavigationReply::Escape()).GetBoundaryRule() == EUINavigationRule::Escape);
		});
	});

	Describe("Where focus starts on a menu without a Desired Focus Target", [this]()
	{
		It("is the first widget that can take focus, in designer order", [this]()
		{
			// A panel holding a title and two buttons.
			const TArray<ModularUI::FFocusStartCandidate> Candidates = { MakeCandidate(0, false), MakeCandidate(1, false), MakeCandidate(1, true), MakeCandidate(1, true) };
			TestEqual(TEXT("The first button"), ModularUI::FindFocusStartIndex(Candidates), 2);
		});

		It("looks inside what comes first before what comes after it, such as a child user widget's buttons", [this]()
		{
			// A child user widget holding a button, then a button after it.
			const TArray<ModularUI::FFocusStartCandidate> Candidates = { MakeCandidate(0, false), MakeCandidate(1, false), MakeCandidate(2, true), MakeCandidate(0, true) };
			TestEqual(TEXT("The button inside the child"), ModularUI::FindFocusStartIndex(Candidates), 2);
		});

		It("passes over hidden or disabled buttons, and everything inside a hidden or disabled widget", [this]()
		{
			const TArray<ModularUI::FFocusStartCandidate> Candidates = {
				MakeCandidate(0, true, /*bVisible*/ false),
				MakeCandidate(0, true, /*bVisible*/ true, /*bEnabled*/ false),
				MakeCandidate(0, false, /*bVisible*/ false),
				MakeCandidate(1, true),
				MakeCandidate(2, true),
				MakeCandidate(0, false, /*bVisible*/ true, /*bEnabled*/ false),
				MakeCandidate(1, true),
				MakeCandidate(0, true) };
			TestEqual(TEXT("The first button outside them"), ModularUI::FindFocusStartIndex(Candidates), 7);
		});

		It("finds nothing where nothing can take focus", [this]()
		{
			const TArray<ModularUI::FFocusStartCandidate> Candidates = { MakeCandidate(0, false), MakeCandidate(1, false) };
			const TArray<ModularUI::FFocusStartCandidate> NoCandidates;
			TestEqual(TEXT("Nothing focusable"), ModularUI::FindFocusStartIndex(Candidates), static_cast<int32>(INDEX_NONE));
			TestEqual(TEXT("Nothing at all"), ModularUI::FindFocusStartIndex(NoCandidates), static_cast<int32>(INDEX_NONE));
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

	Describe("The highlight", [this]()
	{
		It("never shows on a widget without focus", [this]()
		{
			for (int32 Case = 0; Case < 8; ++Case)
			{
				const bool bStepping = (Case & 1) != 0;
				const bool bPointerOn = (Case & 2) != 0;
				const bool bAlwaysShowHighlight = (Case & 4) != 0;
				TestFalse(*FString::Printf(TEXT("Stepping %s, pointer on it %s, Always Show Highlight %s"), bStepping ? TEXT("yes") : TEXT("no"),
					bPointerOn ? TEXT("yes") : TEXT("no"), bAlwaysShowHighlight ? TEXT("on") : TEXT("off")),
					ModularUI::ShouldShowHighlight(false, bStepping, bPointerOn, bAlwaysShowHighlight));
			}
		});

		It("shows on the focused widget while the player steps with the keys or a gamepad, wherever the pointer is", [this]()
		{
			TestTrue(TEXT("Pointer elsewhere, Always Show Highlight off"), ModularUI::ShouldShowHighlight(true, true, false, false));
			TestTrue(TEXT("Hidden cursor on it"), ModularUI::ShouldShowHighlight(true, true, true, false));
		});

		It("shows on the focused widget the pointer is on", [this]()
		{
			TestTrue(TEXT("Always Show Highlight off"), ModularUI::ShouldShowHighlight(true, false, true, false));
			TestTrue(TEXT("Always Show Highlight on"), ModularUI::ShouldShowHighlight(true, false, true, true));
		});

		It("stays on the focused widget with Always Show Highlight while the pointer is over nothing", [this]()
		{
			TestTrue(TEXT("Always Show Highlight on"), ModularUI::ShouldShowHighlight(true, false, false, true));
			TestFalse(TEXT("Always Show Highlight off"), ModularUI::ShouldShowHighlight(true, false, false, false));
		});
	});

	Describe("A still pointer", [this]()
	{
		It("takes the highlight as a menu takes input back, while the player points, with either Always Show Highlight setting", [this]()
		{
			TestTrue(TEXT("Returning, pointing"), ModularUI::DoesStillPointerTakeHighlight(true, true));
		});

		It("leaves the highlight alone while the player steps with the keys or a gamepad", [this]()
		{
			TestFalse(TEXT("Returning, stepping"), ModularUI::DoesStillPointerTakeHighlight(false, true));
		});

		It("never takes the highlight as a menu opens, or as what's on it changes, under it", [this]()
		{
			TestFalse(TEXT("Not returning, pointing"), ModularUI::DoesStillPointerTakeHighlight(true, false));
			TestFalse(TEXT("Not returning, stepping"), ModularUI::DoesStillPointerTakeHighlight(false, false));
		});
	});

	Describe("A menu asked where focus should go", [this]()
	{
		It("answers with where focus was, while focus comes to it from outside, such as when a dialog over it closes", [this]()
		{
			TestTrue(TEXT("Focus on a dialog over it, or another window"), ModularUI::DoesFocusComeBackToRemembered(true, ModularUI::EFocusPlace::Elsewhere));
			TestTrue(TEXT("Focus on a widget under a menu"), ModularUI::DoesFocusComeBackToRemembered(true, ModularUI::EFocusPlace::UnderModal));
			TestTrue(TEXT("Nothing focused"), ModularUI::DoesFocusComeBackToRemembered(true, ModularUI::EFocusPlace::Nothing));
			TestTrue(TEXT("The game viewport"), ModularUI::DoesFocusComeBackToRemembered(true, ModularUI::EFocusPlace::GameViewport));
			TestTrue(TEXT("The menu itself"), ModularUI::DoesFocusComeBackToRemembered(true, ModularUI::EFocusPlace::WidgetItself));
		});

		It("answers with its designer's start while focus is on it already, or while the widget that had focus can't take it", [this]()
		{
			TestFalse(TEXT("Focus on one of its buttons"), ModularUI::DoesFocusComeBackToRemembered(true, ModularUI::EFocusPlace::InsideWidget));
			TestFalse(TEXT("Nothing remembered, focus on a dialog over it"), ModularUI::DoesFocusComeBackToRemembered(false, ModularUI::EFocusPlace::Elsewhere));
			TestFalse(TEXT("Nothing remembered, nothing focused"), ModularUI::DoesFocusComeBackToRemembered(false, ModularUI::EFocusPlace::Nothing));
		});
	});

	Describe("A widget's highlight through a focus change", [this]()
	{
		It("stays lit while the change takes focus off the widget and its menu takes focus back, such as after a press on a tab", [this]()
		{
			TestTrue(TEXT("Focused, focus leaving, the menu taking it back"), ModularUI::ShouldHoldHighlight(true, false, true));
		});

		It("goes out as it always did otherwise", [this]()
		{
			TestFalse(TEXT("Not focused"), ModularUI::ShouldHoldHighlight(false, false, true));
			TestFalse(TEXT("Focus staying on the widget, or on something inside it"), ModularUI::ShouldHoldHighlight(true, true, true));
			TestFalse(TEXT("Focus going where the menu leaves it, such as to another of its buttons, or a dialog"), ModularUI::ShouldHoldHighlight(true, false, false));
		});

		It("is let go once the widget is no longer drawn, or its menu has given focus back somewhere else, or to nothing", [this]()
		{
			TestTrue(TEXT("The widget no longer drawn"), ModularUI::ShouldReleaseHeldHighlight(false, true, false, true));
			TestTrue(TEXT("The menu open, and done giving focus back"), ModularUI::ShouldReleaseHeldHighlight(true, true, false, false));
			TestTrue(TEXT("The menu closed"), ModularUI::ShouldReleaseHeldHighlight(true, false, false, false));
		});

		It("is kept while its menu is still giving focus back, and as its menu closes", [this]()
		{
			TestFalse(TEXT("The menu open, giving focus back"), ModularUI::ShouldReleaseHeldHighlight(true, true, false, true));
			TestFalse(TEXT("The menu closing"), ModularUI::ShouldReleaseHeldHighlight(true, true, true, false));
			TestFalse(TEXT("The menu closing, deactivated already"), ModularUI::ShouldReleaseHeldHighlight(true, false, true, false));
		});
	});

	Describe("A menu's focus while it closes", [this]()
	{
		It("stays where it is through a mouse press the menu answers, the press that closes it included, so what was lit stays lit", [this]()
		{
			TestTrue(TEXT("A press while the menu is open"), ModularUI::ShouldMenuKeepFocus(true, false, true));
			TestTrue(TEXT("A press that closed the menu, or came while it closes"), ModularUI::ShouldMenuKeepFocus(true, true, true));
		});

		It("isn't taken back once lost, as a closing menu gives no focus back", [this]()
		{
			TestTrue(TEXT("Focus lost while the menu is open"), ModularUI::ShouldMenuKeepFocus(true, false, false));
			TestFalse(TEXT("Focus lost while the menu closes"), ModularUI::ShouldMenuKeepFocus(true, true, false));
		});

		It("is never kept by a menu that doesn't keep its focus, or isn't open or taking input", [this]()
		{
			TestFalse(TEXT("A press, the menu open"), ModularUI::ShouldMenuKeepFocus(false, false, true));
			TestFalse(TEXT("A press, the menu closing"), ModularUI::ShouldMenuKeepFocus(false, true, true));
			TestFalse(TEXT("Focus lost"), ModularUI::ShouldMenuKeepFocus(false, false, false));
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
