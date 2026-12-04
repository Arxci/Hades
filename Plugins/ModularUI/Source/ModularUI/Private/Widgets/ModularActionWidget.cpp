﻿#include "Widgets/ModularActionWidget.h"

#include "CommonInputBaseTypes.h"
#include "CommonInputSettings.h"
#include "CommonInputSubsystem.h"
#include "CommonInputTypeEnum.h"
#include "Engine/DataTable.h"
#include "ICommonInputModule.h"

#include "ModularUIInput.h"

#define LOCTEXT_NAMESPACE "ModularActionWidget"

FSlateBrush UModularActionWidget::GetIcon() const
{
	if (!IsDesignTime() && ShowsBack())
	{
		if (const UCommonInputSubsystem* CommonInput = GetInputSubsystem())
		{
			const ECommonInputType InputType = CommonInput->GetCurrentInputType();
			const FKey BackIconKey = ModularUI::GetBackIconKey(InputType);
			FSlateBrush Brush;
			if (BackIconKey.IsValid() && UCommonInputPlatformSettings::Get()->TryGetInputBrush(Brush, BackIconKey, InputType, CommonInput->GetCurrentGamepadName()))
			{
				return Brush;
			}
		}
	}
	return Super::GetIcon();
}

#if WITH_EDITOR
const FText UModularActionWidget::GetPaletteCategory()
{
	return LOCTEXT("PaletteCategory", "Modular UI");
}
#endif

bool UModularActionWidget::ShowsBack() const
{
	// The same choice Common UI makes for the icon: the Enhanced Input action while support is on, or else the rows.
	if (EnhancedInputAction && ModularUI::IsEnhancedInputSupportEnabled())
	{
		return EnhancedInputAction.Get() == ICommonInputModule::GetSettings().GetEnhancedInputBackAction();
	}
	const FDataTableRowHandle BackRow = ICommonInputModule::GetSettings().GetDefaultBackAction();
	return InputActions.Num() == 1 && !BackRow.RowName.IsNone() && InputActions[0].DataTable == BackRow.DataTable && InputActions[0].RowName == BackRow.RowName;
}

#undef LOCTEXT_NAMESPACE
