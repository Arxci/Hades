#include "Widgets/ModularButton.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/Image.h"
#include "Components/VerticalBox.h"
#include "Misc/AutomationTest.h"

#include "ModularUICursorSubsystem.h"
#include "Tests/ModularUITestMenus.h"

BEGIN_DEFINE_SPEC(FModularButtonSpec, "ModularUI.Button", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FModularUITestMenus> Menus;

	/** An open menu, for a button to be on. */
	UModularUITestMenu* Menu = nullptr;

	/** Puts a button on the menu, which Prepare has changed by then. */
	UModularUITestLockableButton& Show(TFunctionRef<void(UModularUITestLockableButton&)> Prepare = [](UModularUITestLockableButton&) {});

	/** Steps to a button, as the arrow keys do. */
	void StepTo(UWidget& Widget);

	/** Compares a button's style, and its icon's color, by their text, so a failure says which it got. */
	void TestLook(const TCHAR* When, const UModularUITestLockableButton& Button, const UClass* Style, const FLinearColor& IconColor);
END_DEFINE_SPEC(FModularButtonSpec)

UModularUITestLockableButton& FModularButtonSpec::Show(TFunctionRef<void(UModularUITestLockableButton&)> Prepare)
{
	UModularUITestLockableButton* Button = NewObject<UModularUITestLockableButton>(Menu->WidgetTree);
	Button->SetPlayerContext(Menu->GetPlayerContext());
	Prepare(*Button);
	Menu->First->GetParent()->AddChild(Button);
	Menus->PassFrame();
	return *Button;
}

void FModularButtonSpec::StepTo(UWidget& Widget)
{
	TestTrue(TEXT("The player steps there"), UModularUICursorSubsystem::Get(&Menus->GetLocalPlayer())->StepTo(&Widget));
	Menus->PassFrame();
}

void FModularButtonSpec::TestLook(const TCHAR* When, const UModularUITestLockableButton& Button, const UClass* Style, const FLinearColor& IconColor)
{
	TestEqual(FString::Printf(TEXT("%s, its style"), When), GetNameSafe(Button.GetStyle() ? Button.GetStyle()->GetClass() : nullptr), GetNameSafe(Style));
	TestEqual(FString::Printf(TEXT("%s, its icon's color"), When), Button.GetIcon().GetColorAndOpacity().ToString(), IconColor.ToString());
}

void FModularButtonSpec::Define()
{
	BeforeEach([this]()
	{
		Menus = MakeUnique<FModularUITestMenus>(*this);
		Menus->BringToFront();
		Menu = &Menus->OpenFully(ModularUIGameplayTags::UI_Layer_Menu);
	});

	AfterEach([this]()
	{
		Menu = nullptr;
		Menus.Reset();
	});

	Describe("A button that can't be used now, which is locked", [this]()
	{
		It("has looks of its own for that, lit or not, and the ones it had once it can be used again", [this]()
		{
			UModularUITestLockableButton& Button = Show();
			TestLook(TEXT("Before"), Button, UModularUITestStyle::StaticClass(), FLinearColor::Blue);
			Button.SetIsLocked(true);
			TestLook(TEXT("Locked"), Button, UModularUITestUnavailableStyle::StaticClass(), FLinearColor::Gray);
			StepTo(Button);
			TestLook(TEXT("Locked and lit"), Button, UModularUITestUnavailableHighlightStyle::StaticClass(), FLinearColor::Black);
			Button.SetIsLocked(false);
			TestLook(TEXT("Lit, and not locked any more"), Button, UModularUITestHighlightStyle::StaticClass(), FLinearColor::Green);
			Button.SetIsLocked(true);
			TestLook(TEXT("Locked while it's lit"), Button, UModularUITestUnavailableHighlightStyle::StaticClass(), FLinearColor::Black);
			StepTo(*Menu->First);
			TestLook(TEXT("Locked, and not lit any more"), Button, UModularUITestUnavailableStyle::StaticClass(), FLinearColor::Gray);
			Button.SetIsLocked(false);
			TestLook(TEXT("After"), Button, UModularUITestStyle::StaticClass(), FLinearColor::Blue);
		});

		It("has them from the start when it's locked before it's on the screen", [this]()
		{
			UModularUITestLockableButton& Button = Show([](UModularUITestLockableButton& Made) { Made.SetIsLocked(true); });
			TestLook(TEXT("Locked"), Button, UModularUITestUnavailableStyle::StaticClass(), FLinearColor::Gray);
			Button.SetIsLocked(false);
			TestLook(TEXT("After"), Button, UModularUITestStyle::StaticClass(), FLinearColor::Blue);
		});

		It("looks like any other when it has none", [this]()
		{
			UModularUITestLockableButton& Button = Show([](UModularUITestLockableButton& Made) { Made.bHasUnavailableStyles = false; });
			Button.SetIsLocked(true);
			TestLook(TEXT("Locked"), Button, UModularUITestStyle::StaticClass(), FLinearColor::Blue);
			StepTo(Button);
			TestLook(TEXT("Locked and lit"), Button, UModularUITestHighlightStyle::StaticClass(), FLinearColor::Green);
		});

		It("goes back to the style it's given meanwhile", [this]()
		{
			UModularUITestLockableButton& Button = Show();
			Button.SetIsLocked(true);
			Button.SetBaseStyle(UModularUITestHighlightStyle::StaticClass());
			TestLook(TEXT("Locked"), Button, UModularUITestUnavailableStyle::StaticClass(), FLinearColor::Gray);
			Button.SetIsLocked(false);
			TestLook(TEXT("After"), Button, UModularUITestHighlightStyle::StaticClass(), FLinearColor::Blue);
		});

		It("can still be lit and pressed, which does nothing but say so", [this]()
		{
			UModularUITestLockableButton& Button = Show();
			FModularUITestEvents Heard;
			Button.OnClicked().AddLambda([&Heard]() { Heard.Add(TEXT("Clicked")); });
			Button.OnLockClicked().AddLambda([&Heard]() { Heard.Add(TEXT("Lock Clicked")); });
			for (const bool bLocked : { true, false })
			{
				Button.SetIsLocked(bLocked);
				StepTo(Button);
				TestTrue(TEXT("It's lit"), Button.IsHighlighted());
				Menus->Press(EKeys::Enter);
				Menus->Release(EKeys::Enter);
				TestEqual(FString::Printf(TEXT("%s, a press says"), bLocked ? TEXT("Locked") : TEXT("After")), Heard.Take(), bLocked ? TEXT("Lock Clicked") : TEXT("Clicked"));
			}
			Button.OnClicked().Clear();
			Button.OnLockClicked().Clear();
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
