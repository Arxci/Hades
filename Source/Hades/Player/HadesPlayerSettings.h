#pragma once

#include "CoreMinimal.h"

#include "GameFramework/SaveGame.h"

#include "GameplayTagContainer.h"

#include "HadesPlayerSettings.generated.h"

class ULocalPlayer;

DECLARE_MULTICAST_DELEGATE_OneParam(FHadesAlwaysShowQuickSlotsSignature, bool /*bAlwaysShow*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FHadesAlwaysShowAmmoCounterSignature, bool /*bAlwaysShow*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FHadesShowHintsSignature, bool /*bShowHints*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FHadesScreenEffectsSignature, float /*ScreenEffects*/);
DECLARE_MULTICAST_DELEGATE(FHadesCrosshairSignature);


/** When the player wants a crosshair. */
UENUM(BlueprintType)
enum class EHadesCrosshair : uint8
{
	/** Only while they aim. */
	WhileAiming,

	/** While they aim, and a dot in its place the rest of the time, even with empty hands. A fixed point to look at helps some players against motion sickness. */
	Always,

	Off
};


/** A local player's preferences. They last the whole session; save them with Async Save Game To Slot For Local Player to keep them for the next one. */
UCLASS()
class HADES_API UHadesPlayerSettings : public ULocalPlayerSaveGame
{
	GENERATED_BODY()

public:
	/** Null without a local player. */
	static UHadesPlayerSettings* Get(const ULocalPlayer* LocalPlayer);

	UFUNCTION(BlueprintPure, Category = "Settings|Input")
	bool IsInputToggleEnabled(UPARAM(meta = (Categories = "Input")) FGameplayTag InputTag) const { return ToggleInputTags.HasTagExact(InputTag); }

	UFUNCTION(BlueprintCallable, Category = "Settings|Input")
	void SetInputToggleEnabled(UPARAM(meta = (Categories = "Input")) FGameplayTag InputTag, bool bEnabled);

	/**
	 * Whether the quick slots stay on the HUD all the time, rather than showing for a few seconds when a quick slot's key is pressed or
	 * something on them changes: for players who need longer to read them than the HUD's stay time gives. Off by default.
	 */
	UFUNCTION(BlueprintPure, Category = "Settings|HUD")
	bool GetAlwaysShowQuickSlots() const { return bAlwaysShowQuickSlots; }

	/** Takes effect at once. The console command Hades.QuickSlots.AlwaysShow does the same. */
	UFUNCTION(BlueprintCallable, Category = "Settings|HUD")
	void SetAlwaysShowQuickSlots(bool bAlwaysShow);

	/** Always Show Quick Slots changed, for whatever shows them, such as the HUD. */
	FHadesAlwaysShowQuickSlotsSignature OnAlwaysShowQuickSlotsChanged;

	/**
	 * Whether the ammo counter stays on the HUD for as long as a gun is in hand, rather than showing for a few seconds when the gun's rounds
	 * change: for players who need longer to read it than the counter's stay time gives. Without a gun in hand there's nothing to count, so
	 * the counter is hidden whatever this says. Off by default.
	 */
	UFUNCTION(BlueprintPure, Category = "Settings|HUD")
	bool GetAlwaysShowAmmoCounter() const { return bAlwaysShowAmmoCounter; }

	/** Takes effect at once. The console command Hades.AmmoCounter.AlwaysShow does the same. */
	UFUNCTION(BlueprintCallable, Category = "Settings|HUD")
	void SetAlwaysShowAmmoCounter(bool bAlwaysShow);

	/** Always Show Ammo Counter changed, for whatever shows it, such as the HUD's ammo counter. */
	FHadesAlwaysShowAmmoCounterSignature OnAlwaysShowAmmoCounterChanged;

	/**
	 * Whether teaching prompts show, such as the heal prompt that names the quick heal key at low health. Turning them off never hides
	 * what the player needs in order to act, such as the interact prompt. On by default.
	 */
	UFUNCTION(BlueprintPure, Category = "Settings|HUD")
	bool GetShowHints() const { return bShowHints; }

	/** Takes effect at once: a hint on screen goes. The console command Hades.Hints does the same. */
	UFUNCTION(BlueprintCallable, Category = "Settings|HUD")
	void SetShowHints(bool bShow);

	/** Hints changed, for whatever shows hints and should take one away at once, such as a tutorial panel. The heal prompt checks every frame. */
	FHadesShowHintsSignature OnShowHintsChanged;

	/**
	 * How strong full-screen effects are, from 0 to 1, for players who find them too much. At 0 the low-health look has no throb, no blur
	 * and no double vision, and a weaker steady look remains so the signal is not lost. 1 by default.
	 */
	UFUNCTION(BlueprintPure, Category = "Settings|Display")
	float GetScreenEffects() const { return ScreenEffects; }

	/** Takes effect at once. Kept between 0 and 1. The console command Hades.ScreenEffects does the same. */
	UFUNCTION(BlueprintCallable, Category = "Settings|Display")
	void SetScreenEffects(float NewScreenEffects);

	/** Screen Effects changed, for whatever draws full-screen effects. */
	FHadesScreenEffectsSignature OnScreenEffectsChanged;

	/** How strong camera shakes are, from 0 for none to 1, for players whom they make sick. 1 by default. */
	UFUNCTION(BlueprintPure, Category = "Settings|Display")
	float GetCameraShake() const { return CameraShake; }

	/** Counts from the next shake on. Kept between 0 and 1. The console command Hades.CameraShake does the same. */
	UFUNCTION(BlueprintCallable, Category = "Settings|Display")
	void SetCameraShake(float NewCameraShake);

	/** When the crosshair shows. While Aiming by default. */
	UFUNCTION(BlueprintPure, Category = "Settings|Crosshair")
	EHadesCrosshair GetCrosshair() const { return Crosshair; }

	/** Takes effect at once. The console command Hades.Crosshair does the same. */
	UFUNCTION(BlueprintCallable, Category = "Settings|Crosshair")
	void SetCrosshair(EHadesCrosshair NewCrosshair);

	/** The crosshair's color, for players who can't tell the usual one from what's behind it. White by default. */
	UFUNCTION(BlueprintPure, Category = "Settings|Crosshair")
	FLinearColor GetCrosshairColor() const { return CrosshairColor; }

	/** Takes effect at once. The console command Hades.Crosshair.Color does the same. */
	UFUNCTION(BlueprintCallable, Category = "Settings|Crosshair")
	void SetCrosshairColor(FLinearColor NewColor);

	/** How large the crosshair is, from 0.5 to 2. 1 by default. */
	UFUNCTION(BlueprintPure, Category = "Settings|Crosshair")
	float GetCrosshairSize() const { return CrosshairSize; }

	/** Takes effect at once. Kept between 0.5 and 2. The console command Hades.Crosshair.Size does the same. */
	UFUNCTION(BlueprintCallable, Category = "Settings|Crosshair")
	void SetCrosshairSize(float NewSize);

	/** The crosshair, its color or its size changed, for whatever shows it. */
	FHadesCrosshairSignature OnCrosshairChanged;

private:
	UPROPERTY()
	FGameplayTagContainer ToggleInputTags;

	UPROPERTY()
	bool bAlwaysShowQuickSlots = false;

	UPROPERTY()
	bool bAlwaysShowAmmoCounter = false;

	UPROPERTY()
	bool bShowHints = true;

	UPROPERTY()
	float ScreenEffects = 1.0f;

	UPROPERTY()
	float CameraShake = 1.0f;

	UPROPERTY()
	EHadesCrosshair Crosshair = EHadesCrosshair::WhileAiming;

	UPROPERTY()
	FLinearColor CrosshairColor = FLinearColor::White;

	UPROPERTY()
	float CrosshairSize = 1.0f;
};
