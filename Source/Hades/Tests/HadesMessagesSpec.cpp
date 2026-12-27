#include "Hades/Player/HadesPlayerController.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Blueprint/WidgetTree.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Containers/Ticker.h"
#include "Misc/AutomationTest.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UnrealType.h"

#include "Hades/Character/HadesCharacterBase.h"
#include "Hades/HadesGameplayTags.h"
#include "Hades/Inventory/HadesInventoryComponent.h"
#include "Hades/Player/HadesHintComponent.h"
#include "Hades/Player/HadesObjectiveComponent.h"
#include "Hades/Tests/HadesTestPlayer.h"
#include "Hades/Weapons/HadesWeaponComponent.h"

#include "Data/InventoryContainerLayout.h"
#include "Data/InventoryEquipRules.h"
#include "Data/InventoryItemDefinition.h"
#include "Data/InventoryItemUse.h"
#include "Data/InventoryStackRules.h"
#include "Equipment/InventoryEquipmentComponent.h"
#include "InventorySubsystem.h"
#include "InventoryWeapon.h"
#include "Messages/ModularMessageFeed.h"
#include "Messages/ModularMessageSubsystem.h"
#include "ModularUIGameplayTags.h"
#include "ModularWeaponDefinition.h"

BEGIN_DEFINE_SPEC(FHadesMessagesSpec, "Hades.Messages", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TUniquePtr<THadesTestPlayer<AHadesPlayerController>> Player;
	UModularMessageSubsystem* Messages = nullptr;

	/** What the player sees of the channel a test looks at. */
	TStrongObjectPtr<UModularMessageFeed> Feed;
	TSharedPtr<SWidget> Screen;
	UTextBlock* Shown = nullptr;

	// The hero of the tests of the hint tags.
	AHadesCharacterBase* Hero = nullptr;
	UHadesInventoryComponent* Inventory = nullptr;
	UInventoryEquipmentComponent* Equipment = nullptr;

	/** Puts a feed of the channel on the screen, and shows the title or the text of its messages in Shown. */
	void AddFeed(const FGameplayTag& Channel, const TCHAR* TextName);

	/** Lets a message go that was hidden. */
	static void PassNoTime() { FTSTicker::GetCoreTicker().Tick(0.0f); }

	/** What the hints' Show While is checked against now. */
	FGameplayTagContainer GetHintTags() const;

	/** Gives the player a hero with a bag, two hands and room for a light. */
	void AddHero();
	UInventoryItemDefinition* MakeItem(const FGameplayTag& Slot = FGameplayTag()) const;
	FInventoryItemHandle Give(UInventoryItemDefinition& Item, int32 Count = 1);
	void Equip(FInventoryItemHandle Item, const FGameplayTag& Slot);

	void TestHintTag(const TCHAR* When, const FGameplayTag& Tag, bool bHas);
END_DEFINE_SPEC(FHadesMessagesSpec)

void FHadesMessagesSpec::AddFeed(const FGameplayTag& Channel, const TCHAR* TextName)
{
	{
		// The class is only meant for a Blueprint to be made of it, so it's abstract.
		FScopedAllowAbstractClassAllocation AllowAbstract;
		Feed.Reset(NewObject<UModularMessageFeed>(&Player->GetWorld()));
	}
	Feed->SetPlayerContext(FLocalPlayerContext(Player->Controller));
	Feed->WidgetTree = NewObject<UWidgetTree>(Feed.Get());
	USizeBox* Panel = NewObject<USizeBox>(Feed->WidgetTree);
	Feed->WidgetTree->RootWidget = Panel;
	Shown = NewObject<UTextBlock>(Feed->WidgetTree);

	const auto Find = [](const TCHAR* Name) { return FindFProperty<FProperty>(UModularMessageFeed::StaticClass(), Name); };
	*Find(TEXT("MessagePanel"))->ContainerPtrToValuePtr<TObjectPtr<UWidget>>(Feed.Get()) = Panel;
	*Find(TextName)->ContainerPtrToValuePtr<TObjectPtr<UTextBlock>>(Feed.Get()) = Shown;
	Find(TEXT("Channels"))->ContainerPtrToValuePtr<FGameplayTagContainer>(Feed.Get())->AddTag(Channel);
	Find(TEXT("HideTransition"))->ContainerPtrToValuePtr<FModularUITransition>(Feed.Get())->Duration = 0.0f;
	Feed->Initialize();
	Screen = Feed->TakeWidget();
}

FGameplayTagContainer FHadesMessagesSpec::GetHintTags() const
{
	// It looks for something to heal with once a frame.
	Player->PassFrame();

	struct FParameters
	{
		FGameplayTagContainer Tags;
	};
	FParameters Parameters;
	UHadesHintComponent* Hints = Player->Controller->FindComponentByClass<UHadesHintComponent>();
	Hints->ProcessEvent(Hints->FindFunctionChecked(TEXT("AddPlayerTags")), &Parameters);
	return Parameters.Tags;
}

void FHadesMessagesSpec::AddHero()
{
	Hero = Player->GetWorld().SpawnActor<AHadesCharacterBase>();
	Inventory = NewObject<UHadesInventoryComponent>(Hero);
	TArray<FInventoryContainerConfig>& Containers = *FindFProperty<FArrayProperty>(UInventoryComponent::StaticClass(), TEXT("Containers"))
		->ContainerPtrToValuePtr<TArray<FInventoryContainerConfig>>(Inventory);
	const auto AddContainer = [this, &Containers](const FGameplayTag& Tag, const TArray<FGameplayTag>& Slots)
	{
		UInventoryContainerLayout* Layout = NewObject<UInventoryContainerLayout>(Hero);
		Layout->Type = Slots.IsEmpty() ? EInventoryContainerType::List : EInventoryContainerType::Slots;
		Layout->bEquipment = !Slots.IsEmpty();
		for (const FGameplayTag& Slot : Slots)
		{
			Layout->Slots.AddDefaulted_GetRef().Tag = Slot;
		}
		FInventoryContainerConfig& Config = Containers.AddDefaulted_GetRef();
		Config.Tag = Tag;
		Config.Layout = Layout;
	};
	AddContainer(HadesGameplayTags::Container_Inventory, {});
	AddContainer(HadesGameplayTags::Container_LightSource, { HadesGameplayTags::Equipment_Slot_LightSource });

	Equipment = NewObject<UInventoryEquipmentComponent>(Hero);
	NewObject<UHadesWeaponComponent>(Hero)->RegisterComponent();
	Equipment->RegisterComponent();
	Inventory->RegisterComponent();
	Player->Controller->Possess(Hero);
}

UInventoryItemDefinition* FHadesMessagesSpec::MakeItem(const FGameplayTag& Slot) const
{
	UInventoryItemDefinition* Item = NewObject<UInventoryItemDefinition>(Hero);
	Item->StackRules = NewObject<UInventoryStackRules>(Item);
	Item->StackRules->MaxStackSize = Slot.IsValid() ? 1 : 30;
	if (Slot.IsValid())
	{
		Item->EquipRules = NewObject<UInventoryEquipRules>(Item);
		Item->EquipRules->Slots.AddTag(Slot);
	}
	return Item;
}

FInventoryItemHandle FHadesMessagesSpec::Give(UInventoryItemDefinition& Item, int32 Count)
{
	TArray<FInventoryItemHandle> Added;
	TestEqual(TEXT("How many of the items fit"), Inventory->AddItem(FInventoryItemSpec(&Item, Count), /*bAllowPartial*/ false, Added), Count);
	return Added.IsEmpty() ? FInventoryItemHandle() : Added.Last();
}

void FHadesMessagesSpec::Equip(FInventoryItemHandle Item, const FGameplayTag& Slot)
{
	EInventoryError Error = EInventoryError::None;
	Equipment->EquipInPlace(Item, Slot, Error);
	TestTrue(TEXT("The item can be equipped"), Error == EInventoryError::None);
}

void FHadesMessagesSpec::TestHintTag(const TCHAR* When, const FGameplayTag& Tag, bool bHas)
{
	TestEqual(FString::Printf(TEXT("%s, whether the player has %s"), When, *Tag.ToString()), GetHintTags().HasTag(Tag), bHas);
}

void FHadesMessagesSpec::Define()
{
	BeforeEach([this]()
	{
		// Its containers are in the controller's Blueprint.
		AddExpectedMessagePlain(TEXT("ItemBoxInventory has no containers with a layout"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
		Player = MakeUnique<THadesTestPlayer<AHadesPlayerController>>(*this);
		Messages = UModularMessageSubsystem::GetForPlayer(Player->Controller);
	});

	AfterEach([this]()
	{
		Screen.Reset();
		Feed.Reset();
		Player.Reset();
	});

	Describe("An objective", [this]()
	{
		BeforeEach([this]()
		{
			AddFeed(ModularUIGameplayTags::UI_Message_Objective, TEXT("TitleText"));
		});

		It("shows, and can be asked for, until another takes its place", [this]()
		{
			UWorld* World = &Player->GetWorld();
			TestTrue(TEXT("There's none at first"), UHadesObjectiveComponent::GetObjective(World).IsEmpty());

			UHadesObjectiveComponent::SetObjective(World, INVTEXT("Find the basement key"));
			TestEqual(TEXT("What shows"), Shown->GetText().ToString(), TEXT("Find the basement key"));
			TestEqual(TEXT("The objective"), UHadesObjectiveComponent::GetObjective(World).ToString(), TEXT("Find the basement key"));

			UHadesObjectiveComponent::SetObjective(World, INVTEXT("Open the basement"));
			PassNoTime();
			TestEqual(TEXT("What shows after another"), Shown->GetText().ToString(), TEXT("Open the basement"));
			TestEqual(TEXT("The objective after another"), UHadesObjectiveComponent::GetObjective(World).ToString(), TEXT("Open the basement"));
		});

		It("shows once more when it's done, and is forgotten", [this]()
		{
			UWorld* World = &Player->GetWorld();
			UHadesObjectiveComponent::SetObjective(World, INVTEXT("Find the basement key"));
			Messages->ClearChannel(ModularUIGameplayTags::UI_Message_Objective);
			PassNoTime();
			Shown->SetText(FText::GetEmpty());

			UHadesObjectiveComponent::FinishObjective(World);
			TestEqual(TEXT("What shows"), Shown->GetText().ToString(), TEXT("Find the basement key"));
			TestTrue(TEXT("There's no objective anymore"), UHadesObjectiveComponent::GetObjective(World).IsEmpty());

			Shown->SetText(FText::GetEmpty());
			UHadesObjectiveComponent::FinishObjective(World);
			TestTrue(TEXT("Nothing shows when there's none to finish"), Shown->GetText().IsEmpty());
		});

		It("stays when another without a text would take its place, and the log says so", [this]()
		{
			AddExpectedMessagePlain(TEXT("Set Objective was given no text"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			UWorld* World = &Player->GetWorld();
			UHadesObjectiveComponent::SetObjective(World, INVTEXT("Find the basement key"));
			UHadesObjectiveComponent::SetObjective(World, FText::GetEmpty());
			TestEqual(TEXT("The objective"), UHadesObjectiveComponent::GetObjective(World).ToString(), TEXT("Find the basement key"));
		});
	});

	It("shows a notice to the player whose hero it's about", [this]()
	{
		AddFeed(ModularUIGameplayTags::UI_Message_Notice, TEXT("MessageText"));
		AHadesCharacterBase* Mine = Player->GetWorld().SpawnActor<AHadesCharacterBase>();
		AHadesCharacterBase* Nobodys = Player->GetWorld().SpawnActor<AHadesCharacterBase>();
		Player->Controller->Possess(Mine);

		AHadesPlayerController::ShowNoticeTo(Mine, INVTEXT("It's locked."));
		TestEqual(TEXT("What shows"), Shown->GetText().ToString(), TEXT("It's locked."));

		AHadesPlayerController::ShowNoticeTo(Nobodys, INVTEXT("Not enough space."));
		TestEqual(TEXT("What shows after one for a hero nobody plays"), Shown->GetText().ToString(), TEXT("It's locked."));
	});

	It("keeps messages for as long as the player's Message Time says", [this]()
	{
		TestEqual(TEXT("At first"), Messages->GetMessageTime(), 1.0f);
		Player->Settings->SetMessageTime(3.0f);
		TestEqual(TEXT("Once the player changes it"), Messages->GetMessageTime(), 3.0f);

		// As when the game starts: the settings are loaded, and nobody goes by them yet.
		Messages->SetMessageTime(1.0f);
		Player->Controller->ReceivedPlayer();
		TestEqual(TEXT("When the game starts"), Messages->GetMessageTime(), 3.0f);
	});

	It("turns the hints off and on as the player's setting Hints says", [this]()
	{
		const UHadesHintComponent* Hints = Player->Controller->FindComponentByClass<UHadesHintComponent>();
		TestTrue(TEXT("At first, they show"), Hints->AreHintsShown());
		Player->Settings->SetShowHints(false);
		TestFalse(TEXT("Once the player turns them off, they show"), Hints->AreHintsShown());
		Player->Settings->SetShowHints(true);
		TestTrue(TEXT("Once the player turns them on again, they show"), Hints->AreHintsShown());
	});

	Describe("The hints", [this]()
	{
		BeforeEach([this]()
		{
			AddHero();
		});

		It("know whether the gun in hand can shoot, and whether it has few rounds left and more to load", [this]()
		{
			// Any tag does for its ammo.
			UModularWeaponDefinition* Weapon = NewObject<UModularWeaponDefinition>(Hero);
			FModularWeaponMagazine& Magazine = Weapon->Magazines.AddDefaulted_GetRef();
			Magazine.Rounds = HadesGameplayTags::Item_Stat_Rounds;
			Magazine.Size = 10.0f;
			Magazine.Ammo = HadesGameplayTags::Item_Stat_SpareRounds;
			UInventoryItemDefinition* Gun = MakeItem(HadesGameplayTags::Equipment_Slot_Hand_Right);
			FInventoryWeapon Fragment;
			Fragment.Weapon = Weapon;
			Gun->Fragments.Add(FInstancedStruct::Make(Fragment));
			UInventoryItemDefinition* Bullets = MakeItem();
			Bullets->Tags.AddTag(HadesGameplayTags::Item_Stat_SpareRounds);

			UInventorySubsystem* Items = UInventorySubsystem::Get(&Player->GetWorld());
			const FInventoryItemHandle InHand = Give(*Gun);
			Items->SetTagValue(InHand, HadesGameplayTags::Item_Stat_Rounds, 10.0f);
			TestHintTag(TEXT("With the gun in the bag"), HadesGameplayTags::Hint_GunInHand, false);

			Equip(InHand, HadesGameplayTags::Equipment_Slot_Hand_Right);
			TestHintTag(TEXT("With a full gun in hand"), HadesGameplayTags::Hint_GunInHand, true);
			TestHintTag(TEXT("With a full gun in hand"), HadesGameplayTags::Hint_FewRounds, false);

			Items->SetTagValue(InHand, HadesGameplayTags::Item_Stat_Rounds, 3.0f);
			TestHintTag(TEXT("With 3 of 10 rounds and none to load"), HadesGameplayTags::Hint_FewRounds, false);

			Give(*Bullets, 5);
			TestHintTag(TEXT("With 3 of 10 rounds and 5 to load"), HadesGameplayTags::Hint_FewRounds, true);
			TestHintTag(TEXT("With 3 of 10 rounds and 5 to load"), HadesGameplayTags::Hint_GunInHand, true);

			Items->SetTagValue(InHand, HadesGameplayTags::Item_Stat_Rounds, 4.0f);
			TestHintTag(TEXT("With 4 of 10 rounds"), HadesGameplayTags::Hint_FewRounds, false);

			Items->SetTagValue(InHand, HadesGameplayTags::Item_Stat_Rounds, 0.0f);
			TestHintTag(TEXT("With an empty gun"), HadesGameplayTags::Hint_GunInHand, false);
			TestHintTag(TEXT("With an empty gun"), HadesGameplayTags::Hint_FewRounds, true);
		});

		It("stay away while the hero is dead, or the player has none", [this]()
		{
			const FGameplayTagContainer& NoHintsWhile = *FindFProperty<FStructProperty>(UHadesHintComponent::StaticClass(), TEXT("NoHintsWhile"))
				->ContainerPtrToValuePtr<FGameplayTagContainer>(Player->Controller->FindComponentByClass<UHadesHintComponent>());
			TestTrue(TEXT("Being dead keeps them away"), NoHintsWhile.HasTagExact(HadesGameplayTags::Status_Health_Empty));
			TestHintTag(TEXT("With a hero who's alive"), HadesGameplayTags::Status_Health_Empty, false);
			Player->Controller->UnPossess();
			TestHintTag(TEXT("Without a hero"), HadesGameplayTags::Status_Health_Empty, true);
		});

		It("know whether the light the player has is off", [this]()
		{
			TestHintTag(TEXT("Without a light"), HadesGameplayTags::Hint_LightOff, false);

			const FInventoryItemHandle Light = Give(*MakeItem(HadesGameplayTags::Equipment_Slot_LightSource));
			Equip(Light, HadesGameplayTags::Equipment_Slot_LightSource);
			TestHintTag(TEXT("With one that's off"), HadesGameplayTags::Hint_LightOff, true);

			UInventorySubsystem::Get(&Player->GetWorld())->SetTagValue(Light, HadesGameplayTags::Item_State_LightOn, 1.0f);
			TestHintTag(TEXT("With one that's on"), HadesGameplayTags::Hint_LightOff, false);
		});

		It("know whether quick heal has something to use", [this]()
		{
			TestHintTag(TEXT("Without a healing item"), HadesGameplayTags::Hint_CanHeal, false);

			UInventoryItemDefinition* Herb = MakeItem();
			Herb->TagValues.Emplace(HadesGameplayTags::Item_Stat_Healing, 25.0f);
			Herb->Fragments.Add(FInstancedStruct::Make(FInventoryItemUse()));
			const FInventoryItemHandle Herbs = Give(*Herb);
			TestHintTag(TEXT("With a healing item"), HadesGameplayTags::Hint_CanHeal, true);

			UInventorySubsystem::Get(&Player->GetWorld())->RemoveItem(Herbs);
			TestHintTag(TEXT("Once it's used up"), HadesGameplayTags::Hint_CanHeal, false);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
