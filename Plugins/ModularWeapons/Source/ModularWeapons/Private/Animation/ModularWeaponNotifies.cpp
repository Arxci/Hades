#include "Animation/ModularWeaponNotifies.h"

#include "Components/SkeletalMeshComponent.h"

#include "ModularWeaponComponent.h"


void UModularAnimNotify_WeaponMoment::Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	Super::Notify(MeshComp, Animation, EventReference);

	if (UModularWeaponComponent* WeaponComponent = UModularWeaponComponent::FindWeaponComponent(MeshComp ? MeshComp->GetOwner() : nullptr))
	{
		WeaponComponent->HandleWeaponMoment(MeshComp, Animation, EventReference);
	}
}

FString UModularAnimNotify_WeaponMoment::GetNotifyName_Implementation() const
{
	return TEXT("Weapon Moment");
}

FString UModularAnimNotifyState_WeaponSwing::GetNotifyName_Implementation() const
{
	return TEXT("Weapon Swing");
}
