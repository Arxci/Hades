#pragma once

#include "CoreMinimal.h"

#include "Subsystems/LocalPlayerSubsystem.h"

#include "ModularUITextSubsystem.generated.h"

class APlayerController;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FModularTextScaleChangedSignature, float, TextScale);


/**
 * How large a local player wants the texts of the game, for those who can't read small words. Every Modular Text on their screen goes by it,
 * in menus and on the HUD, whatever its style. Give the player a setting for it, and set it as your settings load, as it counts until the
 * game closes.
 */
UCLASS()
class MODULARUI_API UModularUITextSubsystem : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

public:
	static UModularUITextSubsystem* Get(const ULocalPlayer* LocalPlayer);

	/** The subsystem of the local player the player controller belongs to. */
	static UModularUITextSubsystem* GetForPlayer(const APlayerController* PlayerController);

	/** Shows every Modular Text this many times as large as its style says, such as 1.5, or 1 for as large as it's made. It takes effect at once. */
	UFUNCTION(BlueprintCallable, Category = "Modular UI|Text")
	void SetTextScale(float InTextScale);

	UFUNCTION(BlueprintPure, Category = "Modular UI|Text")
	float GetTextScale() const { return TextScale; }

	/** The Text Scale changed, for a widget that arranges itself another way around large texts. Modular Texts follow by themselves. */
	UPROPERTY(BlueprintAssignable, Category = "Modular UI|Text")
	FModularTextScaleChangedSignature OnTextScaleChanged;

private:
	float TextScale = 1.0f;
};
