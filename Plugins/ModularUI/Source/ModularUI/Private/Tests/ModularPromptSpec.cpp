#include "Widgets/ModularPromptTypes.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/TextBlock.h"
#include "Misc/AutomationTest.h"
#include "UObject/StrongObjectPtr.h"

#include "Widgets/ModularButton.h"

BEGIN_DEFINE_SPEC(FModularPromptSpec, "ModularUI.Prompts", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TStrongObjectPtr<UTextBlock> Title;
	TStrongObjectPtr<UTextBlock> Message;
	TStrongObjectPtr<UModularButton> Confirm;
	TStrongObjectPtr<UModularButton> Cancel;

	/** The widgets that show one question after another, as a dialog does each time it opens. */
	FModularPromptView View;

	static UModularButton* MakeButton(const FText& Label);
	void Ask(const FText& InTitle, const FText& InMessage, const FText& ConfirmLabel, const FText& CancelLabel);
	void TestAnswers(const TCHAR* When, const TCHAR* ConfirmLabel, const TCHAR* CancelLabel);
END_DEFINE_SPEC(FModularPromptSpec)

UModularButton* FModularPromptSpec::MakeButton(const FText& Label)
{
	// The class is only meant for a Blueprint to be made of it, so it's abstract.
	FScopedAllowAbstractClassAllocation AllowAbstract;
	UModularButton* Button = NewObject<UModularButton>();
	Button->SetLabelText(Label);
	return Button;
}

void FModularPromptSpec::Ask(const FText& InTitle, const FText& InMessage, const FText& ConfirmLabel, const FText& CancelLabel)
{
	FModularPromptRequest Request;
	Request.Title = InTitle;
	Request.Message = InMessage;
	Request.ConfirmLabel = ConfirmLabel;
	Request.CancelLabel = CancelLabel;
	View.Show(Request);
}

void FModularPromptSpec::TestAnswers(const TCHAR* When, const TCHAR* ConfirmLabel, const TCHAR* CancelLabel)
{
	TestEqual(FString::Printf(TEXT("%s, the first answer"), When), Confirm->GetLabelText().ToString(), ConfirmLabel);
	TestEqual(FString::Printf(TEXT("%s, the second answer"), When), Cancel->GetLabelText().ToString(), CancelLabel);
}

void FModularPromptSpec::Define()
{
	BeforeEach([this]()
	{
		Title.Reset(NewObject<UTextBlock>());
		Message.Reset(NewObject<UTextBlock>());
		Confirm.Reset(MakeButton(INVTEXT("Yes")));
		Cancel.Reset(MakeButton(INVTEXT("No")));
		View = FModularPromptView();
		View.TitleText = Title.Get();
		View.MessageText = Message.Get();
		View.ConfirmButton = Confirm.Get();
		View.CancelButton = Cancel.Get();
	});

	AfterEach([this]()
	{
		View = FModularPromptView();
		Cancel.Reset();
		Confirm.Reset();
		Message.Reset();
		Title.Reset();
	});

	Describe("The answers", [this]()
	{
		It("say what each question calls them, and the buttons' own words for a question that says nothing", [this]()
		{
			Ask(INVTEXT("Quit?"), FText(), INVTEXT("Quit"), INVTEXT("Stay"));
			TestAnswers(TEXT("The first question"), TEXT("Quit"), TEXT("Stay"));
			Ask(INVTEXT("Load?"), FText(), INVTEXT("Load"), FText());
			TestAnswers(TEXT("One that names only its first answer"), TEXT("Load"), TEXT("No"));
			Ask(INVTEXT("Sure?"), FText(), FText(), FText());
			TestAnswers(TEXT("One that names neither"), TEXT("Yes"), TEXT("No"));
		});

		It("keep words that the game itself put on a button", [this]()
		{
			Ask(INVTEXT("Quit?"), FText(), INVTEXT("Quit"), FText());
			Ask(INVTEXT("Sure?"), FText(), FText(), FText());
			Confirm->SetLabelText(INVTEXT("Of course"));
			Ask(INVTEXT("Sure?"), FText(), FText(), FText());
			TestAnswers(TEXT("Its own label changed between two questions"), TEXT("Of course"), TEXT("No"));
		});
	});

	Describe("A question that lists its answers where there's no place for them", [this]()
	{
		It("asks with a yes and a no, which say what they give, and says in the log what's missing", [this]()
		{
			FModularPromptRequest Request;
			Request.Answers = { { TEXT("Save"), INVTEXT("Save and quit") }, { TEXT("Quit"), INVTEXT("Quit") }, { TEXT("Stay"), INVTEXT("Cancel") } };
			AddExpectedMessagePlain(TEXT("Give it an Answer Panel and an Answer Button Class"), ELogVerbosity::Warning);
			View.Show(Request);
			TestAnswers(TEXT("With three answers"), TEXT("Save and quit"), TEXT("Cancel"));
			TestEqual(TEXT("A yes gives"), View.GetAnswerName(View.GetConfirmAnswer()).ToString(), TEXT("Save"));
			TestEqual(TEXT("A no gives"), View.GetAnswerName(View.GetCancelAnswer()).ToString(), TEXT("Stay"));

			Ask(INVTEXT("Sure?"), FText(), FText(), FText());
			TestAnswers(TEXT("The next question, which lists none"), TEXT("Yes"), TEXT("No"));
			TestEqual(TEXT("A yes to it gives"), View.GetAnswerName(View.GetConfirmAnswer()).ToString(), TEXT("Confirm"));
			TestEqual(TEXT("A no to it gives"), View.GetAnswerName(View.GetCancelAnswer()).ToString(), TEXT("Cancel"));
		});
	});

	Describe("A question whose answers can't be told apart", [this]()
	{
		It("says so in the log, and takes the last one for Back when there's none of the name it says", [this]()
		{
			AddExpectedMessagePlain(TEXT("Give it an Answer Panel and an Answer Button Class"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, /*Occurrences*/ 0);
			AddExpectedMessagePlain(TEXT("each answer of its question needs a Name of its own"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, /*Occurrences*/ 2);
			FModularPromptRequest Request;
			Request.Answers = { { TEXT("Save"), FText() }, { TEXT("Save"), FText() } };
			View.Show(Request);
			Request.Answers = { { TEXT("Save"), FText() }, { FName(), FText() } };
			View.Show(Request);

			AddExpectedMessagePlain(TEXT("has no answer Leave to count as Cancel"), ELogVerbosity::Warning);
			Request.Answers = { { TEXT("Save"), FText() }, { TEXT("Stay"), FText() } };
			Request.CancelAnswer = TEXT("Leave");
			View.Show(Request);
			TestEqual(TEXT("Back gives"), View.GetAnswerName(View.GetCancelAnswer()).ToString(), TEXT("Stay"));
		});
	});

	Describe("The words", [this]()
	{
		It("take no room while a question has none", [this]()
		{
			const ESlateVisibility AsPlaced = Message->GetVisibility();
			Ask(INVTEXT("Quit?"), FText(), FText(), FText());
			TestTrue(TEXT("The title shows"), Title->GetVisibility() == ESlateVisibility::HitTestInvisible);
			TestTrue(TEXT("An empty sentence doesn't"), Message->GetVisibility() == ESlateVisibility::Collapsed);

			Ask(FText(), INVTEXT("Discard the herb?"), FText(), FText());
			TestTrue(TEXT("An empty title doesn't"), Title->GetVisibility() == ESlateVisibility::Collapsed);
			TestTrue(TEXT("The next question's sentence shows"), Message->GetVisibility() == AsPlaced);
			TestEqual(TEXT("And says it"), Message->GetText().ToString(), TEXT("Discard the herb?"));
		});

		It("stay hidden where the game hides the sentence, such as to show it in a widget of its own", [this]()
		{
			Message->SetVisibility(ESlateVisibility::Hidden);
			Ask(INVTEXT("Quit?"), INVTEXT("It isn't saved."), FText(), FText());
			TestTrue(TEXT("With a sentence"), Message->GetVisibility() == ESlateVisibility::Hidden);
			Ask(INVTEXT("Quit?"), FText(), FText(), FText());
			TestTrue(TEXT("Without one"), Message->GetVisibility() == ESlateVisibility::Collapsed);
			Ask(INVTEXT("Quit?"), INVTEXT("It isn't saved."), FText(), FText());
			TestTrue(TEXT("With one again"), Message->GetVisibility() == ESlateVisibility::Hidden);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
