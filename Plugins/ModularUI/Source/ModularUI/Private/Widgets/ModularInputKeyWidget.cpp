#include "Widgets/ModularInputKeyWidget.h"

#include "CommonInputBaseTypes.h"
#include "CommonInputSettings.h"
#include "CommonInputSubsystem.h"
#include "CommonInputTypeEnum.h"
#include "Components/Image.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"

#include "ModularUIInput.h"

void UModularInputKeyWidget::SetInputAction(const UInputAction* InInputAction)
{
	InputAction = InInputAction;
	Refresh();
}

void UModularInputKeyWidget::ShowKey(FKey Key)
{
	GivenKey = Key;
	Refresh();
}

void UModularInputKeyWidget::SetShowOn(EModularInputKeyShowOn InShowOn)
{
	ShowOn = InShowOn;
	Refresh();
}

void UModularInputKeyWidget::NativePreConstruct()
{
	Super::NativePreConstruct();

#if WITH_EDITOR
	if (IsDesignTime())
	{
		RefreshDesignerPreview();
	}
#endif
}

void UModularInputKeyWidget::NativeConstruct()
{
	Super::NativeConstruct();

	// The key changes with the device in use, and with the player's rebinding, which rebuilds the control mappings.
	if (UCommonInputSubsystem* CommonInput = UCommonInputSubsystem::Get(GetOwningLocalPlayer()))
	{
		CommonInput->OnInputMethodChangedNative.AddUObject(this, &ThisClass::HandleInputMethodChanged);
	}
	if (UEnhancedInputLocalPlayerSubsystem* EnhancedInput = GetEnhancedInput())
	{
		EnhancedInput->ControlMappingsRebuiltDelegate.AddUniqueDynamic(this, &ThisClass::HandleControlMappingsRebuilt);
	}
	Refresh();
}

void UModularInputKeyWidget::NativeDestruct()
{
	if (UCommonInputSubsystem* CommonInput = UCommonInputSubsystem::Get(GetOwningLocalPlayer()))
	{
		CommonInput->OnInputMethodChangedNative.RemoveAll(this);
	}
	if (UEnhancedInputLocalPlayerSubsystem* EnhancedInput = GetEnhancedInput())
	{
		EnhancedInput->ControlMappingsRebuiltDelegate.RemoveAll(this);
	}

	Super::NativeDestruct();
}

void UModularInputKeyWidget::HandleControlMappingsRebuilt()
{
	Refresh();
}

void UModularInputKeyWidget::HandleInputMethodChanged(ECommonInputType InputType)
{
	Refresh();
}

UEnhancedInputLocalPlayerSubsystem* UModularInputKeyWidget::GetEnhancedInput() const
{
	const ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
	return LocalPlayer ? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
}

void UModularInputKeyWidget::Refresh()
{
	// In the designer there's no player to ask, so it stays as laid out, to be seen and placed.
	if (IsDesignTime())
	{
		return;
	}

	const UCommonInputSubsystem* CommonInput = UCommonInputSubsystem::Get(GetOwningLocalPlayer());
	const ECommonInputType InputType = CommonInput ? CommonInput->GetCurrentInputType() : ECommonInputType::MouseAndKeyboard;
	const bool bDeviceShown = ShowOn == EModularInputKeyShowOn::AnyDevice
		|| (ShowOn == EModularInputKeyShowOn::Gamepad && InputType == ECommonInputType::Gamepad)
		|| (ShowOn == EModularInputKeyShowOn::KeyboardAndMouse && InputType == ECommonInputType::MouseAndKeyboard);

	FKey Key;
	FSlateBrush Brush;
	bool bHasIcon = false;
	if (CommonInput && bDeviceShown)
	{
		Key = GivenKey.IsValid() ? GivenKey : ModularUI::FindKeyToShow(GetOwningLocalPlayer(), InputAction);
		bHasIcon = ModularUI::GetKeyIcon(*CommonInput, Key, Brush);
	}
	if (bHasIcon && KeyIcon)
	{
		KeyIcon->SetBrush(Brush);
	}

	// Collapsed without an icon, as Common Action Widget is, so whatever is laid out around it closes up. Never hit-testable, so it
	// doesn't take the mouse from the button or item it's on.
	SetVisibility(bHasIcon ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);

	const FKey Shown = bHasIcon ? Key : FKey();
	if (Shown != ShownKey)
	{
		ShownKey = Shown;
		OnKeyChanged(ShownKey);
	}
}

#if WITH_EDITOR
void UModularInputKeyWidget::RefreshDesignerPreview()
{
	if (!KeyIcon)
	{
		return;
	}

	// The designer runs this again whenever a setting changes, so Key Icon's own brush is kept, to show again once there's no key to draw.
	if (!bHasLaidOutBrush)
	{
		LaidOutBrush = KeyIcon->GetBrush();
		bHasLaidOutBrush = true;
	}

	// As a Common Action Widget draws its own Design Time Key: the key's brush for the kind of device the key belongs to, on the platform's
	// default gamepad. Without a key, or a brush for it in the controller data, Key Icon shows as laid out.
	FSlateBrush Brush;
	bool bHasIcon = false;
	if (DesignTimeKey.IsValid())
	{
		ECommonInputType DefaultInputType = ECommonInputType::MouseAndKeyboard;
		FName DefaultGamepadName;
		FCommonInputBase::GetCurrentPlatformDefaults(DefaultInputType, DefaultGamepadName);

		const ECommonInputType KeyInputType = DesignTimeKey.IsGamepadKey() ? ECommonInputType::Gamepad
			: DesignTimeKey.IsTouch() ? ECommonInputType::Touch : ECommonInputType::MouseAndKeyboard;
		bHasIcon = UCommonInputPlatformSettings::Get()->TryGetInputBrush(Brush, DesignTimeKey, KeyInputType, DefaultGamepadName);
	}
	KeyIcon->SetBrush(bHasIcon ? Brush : LaidOutBrush);
}
#endif
