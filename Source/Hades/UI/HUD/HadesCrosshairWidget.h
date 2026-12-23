#pragma once

#include "CoreMinimal.h"

#include "Widgets/ModularCrosshairWidget.h"

#include "HadesCrosshairWidget.generated.h"


/**
 * The crosshair on the HUD. It shows while the player aims, and goes by their own settings: Crosshair, Crosshair Color, which tints the color
 * it has in the designer, and Crosshair Size. Its Show While says that it's for aiming. For a weapon that shouldn't have one, such as a knife,
 * put a tag of the weapon under Show While's Must Not Have Tags.
 */
UCLASS(Abstract)
class HADES_API UHadesCrosshairWidget : public UModularCrosshairWidget
{
	GENERATED_BODY()

public:
	UHadesCrosshairWidget(const FObjectInitializer& ObjectInitializer);

#if WITH_EDITOR
	virtual void ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, class IWidgetCompilerLog& CompileLog) const override;
#endif

protected:
	//~ Begin UUserWidget Interface
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	//~ End UUserWidget Interface

private:
	void FollowSettings();

	/** The Color And Opacity it has where it's placed, which the player's color tints. */
	FLinearColor DesignerColor = FLinearColor::White;
};
