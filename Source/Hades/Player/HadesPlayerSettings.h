#pragma once

#include "CoreMinimal.h"

#include "GameFramework/SaveGame.h"

#include "GameplayTagContainer.h"

#include "HadesPlayerSettings.generated.h"

class ULocalPlayer;

DECLARE_MULTICAST_DELEGATE_OneParam(FHadesAlwaysShowQuickSlotsSignature, bool /*bAlwaysShow*/);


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

private:
	UPROPERTY()
	FGameplayTagContainer ToggleInputTags;

	UPROPERTY()
	bool bAlwaysShowQuickSlots = false;
};
