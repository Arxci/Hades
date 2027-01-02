#include "ModularTextRule.h"

#include "Blueprint/WidgetTree.h"
#include "Components/TextBlock.h"
#include "Kismet2/CompilerResultsLog.h"
#include "WidgetBlueprint.h"

#include "ModularUICompile.h"
#include "Widgets/ModularTextBlock.h"

#define LOCTEXT_NAMESPACE "ModularTextRule"

void UModularTextRule::ExecuteRule(UWidgetBlueprint* WidgetBlueprint, FCompilerResultsLog& MessageLog)
{
	TArray<FText> Names;
	WidgetBlueprint->WidgetTree->ForEachWidget([&Names](UWidget* Widget)
	{
		if (Widget->IsA<UTextBlock>() && !Widget->IsA<UModularTextBlock>())
		{
			Names.Add(ModularUI::GetNameInMessage(*Widget));
		}
	});
	if (!Names.IsEmpty())
	{
		MessageLog.Note(*FText::Format(LOCTEXT("KeepsItsSize", "When the player makes texts larger, these keep their size, as only a Modular Text follows the player's Text Scale: {0}. Use a Modular Text in place of each. It's in the Palette, under Modular UI, and is set up like any Common Text."),
			FText::Join(LOCTEXT("Separator", ", "), Names)).ToString());
	}
}

#undef LOCTEXT_NAMESPACE
