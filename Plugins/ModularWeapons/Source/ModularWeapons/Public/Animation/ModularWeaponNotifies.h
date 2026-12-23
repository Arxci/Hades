#pragma once

#include "CoreMinimal.h"

#include "Animation/AnimNotifies/AnimNotify.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"

#include "ModularWeaponNotifies.generated.h"


/**
 * Marks the moment in a weapon's User Montage when it happens: a throw leaves the hand, the magazine goes in, a shell is loaded.
 * It tells the Weapon Component of the mesh's owner. Without one, it does nothing.
 */
UCLASS(meta = (DisplayName = "Weapon Moment"))
class MODULARWEAPONS_API UModularAnimNotify_WeaponMoment : public UAnimNotify
{
	GENERATED_BODY()

public:
	//~ Begin UAnimNotify Interface
	virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
	virtual FString GetNotifyName_Implementation() const override;
	//~ End UAnimNotify Interface
};


/**
 * Marks the part of a weapon's User Montage in which its Swing can hit, such as a blade from the wind-up to the follow-through. With a Weapon Moment
 * in the montage too, nothing before that hits.
 */
UCLASS(meta = (DisplayName = "Weapon Swing"))
class MODULARWEAPONS_API UModularAnimNotifyState_WeaponSwing : public UAnimNotifyState
{
	GENERATED_BODY()

public:
	//~ Begin UAnimNotifyState Interface
	virtual FString GetNotifyName_Implementation() const override;
	//~ End UAnimNotifyState Interface
};
