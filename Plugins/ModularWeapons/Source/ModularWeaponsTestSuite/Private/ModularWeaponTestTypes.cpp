#include "ModularWeaponTestTypes.h"

#include "Animation/AnimInstanceProxy.h"
#include "Animation/Skeleton.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameplayTagsManager.h"

#include "ModularWeapon.h"
#include "ModularWeaponDefinition.h"

namespace
{
	/** Keeps the weight of the default slot, as the Slot node of an anim graph does. */
	struct FTestAnimInstanceProxy : public FAnimInstanceProxy
	{
		using FAnimInstanceProxy::FAnimInstanceProxy;

	protected:
		//~ Begin FAnimInstanceProxy Interface
		virtual void Initialize(UAnimInstance* AnimInstance) override
		{
			FAnimInstanceProxy::Initialize(AnimInstance);
			RegisterSlotNodeWithAnimInstance(FAnimSlotGroup::DefaultSlotName);
		}

		virtual void Update(float DeltaSeconds) override
		{
			float Weight = 0.0f;
			float SourceWeight = 0.0f;
			float TotalWeight = 0.0f;
			GetSlotWeight(FAnimSlotGroup::DefaultSlotName, Weight, SourceWeight, TotalWeight);
			UpdateSlotNodeWeight(FAnimSlotGroup::DefaultSlotName, Weight, 1.0f);
		}
		//~ End FAnimInstanceProxy Interface
	};
}

namespace ModularWeaponTestTags
{
	FGameplayTag Stat_Damage;
	FGameplayTag Stat_Speed;
	FGameplayTag Stat_Capacity;
	FGameplayTag Stat_Durability;
	FGameplayTag Rounds;
	FGameplayTag Rounds_Shells;
	FGameplayTag Ammo_Bullet;
	FGameplayTag Ammo_Shell;
	FGameplayTag Input_Fire;
	FGameplayTag Input_Reload;
	FGameplayTag Input_Aim;
	FGameplayTag Action_Heavy;
	FGameplayTag Action_Inspect;
	FGameplayTag State_Crouching;
	FGameplayTag State_Walking;

	void AddTags()
	{
		UGameplayTagsManager& Manager = UGameplayTagsManager::Get();
		Stat_Damage = Manager.AddNativeGameplayTag(TEXT("Weapon.Test.Stat.Damage"));
		Stat_Speed = Manager.AddNativeGameplayTag(TEXT("Weapon.Test.Stat.Speed"));
		Stat_Capacity = Manager.AddNativeGameplayTag(TEXT("Weapon.Test.Stat.Capacity"));
		Stat_Durability = Manager.AddNativeGameplayTag(TEXT("Weapon.Test.Stat.Durability"));
		Rounds = Manager.AddNativeGameplayTag(TEXT("Weapon.Test.Rounds"));
		Rounds_Shells = Manager.AddNativeGameplayTag(TEXT("Weapon.Test.Rounds.Shells"));
		Ammo_Bullet = Manager.AddNativeGameplayTag(TEXT("Weapon.Test.Ammo.Bullet"));
		Ammo_Shell = Manager.AddNativeGameplayTag(TEXT("Weapon.Test.Ammo.Shell"));
		Input_Fire = Manager.AddNativeGameplayTag(TEXT("Weapon.Test.Input.Fire"));
		Input_Reload = Manager.AddNativeGameplayTag(TEXT("Weapon.Test.Input.Reload"));
		Input_Aim = Manager.AddNativeGameplayTag(TEXT("Weapon.Test.Input.Aim"));
		Action_Heavy = Manager.AddNativeGameplayTag(TEXT("Weapon.Action.Attack.Test.Heavy"));
		Action_Inspect = Manager.AddNativeGameplayTag(TEXT("Weapon.Action.Test.Inspect"));
		State_Crouching = Manager.AddNativeGameplayTag(TEXT("Weapon.Test.State.Crouching"));
		State_Walking = Manager.AddNativeGameplayTag(TEXT("Weapon.Test.State.Walking"));
	}
}

FString UModularTestWeaponComponent::TakeEvents()
{
	const FString Taken = FString::Join(Events, TEXT(", "));
	Events.Reset();
	return Taken;
}

void UModularTestWeaponComponent::OnRegister()
{
	Super::OnRegister();

	OnWeaponEquipped.AddUniqueDynamic(this, &ThisClass::HandleEquipped);
	OnWeaponDrawn.AddUniqueDynamic(this, &ThisClass::HandleDrawn);
	OnWeaponPutAway.AddUniqueDynamic(this, &ThisClass::HandlePutAway);
	OnWeaponUnequipped.AddUniqueDynamic(this, &ThisClass::HandleUnequipped);
	OnActionStarted.AddUniqueDynamic(this, &ThisClass::HandleActionStarted);
	OnActionEnded.AddUniqueDynamic(this, &ThisClass::HandleActionEnded);
	OnAttack.AddUniqueDynamic(this, &ThisClass::HandleAttack);
	OnHit.AddUniqueDynamic(this, &ThisClass::HandleHit);
	OnAmmoChanged.AddUniqueDynamic(this, &ThisClass::HandleAmmoChanged);
	OnEmpty.AddUniqueDynamic(this, &ThisClass::HandleEmpty);
}

void UModularTestWeaponComponent::AddEvent(UModularWeapon* Weapon, const FString& What)
{
	// Every test makes its own assets, so Unreal gives their names a number that says nothing here.
	const FString Event = Weapon->GetDefinition()->GetFName().GetPlainNameString() + TEXT(" ") + What;
	Events.Add(Event);
	if (React)
	{
		React(Event, *Weapon);
	}
}

void UModularTestWeaponComponent::HandleEquipped(UModularWeaponComponent* Component, UModularWeapon* Weapon)
{
	AddEvent(Weapon, TEXT("equipped"));
}

void UModularTestWeaponComponent::HandleDrawn(UModularWeaponComponent* Component, UModularWeapon* Weapon)
{
	AddEvent(Weapon, TEXT("drawn"));
}

void UModularTestWeaponComponent::HandlePutAway(UModularWeaponComponent* Component, UModularWeapon* Weapon)
{
	AddEvent(Weapon, TEXT("put away"));
}

void UModularTestWeaponComponent::HandleUnequipped(UModularWeaponComponent* Component, UModularWeapon* Weapon)
{
	AddEvent(Weapon, TEXT("unequipped"));
}

void UModularTestWeaponComponent::HandleActionStarted(UModularWeaponComponent* Component, UModularWeapon* Weapon, FGameplayTag Action)
{
	AddEvent(Weapon, Action.GetTagLeafName().ToString() + TEXT(" started"));
}

void UModularTestWeaponComponent::HandleActionEnded(UModularWeaponComponent* Component, UModularWeapon* Weapon, FGameplayTag Action, bool bInterrupted)
{
	AddEvent(Weapon, Action.GetTagLeafName().ToString() + (bInterrupted ? TEXT(" interrupted") : TEXT(" ended")));
}

void UModularTestWeaponComponent::HandleAttack(UModularWeaponComponent* Component, UModularWeapon* Weapon, const FModularAttack& Attack)
{
	Attacks.Add(Attack);
	AddEvent(Weapon, TEXT("attacks"));
}

void UModularTestWeaponComponent::HandleHit(UModularWeaponComponent* Component, UModularWeapon* Weapon, const FModularHit& Hit)
{
	Hits.Add(Hit);
	HitTexts.Add(FString::Printf(TEXT("%s %g"), *GetNameSafe(Hit.Target), Hit.GetTotal(EModularHitType::Damage)));
	AddEvent(Weapon, TEXT("hits"));
}

void UModularTestWeaponComponent::HandleAmmoChanged(UModularWeaponComponent* Component, UModularWeapon* Weapon)
{
	AmmoChanges.Add(Weapon);
}

void UModularTestWeaponComponent::HandleEmpty(UModularWeaponComponent* Component, UModularWeapon* Weapon, FGameplayTag Action)
{
	AddEvent(Weapon, TEXT("empty"));
}

void UModularTestAnimInstance::LinkAnimClassLayers(TSubclassOf<UAnimInstance> InClass)
{
	Layers.Add(InClass);
}

void UModularTestAnimInstance::UnlinkAnimClassLayers(TSubclassOf<UAnimInstance> InClass)
{
	// All of that class at once, as Unreal does.
	Layers.Remove(InClass);
}

FAnimInstanceProxy* UModularTestAnimInstance::CreateAnimInstanceProxy()
{
	return new FTestAnimInstanceProxy(this);
}

bool UModularTestMesh::HasAnySockets() const
{
	return !Sockets.IsEmpty();
}

bool UModularTestMesh::DoesSocketExist(FName SocketName) const
{
	return Sockets.Contains(SocketName);
}

FTransform UModularTestMesh::GetSocketTransform(FName SocketName, ERelativeTransformSpace TransformSpace) const
{
	const FTransform* Socket = Sockets.Find(SocketName);
	if (Socket && TransformSpace == RTS_Component)
	{
		return *Socket;
	}
	return Socket && TransformSpace == RTS_World ? *Socket * GetComponentTransform() : Super::GetSocketTransform(SocketName, TransformSpace);
}

AModularTestLook::AModularTestLook()
{
	Body = CreateDefaultSubobject<UModularTestMesh>(TEXT("Body"));
	Body->Sockets.Add(TEXT("Muzzle"), FTransform(FVector(60.0, 0.0, 0.0)));
	SetRootComponent(Body);

	Slide = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Slide"));
	Slide->SetupAttachment(Body);
}

void AModularTestLook::PreInitializeComponents()
{
	Slide->SetSkeletalMeshAsset(LoadObject<USkeletalMesh>(nullptr, TEXT("/Engine/EngineMeshes/SkeletalCube.SkeletalCube")));
	if (SlideAnimClass)
	{
		Slide->SetAnimInstanceClass(SlideAnimClass);
	}

	Super::PreInitializeComponents();
}

void AModularTestLook::BeginPlay()
{
	Super::BeginPlay();

	const UModularTestWeaponComponent* Component = GetOwner() ? GetOwner()->FindComponentByClass<UModularTestWeaponComponent>() : nullptr;
	if (Component && Component->ReactToLook)
	{
		Component->ReactToLook();
	}
}

AModularTestLook_Animated::AModularTestLook_Animated()
{
	SlideAnimClass = UModularTestAnimInstance::StaticClass();
}

AModularTestLook_Plain::AModularTestLook_Plain()
{
	SetRootComponent(CreateDefaultSubobject<UModularTestMesh>(TEXT("Body")));
}
