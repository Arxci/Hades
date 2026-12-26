#pragma once

#include "CoreMinimal.h"

#include "Animation/AnimInstance.h"

#include "ModularWeaponAnimInstance.generated.h"

class UModularWeapon;


/**
 * The parent for the Animation Blueprint of a weapon's own mesh, such as for a pistol whose slide stays back while it's empty. It finds the weapon
 * that the mesh belongs to, and keeps up to date what its Anim Graph can go by. Without that weapon, everything stays as it was last.
 */
UCLASS(meta = (DisplayName = "Modular Weapon Anim Instance"))
class MODULARWEAPONS_API UModularWeaponAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	/** The weapon the mesh belongs to. Null while it's no weapon's. */
	UFUNCTION(BlueprintPure, Category = "Weapon")
	UModularWeapon* GetWeapon() const;

	/** The rounds in the weapon's first magazine. */
	UPROPERTY(BlueprintReadOnly, Transient, Category = "Weapon")
	int32 Rounds = 0;

	/** The weapon's first magazine is empty. A weapon without a magazine never is. */
	UPROPERTY(BlueprintReadOnly, Transient, Category = "Weapon")
	bool bIsEmpty = false;

	/** Whoever has the weapon aims. */
	UPROPERTY(BlueprintReadOnly, Transient, Category = "Weapon")
	bool bIsAiming = false;

protected:
	//~ Begin UAnimInstance Interface
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;
	//~ End UAnimInstance Interface

private:
	TWeakObjectPtr<UModularWeapon> Weapon;
};
