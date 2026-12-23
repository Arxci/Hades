#include "ModularSwingTestTypes.h"

#include "Animation/AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"

#include "Abilities/ModularAbilityTask_WeaponSwing.h"
#include "ModularWeapon.h"


FString UModularTestAbility_Swing::TakeHits()
{
	const FString Taken = FString::Join(Hits, TEXT(", "));
	Hits.Reset();
	return Taken;
}

void UModularTestAbility_Swing::EndSwing()
{
	Task->EndTask();
}

void UModularTestAbility_Swing::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);

	Task = UModularAbilityTask_WeaponSwing::WeaponSwing(this, Weapon.Get(), TEXT("BladeStart"), TEXT("BladeEnd"));
	Task->OnHit.AddDynamic(this, &ThisClass::HandleHit);
	Task->ReadyForActivation();
}

void UModularTestAbility_Swing::HandleHit(const FHitResult& HitResult)
{
	Hits.Add(GetNameSafe(HitResult.GetActor()));
	if (bEndsWithHit)
	{
		End();
	}
}


void UModularTestNotify_GoToNext::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	Super::Notify(MeshComp, Animation, EventReference);

	MeshComp->GetAnimInstance()->Montage_JumpToSection(TEXT("Next"));
}
