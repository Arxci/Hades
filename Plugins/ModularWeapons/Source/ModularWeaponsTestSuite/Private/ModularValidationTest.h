#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

class FAutomationTestBase;


/** What data validation has to say about an asset or a class. */
namespace ModularValidationTest
{
	/** Tests that it has nothing to say, not even a note. */
	void TestNothing(FAutomationTestBase& Test, const TCHAR* What, const UObject& Object);

	/** Tests that it has one thing to say: a "Warning", or an "Info" for a note, with these words in it. */
	void TestOneThing(FAutomationTestBase& Test, const TCHAR* Kind, const TCHAR* Words, const UObject& Object);
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
