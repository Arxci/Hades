#include "ModularTextRule.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Blueprint/WidgetTree.h"
#include "CommonRichTextBlock.h"
#include "CommonTextBlock.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Kismet2/CompilerResultsLog.h"
#include "Misc/AutomationTest.h"
#include "UObject/StrongObjectPtr.h"
#include "WidgetBlueprint.h"

#include "Widgets/ModularTextBlock.h"

BEGIN_DEFINE_SPEC(FModularTextRuleSpec, "ModularUI.Editor.Text Rule", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	/** What the rule says of a Widget Blueprint with these in its designer, by the names they have there. */
	TArray<FString> Ask(const TArray<TPair<FName, UClass*>>& Placed);
END_DEFINE_SPEC(FModularTextRuleSpec)

TArray<FString> FModularTextRuleSpec::Ask(const TArray<TPair<FName, UClass*>>& Placed)
{
	const TStrongObjectPtr<UWidgetBlueprint> Blueprint(NewObject<UWidgetBlueprint>());
	UVerticalBox* Box = Blueprint->WidgetTree->ConstructWidget<UVerticalBox>();
	Blueprint->WidgetTree->RootWidget = Box;
	for (const TPair<FName, UClass*>& Widget : Placed)
	{
		Box->AddChild(Blueprint->WidgetTree->ConstructWidget<UWidget>(Widget.Value, Widget.Key));
	}

	FCompilerResultsLog Log;
	Log.bSilentMode = true;
	GetMutableDefault<UModularTextRule>()->ExecuteRule(Blueprint.Get(), Log);
	TestEqual(TEXT("Warnings and errors"), Log.NumWarnings + Log.NumErrors, 0);

	TArray<FString> Said;
	for (const TSharedRef<FTokenizedMessage>& Message : Log.Messages)
	{
		Said.Add(Message->ToText().ToString());
	}
	return Said;
}

void FModularTextRuleSpec::Define()
{
	It("names every text that keeps its size", [this]()
	{
		const TArray<FString> Said = Ask({{TEXT("Title"), UTextBlock::StaticClass()}, {TEXT("Words"), UModularTextBlock::StaticClass()}, {TEXT("Hint"), UCommonTextBlock::StaticClass()}});
		if (TestEqual(TEXT("Messages"), Said.Num(), 1))
		{
			TestTrue(*FString::Printf(TEXT("Names the Text and the Common Text, and not the Modular Text: %s"), *Said[0]), Said[0].Contains(TEXT(": Title, Hint.")) && !Said[0].Contains(TEXT("Words")));
		}
	});

	It("says nothing where each text follows the player, nor of a rich text, which has no such kind", [this]()
	{
		TestEqual(TEXT("With a Modular Text"), Ask({{TEXT("Words"), UModularTextBlock::StaticClass()}}).Num(), 0);
		TestEqual(TEXT("With a Common Rich Text"), Ask({{TEXT("Story"), UCommonRichTextBlock::StaticClass()}}).Num(), 0);
		TestEqual(TEXT("With none"), Ask({}).Num(), 0);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
