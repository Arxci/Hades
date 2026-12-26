#include "Animation/ModularWeaponAnimInstance.h"

#include "AbilitySystemComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Actor.h"

#include "ModularWeapon.h"
#include "ModularWeaponComponent.h"
#include "ModularWeaponDefinition.h"
#include "ModularWeaponsTags.h"

namespace
{
	/** The weapon a mesh belongs to, of whoever has the mesh, or has the actor it's in. */
	UModularWeapon* FindWeaponWith(const UMeshComponent& Mesh)
	{
		for (const AActor* Actor = Mesh.GetOwner(); Actor; Actor = Actor->GetAttachParentActor())
		{
			const UModularWeaponComponent* Component = UModularWeaponComponent::FindWeaponComponent(Actor);
			const TArray<UModularWeapon*> Weapons = Component ? Component->GetWeapons() : TArray<UModularWeapon*>();
			if (UModularWeapon* const* Found = Weapons.FindByPredicate([&Mesh](const UModularWeapon* Weapon) { return Weapon->HasMesh(&Mesh); }))
			{
				return *Found;
			}
		}
		return nullptr;
	}
}


UModularWeapon* UModularWeaponAnimInstance::GetWeapon() const
{
	return Weapon.Get();
}

void UModularWeaponAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	const USkeletalMeshComponent* Mesh = GetSkelMeshComponent();
	if (Mesh && (!Weapon.IsValid() || !Weapon->HasMesh(Mesh)))
	{
		Weapon = FindWeaponWith(*Mesh);
	}
	if (!Weapon.IsValid())
	{
		return;
	}

	const FModularWeaponMagazine* Magazine = Weapon->GetDefinition()->FindMagazine(FGameplayTag());
	const UAbilitySystemComponent* User = Weapon->GetWeaponComponent()->GetAbilitySystem();
	Rounds = Magazine ? Weapon->GetRounds(*Magazine) : 0;
	bIsEmpty = Magazine && Rounds == 0;
	bIsAiming = User && User->HasMatchingGameplayTag(ModularWeaponsTags::Weapon_Action_Aim);
}
