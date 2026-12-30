#include "Widgets/ModularBoundActionButton.h"

#include "CommonInputSettings.h"
#include "CommonInputSubsystem.h"
#include "Engine/LocalPlayer.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"
#include "ICommonInputModule.h"
#include "Input/UIActionBinding.h"
#include "InputAction.h"
#include "InputCoreTypes.h"

#include "ModularActivatableWidget.h"
#include "ModularUIFocus.h"
#include "ModularUIInput.h"

void UModularBoundActionButton::SetRepresentedAction(FUIActionBindingHandle InBindingHandle)
{
	StopListening();
	Super::SetRepresentedAction(InBindingHandle);
	ShownBinding = InBindingHandle;

	// Modular UI's holds report their progress through the binding. Common UI's button listens to every binding it shows, so this only adds
	// itself should an engine version not.
	if (const TSharedPtr<FUIActionBinding> FoundBinding = FUIActionBinding::FindBinding(ShownBinding))
	{
		if (!FoundBinding->OnHoldActionProgressed.IsBoundToObject(this))
		{
			FoundBinding->OnHoldActionProgressed.AddUObject(this, &ThisClass::NativeOnActionProgress);
		}
	}

	const float ActionHoldTime = GetActionHoldTime();
	OnRepresentedActionChanged(ActionHoldTime > 0.0f, ActionHoldTime);
}

bool UModularBoundActionButton::IsHoldAction() const
{
	return GetActionHoldTime() > 0.0f;
}

float UModularBoundActionButton::GetActionHoldTime() const
{
	const TSharedPtr<FUIActionBinding> FoundBinding = FUIActionBinding::FindBinding(ShownBinding);
	return FoundBinding ? ModularUI::GetHoldTime(FoundBinding->InputAction.Get()) : 0.0f;
}

void UModularBoundActionButton::NativeDestruct()
{
	StopListening();

	Super::NativeDestruct();
}

void UModularBoundActionButton::NativeOnClicked()
{
	// Asked first, as the action may close its screen, and its binding with it.
	const bool bPressHighlighted = IsAcceptLetThrough();

	Super::NativeOnClicked();

	if (bPressHighlighted)
	{
		PressHighlighted();
	}
}

bool UModularBoundActionButton::IsAcceptLetThrough() const
{
	const TSharedPtr<FUIActionBinding> FoundBinding = FUIActionBinding::FindBinding(ShownBinding);
	if (!FoundBinding || FoundBinding->bConsumesInput)
	{
		return false;
	}
	const UInputAction* Accept = ModularUI::GetAcceptInputAction();
	return Accept ? FoundBinding->InputAction.Get() == Accept
		: !FoundBinding->LegacyActionTableRow.IsNull() && FoundBinding->LegacyActionTableRow == ICommonInputModule::GetSettings().GetDefaultClickAction();
}

void UModularBoundActionButton::PressHighlighted() const
{
	const ULocalPlayer* LocalPlayer = ShownBinding.IsValid() ? ShownBinding.GetBoundLocalPlayer() : GetOwningLocalPlayer();
	const TSharedPtr<const FSlateUser> SlateUser = LocalPlayer && FSlateApplication::IsInitialized() ? LocalPlayer->GetSlateUser() : TSharedPtr<const FSlateUser>();
	if (!SlateUser)
	{
		return;
	}

	// This button takes no focus, so the press of a click on it moves focus to whatever does under it, such as the game viewport, and the menu
	// takes it back only at the end of that frame. A quick click ends within it, so the menu takes focus back now: the innermost that keeps it.
	const UWidget* BoundWidget = ShownBinding.GetBoundWidget();
	const UModularActivatableWidget* Menu = Cast<UModularActivatableWidget>(BoundWidget);
	if (!Menu && BoundWidget)
	{
		Menu = ModularUI::FindEnclosing<UModularActivatableWidget>(*BoundWidget);
	}
	while (Menu && !Menu->TakeFocusBackNow())
	{
		Menu = ModularUI::FindEnclosing<UModularActivatableWidget>(*Menu);
	}

	// The player didn't press Enter, so what they play with stays what it was, such as a gamepad, with its pictures beside every action.
	const TWeakObjectPtr<UCommonInputSubsystem> Input = UCommonInputSubsystem::Get(LocalPlayer);
	const ECommonInputType PlayedWith = Input.IsValid() ? Input->GetCurrentInputType() : ECommonInputType::MouseAndKeyboard;
	const FKeyEvent Accept(EKeys::Enter, FModifierKeysState(), static_cast<uint32>(SlateUser->GetUserIndex()), /*bIsRepeat*/ false, 0, 0);
	FSlateApplication::Get().ProcessKeyDownEvent(Accept);
	FSlateApplication::Get().ProcessKeyUpEvent(Accept);
	if (Input.IsValid())
	{
		Input->SetCurrentInputType(PlayedWith);
	}
}

void UModularBoundActionButton::StopListening()
{
	// Everything this listened to on the binding goes, Common UI's button's own listening included, as it moves to another binding or goes.
	if (const TSharedPtr<FUIActionBinding> FoundBinding = FUIActionBinding::FindBinding(ShownBinding))
	{
		FoundBinding->OnHoldActionProgressed.RemoveAll(this);
	}
	ShownBinding = FUIActionBindingHandle();
}
