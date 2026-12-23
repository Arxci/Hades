#include "ModularHitReceiverComponent.h"

#include "Components/PrimitiveComponent.h"
#include "Components/SkinnedMeshComponent.h"
#include "Engine/SkinnedAsset.h"
#include "GameFramework/Actor.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/SkeletalBodySetup.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"
#endif

#include "ModularDamage.h"
#include "ModularDamageRules.h"

#if !UE_BUILD_SHIPPING
namespace
{
	/** Whether a hit can name a bone of a mesh or one under it: only where its Physics Asset has a body. */
	bool HasPhysicsBody(const USkinnedMeshComponent& Mesh, FName Bone)
	{
		const UPhysicsAsset* PhysicsAsset = Mesh.GetPhysicsAsset();
		return PhysicsAsset && PhysicsAsset->SkeletalBodySetups.ContainsByPredicate([&Mesh, Bone](const TObjectPtr<USkeletalBodySetup>& Body)
		{
			return Body && (Body->BoneName == Bone || Mesh.BoneIsChildOf(Body->BoneName, Bone));
		});
	}
}
#endif

UModularHitReceiverComponent::UModularHitReceiverComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

UModularHitReceiverComponent* UModularHitReceiverComponent::FindHitReceiver(const AActor* Actor)
{
	return Actor ? Actor->FindComponentByClass<UModularHitReceiverComponent>() : nullptr;
}

FGameplayTag UModularHitReceiverComponent::GetHitZone(const FHitResult& HitResult, float& Multiplier) const
{
	Multiplier = 1.0f;

	// Something else that was hit, such as an actor this one carries, is in none of its zones.
	const UPrimitiveComponent* Component = HitResult.GetComponent();
	const AActor* HitActor = Component ? Component->GetOwner() : HitResult.GetActor();
	if (HitActor && HitActor != GetOwner())
	{
		return FGameplayTag();
	}

	int32 Index = Component ? ModularDamageRules::FindZoneByComponent(HitZones, Component->GetFName(), Component->ComponentTags) : INDEX_NONE;
	if (Index == INDEX_NONE)
	{
		const USkinnedMeshComponent* Mesh = Cast<USkinnedMeshComponent>(Component);
		Index = ModularDamageRules::FindZoneByBone(HitZones, HitResult.BoneName, [Mesh](FName Bone) { return Mesh ? Mesh->GetParentBone(Bone) : FName(); });
	}
	if (Index == INDEX_NONE)
	{
		return FGameplayTag();
	}

	Multiplier = ModularDamageRules::ClampAmount(HitZones[Index].Multiplier);
	return HitZones[Index].Zone;
}

bool UModularHitReceiverComponent::ModifyHit_Implementation(FModularHit& Hit)
{
	return true;
}

bool UModularHitReceiverComponent::IsInHitZone(const UPrimitiveComponent& Component) const
{
	return ModularDamageRules::FindZoneByComponent(HitZones, Component.GetFName(), Component.ComponentTags) != INDEX_NONE;
}

void UModularHitReceiverComponent::BeginPlay()
{
	Super::BeginPlay();

#if !UE_BUILD_SHIPPING
	if (FindHitReceiver(GetOwner()) != this)
	{
		UE_LOG(LogModularDamage, Warning, TEXT("[Damage] %s has more than one Hit Receiver, and only the first is asked about hits, so %s does nothing. Keep one. When a parent Blueprint has one already, set that one up instead."),
			*GetNameSafe(GetOwner()), *GetName());
		return;
	}

	TInlineComponentArray<USkinnedMeshComponent*> Meshes(GetOwner());
	Meshes.RemoveAll([](const USkinnedMeshComponent* Mesh) { return !Mesh->GetSkinnedAsset(); });
	if (Meshes.IsEmpty())
	{
		return;
	}
	for (const FModularHitZone& Zone : HitZones)
	{
		for (const FName Bone : Zone.Bones)
		{
			if (!Meshes.ContainsByPredicate([Bone](const USkinnedMeshComponent* Mesh) { return Mesh->GetBoneIndex(Bone) != INDEX_NONE; }))
			{
				UE_LOG(LogModularDamage, Warning, TEXT("[Damage] The hit zone %s of %s names the bone %s, but none of its skeletal meshes has one, so that name does nothing. Copy the bone's name from the mesh's skeleton."),
					*Zone.Zone.ToString(), *GetNameSafe(GetOwner()), *Bone.ToString());
			}
			else if (!Meshes.ContainsByPredicate([Bone](const USkinnedMeshComponent* Mesh) { return HasPhysicsBody(*Mesh, Bone); }))
			{
				UE_LOG(LogModularDamage, Warning, TEXT("[Damage] The hit zone %s of %s names the bone %s, but the mesh's Physics Asset has no body on it or under it, so no hit lands there. Give the bone a body, or name the nearest bone above it that has one."),
					*Zone.Zone.ToString(), *GetNameSafe(GetOwner()), *Bone.ToString());
			}
		}
	}
#endif
}

#if WITH_EDITOR

#define LOCTEXT_NAMESPACE "ModularHitReceiver"

EDataValidationResult UModularHitReceiverComponent::IsDataValid(FDataValidationContext& Context) const
{
	const EDataValidationResult Result = CombineDataValidationResults(Super::IsDataValid(Context), EDataValidationResult::Valid);

	const auto DescribeZone = [this](int32 Index)
	{
		return HitZones[Index].Zone.IsValid() ? FText::FromName(HitZones[Index].Zone.GetTagName()) : FText::Format(LOCTEXT("ZoneNumber", "Hit Zone {0}"), FText::AsNumber(Index));
	};
	const auto WarnAboutNamesInBoth = [&Context, &DescribeZone](int32 Earlier, int32 Later, const TArray<FName>& EarlierNames, const TArray<FName>& LaterNames)
	{
		for (const FName Name : LaterNames)
		{
			if (EarlierNames.Contains(Name))
			{
				Context.AddWarning(FText::Format(LOCTEXT("NamedTwice", "{0} and {1} both name {2}, and only {0} gets its hits. Take it out of one of them."), DescribeZone(Earlier), DescribeZone(Later), FText::FromName(Name)));
			}
		}
	};

	for (int32 Index = 0; Index < HitZones.Num(); ++Index)
	{
		const FModularHitZone& Zone = HitZones[Index];
		if (!Zone.Zone.IsValid())
		{
			Context.AddWarning(FText::Format(LOCTEXT("NoTag", "{0} has no tag, so no bonus or reaction can count only there. Give it a Zone, such as Hit.Zone.Head."), DescribeZone(Index)));
		}
		if (Zone.Bones.IsEmpty() && Zone.Components.IsEmpty())
		{
			Context.AddWarning(FText::Format(LOCTEXT("NoPlace", "{0} has no Bones and no Components, so no hit ever lands there. Name a bone, such as head, or a component."), DescribeZone(Index)));
		}
		for (int32 Earlier = 0; Earlier < Index; ++Earlier)
		{
			WarnAboutNamesInBoth(Earlier, Index, HitZones[Earlier].Bones, Zone.Bones);
			WarnAboutNamesInBoth(Earlier, Index, HitZones[Earlier].Components, Zone.Components);
		}
	}

	return Result;
}

#undef LOCTEXT_NAMESPACE

#endif // WITH_EDITOR
