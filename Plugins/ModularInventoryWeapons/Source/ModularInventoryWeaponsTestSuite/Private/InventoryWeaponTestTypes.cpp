#include "InventoryWeaponTestTypes.h"

#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "GameplayTagsManager.h"

#include "Actions/ModularWeaponAction.h"
#include "Data/InventoryContainerLayout.h"
#include "Data/InventoryItemDefinition.h"
#include "Equipment/InventoryEquipmentComponent.h"
#include "InventorySubsystem.h"
#include "ModularDamageLibrary.h"
#include "ModularHitReceiverComponent.h"
#include "ModularWeapon.h"
#include "ModularWeaponDefinition.h"

namespace WeaponTest
{
	FGameplayTag RightHand;
	FGameplayTag LeftHand;
	FGameplayTag Shoulder;
	FGameplayTag MagazineSlot;
	FGameplayTag BarrelSlot;
	FGameplayTag UnderbarrelSlot;

	FGameplayTag Bag;
	FGameplayTag List;
	FGameplayTag Worn;
	FGameplayTag Attachments;
	FGameplayTag PouchInside;

	FGameplayTag Damage;
	FGameplayTag Speed;
	FGameplayTag Capacity;
	FGameplayTag Durability;

	FGameplayTag Rounds;
	FGameplayTag Bullet;
	FGameplayTag Bullet_Heavy;
	FGameplayTag Shell;
	FGameplayTag Arrow;

	FGameplayTag Strong;
	FGameplayTag Handgun;
	FGameplayTag Rare;
	FGameplayTag Loud;

	void AddTags()
	{
		UGameplayTagsManager& Manager = UGameplayTagsManager::Get();
		RightHand = Manager.AddNativeGameplayTag(TEXT("InventoryWeaponTest.Slot.Hand.Right"));
		LeftHand = Manager.AddNativeGameplayTag(TEXT("InventoryWeaponTest.Slot.Hand.Left"));
		Shoulder = Manager.AddNativeGameplayTag(TEXT("InventoryWeaponTest.Slot.Shoulder"));
		MagazineSlot = Manager.AddNativeGameplayTag(TEXT("InventoryWeaponTest.Slot.Attachment.Magazine"));
		BarrelSlot = Manager.AddNativeGameplayTag(TEXT("InventoryWeaponTest.Slot.Attachment.Barrel"));
		UnderbarrelSlot = Manager.AddNativeGameplayTag(TEXT("InventoryWeaponTest.Slot.Attachment.Underbarrel"));

		Bag = Manager.AddNativeGameplayTag(TEXT("InventoryWeaponTest.Container.Bag"));
		List = Manager.AddNativeGameplayTag(TEXT("InventoryWeaponTest.Container.List"));
		Worn = Manager.AddNativeGameplayTag(TEXT("InventoryWeaponTest.Container.Worn"));
		Attachments = Manager.AddNativeGameplayTag(TEXT("InventoryWeaponTest.Container.Attachments"));
		PouchInside = Manager.AddNativeGameplayTag(TEXT("InventoryWeaponTest.Container.Pouch"));

		Damage = Manager.AddNativeGameplayTag(TEXT("InventoryWeaponTest.Stat.Damage"));
		Speed = Manager.AddNativeGameplayTag(TEXT("InventoryWeaponTest.Stat.Speed"));
		Capacity = Manager.AddNativeGameplayTag(TEXT("InventoryWeaponTest.Stat.Capacity"));
		Durability = Manager.AddNativeGameplayTag(TEXT("InventoryWeaponTest.Stat.Durability"));

		Rounds = Manager.AddNativeGameplayTag(TEXT("InventoryWeaponTest.Rounds"));
		Bullet = Manager.AddNativeGameplayTag(TEXT("InventoryWeaponTest.Ammo.Bullet"));
		Bullet_Heavy = Manager.AddNativeGameplayTag(TEXT("InventoryWeaponTest.Ammo.Bullet.Heavy"));
		Shell = Manager.AddNativeGameplayTag(TEXT("InventoryWeaponTest.Ammo.Shell"));
		Arrow = Manager.AddNativeGameplayTag(TEXT("InventoryWeaponTest.Ammo.Arrow"));

		Strong = Manager.AddNativeGameplayTag(TEXT("InventoryWeaponTest.State.Strong"));
		Handgun = Manager.AddNativeGameplayTag(TEXT("InventoryWeaponTest.Type.Handgun"));
		Rare = Manager.AddNativeGameplayTag(TEXT("InventoryWeaponTest.Type.Rare"));
		Loud = Manager.AddNativeGameplayTag(TEXT("InventoryWeaponTest.Type.Loud"));
	}
}

FString UInventoryTestWeaponComponent::TakeEvents()
{
	return Take(Events);
}

FString UInventoryTestWeaponComponent::TakeAmmoChanges()
{
	return Take(AmmoChanges);
}

FString UInventoryTestWeaponComponent::TakeAttacks()
{
	return Take(Attacks);
}

float UInventoryTestWeaponComponent::TakeDamageDone()
{
	const float Taken = DamageDone;
	DamageDone = 0.0f;
	return Taken;
}

FString UInventoryTestWeaponComponent::Take(TArray<FString>& Names)
{
	const FString Taken = FString::Join(Names, TEXT(", "));
	Names.Reset();
	return Taken;
}

void UInventoryTestWeaponComponent::ReactOnce(const FString& Event, TFunction<void()> Reaction)
{
	Reactions.Add({ Event, MoveTemp(Reaction) });
}

void UInventoryTestWeaponComponent::ListenTo(UInventoryEquipmentComponent& EquipmentComponent)
{
	EquipmentComponent.OnItemEquipped.RemoveDynamic(this, &ThisClass::RecordItemEquipped);
	EquipmentComponent.OnItemEquipped.AddDynamic(this, &ThisClass::RecordItemEquipped);
	EquipmentComponent.OnItemUnequipped.RemoveDynamic(this, &ThisClass::RecordItemUnequipped);
	EquipmentComponent.OnItemUnequipped.AddDynamic(this, &ThisClass::RecordItemUnequipped);
	EquipmentComponent.OnItemCosmeticsApplied.RemoveDynamic(this, &ThisClass::RecordItemCosmeticsApplied);
	EquipmentComponent.OnItemCosmeticsApplied.AddDynamic(this, &ThisClass::RecordItemCosmeticsApplied);
}

FString UInventoryTestWeaponComponent::GetName(const UModularWeapon& Weapon)
{
	// Every test makes its own assets, so Unreal gives their names a number that says nothing here.
	return Weapon.GetDefinition()->GetFName().GetPlainNameString();
}

FString UInventoryTestWeaponComponent::GetItemName(FInventoryItemHandle Item) const
{
	if (!Item.IsSet())
	{
		return TEXT("nothing");
	}

	const UInventorySubsystem* InventorySubsystem = UInventorySubsystem::Get(this);
	const UInventoryItemDefinition* Definition = InventorySubsystem ? InventorySubsystem->GetItemDefinition(Item) : nullptr;
	return Definition ? Definition->GetFName().GetPlainNameString() : FString(TEXT("something gone"));
}

void UInventoryTestWeaponComponent::AddEvent(const FString& Event)
{
	Events.Add(Event);
	React(Event);
}

void UInventoryTestWeaponComponent::React(const FString& Event)
{
	const int32 Index = Reactions.IndexOfByPredicate([&Event](const FReaction& Reaction) { return Reaction.Event == Event; });
	if (Index != INDEX_NONE)
	{
		// Off the list first, as what it does can bring the same event again.
		const TFunction<void()> Function = MoveTemp(Reactions[Index].Function);
		Reactions.RemoveAt(Index);
		Function();
	}
}

void UInventoryTestWeaponComponent::OnRegister()
{
	Super::OnRegister();

	OnWeaponEquipped.AddUniqueDynamic(this, &ThisClass::RecordEquipped);
	OnWeaponDrawn.AddUniqueDynamic(this, &ThisClass::RecordDrawn);
	OnWeaponPutAway.AddUniqueDynamic(this, &ThisClass::RecordPutAway);
	OnWeaponUnequipped.AddUniqueDynamic(this, &ThisClass::RecordUnequipped);
	OnSwitchStarted.AddUniqueDynamic(this, &ThisClass::RecordSwitch);
	OnAttack.AddUniqueDynamic(this, &ThisClass::RecordAttack);
	OnHit.AddUniqueDynamic(this, &ThisClass::RecordHit);
	OnAmmoChanged.AddUniqueDynamic(this, &ThisClass::RecordAmmoChanged);
}

void UInventoryTestWeaponComponent::RecordEquipped(UModularWeaponComponent* Component, UModularWeapon* Weapon)
{
	AddEvent(GetName(*Weapon) + TEXT(" equipped"));
}

void UInventoryTestWeaponComponent::RecordDrawn(UModularWeaponComponent* Component, UModularWeapon* Weapon)
{
	AddEvent(GetName(*Weapon) + TEXT(" drawn"));
}

void UInventoryTestWeaponComponent::RecordPutAway(UModularWeaponComponent* Component, UModularWeapon* Weapon)
{
	AddEvent(GetName(*Weapon) + TEXT(" put away"));
}

void UInventoryTestWeaponComponent::RecordUnequipped(UModularWeaponComponent* Component, UModularWeapon* Weapon)
{
	AddEvent(GetName(*Weapon) + TEXT(" unequipped"));
}

void UInventoryTestWeaponComponent::RecordSwitch(UInventoryWeaponComponent* Component, FInventoryItemHandle Item)
{
	AddEvent(TEXT("switches to ") + GetItemName(Item));
}

void UInventoryTestWeaponComponent::RecordAttack(UModularWeaponComponent* Component, UModularWeapon* Weapon, const FModularAttack& Attack)
{
	Attacks.Add(GetName(*Weapon));
}

void UInventoryTestWeaponComponent::RecordHit(UModularWeaponComponent* Component, UModularWeapon* Weapon, const FModularHit& Hit)
{
	DamageDone += Hit.GetTotal(EModularHitType::Damage);
}

void UInventoryTestWeaponComponent::RecordAmmoChanged(UModularWeaponComponent* Component, UModularWeapon* Weapon)
{
	AmmoChanges.Add(GetName(*Weapon));
}

void UInventoryTestWeaponComponent::RecordItemEquipped(FInventoryItemHandle Item, FGameplayTag Slot)
{
	React(GetItemName(Item) + TEXT(" item equipped"));
}

void UInventoryTestWeaponComponent::RecordItemUnequipped(FInventoryItemHandle Item, FGameplayTag Slot)
{
	React(GetItemName(Item) + TEXT(" item unequipped"));
}

void UInventoryTestWeaponComponent::RecordItemCosmeticsApplied(FInventoryItemHandle Item, FGameplayTag Slot)
{
	React(GetItemName(Item) + TEXT(" item shown"));
}

int32 UInventoryTestInventory::TakeChanges()
{
	const int32 Taken = Changes;
	Changes = 0;
	return Taken;
}

void UInventoryTestInventory::OnRegister()
{
	Super::OnRegister();

	OnInventoryChanged.AddUniqueDynamic(this, &ThisClass::RecordChange);
}

void UInventoryTestInventory::RecordChange(UInventoryComponent* Inventory)
{
	++Changes;
	if (AtChange)
	{
		AtChange();
	}
}

AInventoryTestPlayer::AInventoryTestPlayer()
{
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	Receiver = CreateDefaultSubobject<UModularHitReceiverComponent>(TEXT("Receiver"));
	Receiver->OnHitReceived.AddDynamic(this, &ThisClass::HearHit);
}

void AInventoryTestPlayer::BeginPlay()
{
	Super::BeginPlay();

	if (AtBeginPlay)
	{
		AtBeginPlay();
	}
}

void UInventoryTestStarter::BeginPlay()
{
	Super::BeginPlay();

	if (AtBeginPlay)
	{
		AtBeginPlay();
	}
}

AInventoryTestChest::AInventoryTestChest()
{
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	Layout = CreateDefaultSubobject<UInventoryContainerLayout>(TEXT("Layout"));
	Layout->Type = EInventoryContainerType::List;

	Inventory = CreateDefaultSubobject<UInventoryTestInventory>(TEXT("Inventory"));
	Inventory->Containers.AddDefaulted_GetRef().Layout = Layout;
}

AInventoryTestTarget::AInventoryTestTarget()
{
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	Receiver = CreateDefaultSubobject<UModularHitReceiverComponent>(TEXT("Receiver"));
	Receiver->OnHitReceived.AddDynamic(this, &ThisClass::RecordHit);
}

void AInventoryTestTarget::RecordHit(UModularHitReceiverComponent* HitReceiver, const FModularHit& Hit)
{
	DamageTaken += Hit.GetTotal(EModularHitType::Damage);
}

AInventoryTestGrenade::AInventoryTestGrenade()
{
	PrimaryActorTick.bCanEverTick = true;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

void AInventoryTestGrenade::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	TimeLeft -= DeltaSeconds;
	if (TimeLeft <= 0.0f)
	{
		FModularHit Hit;
		UModularDamageLibrary::ApplyHit(Source, HitEffects, Target, {}, Hit);
		Destroy();
	}
}

void UInventoryTestDelivery::Deliver_Implementation(const FModularAttack& Attack)
{
	AInventoryTestGrenade* Grenade = GetWorld()->SpawnActor<AInventoryTestGrenade>();
	Grenade->Source = Attack.Weapon->MakeHitSource(Attack.Strength);
	for (const FModularWeaponHitEffect& HitEffect : Attack.Action->HitEffects)
	{
		Grenade->HitEffects.Add(Attack.Weapon->GetHitEffect(HitEffect));
	}
	Grenade->Target = Target.Get();
}

bool UInventoryTestMesh::HasAnySockets() const
{
	return !Sockets.IsEmpty();
}

bool UInventoryTestMesh::DoesSocketExist(FName SocketName) const
{
	return Sockets.Contains(SocketName);
}

FTransform UInventoryTestMesh::GetSocketTransform(FName SocketName, ERelativeTransformSpace TransformSpace) const
{
	const FTransform* Socket = Sockets.Find(SocketName);
	return Socket && TransformSpace == RTS_World ? *Socket * GetComponentTransform() : Super::GetSocketTransform(SocketName, TransformSpace);
}

void UInventoryTestPiece::GatherAssets(TArray<FSoftObjectPath>& OutAssets) const
{
	if (!Asset.IsNull())
	{
		OutAssets.Add(Asset.ToSoftObjectPath());
	}
}

UObject* UInventoryTestPiece::Spawn(AActor* Owner, USceneComponent* Parent) const
{
	UInventoryTestMesh* Mesh = NewObject<UInventoryTestMesh>(Owner);
	Mesh->Sockets.Add(TEXT("Muzzle"), FTransform(FVector(60.0, 0.0, 0.0)));
	Mesh->SetupAttachment(Parent, AttachSocket);
	Mesh->SetRelativeTransform(RelativeTransform);
	Mesh->RegisterComponent();
	return Mesh;
}
