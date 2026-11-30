#include "ModularButtonHold.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Misc/AutomationTest.h"

BEGIN_DEFINE_SPEC(FModularButtonHoldSpec, "ModularUI.ButtonHold", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	/** Compares margins by their text, so a failure says which margin it got. */
	void TestMargin(const TCHAR* What, const FMargin& Actual, const FMargin& Expected)
	{
		TestEqual(What, FString::Printf(TEXT("%g, %g, %g, %g"), Actual.Left, Actual.Top, Actual.Right, Actual.Bottom),
			FString::Printf(TEXT("%g, %g, %g, %g"), Expected.Left, Expected.Top, Expected.Right, Expected.Bottom));
	}
END_DEFINE_SPEC(FModularButtonHoldSpec)

void FModularButtonHoldSpec::Define()
{
	Describe("A hold fill under the button Style's Button Padding", [this]()
	{
		It("reaches the button's edges, with its slot's own Padding counted from them", [this]()
		{
			const FMargin ButtonPadding(16.0f, 8.0f);
			TestMargin(TEXT("Flush"), FModularButtonHold::GetFillPadding(FMargin(0.0f), ButtonPadding, true), FMargin(-16.0f, -8.0f));
			TestMargin(TEXT("Inset by 2"), FModularButtonHold::GetFillPadding(FMargin(2.0f), ButtonPadding, true), FMargin(-14.0f, -6.0f));
			TestMargin(TEXT("Inside the padding"), FModularButtonHold::GetFillPadding(FMargin(2.0f), ButtonPadding, false), FMargin(2.0f));
		});

		It("never moves further each time the Style is applied, and follows the Style and the designer", [this]()
		{
			UOverlay* Overlay = NewObject<UOverlay>();
			UImage* Fill = NewObject<UImage>();
			UOverlaySlot* FillSlot = Overlay->AddChildToOverlay(Fill);
			FillSlot->SetPadding(FMargin(2.0f));

			FModularButtonHold Hold;
			Hold.SetFill(Fill, TEXT("Progress"), 0.0f, TFunction<void(float)>());
			Hold.SetButtonPadding(FMargin(16.0f, 8.0f), true);
			TestMargin(TEXT("Applied"), FillSlot->GetPadding(), FMargin(-14.0f, -6.0f));

			Hold.SetButtonPadding(FMargin(16.0f, 8.0f), true);
			Hold.SetFill(Fill, TEXT("Progress"), 0.0f, TFunction<void(float)>());
			Hold.SetButtonPadding(FMargin(16.0f, 8.0f), true);
			TestMargin(TEXT("Applied again, and constructed again"), FillSlot->GetPadding(), FMargin(-14.0f, -6.0f));

			Hold.SetButtonPadding(FMargin(4.0f), true);
			TestMargin(TEXT("Another Style"), FillSlot->GetPadding(), FMargin(-2.0f));

			FillSlot->SetPadding(FMargin(0.0f));
			Hold.SetButtonPadding(FMargin(4.0f), true);
			TestMargin(TEXT("The designer's own Padding"), FillSlot->GetPadding(), FMargin(-4.0f));

			Hold.SetButtonPadding(FMargin(4.0f), false);
			TestMargin(TEXT("Not covering"), FillSlot->GetPadding(), FMargin(0.0f));
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
