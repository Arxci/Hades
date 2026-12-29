#include "ModularUICursorSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/Button.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"
#include "Misc/AutomationTest.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/SBoxPanel.h"

#include "Tests/ModularUITestPlayer.h"
#include "Tests/ModularUITestScreen.h"

BEGIN_DEFINE_SPEC(FModularUIStepToSpec, "ModularUI.StepTo", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FModularUITestPlayer> Player;
	UModularUICursorSubsystem* Cursor = nullptr;

	/** Two entries of a menu, on a screen Slate knows. */
	TStrongObjectPtr<UButton> First;
	TStrongObjectPtr<UButton> Second;
	TUniquePtr<FModularUITestScreen> Screen;

	/** What had the keyboard before the test, such as the editor's own window. It gets it back. */
	TSharedPtr<SWidget> FocusBefore;

	bool HasFocus(const UButton& Button) const;
END_DEFINE_SPEC(FModularUIStepToSpec)

bool FModularUIStepToSpec::HasFocus(const UButton& Button) const
{
	return Player->GetLocalPlayer().GetSlateUser()->HasFocus(Button.GetCachedWidget()).IsSet();
}

void FModularUIStepToSpec::Define()
{
	BeforeEach([this]()
	{
		Player = MakeUnique<FModularUITestPlayer>(*this);
		Cursor = UModularUICursorSubsystem::Get(&Player->GetLocalPlayer());

		First.Reset(NewObject<UButton>());
		Second.Reset(NewObject<UButton>());
		Screen = MakeUnique<FModularUITestScreen>(SNew(SVerticalBox) + SVerticalBox::Slot()[First->TakeWidget()] + SVerticalBox::Slot()[Second->TakeWidget()]);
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
		Second.Reset();
		First.Reset();
		Cursor = nullptr;
		Player.Reset();
	});

	It("moves the highlight to a widget, as a step there does", [this]()
	{
		if (!TestNotNull(TEXT("The player has a cursor"), Cursor) || !TestTrue(TEXT("And a keyboard"), Player->GetLocalPlayer().GetSlateUser().IsValid()))
		{
			return;
		}
		TestTrue(TEXT("The player points at first"), Cursor->IsPointing());
		TestTrue(TEXT("It steps to the second entry"), Cursor->StepTo(Second.Get()));
		TestTrue(TEXT("Which has focus"), HasFocus(*Second));
		TestFalse(TEXT("The player steps now, so the cursor hides"), Cursor->IsPointing());

		TestTrue(TEXT("Again, it's there already"), Cursor->StepTo(Second.Get()));
		TestTrue(TEXT("And keeps focus"), HasFocus(*Second));
		TestTrue(TEXT("Back to the first"), Cursor->StepTo(First.Get()));
		TestTrue(TEXT("Which has focus now"), HasFocus(*First));
	});

	It("does nothing for a widget that isn't on the screen", [this]()
	{
		if (!TestNotNull(TEXT("The player has a cursor"), Cursor))
		{
			return;
		}
		const TStrongObjectPtr<UButton> Elsewhere(NewObject<UButton>());
		TestFalse(TEXT("No widget"), Cursor->StepTo(nullptr));
		TestFalse(TEXT("One that was never made"), Cursor->StepTo(Elsewhere.Get()));
		const TSharedRef<SWidget> Kept = Elsewhere->TakeWidget();
		TestFalse(TEXT("One on no window"), Cursor->StepTo(Elsewhere.Get()));
		TestTrue(TEXT("The player still points"), Cursor->IsPointing());
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
