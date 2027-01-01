#include "Widgets/ModularTextBlock.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Blueprint/UserWidget.h"
#include "Misc/AutomationTest.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/Text/STextBlock.h"

#include "ModularUITextSubsystem.h"
#include "Tests/ModularUITestPlayer.h"
#include "Tests/ModularUITestTypes.h"

BEGIN_DEFINE_SPEC(FModularTextBlockSpec, "ModularUI.Text", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FModularUITestPlayer> Player;
	UModularUITextSubsystem* Texts = nullptr;

	/** The widgets a test shows, and what keeps each on the screen. */
	TArray<TStrongObjectPtr<UModularUITestText>> Shown;
	TArray<TSharedRef<SWidget>> Screen;

	/** Shows the player a text of size 20. */
	UModularUITestText& Show();

	/** The text as it's drawn. */
	static STextBlock& GetDrawn(const UModularTextBlock& Text) { return static_cast<STextBlock&>(*Text.GetCachedWidget()); }
	static float GetDrawnSize(const UModularTextBlock& Text) { return GetDrawn(Text).GetFont().Size; }

	/** How much room it asks for. */
	static FVector2D Measure(const UModularTextBlock& Text);
END_DEFINE_SPEC(FModularTextBlockSpec)

UModularUITestText& FModularTextBlockSpec::Show()
{
	UModularUITestText* Widget = Shown.Emplace_GetRef(CreateWidget<UModularUITestText>(Player->Controller)).Get();
	Screen.Add(Widget->TakeWidget());
	return *Widget;
}

FVector2D FModularTextBlockSpec::Measure(const UModularTextBlock& Text)
{
	GetDrawn(Text).SlatePrepass(1.0f);
	return GetDrawn(Text).GetDesiredSize();
}

void FModularTextBlockSpec::Define()
{
	BeforeEach([this]()
	{
		Player = MakeUnique<FModularUITestPlayer>(*this);
		Texts = UModularUITextSubsystem::Get(&Player->GetLocalPlayer());
	});

	AfterEach([this]()
	{
		Screen.Reset();
		Shown.Reset();
		Texts = nullptr;
		Player.Reset();
	});

	It("is as many times as large as the player's Text Scale says, at once and from the start", [this]()
	{
		const UModularTextBlock& Text = Show().GetText();
		TestEqual(TEXT("At first"), GetDrawnSize(Text), 20.0f);
		Texts->SetTextScale(1.5f);
		TestEqual(TEXT("Once it's changed"), GetDrawnSize(Text), 30.0f);
		TestEqual(TEXT("One that's shown afterwards"), GetDrawnSize(Show().GetText()), 30.0f);
		TestEqual(TEXT("What it's set to stays"), Text.GetFont().Size, 20.0f);
		Texts->SetTextScale(1.0f);
		TestEqual(TEXT("Once it's changed back"), GetDrawnSize(Text), 20.0f);
	});

	It("asks for as much more room", [this]()
	{
		const UModularTextBlock& Text = Show().GetText();
		const FVector2D Usual = Measure(Text);
		Texts->SetTextScale(2.0f);
		const FVector2D Large = Measure(Text);
		TestEqual(TEXT("How many times as wide"), Large.X / Usual.X, 2.0, 0.1);
		TestEqual(TEXT("How many times as high"), Large.Y / Usual.Y, 2.0, 0.1);
	});

	It("stays that large in another style, such as the one of a button that's lit, and in a font set by hand", [this]()
	{
		Texts->SetTextScale(2.0f);
		UModularTextBlock& Text = Show().GetText();
		Text.SetStyle(UModularUITestLargeTextStyle::StaticClass());
		TestEqual(TEXT("In a style of 28"), GetDrawnSize(Text), 56.0f);

		FSlateFontInfo Font = Text.GetFont();
		Font.Size = 10.0f;
		Text.SetFont(Font);
		TestEqual(TEXT("In a font of 10"), GetDrawnSize(Text), 20.0f);
	});

	It("keeps a color it was given since", [this]()
	{
		UModularTextBlock& Text = Show().GetText();
		Text.SetColorAndOpacity(FLinearColor::Red);
		Texts->SetTextScale(2.0f);
		TestTrue(TEXT("It's still red"), Text.GetColorAndOpacity() == FSlateColor(FLinearColor::Red));
	});

	It("has the size the player chose while it was off the screen, such as in a menu that's kept", [this]()
	{
		UModularUITestText& Widget = Show();
		Screen.Reset();
		Texts->SetTextScale(2.0f);
		Screen.Add(Widget.TakeWidget());
		TestEqual(TEXT("Its size"), GetDrawnSize(Widget.GetText()), 40.0f);
		Texts->SetTextScale(1.5f);
		TestEqual(TEXT("Its size once it's changed"), GetDrawnSize(Widget.GetText()), 30.0f);
	});

	It("is as large as it's made where there's no player, such as in the designer", [this]()
	{
		Texts->SetTextScale(2.0f);
		const TStrongObjectPtr<UModularTextBlock> Text(NewObject<UModularTextBlock>());
		Text->SetStyle(UModularUITestTextStyle::StaticClass());
		const TSharedRef<SWidget> Drawn = Text->TakeWidget();
		TestEqual(TEXT("Its size"), GetDrawnSize(*Text), 20.0f);
	});

	It("never vanishes because of a Text Scale of 0", [this]()
	{
		const UModularTextBlock& Text = Show().GetText();
		Texts->SetTextScale(0.0f);
		TestTrue(TEXT("It still has a size"), GetDrawnSize(Text) > 0.0f);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
