#include "InventoryUIFunctionLibrary.h"

#include "Widgets/InventoryStatWidget.h"

void UInventoryUIFunctionLibrary::ShowItemOnStatWidgets(UUserWidget* Widget, FInventoryItemHandle Item)
{
	if (UInventoryStatWidget* StatWidget = Cast<UInventoryStatWidget>(Widget))
	{
		StatWidget->SetItem(Item);
	}
	else if (Widget)
	{
		UInventoryStatWidget::ShowItemIn(*Widget, Item);
	}
}

FLinearColor UInventoryUIFunctionLibrary::PickMeterColor(const FInventoryMeterColors& Colors, float Fraction)
{
	return Colors.Pick(Fraction);
}
