#include "ModularWeaponComponent.h"

#include "Animation/AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"

#include "ModularWeapon.h"
#include "ModularWeaponDefinition.h"
#include "ModularWeapons.h"
#include "ModularWeaponsLog.h"

// The part of the Weapon Component that shows weapons on their user.

namespace
{
	/** A component of an actor, by its name or a component tag. */
	template <typename T>
	T* FindNamedComponent(const AActor& Actor, FName NameOrTag)
	{
		const TInlineComponentArray<T*> Components(&Actor);
		T* const* Found = Components.FindByPredicate([NameOrTag](const T* Component) { return Component->GetFName() == NameOrTag || Component->ComponentHasTag(NameOrTag); });
		return Found ? *Found : nullptr;
	}

	/** What a weapon's Look is attached to: the component it names, or else the User Mesh, or else the user itself. */
	USceneComponent* FindLookParent(const UModularWeapon& Weapon, const UModularWeaponComponent& WeaponComponent)
	{
		const AActor& User = *WeaponComponent.GetOwner();
		const FName Name = Weapon.GetDefinition()->Look.AttachComponent;
		if (!Name.IsNone())
		{
			if (USceneComponent* Named = FindNamedComponent<USceneComponent>(User, Name))
			{
				return Named;
			}
			if (ModularWeaponsLog::IsFirst(Weapon, *Weapon.GetDefinition(), Name))
			{
				UE_LOG(LogModularWeapons, Warning, TEXT("[Weapons] %s has no component with the name or component tag %s, so the Look of %s is attached as if Attach Component was empty. Correct it in that weapon asset."),
					*GetNameSafe(&User), *Name.ToString(), *GetNameSafe(Weapon.GetDefinition()));
			}
		}

		USceneComponent* Mesh = WeaponComponent.FindUserMesh();
		return Mesh ? Mesh : User.GetRootComponent();
	}
}

USkeletalMeshComponent* UModularWeaponComponent::FindUserMesh() const
{
	const AActor* User = GetOwner();
	if (!User)
	{
		return nullptr;
	}
	if (!UserMesh.IsNone())
	{
		if (USkeletalMeshComponent* Named = FindNamedComponent<USkeletalMeshComponent>(*User, UserMesh))
		{
			return Named;
		}
		if (ModularWeaponsLog::IsFirst(*this, *User->GetClass(), UserMesh))
		{
			UE_LOG(LogModularWeapons, Warning, TEXT("[Weapons] %s has no skeletal mesh with the name or component tag %s, so its montages play as if User Mesh was empty. Correct it on the Weapon Component."), *GetNameSafe(User), *UserMesh.ToString());
		}
	}

	const ACharacter* Character = Cast<ACharacter>(User);
	USkeletalMeshComponent* CharacterMesh = Character ? Character->GetMesh() : nullptr;
	return CharacterMesh ? CharacterMesh : User->FindComponentByClass<USkeletalMeshComponent>();
}

void UModularWeaponComponent::AddLook(UModularWeapon& Weapon)
{
	// The Look of what it's attached to comes first, and can have taken it away again.
	if (Weapon.State == EModularWeaponState::PutAway)
	{
		return;
	}

	const FModularWeaponLook& Look = Weapon.Definition->Look;
	AActor* User = GetOwner();
	UWorld* World = GetWorld();
	UClass* Class = Look.Actor.Get();
	if (Class && World && !IsValid(Weapon.LookActor))
	{
		const FTransform Place(User->GetActorRotation(), User->GetActorLocation());
		AActor* Actor = World->SpawnActorDeferred<AActor>(Class, Place, User, Cast<APawn>(User), ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		Weapon.LookActor = Actor;
		if (Actor)
		{
			// Otherwise a gun pushes its user, and stops shots at them. One that should, such as a shield, turns it on in its Begin Play.
			Actor->SetActorEnableCollision(false);
			Actor->FinishSpawning(Place);
		}
		if (Weapon.LookActor != Actor)
		{
			// Its Begin Play took the weapon away, or put it away.
			return;
		}
		if (USceneComponent* Parent = IsValid(Actor) ? FindLookParent(Weapon, *this) : nullptr)
		{
			// A giant's weapon is as large as the giant. The scale of a single bone doesn't count, as some skeletons have a strange one.
			Actor->AttachToComponent(Parent, FAttachmentTransformRules::SnapToTargetNotIncludingScale, Look.AttachSocket);
			Actor->SetActorScale3D(Actor->GetActorScale3D() * Parent->GetComponentScale());
		}
	}

	UClass* AnimLayer = Look.AnimLayer.Get();
	USkeletalMeshComponent* Mesh = AnimLayer ? FindUserMesh() : nullptr;
	if (Mesh && !Weapon.LayerMesh.IsValid())
	{
		Weapon.LayerMesh = Mesh;
		Mesh->LinkAnimClassLayers(AnimLayer);
	}
}

void UModularWeaponComponent::RemoveLook(UModularWeapon& Weapon)
{
	AActor* Actor = Weapon.LookActor;
	Weapon.LookActor = nullptr;
	if (IsValid(Actor))
	{
		Actor->Destroy();
	}

	if (USkeletalMeshComponent* Mesh = Weapon.LayerMesh.Get())
	{
		Weapon.LayerMesh = nullptr;
		Mesh->UnlinkAnimClassLayers(Weapon.Definition->Look.AnimLayer.Get());

		// The layer of another weapon that is out can have gone with it, such as that of a second pistol.
		for (const UModularWeapon* Other : GetWeapons())
		{
			if (Other->LayerMesh == Mesh)
			{
				Mesh->LinkAnimClassLayers(Other->Definition->Look.AnimLayer.Get());
			}
		}
	}
}
