#pragma once

#include "CoreMinimal.h"

#include "Widgets/ModularCrosshairWidget.h"

#include "HadesCrosshairWidget.generated.h"


/**
 * The crosshair on the HUD. It shows while the player aims, and goes by their own settings: Crosshair, Center Dot, Crosshair Color, which tints
 * the color it has in the designer, and Crosshair Size. The dot of a player who wants one all the time is the HUD's own, so the crosshair has
 * none then.
 * Its Show While says that it's for aiming. For a crosshair of its own for each kind of gun, place one for each on the HUD, and add the tag of
 * the gun there, such as Weapon.Type.Handgun.
 */
UCLASS(Abstract)
class HADES_API UHadesCrosshairWidget : public UModularCrosshairWidget
{
	GENERATED_BODY()

public:
	UHadesCrosshairWidget(const FObjectInitializer& ObjectInitializer);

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
