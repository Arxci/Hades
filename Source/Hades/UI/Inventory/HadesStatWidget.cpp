#include "HadesStatWidget.h"

#include "GameFramework/Pawn.h"

#if WITH_EDITOR
#include "Editor/WidgetCompilerLog.h"
#endif

#include "Hades/HadesGameplayTags.h"
#include "Hades/Inventory/HadesInventoryComponent.h"

#define LOCTEXT_NAMESPACE "HadesStatWidget"

#if WITH_EDITOR
void UHadesStatWidget::ValidateCompiledDefaults(IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledDefaults(CompileLog);

	// The numbers this class works out are named by tag. With any other tag, or with the tag and another Source, a stat shows nothing, without
	// a word as the game runs. A Blueprint that works Custom numbers out itself may know other tags.
	const bool bBlueprintWorksOut = GetClass()->IsFunctionImplementedInScript(GET_FUNCTION_NAME_CHECKED(UHadesStatWidget, ResolveCustomValue));
	for (int32 Index = 0; Index < Stats.Num(); ++Index)
	{
		const FInventoryStatDisplay& Stat = Stats[Index];
		const bool bSpareRounds = Stat.Tag == HadesGameplayTags::Item_Stat_SpareRounds;
		if (Stat.Source == EInventoryValueSource::Custom && !bSpareRounds && !bBlueprintWorksOut)
		{
			CompileLog.Warning(FText::Format(LOCTEXT("UnknownCustomStat", "Stats [{0}] has Source Custom and Tag {1}. A Hades Stat Widget works out Item.Stat.SpareRounds only, so this stat never shows. Set its Tag to Item.Stat.SpareRounds, or for a number an item carries, set its Source to Tag Value."),
				FText::AsNumber(Index), FText::FromName(Stat.Tag.GetTagName())));
		}
		else if (Stat.Source == EInventoryValueSource::TagValue && bSpareRounds)
		{
			CompileLog.Warning(FText::Format(LOCTEXT("SpareRoundsAsTagValue", "Stats [{0}] has Source Tag Value and Tag Item.Stat.SpareRounds. No item carries that number: it's counted from the ammo in the inventory, so this stat never shows. Set its Source to Custom."),
				FText::AsNumber(Index)));
		}
	}
}
#endif

bool UHadesStatWidget::ResolveCustomValue_Implementation(const FInventoryStatDisplay& Display, float& OutValue, float& OutMax) const
{
	if (Display.Tag == HadesGameplayTags::Item_Stat_SpareRounds)
	{
		// Counted from the player's inventory, and for a gun only: nothing else has rounds to load. A gun with none left to load reads 0, and one
		// whose rounds never run out has no number to show.
		const UHadesInventoryComponent* Inventory = Cast<UHadesInventoryComponent>(UInventoryComponent::FindInventoryComponent(GetOwningPlayerPawn()));
		const FInventoryItemHandle Gun = GetItem();
		const int32 SpareRounds = Inventory && Inventory->IsGun(Gun) ? Inventory->GetSpareRounds(Gun) : INDEX_NONE;
		OutValue = static_cast<float>(FMath::Max(SpareRounds, 0));
		OutMax = 0.0f;
		return SpareRounds != INDEX_NONE;
	}

	return Super::ResolveCustomValue_Implementation(Display, OutValue, OutMax);
}

#undef LOCTEXT_NAMESPACE
