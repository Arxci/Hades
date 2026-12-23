#pragma once

#include "CoreMinimal.h"

#include "Abilities/Tasks/AbilityTask.h"
#include "Engine/EngineTypes.h"

#include "ModularAbilityTask_WeaponSwing.generated.h"

class FModularWeaponSwing;
class UModularWeapon;


DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FModularWeaponSwingSignature, const FHitResult&, HitResult);


/** Weapon Swing, for an ability of the game's own: checks between two sockets as they move, as a Swing delivery does. */
UCLASS()
class MODULARWEAPONS_API UModularAbilityTask_WeaponSwing : public UAbilityTask
{
	GENERATED_BODY()

public:
	UModularAbilityTask_WeaponSwing();

	/**
	 * Checks what passes between two sockets, from where they were to where they are, until the task or the ability ends. When only the task does,
	 * by End Task, the blade's way until then still counts. What it can hit blocks the project's Weapon Channel. To do what the weapon does to
	 * whoever it hits, give On Hit's result to Apply Weapon Hits.
	 * @param StartSocket One end: a socket on the weapon's mesh, or a bone or socket of the user.
	 * @param EndSocket The other end. The same as Start Socket is a single point, such as a fist.
	 * @param Radius How far it reaches around the line between the two sockets, in centimeters: half its thickness.
	 */
	UFUNCTION(BlueprintCallable, Category = "Ability|Tasks", meta = (DisplayName = "Weapon Swing", HidePin = "OwningAbility", DefaultToSelf = "OwningAbility", BlueprintInternalUseOnly = "TRUE"))
	static UModularAbilityTask_WeaponSwing* WeaponSwing(UGameplayAbility* OwningAbility, UModularWeapon* Weapon, FName StartSocket, FName EndSocket, float Radius = 5.0f);

	/** Something was hit. Each target once, and walls too. */
	UPROPERTY(BlueprintAssignable)
	FModularWeaponSwingSignature OnHit;

protected:
	//~ Begin UGameplayTask Interface
	virtual void Activate() override;
	virtual void TickTask(float DeltaTime) override;
	virtual void OnDestroy(bool bInOwnerFinished) override;
	//~ End UGameplayTask Interface

private:
	/** Tells of everyone the blade got to since the last time. */
	void TellHits();

	/** What the node was given. */
	UPROPERTY(Transient)
	TObjectPtr<UModularWeapon> SwungWeapon;

	FName BladeStart;
	FName BladeEnd;
	float BladeRadius = 0.0f;

	/** Follows the blade while the task runs. */
	TSharedPtr<FModularWeaponSwing> Swing;

	/** It's telling of hits right now. Whoever hears of one can end the task. */
	bool bTellsHits = false;
};
