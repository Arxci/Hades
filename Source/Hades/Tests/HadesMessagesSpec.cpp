#include "Hades/Player/HadesPlayerController.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Blueprint/WidgetTree.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Containers/Ticker.h"
#include "Misc/AutomationTest.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UnrealType.h"

#include "Hades/HadesGameplayTags.h"
#include "Hades/Player/HadesHintComponent.h"
#include "Hades/Player/HadesObjectiveComponent.h"
#include "Hades/Tests/HadesTestHero.h"
#include "Hades/Tests/HadesTestPlayer.h"
#include "Hades/Tests/HadesTestTypes.h"
#include "Hades/UI/Inventory/HadesQuickSlotMenu.h"

#include "Data/InventoryItemUse.h"
#include "Hints/ModularHint.h"
#include "Hints/ModularHintSchedule.h"
#include "InputAction.h"
#include "InventorySubsystem.h"
#include "InventoryWeapon.h"
#include "Messages/ModularMessageFeed.h"
#include "Messages/ModularMessageSubsystem.h"
#include "ModularUIGameplayTags.h"
#include "ModularUITextSubsystem.h"
#include "ModularWeaponDefinition.h"

BEGIN_DEFINE_SPEC(FHadesMessagesSpec, "Hades.Messages", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TUniquePtr<THadesTestPlayer<AHadesPlayerController>> Player;
	UModularMessageSubsystem* Messages = nullptr;

	/** What the player sees of the channel a test looks at. */
	TStrongObjectPtr<UModularMessageFeed> Feed;
	TSharedPtr<SWidget> Screen;
	UTextBlock* Shown = nullptr;

	/** The hero of the tests of the hints. */
	TUniquePtr<FHadesTestHero> Hero;

	/** Puts a feed of the channel on the screen, and shows the title or the text of its messages in Shown. */
	void AddFeed(const FGameplayTag& Channel, const TCHAR* TextName);

	/** Lets a message go that was hidden. */
	static void PassNoTime() { FTSTicker::GetCoreTicker().Tick(0.0f); }

	/** What the hints' Show While is checked against now. */
	FGameplayTagContainer GetHintTags() const;

	/** Makes a kind of item that quick heal can use. */
	UInventoryItemDefinition* MakeHealingItem() const;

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

UInventoryItemDefinition* FHadesMessagesSpec::MakeHealingItem() const
{
	UInventoryItemDefinition* Item = Hero->MakeItem();
	Item->TagValues.Emplace(HadesGameplayTags::Item_Stat_Healing, 25.0f);
	Item->Fragments.Add(FInstancedStruct::Make(FInventoryItemUse()));
	return Item;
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

		// So are its hints, the one that teaches quick heal among them.
		AddExpectedMessagePlain(TEXT("has Hint.CanHeal in its Show While, so nothing teaches the player the key that heals"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
		Player = MakeUnique<THadesTestPlayer<AHadesPlayerController>>(*this);
		Messages = UModularMessageSubsystem::GetForPlayer(Player->Controller);
	});

	AfterEach([this]()
	{
		Screen.Reset();
		Feed.Reset();
		Hero.Reset();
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

	It("says why a quick slot refuses an item in the same words on the HUD and in the quick slot menu", [this]()
	{
		AddFeed(ModularUIGameplayTags::UI_Message_Notice, TEXT("MessageText"));
		Player->Controller->Possess(Player->GetWorld().SpawnActor<AHadesCharacterBase>());
		UHadesTestQuickSlot* Slot = NewObject<UHadesTestQuickSlot>(&Player->GetWorld());
		Slot->SetPlayerContext(FLocalPlayerContext(Player->Controller));

		Slot->Refuse();
		const FText& Hint = FindFProperty<FTextProperty>(UHadesQuickSlotMenu::StaticClass(), TEXT("RefusedHint"))
			->GetPropertyValue_InContainer(GetDefault<UHadesQuickSlotMenu>());
		TestFalse(TEXT("The menu says nothing"), Hint.IsEmpty());
		// The same text for the translator as well, not only the same letters.
		TestTrue(TEXT("The HUD says what the menu says"), Shown->GetText().IdenticalTo(Hint));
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

	It("shows texts as large as the player's Text Size says", [this]()
	{
		UModularUITextSubsystem* Texts = UModularUITextSubsystem::GetForPlayer(Player->Controller);
		TestEqual(TEXT("At first"), Texts->GetTextScale(), 1.0f);
		Player->Settings->SetTextSize(1.5f);
		TestEqual(TEXT("Once the player changes it"), Texts->GetTextScale(), 1.5f);

		// As when the game starts: the settings are loaded, and nobody goes by them yet.
		Texts->SetTextScale(1.0f);
		Player->Controller->ReceivedPlayer();
		TestEqual(TEXT("When the game starts"), Texts->GetTextScale(), 1.5f);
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
			Hero = MakeUnique<FHadesTestHero>(*this, *Player->Controller);
		});

		It("know whether the gun in hand can shoot, and whether it has few rounds left and more to load", [this]()
		{
			// Any tag does for its ammo.
			UModularWeaponDefinition* Weapon = NewObject<UModularWeaponDefinition>(Hero->Character);
			FModularWeaponMagazine& Magazine = Weapon->Magazines.AddDefaulted_GetRef();
			Magazine.Rounds = HadesGameplayTags::Item_Stat_Rounds;
			Magazine.Size = 10.0f;
			Magazine.Ammo = HadesGameplayTags::Item_Stat_SpareRounds;
			UInventoryItemDefinition* Gun = Hero->MakeItem(HadesGameplayTags::Equipment_Slot_Hand_Right);
			FInventoryWeapon Fragment;
			Fragment.Weapon = Weapon;
			Gun->Fragments.Add(FInstancedStruct::Make(Fragment));
			UInventoryItemDefinition* Bullets = Hero->MakeItem();
			Bullets->Tags.AddTag(HadesGameplayTags::Item_Stat_SpareRounds);

			UInventorySubsystem* Items = UInventorySubsystem::Get(&Player->GetWorld());
			const FInventoryItemHandle InHand = Hero->Give(*Gun);
			Items->SetTagValue(InHand, HadesGameplayTags::Item_Stat_Rounds, 10.0f);
			TestHintTag(TEXT("With the gun in the bag"), HadesGameplayTags::Hint_GunInHand, false);

			Hero->Equip(InHand, HadesGameplayTags::Equipment_Slot_Hand_Right);
			TestHintTag(TEXT("With a full gun in hand"), HadesGameplayTags::Hint_GunInHand, true);
			TestHintTag(TEXT("With a full gun in hand"), HadesGameplayTags::Hint_FewRounds, false);

			Items->SetTagValue(InHand, HadesGameplayTags::Item_Stat_Rounds, 3.0f);
			TestHintTag(TEXT("With 3 of 10 rounds and none to load"), HadesGameplayTags::Hint_FewRounds, false);

			Hero->Give(*Bullets, 5);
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

			const FInventoryItemHandle Light = Hero->Give(*Hero->MakeItem(HadesGameplayTags::Equipment_Slot_LightSource));
			Hero->Equip(Light, HadesGameplayTags::Equipment_Slot_LightSource);
			TestHintTag(TEXT("With one that's off"), HadesGameplayTags::Hint_LightOff, true);

			UInventorySubsystem::Get(&Player->GetWorld())->SetTagValue(Light, HadesGameplayTags::Item_State_LightOn, 1.0f);
			TestHintTag(TEXT("With one that's on"), HadesGameplayTags::Hint_LightOff, false);
		});

		It("know whether quick heal has something to use", [this]()
		{
			TestHintTag(TEXT("Without a healing item"), HadesGameplayTags::Hint_CanHeal, false);

			const FInventoryItemHandle Herbs = Hero->Give(*MakeHealingItem());
			TestHintTag(TEXT("With a healing item"), HadesGameplayTags::Hint_CanHeal, true);

			UInventorySubsystem::Get(&Player->GetWorld())->RemoveItem(Herbs);
			TestHintTag(TEXT("Once it's used up"), HadesGameplayTags::Hint_CanHeal, false);
		});

		It("name what quick heal would use, in the hint that asks for something to heal with", [this]()
		{
			UHadesHintComponent* Hints = Player->Controller->FindComponentByClass<UHadesHintComponent>();
			const auto Find = [](const TCHAR* Name) { return FindFProperty<FProperty>(UModularHintComponent::StaticClass(), Name); };
			const auto MakeHint = [Hints](const FGameplayTag& Tag)
			{
				UModularHint* Hint = NewObject<UModularHint>(Hints);
				Hint->Keys.AddDefaulted_GetRef().InputAction = NewObject<UInputAction>(Hint);
				Hint->ShowWhile.MustHaveTags.AddTag(Tag);
				return Hint;
			};
			UModularHint* Light = MakeHint(HadesGameplayTags::Hint_LightOff);
			UModularHint* Heal = MakeHint(HadesGameplayTags::Hint_CanHeal);
			*Find(TEXT("Hints"))->ContainerPtrToValuePtr<TArray<TObjectPtr<const UModularHint>>>(Hints) = { Light, Heal };

			UInventoryItemDefinition* Herb = MakeHealingItem();
			Herb->DisplayName = INVTEXT("Herb");
			Hero->Give(*Herb);
			Player->PassFrame();

			FModularHintSchedule& Schedule = *Find(TEXT("Schedule"))->ContainerPtrToValuePtr<FModularHintSchedule>(Hints);
			TestEqual(TEXT("The item in its words"), Schedule.GetTexts(*Heal).FindRef(TEXT("Item")).ToString(), TEXT("Herb"));
			TestTrue(TEXT("Nothing in the words of the one before it"), Schedule.GetTexts(*Light).IsEmpty());
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
