﻿#pragma once

#include "CoreMinimal.h"

#include "CommonActionWidget.h"

#include "ModularActionWidget.generated.h"


/**
 * A Common Action Widget that can show another key as Back's icon: Back Icon Keys, in Project Settings > Plugins > Modular UI. While Back
 * Icon Keys has a key for the input method in use, and the platform's controller data has an icon for that key, Back shows that key's icon
 * instead of its own key's, such as the right mouse button's in a game where the right mouse button goes Back. Every other action, and Back
 * otherwise, shows as on a Common Action Widget.
 * To use it, put it in an action button, such as the action bar's Action Button Class or any Common Button, in place of the button's Input
 * Action Widget, and name it InputActionWidget, as that one was named. Its icon updates whenever Common UI updates it: as the button's
 * action changes, as the input method changes, and as it's rebuilt. Back Icon Keys is read each time.
 */
UCLASS(meta = (DisplayName = "Modular Action Widget"))
class MODULARUI_API UModularActionWidget : public UCommonActionWidget
{
	GENERATED_BODY()

public:
	//~ Begin UCommonActionWidget Interface
	virtual FSlateBrush GetIcon() const override;
	//~ End UCommonActionWidget Interface

#if WITH_EDITOR
	virtual const FText GetPaletteCategory() override;
#endif

private:
	/** Whether it shows Common UI's Back: its Enhanced Input Back Action while Enhanced Input support is on, or else its Default Back Action row. */
	bool ShowsBack() const;
};
