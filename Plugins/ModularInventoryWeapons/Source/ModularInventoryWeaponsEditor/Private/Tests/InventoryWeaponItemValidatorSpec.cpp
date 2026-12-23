#include "Validation/InventoryWeaponItemValidator.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AssetRegistry/AssetData.h"
#include "Editor.h"
#include "EditorValidatorSubsystem.h"
#include "GameFramework/Actor.h"
#include "GameplayTagsManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/DataValidation.h"
#include "UObject/StrongObjectPtr.h"

#include "Actions/ModularWeaponAction.h"
#include "Data/InventoryEquipRules.h"
#include "Data/InventoryItemCosmetics.h"
#include "Data/InventoryItemDefinition.h"
#include "Data/InventoryStackRules.h"
#include "Equipment/InventoryEquipmentPiece.h"
#include "InventoryWeapon.h"
#include "ModularWeaponDefinition.h"
#include "Parts/ModularWeaponCost.h"

namespace WeaponValidationTest
{
	FGameplayTag Hand;
	FGameplayTag Damage;
	FGameplayTag Capacity;
	FGameplayTag Rounds;

	/** Adds the tags these tests use as Unreal starts. Unreal's macro for tags is only for modules that a finished game has too. */
	struct FTestTags : public FGameplayTagNativeAdder
	{
		virtual void AddTags() override
		{
			UGameplayTagsManager& Manager = UGameplayTagsManager::Get();
			Hand = Manager.AddNativeGameplayTag(TEXT("InventoryWeaponTest.Validation.Hand"));
			Damage = Manager.AddNativeGameplayTag(TEXT("InventoryWeaponTest.Validation.Damage"));
			Capacity = Manager.AddNativeGameplayTag(TEXT("InventoryWeaponTest.Validation.Capacity"));
			Rounds = Manager.AddNativeGameplayTag(TEXT("InventoryWeaponTest.Validation.Rounds"));
		}
	};

	FTestTags TestTags;
}

BEGIN_DEFINE_SPEC(FInventoryWeaponItemValidatorSpec, "ModularInventoryWeapons.Validation", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	// A well-made gun, and its weapon asset. Each test changes one thing about them.
	TStrongObjectPtr<UInventoryItemDefinition> Item;
	TStrongObjectPtr<UModularWeaponDefinition> Weapon;

	void MakeGun()
	{
		Weapon.Reset(NewObject<UModularWeaponDefinition>());
		UModularWeaponAction_Attack* Attack = NewObject<UModularWeaponAction_Attack>(Weapon.Get());
		Attack->HitEffects.AddDefaulted_GetRef().AmountStat = WeaponValidationTest::Damage;
		Weapon->Actions.Add(Attack);
		FModularWeaponMagazine& Magazine = Weapon->Magazines.AddDefaulted_GetRef();
		Magazine.Rounds = WeaponValidationTest::Rounds;
		Magazine.Size.Stat = WeaponValidationTest::Capacity;

		Item.Reset(NewObject<UInventoryItemDefinition>());
		Item->TagValues.Emplace(WeaponValidationTest::Damage, 20.0f);
		Item->TagValues.Emplace(WeaponValidationTest::Capacity, 12.0f);
		UInventoryEquipRules* Rules = NewObject<UInventoryEquipRules>(Item.Get());
		Rules->Slots.AddTag(WeaponValidationTest::Hand);
		Item->EquipRules = Rules;
		Item->Fragments.Add(MakeFragment(Weapon.Get()));
	}

	static FInstancedStruct MakeFragment(UModularWeaponDefinition* Definition)
	{
		FInventoryWeapon Fragment;
		Fragment.Weapon = Definition;
		return FInstancedStruct::Make(Fragment);
	}

	/** Lists a number in the Stats of the weapon asset. */
	void AddToStats(FGameplayTag Stat, float Number)
	{
		FModularWeaponStat& Listed = Weapon->Stats.AddDefaulted_GetRef();
		Listed.Stat = Stat;
		Listed.Number = FScalableFloat(Number);
	}

	void RemoveFromItem(FGameplayTag Stat)
	{
		Item->TagValues.RemoveAll([Stat](const FInventoryTagValue& TagValue) { return TagValue.Tag == Stat; });
	}

	void SetMaxStackSize(int32 Size)
	{
		UInventoryStackRules* Rules = NewObject<UInventoryStackRules>(Item.Get());
		Rules->MaxStackSize = Size;
		Item->StackRules = Rules;
	}

	/** Gives the item a mesh of its own. */
	void AddPiece()
	{
		Item->Cosmetics = NewObject<UInventoryItemCosmetics>(Item.Get());
		Item->Cosmetics->Pieces.Add(NewObject<UInventoryEquipmentPiece_Actor>(Item->Cosmetics));
	}

	static TArray<FString> GetMessages(const FDataValidationContext& Context)
	{
		TArray<FString> Messages;
		for (const FDataValidationContext::FIssue& Issue : Context.GetIssues())
		{
			Messages.Add(Issue.Message.ToString());
		}
		return Messages;
	}

	/** Validates the item, and gives its warnings. */
	TArray<FString> Validate()
	{
		FDataValidationContext Context;
		const EDataValidationResult Result = NewObject<UInventoryWeaponItemValidator>()->ValidateLoadedAsset(FAssetData(), Item.Get(), Context);
		TestTrue(TEXT("The item is valid, as there are only warnings"), Result == EDataValidationResult::Valid);
		for (const FDataValidationContext::FIssue& Issue : Context.GetIssues())
		{
			TestTrue(TEXT("It's only a warning"), Issue.Severity == EMessageSeverity::Warning);
		}
		return GetMessages(Context);
	}

	void TestNoWarning()
	{
		TestEqual(TEXT("Warnings"), FString::Join(Validate(), TEXT(" | ")), FString());
	}

	/** Checks that the item gets one warning, and that it names something, such as a stat. */
	void TestOneWarning(const FString& Name)
	{
		const TArray<FString> Warnings = Validate();
		const FString All = FString::Join(Warnings, TEXT(" | "));
		TestEqual(FString::Printf(TEXT("Number of warnings in \"%s\""), *All), Warnings.Num(), 1);
		TestTrue(FString::Printf(TEXT("\"%s\" names %s"), *All, *Name), All.Contains(Name));
	}
END_DEFINE_SPEC(FInventoryWeaponItemValidatorSpec)

void FInventoryWeaponItemValidatorSpec::Define()
{
	BeforeEach([this]()
	{
		MakeGun();
	});

	AfterEach([this]()
	{
		Item.Reset();
		Weapon.Reset();
	});

	Describe("A weapon item gets no warning", [this]()
	{
		It("when it's well made", [this]()
		{
			TestNoWarning();
		});

		It("when its weapon asset has a stat in its place", [this]()
		{
			RemoveFromItem(WeaponValidationTest::Damage);
			AddToStats(WeaponValidationTest::Damage, 20.0f);
			TestNoWarning();
		});

		It("when its weapon asset has a 0 for the items without a stat", [this]()
		{
			AddToStats(WeaponValidationTest::Damage, 0.0f);
			TestNoWarning();
		});

		It("when only its weapon asset says how many rounds are in it", [this]()
		{
			AddToStats(WeaponValidationTest::Rounds, 5.0f);
			TestNoWarning();
		});

		It("when it uses itself up and doesn't stack", [this]()
		{
			UModularWeaponAction_Attack* Attack = CastChecked<UModularWeaponAction_Attack>(Weapon->Actions[0]);
			Attack->Costs.Add(NewObject<UModularWeaponCost_UseUp>(Attack));
			TestNoWarning();
		});

		It("when it stacks and its weapon has no magazine, such as a grenade", [this]()
		{
			Weapon->Magazines.Reset();
			SetMaxStackSize(5);
			TestNoWarning();
		});

		It("when it has a magazine and stack rules that keep it on its own", [this]()
		{
			SetMaxStackSize(1);
			TestNoWarning();
		});

		It("when it has Pieces and its weapon asset has no Look", [this]()
		{
			AddPiece();
			TestNoWarning();
		});

		It("when its weapon asset has a Look and it has no Pieces", [this]()
		{
			Weapon->Look.Actor = AActor::StaticClass();
			TestNoWarning();
		});
	});

	Describe("A weapon item gets a warning", [this]()
	{
		It("when its fragment has no weapon", [this]()
		{
			Item->Fragments[0] = MakeFragment(nullptr);
			TestOneWarning(TEXT("no Weapon"));
		});

		It("when its fragment is under Instance Fragments", [this]()
		{
			Item->InstanceFragments.Add(Item->Fragments[0]);
			Item->Fragments.Reset();
			TestOneWarning(TEXT("Instance Fragments"));
		});

		It("when it has no equip rules", [this]()
		{
			Item->EquipRules = nullptr;
			TestOneWarning(TEXT("Equip Rules"));
		});

		It("when its equip rules have no slot", [this]()
		{
			Item->EquipRules = NewObject<UInventoryEquipRules>(Item.Get());
			TestOneWarning(TEXT("slot"));
		});

		It("with the name of a stat that it doesn't have, and its weapon asset neither", [this]()
		{
			RemoveFromItem(WeaponValidationTest::Damage);
			TestOneWarning(WeaponValidationTest::Damage.ToString());
		});

		It("when nothing says how big its magazine is", [this]()
		{
			RemoveFromItem(WeaponValidationTest::Capacity);
			TestOneWarning(WeaponValidationTest::Capacity.ToString());
		});

		It("for each stat that is missing", [this]()
		{
			Item->TagValues.Reset();
			TestEqual(TEXT("Number of warnings"), Validate().Num(), 2);
		});

		It("with the name of a stat that both it and its weapon asset have", [this]()
		{
			AddToStats(WeaponValidationTest::Damage, 5.0f);
			TestOneWarning(WeaponValidationTest::Damage.ToString());
		});

		It("when both it and its weapon asset say how many rounds are in it", [this]()
		{
			Item->TagValues.Emplace(WeaponValidationTest::Rounds, 12.0f);
			AddToStats(WeaponValidationTest::Rounds, 5.0f);
			TestOneWarning(WeaponValidationTest::Rounds.ToString());
		});

		It("when it stacks and its weapon has a magazine, as a whole stack shares its rounds", [this]()
		{
			SetMaxStackSize(2);
			TestOneWarning(TEXT("Max Stack Size"));
		});

		It("when it has Pieces and its weapon asset has a Look, as both show", [this]()
		{
			AddPiece();
			Weapon->Look.Actor = AActor::StaticClass();
			TestOneWarning(TEXT("Pieces"));
		});

		It("together with those of the project's other checks", [this]()
		{
			Item->InstanceFragments.Add(Item->Fragments[0]);
			FDataValidationContext Context;
			GEditor->GetEditorSubsystem<UEditorValidatorSubsystem>()->IsObjectValidWithContext(Item.Get(), Context);
			const bool bIsThere = GetMessages(Context).ContainsByPredicate([](const FString& Message) { return Message.Contains(TEXT("Instance Fragments")); });
			TestTrue(TEXT("It's among the warnings of all checks"), bIsThere);
		});
	});

	Describe("Another asset", [this]()
	{
		It("gets no warning when it's an item that isn't a weapon", [this]()
		{
			Item->Fragments.Reset();
			Item->TagValues.Reset();
			Item->EquipRules = nullptr;
			TestNoWarning();
		});

		It("isn't looked at when it isn't an item", [this]()
		{
			FDataValidationContext Context;
			const UInventoryWeaponItemValidator* Validator = GetDefault<UInventoryWeaponItemValidator>();
			TestTrue(TEXT("Looks at an item"), Validator->CanValidateAsset_Implementation(FAssetData(), Item.Get(), Context));
			TestFalse(TEXT("Looks at a weapon asset"), Validator->CanValidateAsset_Implementation(FAssetData(), Weapon.Get(), Context));
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
