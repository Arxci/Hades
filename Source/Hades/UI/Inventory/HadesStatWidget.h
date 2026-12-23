#pragma once

#include "CoreMinimal.h"

#include "Widgets/InventoryStatWidget.h"

#include "HadesStatWidget.generated.h"


/**
 * The plugin's stat widget, with the numbers Hades works out itself. A stat in Stats whose Source is Custom shows the number its Tag names:
 * - Item.Stat.SpareRounds: the rounds in the player's inventory that would load the gun shown, not counting those in it. Shown for a gun only,
 *   and at 0 too, as a gun with nothing left to load it is worth knowing. Hidden while they never run out, such as with a cheat.
 * Every other stat works as in the plugin's widget, so any stat widget in the game can be made from this class.
 */
UCLASS(Abstract)
class HADES_API UHadesStatWidget : public UInventoryStatWidget
{
	GENERATED_BODY()

public:
#if WITH_EDITOR
	virtual void ValidateCompiledDefaults(class IWidgetCompilerLog& CompileLog) const override;
#endif

protected:
	//~ Begin UInventoryStatWidget Interface
	virtual bool ResolveCustomValue_Implementation(const FInventoryStatDisplay& Display, float& OutValue, float& OutMax) const override;
	//~ End UInventoryStatWidget Interface
};
