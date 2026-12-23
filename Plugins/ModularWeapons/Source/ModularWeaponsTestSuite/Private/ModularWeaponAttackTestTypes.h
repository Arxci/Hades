#pragma once

#include "CoreMinimal.h"

#include "Actions/ModularWeaponAction.h"
#include "Parts/ModularWeaponDelivery.h"
#include "Parts/ModularWeaponRecoil.h"
#include "Parts/ModularWeaponTrigger.h"

#include "ModularWeaponAttackTestTypes.generated.h"

class UModularWeapon;
class UModularWeaponComponent;


/** A trigger as a designer makes one in Blueprint: it overrides On Pressed alone. Every second press attacks, twice as strong. */
UCLASS(HideDropdown, NotBlueprintable)
class UModularTestTrigger_SecondPress : public UModularWeaponTrigger
{
	GENERATED_BODY()

public:
	int32 Presses = 0;

	//~ Begin UModularWeaponTrigger Interface
	virtual void OnPressed_Implementation() override;
	//~ End UModularWeaponTrigger Interface
};


/** A delivery that takes time and reaches nobody, such as a swing through the air. It remembers what it was told. */
UCLASS(HideDropdown, NotBlueprintable)
class UModularTestDelivery_Lasting : public UModularWeaponDelivery
{
	GENERATED_BODY()

public:
	/** What it was told since the last time it was asked, such as "deliver, stop". */
	FString TakeCalls();

	int32 Ticks = 0;

	/** What the game does as it's told something, such as taking the weapon away. */
	TFunction<void(const FString& Call)> React;

	//~ Begin UModularWeaponDelivery Interface
	virtual void Deliver_Implementation(const FModularAttack& Attack) override;
	virtual void OnTick_Implementation(float DeltaSeconds) override;
	virtual void Stop_Implementation() override;
	//~ End UModularWeaponDelivery Interface

private:
	void AddCall(const FString& Call);

	TArray<FString> Calls;
};


/** A recoil as a designer makes one in Blueprint, such as one that shakes the camera. It counts what it was told. */
UCLASS(HideDropdown, NotBlueprintable)
class UModularTestRecoil_Shake : public UModularWeaponRecoil
{
	GENERATED_BODY()

public:
	int32 Kicks = 0;
	int32 Ticks = 0;

	//~ Begin UModularWeaponRecoil Interface
	virtual void Kick_Implementation(const FModularAttack& Attack) override;
	virtual void OnTick_Implementation(float DeltaSeconds) override;
	//~ End UModularWeaponRecoil Interface
};


/** A reload as a designer makes one in Blueprint, who overrides On Weapon Moment and forgets its parent: no round ever goes in. */
UCLASS(HideDropdown, NotBlueprintable)
class UModularTestReload_Forgetful : public UModularWeaponAction_Reload
{
	GENERATED_BODY()

public:
	int32 Moments = 0;

	//~ Begin UModularWeaponAction Interface
	virtual void OnWeaponMoment_Implementation() override;
	//~ End UModularWeaponAction Interface
};


/** Something of the game's own that hears On Ammo Changed, such as a HUD. */
UCLASS()
class UModularTestAmmoListener : public UObject
{
	GENERATED_BODY()

public:
	void Listen(UModularWeaponComponent& Component);

	/** What it does then, such as taking an empty weapon away. */
	TFunction<void(UModularWeapon& Weapon)> React;

private:
	UFUNCTION()
	void HandleAmmoChanged(UModularWeaponComponent* Component, UModularWeapon* Weapon);
};
