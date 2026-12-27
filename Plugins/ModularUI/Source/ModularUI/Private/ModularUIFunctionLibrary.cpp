#include "ModularUIFunctionLibrary.h"

#include "CommonActivatableWidget.h"
#include "Components/Image.h"
#include "Components/SizeBox.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

#include "Hints/ModularHint.h"
#include "Hints/ModularHintComponent.h"
#include "Layers/ModularUISubsystem.h"
#include "Messages/ModularMessageSubsystem.h"
#include "ModularUI.h"
#include "ModularUIFocus.h"

namespace
{
	UModularHintComponent* FindHintComponent(const APlayerController* PlayerController, const UModularHint* Hint)
	{
		UModularHintComponent* Hints = Hint ? UModularHintComponent::Get(PlayerController) : nullptr;
		UE_CLOG(!Hints, LogModularUI, Warning, TEXT("[Modular UI] Show Hint, Hide Hint and Set Hint Text need a hint, and a player controller with a Modular Hint Component. The hint was %s, and the player controller %s."),
			*GetNameSafe(Hint), *GetNameSafe(PlayerController));
		return Hints;
	}
}

// Layers
UCommonActivatableWidget* UModularUIFunctionLibrary::PushWidgetToLayer(APlayerController* PlayerController, FGameplayTag LayerTag, TSubclassOf<UCommonActivatableWidget> WidgetClass)
{
	UModularUISubsystem* UI = UModularUISubsystem::GetForPlayer(PlayerController);
	return UI ? UI->K2_PushWidgetToLayer(LayerTag, WidgetClass) : nullptr;
}

void UModularUIFunctionLibrary::PushStreamedWidgetToLayer(APlayerController* PlayerController, FGameplayTag LayerTag, TSoftClassPtr<UCommonActivatableWidget> WidgetClass)
{
	if (UModularUISubsystem* UI = UModularUISubsystem::GetForPlayer(PlayerController))
	{
		UI->PushStreamedWidgetToLayer(LayerTag, WidgetClass, /*bSuspendInput*/ true);
	}
}

// Messages
void UModularUIFunctionLibrary::ShowMessage(APlayerController* PlayerController, const FModularMessage& Message)
{
	if (UModularMessageSubsystem* Messages = UModularMessageSubsystem::GetForPlayer(PlayerController))
	{
		Messages->ShowMessage(Message);
	}
}

void UModularUIFunctionLibrary::ShowMessageText(APlayerController* PlayerController, FGameplayTag Channel, const FText& Text, float Duration)
{
	if (UModularMessageSubsystem* Messages = UModularMessageSubsystem::GetForPlayer(PlayerController))
	{
		Messages->ShowText(Channel, Text, Duration);
	}
}

void UModularUIFunctionLibrary::HideMessage(APlayerController* PlayerController, FGameplayTag Channel, FName Key)
{
	if (UModularMessageSubsystem* Messages = UModularMessageSubsystem::GetForPlayer(PlayerController))
	{
		Messages->HideMessage(Channel, Key);
	}
}

// Hints
void UModularUIFunctionLibrary::ShowHint(APlayerController* PlayerController, const UModularHint* Hint)
{
	if (UModularHintComponent* Hints = FindHintComponent(PlayerController, Hint))
	{
		Hints->ShowHint(*Hint);
	}
}

void UModularUIFunctionLibrary::HideHint(APlayerController* PlayerController, const UModularHint* Hint)
{
	if (UModularHintComponent* Hints = FindHintComponent(PlayerController, Hint))
	{
		Hints->HideHint(*Hint);
	}
}

void UModularUIFunctionLibrary::SetHintText(APlayerController* PlayerController, const UModularHint* Hint, FName Gap, const FText& Text)
{
	if (UModularHintComponent* Hints = FindHintComponent(PlayerController, Hint))
	{
		Hints->SetHintText(*Hint, Gap, Text);
	}
}

// Highlight
bool UModularUIFunctionLibrary::IsHighlightShown(const UWidget* Widget)
{
	return IsValid(Widget) && ModularUI::IsHighlightShown(*Widget);
}

// Widgets
void UModularUIFunctionLibrary::SetSizeBoxSize(USizeBox* Target, const FVector2D NewSize)
{
	if (IsValid(Target))
	{
		Target->SetWidthOverride(NewSize.X);
		Target->SetHeightOverride(NewSize.Y);
	}
}

void UModularUIFunctionLibrary::SetImageBrushSize(UImage* Target, const FVector2D NewSize)
{
	if (IsValid(Target))
	{
		FSlateBrush NewBrush = Target->GetBrush();
		NewBrush.ImageSize = FVector2D(NewSize.X, NewSize.Y);
		Target->SetBrush(NewBrush);
	}
}

void UModularUIFunctionLibrary::InterpolateWidgetRenderOpacity(UWidget* Target, const float TargetOpacity, const float InterpSpeed)
{
	const UWorld* World = IsValid(Target) ? Target->GetWorld() : nullptr;
	if (World)
	{
		const float NewOpacity = FMath::FInterpTo(Target->GetRenderOpacity(), TargetOpacity, World->GetDeltaSeconds(), InterpSpeed);
		Target->SetRenderOpacity(NewOpacity);
	}
}
