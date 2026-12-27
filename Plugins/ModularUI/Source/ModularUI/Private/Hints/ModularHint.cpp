#include "Hints/ModularHint.h"

#include "InputAction.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#define LOCTEXT_NAMESPACE "ModularHint"

#if WITH_EDITOR
EDataValidationResult UModularHint::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = CombineDataValidationResults(Super::IsDataValid(Context), EDataValidationResult::Valid);

	if (Keys.IsEmpty())
	{
		Context.AddError(LOCTEXT("NoKeys", "Keys is empty, so the hint never shows. Add the key it teaches."));
		Result = EDataValidationResult::Invalid;
	}
	for (int32 Index = 0; Index < Keys.Num(); ++Index)
	{
		if (!Keys[Index].InputAction)
		{
			Context.AddError(FText::Format(LOCTEXT("NoInputAction", "Keys {0} has no Input Action, so the hint never shows."), FText::AsNumber(Index)));
			Result = EDataValidationResult::Invalid;
		}
	}
	return Result;
}
#endif

#undef LOCTEXT_NAMESPACE
