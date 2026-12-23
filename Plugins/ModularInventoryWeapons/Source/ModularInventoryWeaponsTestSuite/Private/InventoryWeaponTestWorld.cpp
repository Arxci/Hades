#include "InventoryWeaponTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"
#include "Tickable.h"
#include "UObject/UObjectGlobals.h"

#include "Actions/ModularWeaponAction.h"
#include "Data/InventoryContainerLayout.h"
#include "Data/InventoryEquipRules.h"
#include "Data/InventoryItemCosmetics.h"
#include "Data/InventoryItemDefinition.h"
#include "Data/InventoryStackRules.h"
#include "Equipment/InventoryEquipmentComponent.h"
#include "InventoryRegistry.h"
#include "InventorySubsystem.h"
#include "InventoryWeapon.h"
#include "ModularWeapon.h"
#include "ModularWeaponDefinition.h"
#include "ModularWeaponsTags.h"
#include "Parts/ModularWeaponCost.h"
#include "Parts/ModularWeaponDelivery.h"
#include "Parts/ModularWeaponTrigger.h"

namespace
{
	constexpr int32 TestFramesPerSecond = 50;

	/** A number that is one of the weapon's stats. */
	FModularNumber GetTestStat(FGameplayTag Stat)
	{
		FModularNumber Number = 1.0f;
		Number.Stat = Stat;
		return Number;
	}
}

FInventoryWeaponTestWorld::FInventoryWeaponTestWorld(FAutomationTestBase& InTest)
	: Test(InTest)
{
	verify(Wrapper.CreateTestWorld(EWorldType::Game) && Wrapper.BeginPlayInTestWorld());
	Target = GetWorld().SpawnActor<AInventoryTestTarget>();

	MakeLayouts();
	MakeWeapons();
	MakeOtherItems();
}

FInventoryWeaponTestWorld::~FInventoryWeaponTestWorld()
{
	// Everything in it goes too, so a test that leaves something behind is found out.
	Wrapper.DestroyTestWorld(true);
	Wrapper.ForwardErrorMessages(&Test);

	// The warnings of others are left alone, as every project has its own.
	FAutomationTestExecutionInfo Results;
	Test.GetExecutionInfo(Results);
	for (const FAutomationExecutionEntry& Entry : Results.GetEntries())
	{
		const bool bIsOurs = Entry.Event.Message.StartsWith(TEXT("LogModular")) || Entry.Event.Message.StartsWith(TEXT("LogInventory"));
		if (bIsOurs && Entry.Event.Type == EAutomationEventType::Warning)
		{
			Test.AddError(FString::Printf(TEXT("A warning this test doesn't expect: %s"), *Entry.Event.Message));
		}
	}
}

void FInventoryWeaponTestWorld::MakeLayouts()
{
	BagLayout = Make<UInventoryContainerLayout>(TEXT("Bag"));
	BagLayout->Type = EInventoryContainerType::Grid;
	BagLayout->GridSize = FIntPoint(8, 8);

	ListLayout = Make<UInventoryContainerLayout>(TEXT("List"));
	ListLayout->Type = EInventoryContainerType::List;

	WornLayout = MakeSlots(TEXT("Worn"), { WeaponTest::Shoulder });
	AttachmentsLayout = MakeSlots(TEXT("Attachments"), { WeaponTest::MagazineSlot, WeaponTest::BarrelSlot, WeaponTest::UnderbarrelSlot });
}

void FInventoryWeaponTestWorld::MakeWeapons()
{
	const TArray<FGameplayTag> EitherHand = { WeaponTest::RightHand, WeaponTest::LeftHand };

	Pistol = MakeWeaponItem(TEXT("Pistol"), 10.0f, EitherHand);
	Pistol->Tags.AddTag(WeaponTest::Rare);
	GetAsset(Pistol).Tags.AddTag(WeaponTest::Handgun);
	AddMagazine(*Pistol, 12.0f, WeaponTest::Bullet);
	AddAttachmentSlots(*Pistol);

	Knife = MakeWeaponItem(TEXT("Knife"), 4.0f, EitherHand);
	Axe = MakeWeaponItem(TEXT("Axe"), 8.0f, EitherHand);

	Rifle = MakeWeaponItem(TEXT("Rifle"), 20.0f, { WeaponTest::RightHand });
	Rifle->EquipRules->BlockedSlots.AddTag(WeaponTest::LeftHand);
	AddMagazine(*Rifle, 30.0f, WeaponTest::Bullet);
	AddAttachmentSlots(*Rifle);

	Cannon = MakeWeaponItem(TEXT("Cannon"), 35.0f, { WeaponTest::Shoulder, WeaponTest::RightHand });

	Shotgun = MakeWeaponItem(TEXT("Shotgun"), 30.0f, EitherHand);
	AddMagazine(*Shotgun, 6.0f, WeaponTest::Shell).Style = EModularReloadStyle::OneAtATime;

	Grenade = MakeWeaponItem(TEXT("Grenade"), 40.0f, EitherHand);
	LetStack(*Grenade, 5);
	UModularWeaponAction_Attack& Throw = GetAttack(GetAsset(Grenade));
	Throw.Costs.Add(NewObject<UModularWeaponCost_UseUp>(&Throw));
	Throw.HitEffects[0].Who = EModularHitWho::AnyoneButUser;
	UInventoryTestDelivery* Delivery = NewObject<UInventoryTestDelivery>(&Throw);
	Delivery->Target = Target;
	Throw.Delivery = Delivery;

	Bow = MakeWeaponItem(TEXT("Bow"), 12.0f, EitherHand);
	UModularWeaponAction_Attack& Shot = GetAttack(GetAsset(Bow));
	UModularWeaponCost_Ammo* TakesArrows = NewObject<UModularWeaponCost_Ammo>(&Shot);
	TakesArrows->From = EModularAmmoSource::SpareAmmo;
	TakesArrows->Ammo = WeaponTest::Arrow;
	Shot.Costs.Add(TakesArrows);

	Launcher = MakeWeaponItem(TEXT("Launcher"), 50.0f, { WeaponTest::UnderbarrelSlot });
	AddMagazine(*Launcher, 1.0f, WeaponTest::Shell);

	Claws = MakeWeapon(TEXT("Claws"));
}

void FInventoryWeaponTestWorld::MakeOtherItems()
{
	Magazine = MakeItem(TEXT("Magazine"), { WeaponTest::MagazineSlot });
	Magazine->AttachmentValueModifiers.Emplace(WeaponTest::Capacity, 5.0f);

	Barrel = MakeItem(TEXT("Barrel"), { WeaponTest::BarrelSlot });
	Barrel->AttachmentValueModifiers.Emplace(WeaponTest::Damage, 5.0f);
	Barrel->AttachmentGrantedTags.AddTag(WeaponTest::Loud);

	Bullets = MakeStack(TEXT("Bullets"), 30, WeaponTest::Bullet);
	HeavyBullets = MakeStack(TEXT("HeavyBullets"), 30, WeaponTest::Bullet_Heavy);
	Shells = MakeStack(TEXT("Shells"), 10, WeaponTest::Shell);
	Arrows = MakeStack(TEXT("Arrows"), 20, WeaponTest::Arrow);

	Lantern = MakeItem(TEXT("Lantern"), { WeaponTest::RightHand, WeaponTest::LeftHand });

	Whetstone = MakeItem(TEXT("Whetstone"));
	FInventoryItemSocket& Socket = Whetstone->Sockets.AddDefaulted_GetRef();
	Socket.Cells.Add(FIntPoint(0, -1));
	Socket.ValueModifiers.Emplace(WeaponTest::Damage, 3.0f);

	Pouch = MakeItem(TEXT("Pouch"));
	FInventoryItemContainer& Inside = Pouch->Containers.AddDefaulted_GetRef();
	Inside.Tag = WeaponTest::PouchInside;
	Inside.Layout = ListLayout;

	Stone = MakeItem(TEXT("Stone"));
}

UInventoryContainerLayout* FInventoryWeaponTestWorld::MakeSlots(const TCHAR* Name, const TArray<FGameplayTag>& Slots)
{
	UInventoryContainerLayout* Layout = Make<UInventoryContainerLayout>(Name);
	Layout->Type = EInventoryContainerType::Slots;
	Layout->bEquipment = true;
	for (const FGameplayTag& Slot : Slots)
	{
		Layout->Slots.AddDefaulted_GetRef().Tag = Slot;
	}
	return Layout;
}

UInventoryItemDefinition* FInventoryWeaponTestWorld::MakeItem(const TCHAR* Name, const TArray<FGameplayTag>& Slots)
{
	UInventoryItemDefinition* Item = Make<UInventoryItemDefinition>(Name);
	Item->DisplayName = FText::FromString(FString(Name));
	if (!Slots.IsEmpty())
	{
		UInventoryEquipRules* Rules = NewObject<UInventoryEquipRules>(Item);
		for (const FGameplayTag& Slot : Slots)
		{
			Rules->Slots.AddTag(Slot);
		}
		Item->EquipRules = Rules;
	}
	return Item;
}

UInventoryItemDefinition* FInventoryWeaponTestWorld::MakeStack(const TCHAR* Name, int32 MaxStackSize, FGameplayTag Tag)
{
	UInventoryItemDefinition* Item = MakeItem(Name);
	Item->Tags.AddTag(Tag);
	LetStack(*Item, MaxStackSize);
	return Item;
}

void FInventoryWeaponTestWorld::LetStack(UInventoryItemDefinition& Item, int32 MaxStackSize)
{
	UInventoryStackRules* Rules = NewObject<UInventoryStackRules>(&Item);
	Rules->MaxStackSize = MaxStackSize;
	Item.StackRules = Rules;
}

UModularWeaponDefinition* FInventoryWeaponTestWorld::MakeWeapon(const TCHAR* Name)
{
	UModularWeaponDefinition* Weapon = Make<UModularWeaponDefinition>(Name);
	Weapon->Draw.Time = SwitchTime;
	Weapon->PutAway.Time = SwitchTime;

	UModularWeaponAction_Attack* NewAttack = NewObject<UModularWeaponAction_Attack>(Weapon);
	NewAttack->Trigger = NewObject<UModularWeaponTrigger_Press>(NewAttack);
	NewAttack->Delivery = NewObject<UModularWeaponDelivery_Self>(NewAttack);
	FModularWeaponHitEffect& HitEffect = NewAttack->HitEffects.AddDefaulted_GetRef();
	HitEffect.Amount = 1.0f;
	HitEffect.AmountStat = WeaponTest::Damage;
	HitEffect.Who = EModularHitWho::User;
	Weapon->Actions.Add(NewAttack);
	return Weapon;
}

UInventoryItemDefinition* FInventoryWeaponTestWorld::MakeWeaponItem(const TCHAR* Name, float Damage, const TArray<FGameplayTag>& Slots)
{
	UInventoryItemDefinition* Item = MakeItem(Name, Slots);
	Item->TagValues.Emplace(WeaponTest::Damage, Damage);

	FInventoryWeapon Fragment;
	Fragment.Weapon = MakeWeapon(Name);
	Item->Fragments.Add(FInstancedStruct::Make(Fragment));
	return Item;
}

UModularWeaponAction_Reload& FInventoryWeaponTestWorld::AddMagazine(UInventoryItemDefinition& Item, float Size, FGameplayTag Ammo)
{
	Item.TagValues.Emplace(WeaponTest::Capacity, Size);

	UModularWeaponDefinition& Weapon = GetAsset(&Item);
	FModularWeaponMagazine& NewMagazine = Weapon.Magazines.AddDefaulted_GetRef();
	NewMagazine.Rounds = WeaponTest::Rounds;
	NewMagazine.Size = GetTestStat(WeaponTest::Capacity);
	NewMagazine.Ammo = Ammo;

	UModularWeaponAction_Attack& Shot = GetAttack(Weapon);
	Shot.Costs.Add(NewObject<UModularWeaponCost_Ammo>(&Shot));

	UModularWeaponAction_Reload* NewReload = NewObject<UModularWeaponAction_Reload>(&Weapon);
	NewReload->Animation.Time = ReloadTime;
	Weapon.Actions.Add(NewReload);
	return *NewReload;
}

void FInventoryWeaponTestWorld::AddAttachmentSlots(UInventoryItemDefinition& Item)
{
	FInventoryItemContainer& Container = Item.Containers.AddDefaulted_GetRef();
	Container.Tag = WeaponTest::Attachments;
	Container.Layout = AttachmentsLayout;
}

UModularWeaponDefinition& FInventoryWeaponTestWorld::GetAsset(const UInventoryItemDefinition* Item)
{
	const FInventoryWeapon* Fragment = Item->FindFragment<FInventoryWeapon>();
	check(Fragment && Fragment->Weapon);
	return const_cast<UModularWeaponDefinition&>(*Fragment->Weapon);
}

UModularWeaponAction_Attack& FInventoryWeaponTestWorld::GetAttack(const UModularWeaponDefinition& Weapon)
{
	return *CastChecked<UModularWeaponAction_Attack>(Weapon.Actions[0]);
}

UInventoryTestPiece& FInventoryWeaponTestWorld::AddPiece(UInventoryItemDefinition& Item)
{
	if (!Item.Cosmetics)
	{
		Item.Cosmetics = NewObject<UInventoryItemCosmetics>(&Item);
	}
	UInventoryTestPiece* Piece = NewObject<UInventoryTestPiece>(Item.Cosmetics);
	Item.Cosmetics->Pieces.Add(Piece);
	return *Piece;
}

TSoftObjectPtr<UObject> FInventoryWeaponTestWorld::FindUnloadedAsset()
{
	const TSoftObjectPtr<UObject> Asset(FSoftObjectPath(TEXT("/Engine/EngineMeshes/ParticleCube.ParticleCube")));
	if (UObject* Loaded = Asset.Get())
	{
		// Another test loaded it. The editor keeps an asset for as long as it has this flag.
		Loaded->ClearFlags(RF_Standalone);
		CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS);
	}
	Test.TestNull(TEXT("The asset that should still have to load"), Asset.Get());
	return Asset;
}

void FInventoryWeaponTestWorld::UseBothHands()
{
	const auto SetHands = [](UInventoryItemDefinition& Item, FGameplayTag Hand, FGameplayTag OtherHand)
	{
		Item.EquipRules->Slots = FGameplayTagContainer(Hand);
		Item.EquipRules->BlockedSlots = FGameplayTagContainer(OtherHand);
	};
	SetHands(*Pistol, WeaponTest::RightHand, WeaponTest::LeftHand);
	SetHands(*Knife, WeaponTest::LeftHand, WeaponTest::RightHand);
	SetHands(*Axe, WeaponTest::RightHand, WeaponTest::LeftHand);
}

void FInventoryWeaponTestWorld::AddPlayer(const FInventoryTestPlayerSettings& Settings)
{
	Player = GetWorld().SpawnActorDeferred<AInventoryTestPlayer>(AInventoryTestPlayer::StaticClass(), FTransform::Identity);
	Player->AtBeginPlay = Settings.AtBeginPlay;
	if (Settings.bHasAbilitySystem)
	{
		AddAbilitySystem();
	}

	// Components begin play in the order they were made.
	for (const TCHAR Letter : Settings.Order)
	{
		if (Letter == TEXT('I'))
		{
			AddInventory(Settings);
		}
		else if (Letter == TEXT('E'))
		{
			AddEquipment();
		}
		else if (Letter == TEXT('W'))
		{
			AddWeaponComponent(Settings);
		}
	}
	check(Inventory && Equipment && Component);
	Component->ListenTo(*Equipment);

	UInventoryTestStarter* Starter = NewObject<UInventoryTestStarter>(Player);
	Starter->AtBeginPlay = Settings.AtLastBeginPlay;
	Starter->RegisterComponent();

	Player->FinishSpawning(FTransform::Identity);
}

UAbilitySystemComponent& FInventoryWeaponTestWorld::AddAbilitySystem()
{
	UAbilitySystemComponent* AbilitySystem = NewObject<UAbilitySystemComponent>(Player);
	AbilitySystem->RegisterComponent();
	return *AbilitySystem;
}

void FInventoryWeaponTestWorld::AddInventory(const FInventoryTestPlayerSettings& Settings)
{
	Inventory = NewObject<UInventoryTestInventory>(Player);
	const auto AddContainer = [this](FGameplayTag Tag, UInventoryContainerLayout* Layout)
	{
		FInventoryContainerConfig& Config = Inventory->Containers.AddDefaulted_GetRef();
		Config.Tag = Tag;
		Config.Layout = Layout;
	};
	AddContainer(WeaponTest::Bag, BagLayout);
	AddContainer(WeaponTest::List, ListLayout);
	AddContainer(WeaponTest::Worn, WornLayout);
	Inventory->DroppedItemClass = AInventoryTestChest::StaticClass();

	if (Settings.Worn)
	{
		FInventoryStartingEquipment& Worn = Inventory->StartingEquipment.AddDefaulted_GetRef();
		Worn.Slot = WeaponTest::Shoulder;
		Worn.Item = FInventoryItemSpec(Settings.Worn);
	}
	Inventory->RegisterComponent();
}

void FInventoryWeaponTestWorld::AddEquipment()
{
	Equipment = NewObject<UInventoryEquipmentComponent>(Player);
	Equipment->RegisterComponent();
}

void FInventoryWeaponTestWorld::AddWeaponComponent(const FInventoryTestPlayerSettings& Settings)
{
	Component = NewObject<UInventoryTestWeaponComponent>(Player);
	for (const UModularWeaponDefinition* Weapon : Settings.StartingWeapons)
	{
		Component->StartingWeapons.AddDefaulted_GetRef().Weapon = Weapon;
	}
	Component->RegisterComponent();
}

FInventoryItemHandle FInventoryWeaponTestWorld::Give(UInventoryItemDefinition* Definition, int32 Count, FGameplayTag Container)
{
	TArray<FInventoryItemHandle> Added;
	const EInventoryError Error = GetRegistry().AddItem(FInventoryItemSpec(Definition, Count), Inventory->GetContainer(Container), {}, &Added);
	TestNoError(TEXT("Giving an item"), Error);
	return Added.IsEmpty() ? FInventoryItemHandle() : Added.Last();
}

void FInventoryWeaponTestWorld::Equip(FInventoryItemHandle Item)
{
	EInventoryError Error = EInventoryError::None;
	Equipment->EquipInPlace(Item, GetHand(Item), Error);
	TestNoError(TEXT("Equipping an item in place"), Error);
}

void FInventoryWeaponTestWorld::Unequip(FInventoryItemHandle Item)
{
	EInventoryError Error = EInventoryError::None;
	Equipment->UnequipItem(Item, Error);
	TestNoError(TEXT("Unequipping an item"), Error);
}

UModularWeapon& FInventoryWeaponTestWorld::Hold(FInventoryItemHandle Item)
{
	Equip(Item);

	// Its Draw starts a few frames later when something has to load first.
	RunFrame();
	UModularWeapon& Weapon = GetWeapon(Item);
	for (int32 Frame = 5 * TestFramesPerSecond; Frame > 0 && Weapon.GetState() != EModularWeaponState::Ready; --Frame)
	{
		RunFrame();
	}
	Test.TestTrue(TEXT("The weapon of an item that was equipped seconds ago is ready"), Weapon.GetState() == EModularWeaponState::Ready);

	Component->TakeEvents();
	Component->TakeAmmoChanges();
	Inventory->TakeChanges();
	return Weapon;
}

void FInventoryWeaponTestWorld::Wear(FInventoryItemHandle Item)
{
	TestNoError(TEXT("Wearing an item"), GetRegistry().EquipItem(Item, Inventory->GetContainer(WeaponTest::Worn), WeaponTest::Shoulder));
}

void FInventoryWeaponTestWorld::Attach(FInventoryItemHandle Attachment, FInventoryItemHandle Item)
{
	FInventoryRegistry& Registry = GetRegistry();
	TestNoError(TEXT("Attaching an item"), Registry.EquipItem(Attachment, Registry.FindItemContainer(Item, WeaponTest::Attachments), GetHand(Attachment)));
}

void FInventoryWeaponTestWorld::PutInBag(FInventoryItemHandle Item)
{
	TestNoError(TEXT("Putting an item in the bag"), GetRegistry().MoveItem(Item, Inventory->GetContainer(WeaponTest::Bag)));
}

void FInventoryWeaponTestWorld::TakeAway(FInventoryItemHandle Item)
{
	if (!Chest)
	{
		Chest = GetWorld().SpawnActor<AInventoryTestChest>();
	}
	EInventoryError Error = EInventoryError::None;
	Inventory->TransferItem(Item, Chest->Inventory, 0, false, Error);
	TestNoError(TEXT("Moving an item into a chest"), Error);
}

void FInventoryWeaponTestWorld::TakeBack(FInventoryItemHandle Item)
{
	EInventoryError Error = EInventoryError::None;
	Inventory->TakeItem(Item, 0, false, Error);
	TestNoError(TEXT("Taking an item out of a chest"), Error);
}

bool FInventoryWeaponTestWorld::SwitchTo(FInventoryItemHandle Item)
{
	return Component->SwitchToItem(Item, GetHand(Item));
}

void FInventoryWeaponTestWorld::Attack(UModularWeapon* Weapon)
{
	Component->StartAction(ModularWeaponsTags::Weapon_Action_Attack, Weapon);
	Component->StopAction(ModularWeaponsTags::Weapon_Action_Attack, Weapon);
	Run(0.4f);
}

bool FInventoryWeaponTestWorld::Reload(UModularWeapon* Weapon)
{
	return Component->StartAction(ModularWeaponsTags::Weapon_Action_Reload, Weapon);
}

void FInventoryWeaponTestWorld::Run(float Seconds)
{
	for (int32 Frame = FMath::RoundToInt32(Seconds * TestFramesPerSecond); Frame > 0; --Frame)
	{
		RunFrame();
	}
}

void FInventoryWeaponTestWorld::RunFrame()
{
	Wrapper.TickTestWorld(1.0f / TestFramesPerSecond);
}

void FInventoryWeaponTestWorld::FinishLoading()
{
	FlushAsyncLoading();

	// Unreal tells whoever waits in its own next frame, which the frames of a test world aren't.
	FTickableGameObject::TickObjects(nullptr, LEVELTICK_All, false, 1.0f / TestFramesPerSecond);
}

void FInventoryWeaponTestWorld::Pause(bool bPaused)
{
	if (!Pauser)
	{
		Pauser = GetWorld().SpawnActor<APlayerState>();
	}
	GetWorld().GetWorldSettings()->SetPauserPlayerState(bPaused ? Pauser : nullptr);
}

FInventoryRegistry& FInventoryWeaponTestWorld::GetRegistry() const
{
	return GetWorld().GetSubsystem<UInventorySubsystem>()->GetRegistry();
}

UModularWeapon& FInventoryWeaponTestWorld::GetWeapon(FInventoryItemHandle Item)
{
	UModularWeapon* Weapon = Component->GetWeaponForItem(Item);
	Test.TestNotNull(TEXT("The weapon of an item"), Weapon);
	return Weapon ? *Weapon : *NewObject<UModularWeapon>(Component);
}

const UInventoryItemDefinition* FInventoryWeaponTestWorld::GetDefinition(FInventoryItemHandle Item) const
{
	const FInventoryItemRecord* Record = GetRegistry().FindItem(Item);
	return Record ? Record->Definition.Get() : nullptr;
}

FGameplayTag FInventoryWeaponTestWorld::GetHand(FInventoryItemHandle Item) const
{
	const UInventoryItemDefinition* Definition = GetDefinition(Item);
	return Definition && Definition->EquipRules ? Definition->EquipRules->Slots.First() : FGameplayTag();
}

int32 FInventoryWeaponTestWorld::GetCount(FInventoryItemHandle Item) const
{
	const FInventoryItemRecord* Record = GetRegistry().FindItem(Item);
	return Record ? Record->Count : 0;
}

int32 FInventoryWeaponTestWorld::CountItems(UInventoryItemDefinition* Definition) const
{
	FInventoryItemQuery Query;
	Query.Definitions.Add(Definition);
	return Inventory->CountItems(Query);
}

bool FInventoryWeaponTestWorld::IsRunning(const UModularWeapon& Weapon, FGameplayTag Action)
{
	const UModularWeaponAction* Found = Weapon.FindAction(Action);
	return Found && Found->IsRunning();
}

FString FInventoryWeaponTestWorld::DescribeOut() const
{
	TArray<FString> Names;
	for (const UModularWeapon* Weapon : Component->GetWeapons())
	{
		if (Weapon->GetState() != EModularWeaponState::PutAway)
		{
			const FString State = StaticEnum<EModularWeaponState>()->GetNameStringByValue(static_cast<int64>(Weapon->GetState()));
			Names.Add(UInventoryTestWeaponComponent::GetName(*Weapon) + TEXT(" ") + State);
		}
	}
	Names.Sort();
	return FString::Join(Names, TEXT(", "));
}

FString FInventoryWeaponTestWorld::DescribeEquipped() const
{
	TArray<FString> Names;
	for (const FInventoryItemHandle& Item : Equipment->GetEquippedItems())
	{
		const UInventoryItemDefinition* Definition = GetDefinition(Item);
		Names.Add(Definition ? Definition->GetFName().GetPlainNameString() : FString(TEXT("something gone")));
	}
	Names.Sort();
	return FString::Join(Names, TEXT(", "));
}

void FInventoryWeaponTestWorld::ExpectOut(const TCHAR* When, const TCHAR* Expected) const
{
	Test.TestEqual(*FString::Printf(TEXT("%s, the weapons that are out"), When), DescribeOut(), FString(Expected));
}

void FInventoryWeaponTestWorld::ExpectEquipped(const TCHAR* When, const TCHAR* Expected) const
{
	Test.TestEqual(*FString::Printf(TEXT("%s, the items that are equipped"), When), DescribeEquipped(), FString(Expected));
}

void FInventoryWeaponTestWorld::ExpectEvents(const TCHAR* When, const TCHAR* Expected) const
{
	Test.TestEqual(*FString::Printf(TEXT("%s, the events"), When), Component->TakeEvents(), FString(Expected));
}

void FInventoryWeaponTestWorld::TestAtRest()
{
	Pause(false);
	Run(3.0f);

	bool bWeaponItemIsOut = false;
	bool bOtherWeaponIsOut = false;
	for (const UModularWeapon* Weapon : Component->GetWeapons())
	{
		const FInventoryItemHandle Item = Component->GetItemForWeapon(Weapon);
		const FString Name = UInventoryTestWeaponComponent::GetName(*Weapon);
		if (Item.IsSet() && Equipment->IsEquipped(Item))
		{
			Test.TestTrue(*FString::Printf(TEXT("At rest, %s is ready, as its item is equipped"), *Name), Weapon->GetState() == EModularWeaponState::Ready);
		}
		else if (Item.IsSet())
		{
			Test.TestTrue(*FString::Printf(TEXT("At rest, %s is put away, as its item isn't equipped"), *Name), Weapon->GetState() == EModularWeaponState::PutAway);
		}

		if (Weapon->GetState() != EModularWeaponState::PutAway)
		{
			(Item.IsSet() ? bWeaponItemIsOut : bOtherWeaponIsOut) = true;
		}
	}
	Test.TestFalse(TEXT("At rest, a weapon that is an item is out next to one that isn't"), bWeaponItemIsOut && bOtherWeaponIsOut);

	for (const FInventoryItemHandle& Item : Equipment->GetEquippedItems())
	{
		if (Component->IsWeaponItem(Item))
		{
			Test.TestNotNull(TEXT("At rest, the weapon of an equipped item"), Component->GetWeaponForItem(Item));
		}
	}
	Test.TestFalse(TEXT("At rest, a switch is still on its way"), Component->GetItemSwitchingTo().IsSet());
}

void FInventoryWeaponTestWorld::TestNoError(const TCHAR* What, EInventoryError Error) const
{
	if (Error != EInventoryError::None)
	{
		Test.AddError(FString::Printf(TEXT("%s failed: %s"), What, *UEnum::GetValueAsString(Error)));
	}
}

#endif // WITH_DEV_AUTOMATION_TESTS
