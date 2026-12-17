#include "ModularVitalDefinition.h"

#include "ModularVitalRules.h"
#include "ModularVitalSet.h"

const FModularVitalStatus* UModularVitalDefinition::FindStatus(float Fraction) const
{
	const int32 Index = ModularVitalRules::FindStatus(Statuses, Fraction);
	return Statuses.IsValidIndex(Index) ? &Statuses[Index] : nullptr;
}

#if WITH_EDITOR
#include "Misc/DataValidation.h"

#define LOCTEXT_NAMESPACE "ModularVitalDefinition"

EDataValidationResult UModularVitalDefinition::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = CombineDataValidationResults(Super::IsDataValid(Context), EDataValidationResult::Valid);

	if (!Vital.IsValid())
	{
		Context.AddError(LOCTEXT("NoVital", "Vital is empty, so these rules apply to nothing. Pick the vital they are for, such as Vital.Health."));
		Result = EDataValidationResult::Invalid;
	}
	else if (!UModularVitalSet::FindSetClassFor(Vital))
	{
		Context.AddWarning(FText::Format(LOCTEXT("NoSetDeclaresVital", "No attribute set declares {0}, so no actor can have it. Write a subclass of Modular Vital Set that declares it: section 8 of the plugin's README, Adding a kind of vital, has one to copy."),
			FText::FromName(Vital.GetTagName())));
	}

	for (int32 Index = 0; Index < Statuses.Num(); ++Index)
	{
		if (!Statuses[Index].Tag.IsValid())
		{
			Context.AddWarning(FText::Format(LOCTEXT("StatusWithoutTag", "Status {0} has no Tag, so its owner gets no tag while it shows and code can't tell it from no status. Give it a Tag."),
				FText::AsNumber(Index)));
		}
		for (int32 Other = 0; Other < Index; ++Other)
		{
			if (Statuses[Other].MinFraction == Statuses[Index].MinFraction)
			{
				Context.AddWarning(FText::Format(LOCTEXT("SharedMinFraction", "Statuses {0} and {1} have the same Min Fraction, so status {1} never shows. Give each status its own Min Fraction."),
					FText::AsNumber(Other), FText::AsNumber(Index)));
			}
		}
	}

	if (RegenerationDelay > 0.0f && RegenerationRate == 0.0f)
	{
		Context.AddWarning(LOCTEXT("DelayWithoutRate", "Regeneration Delay is set, but Regeneration Rate is 0, so there is no regeneration to delay. Set a rate, or set the delay back to 0."));
	}

	return Result;
}

#undef LOCTEXT_NAMESPACE
#endif // WITH_EDITOR
