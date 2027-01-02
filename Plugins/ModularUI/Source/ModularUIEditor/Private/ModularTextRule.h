#pragma once

#include "CoreMinimal.h"

#include "WidgetCompilerRule.h"

#include "ModularTextRule.generated.h"


/**
 * For a game that lets the player make texts larger: compiling a Widget Blueprint notes the texts in its designer that keep their size, as only
 * a Modular Text follows the player's Text Scale. It's off until the project lists it among its own rules, in Project Settings > Editor > Widget
 * Designer (Team) > Compiler > Default Compiler Options > Rules.
 */
UCLASS()
class UModularTextRule : public UWidgetCompilerRule
{
	GENERATED_BODY()

public:
	//~ Begin UWidgetCompilerRule Interface
	virtual void ExecuteRule(UWidgetBlueprint* WidgetBlueprint, FCompilerResultsLog& MessageLog) override;
	//~ End UWidgetCompilerRule Interface
};
