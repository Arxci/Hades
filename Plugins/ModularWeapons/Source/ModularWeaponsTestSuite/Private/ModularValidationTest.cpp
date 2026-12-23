#include "ModularValidationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"
#include "Misc/DataValidation.h"

namespace
{
	/** A line for each thing it says: its kind, and then its text. */
	TArray<FString> ValidateObject(const UObject& Object)
	{
		FDataValidationContext Context;
		Object.IsDataValid(Context);

		TArray<FString> Found;
		for (const FDataValidationContext::FIssue& Issue : Context.GetIssues())
		{
			const FText Text = Issue.TokenizedMessage ? Issue.TokenizedMessage->ToText() : Issue.Message;
			const TCHAR* Kind = Issue.Severity == EMessageSeverity::Info ? TEXT("Info") : Issue.Severity == EMessageSeverity::Error ? TEXT("Error") : TEXT("Warning");
			Found.Add(FString::Printf(TEXT("%s: %s"), Kind, *Text.ToString()));
		}
		return Found;
	}
}


void ModularValidationTest::TestNothing(FAutomationTestBase& Test, const TCHAR* What, const UObject& Object)
{
	Test.TestEqual(What, FString::Join(ValidateObject(Object), TEXT(" | ")), TEXT(""));
}

void ModularValidationTest::TestOneThing(FAutomationTestBase& Test, const TCHAR* Kind, const TCHAR* Words, const UObject& Object)
{
	const TArray<FString> Found = ValidateObject(Object);
	const bool bIsIt = Found.Num() == 1 && Found[0].StartsWith(Kind) && Found[0].Contains(Words);
	Test.TestTrue(FString::Printf(TEXT("There's one %s with \"%s\". It says: %s"), Kind, Words, *FString::Join(Found, TEXT(" | "))), bIsIt);
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
