#pragma once

#include "CoreMinimal.h"

#include "Containers/Ticker.h"
#include "GameFramework/SaveGame.h"

#include "GameplayTagContainer.h"

#include "HadesPlayerSettings.generated.h"

class ULocalPlayer;

DECLARE_MULTICAST_DELEGATE(FHadesPlayerSettingsSignature);


/** When the player wants a crosshair. */
UENUM(BlueprintType)
enum class EHadesCrosshair : uint8
{
	Off,

	/** While they aim a weapon. */
	WhileAiming
};


/** When the player wants a dot in the middle of the screen. */
UENUM(BlueprintType)
enum class EHadesCenterDot : uint8
{
	Off,

	/** While they aim. It's a part of the crosshair, and comes as soon as their shot is as accurate as it gets. */
	WhileAiming,

	/** All the time, even with empty hands. A fixed point to look at helps some players against motion sickness. */
	Always
};


/** When the player wants a part of the HUD that comes and goes. */
UENUM(BlueprintType)
enum class EHadesHUDVisibility : uint8
{
	Off,

	/** For a moment, whenever it has something to tell. */
	WhenUsed,

	Always
};


/** The color the player wants the crosshair and the center dot to have. */
UENUM(BlueprintType)
enum class EHadesCrosshairColor : uint8
{
	White,
	Yellow,
	Green,
	Cyan,
	Pink
};


/**
 * A local player's preferences. A moment after one of them changes, they save themselves, so they're the same the next time the game starts, in
 * the editor too. The console command Hades.ResetSettings sets them back.
 */
UCLASS()
class HADES_API UHadesPlayerSettings : public ULocalPlayerSaveGame
{
	GENERATED_BODY()

public:
	UHadesPlayerSettings();

	/** Null without a local player. */
	static UHadesPlayerSettings* Get(const ULocalPlayer* LocalPlayer);

	//~ Begin ULocalPlayerSaveGame Interface
	/** Sets every setting back to how the game starts. The console command Hades.ResetSettings does the same. */
	virtual void ResetToDefault() override;
	virtual void HandlePostLoad() override;
	virtual void HandlePostSave(bool bSuccess) override;
	//~ End ULocalPlayerSaveGame Interface

	/** Saves what changed since the last save, if anything did, rather than a moment later, such as when the player leaves. */
	void SaveChanges();

	/** One of the settings changed, for whatever goes by them, such as the HUD. Ask again for those you need. */
	FHadesPlayerSettingsSignature OnChanged;

	// Input
	/** Whether one press of the input starts what it does and the next one stops it, rather than holding it. On for Input.Crouch by default. */
	UFUNCTION(BlueprintPure, Category = "Settings|Input")
	bool IsInputToggleEnabled(UPARAM(meta = (Categories = "Input")) FGameplayTag InputTag) const { return ToggleInputTags.HasTagExact(InputTag); }

	/** Counts from the next press on. The console commands Hades.Aim, Hades.Run and Hades.Crouch do the same. */
	UFUNCTION(BlueprintCallable, Category = "Settings|Input")
	void SetInputToggleEnabled(UPARAM(meta = (Categories = "Input")) FGameplayTag InputTag, bool bEnabled);

	// Text
	/** How many times as large as usual every text is, in menus and on the HUD, from 1 to 2, for players who can't read small words. 1 by default. */
	UFUNCTION(BlueprintPure, Category = "Settings|Text")
	float GetTextSize() const { return TextSize; }

	/** Takes effect at once. Kept between 1 and 2. The console command Hades.TextSize does the same. */
	UFUNCTION(BlueprintCallable, Category = "Settings|Text")
	void SetTextSize(float NewTextSize);

	// HUD
	/**
	 * When the ammo counter shows: never, when it's used, or as long as a gun is in hand. It's used as long as the player aims, and for a moment
	 * after a shot, a reload or a change of guns. Without a gun, there's nothing to count, whatever this says. When Used by default.
	 */
	UFUNCTION(BlueprintPure, Category = "Settings|HUD")
	EHadesHUDVisibility GetAmmoCounter() const { return AmmoCounter; }

	/** Takes effect at once. The console command Hades.AmmoCounter does the same. */
	UFUNCTION(BlueprintCallable, Category = "Settings|HUD")
	void SetAmmoCounter(EHadesHUDVisibility NewAmmoCounter);

	/**
	 * When the quick slots show: never, for a moment when the player uses one or something on them changes, or all the time, which means as soon
	 * as a weapon is on one. Their keys always work. When Used by default.
	 */
	UFUNCTION(BlueprintPure, Category = "Settings|HUD")
	EHadesHUDVisibility GetQuickSlots() const { return QuickSlots; }

	/** Takes effect at once. The console command Hades.QuickSlots does the same. */
	UFUNCTION(BlueprintCallable, Category = "Settings|HUD")
	void SetQuickSlots(EHadesHUDVisibility NewQuickSlots);

	/**
	 * Whether hints show, such as the key that heals once health is critical. Turning them off never hides what the player needs in order to
	 * act, such as the key on a door they look at, nor any other message. On by default.
	 */
	UFUNCTION(BlueprintPure, Category = "Settings|HUD")
	bool GetShowHints() const { return bShowHints; }

	/** Takes effect at once: a hint on screen goes. The console command Hades.Hints does the same. */
	UFUNCTION(BlueprintCallable, Category = "Settings|HUD")
	void SetShowHints(bool bShow);

	/** How many times as long as usual every message stays, from 1 to 10, for players who need more time to read. 1 by default. */
	UFUNCTION(BlueprintPure, Category = "Settings|HUD")
	float GetMessageTime() const { return MessageTime; }

	/** Counts from the next message on. Kept between 1 and 10. The console command Hades.MessageTime does the same. */
	UFUNCTION(BlueprintCallable, Category = "Settings|HUD")
	void SetMessageTime(float NewMessageTime);

	// Display
	/**
	 * Whether there's blood at the edges of the screen when the player is hurt. Off, the stains are gray, so the player still sees that they're
	 * hurt and where a hit came from. On by default.
	 */
	UFUNCTION(BlueprintPure, Category = "Settings|Display")
	bool GetShowBlood() const { return bShowBlood; }

	/** Takes effect at once. The console command Hades.Blood does the same. */
	UFUNCTION(BlueprintCallable, Category = "Settings|Display")
	void SetShowBlood(bool bShow);

	/**
	 * How strong full-screen effects are, from 0 to 1, for players who find them too much. At 0 the low-health look has no red light, no gray, no
	 * blur and no throb, and a faint trace of the stains remains so the signal is not lost. 1 by default.
	 */
	UFUNCTION(BlueprintPure, Category = "Settings|Display")
	float GetScreenEffects() const { return ScreenEffects; }

	/** Takes effect at once. Kept between 0 and 1. The console command Hades.ScreenEffects does the same. */
	UFUNCTION(BlueprintCallable, Category = "Settings|Display")
	void SetScreenEffects(float NewScreenEffects);

	/** How strong camera shakes are, from 0 for none to 1, for players whom they make sick. 1 by default. */
	UFUNCTION(BlueprintPure, Category = "Settings|Display")
	float GetCameraShake() const { return CameraShake; }

	/** Counts from the next shake on. Kept between 0 and 1. The console command Hades.CameraShake does the same. */
	UFUNCTION(BlueprintCallable, Category = "Settings|Display")
	void SetCameraShake(float NewCameraShake);

	// Crosshair
	/** When the crosshair shows. While Aiming by default. */
	UFUNCTION(BlueprintPure, Category = "Settings|Crosshair")
	EHadesCrosshair GetCrosshair() const { return Crosshair; }

	/** Takes effect at once. The console command Hades.Crosshair does the same. */
	UFUNCTION(BlueprintCallable, Category = "Settings|Crosshair")
	void SetCrosshair(EHadesCrosshair NewCrosshair);

	/** When a dot shows in the middle of the screen. With Crosshair off, only Always shows one. While Aiming by default. */
	UFUNCTION(BlueprintPure, Category = "Settings|Crosshair")
	EHadesCenterDot GetCenterDot() const { return CenterDot; }

	/** Takes effect at once. The console command Hades.CenterDot does the same. */
	UFUNCTION(BlueprintCallable, Category = "Settings|Crosshair")
	void SetCenterDot(EHadesCenterDot NewCenterDot);

	/** The color of the crosshair and the center dot, for players who can't tell the usual one from what's behind it. White by default. */
	UFUNCTION(BlueprintPure, Category = "Settings|Crosshair")
	EHadesCrosshairColor GetCrosshairColor() const { return CrosshairColor; }

	/** Takes effect at once. The console command Hades.Crosshair.Color does the same. */
	UFUNCTION(BlueprintCallable, Category = "Settings|Crosshair")
	void SetCrosshairColor(EHadesCrosshairColor NewColor);

	/** What one of the crosshair colors looks like. Whatever shows one asks here, such as a menu, so they're only written down once. */
	UFUNCTION(BlueprintPure, Category = "Settings|Crosshair")
	static FLinearColor FindCrosshairColor(EHadesCrosshairColor Color);

	/** How large the crosshair and the center dot are, from 1 to 2 times what they usually are. 1 by default. */
	UFUNCTION(BlueprintPure, Category = "Settings|Crosshair")
	float GetCrosshairSize() const { return CrosshairSize; }

	/** Takes effect at once. Kept between 1 and 2. The console command Hades.Crosshair.Size does the same. */
	UFUNCTION(BlueprintCallable, Category = "Settings|Crosshair")
	void SetCrosshairSize(float NewSize);

private:
	/** Gives one of the settings another value. The one it has already changes nothing. */
	template<typename ValueType>
	void Change(ValueType& Setting, const ValueType& NewValue);

	/** Tells everyone who goes by the settings, and saves them soon. */
	void HandleChanged();

	UPROPERTY()
	FGameplayTagContainer ToggleInputTags;

	UPROPERTY()
	float TextSize = 1.0f;

	UPROPERTY()
	EHadesHUDVisibility AmmoCounter = EHadesHUDVisibility::WhenUsed;

	UPROPERTY()
	EHadesHUDVisibility QuickSlots = EHadesHUDVisibility::WhenUsed;

	UPROPERTY()
	bool bShowHints = true;

	UPROPERTY()
	float MessageTime = 1.0f;

	UPROPERTY()
	bool bShowBlood = true;

	UPROPERTY()
	float ScreenEffects = 1.0f;

	UPROPERTY()
	float CameraShake = 1.0f;

	UPROPERTY()
	EHadesCrosshair Crosshair = EHadesCrosshair::WhileAiming;

	UPROPERTY()
	EHadesCenterDot CenterDot = EHadesCenterDot::WhileAiming;

	UPROPERTY()
	EHadesCrosshairColor CrosshairColor = EHadesCrosshairColor::White;

	UPROPERTY()
	float CrosshairSize = 1.0f;

	/** Set while something changed and isn't saved yet. */
	FTSTicker::FDelegateHandle SaveTickHandle;
};
