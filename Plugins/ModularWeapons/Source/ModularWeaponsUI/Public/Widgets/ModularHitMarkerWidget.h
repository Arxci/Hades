#pragma once

#include "CoreMinimal.h"

#include "ModularHitTypes.h"

#include "Widgets/ModularWeaponWidgetBase.h"

#include "ModularHitMarkerWidget.generated.h"

class UModularWeapon;
class UWidgetAnimation;


/**
 * Tells the player that an attack of their pawn landed: it plays Hit Animation, or Zone Animation for a zone that counts for more, such as a
 * head, once for all the targets of one shot. Neither plays for a hit without an amount above 0, such as on someone immune, or a stun without
 * an amount.
 * For games that show it. One that keeps the screen empty just leaves it out.
 */
UCLASS(Abstract, Blueprintable, meta = (DisableNativeTick))
class MODULARWEAPONSUI_API UModularHitMarkerWidget : public UModularWeaponWidgetBase
{
	GENERATED_BODY()

public:
#if WITH_EDITOR
	virtual void ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, class IWidgetCompilerLog& CompileLog) const override;
#endif

protected:
	//~ Begin UModularWeaponWidgetBase Interface
	virtual void NativeOnWeaponComponentChanged(UModularWeaponComponent* OldComponent, UModularWeaponComponent* NewComponent) override;
	//~ End UModularWeaponWidgetBase Interface

	/**
	 * An attack landed, once for each target, such as to play a sound or to show the number with Get Hit Damage. Also when its amounts came down
	 * to 0, but not for a hit that was refused, such as by Modify Hit. Not for what the pawn does to itself, such as healing.
	 */
	UFUNCTION(BlueprintImplementableEvent, Category = "Hit Marker")
	void OnHitLanded(const FModularHit& Hit);

	/**
	 * Plays for a hit. As it ends, or as a new hit takes its place, all it moved goes back to how it is in the designer. So make the marker
	 * invisible there, such as with a Render Opacity of 0.
	 */
	UPROPERTY(BlueprintReadOnly, Transient, Category = "Hit Marker", meta = (BindWidgetAnimOptional))
	TObjectPtr<UWidgetAnimation> HitAnimation;

	/** Plays instead of Hit Animation for a hit in a zone that counts for more, such as a head. All it moved goes back as well. */
	UPROPERTY(BlueprintReadOnly, Transient, Category = "Hit Marker", meta = (BindWidgetAnimOptional))
	TObjectPtr<UWidgetAnimation> ZoneAnimation;

private:
	UFUNCTION()
	void HandleHit(UModularWeaponComponent* Component, UModularWeapon* Weapon, const FModularHit& Hit);

	void PlayMarker(const FModularHit& Hit);

	/** The frame in which one of the animations started last, and whether it was Zone Animation. */
	uint64 MarkerFrame = 0;
	bool bZoneMarker = false;
};
