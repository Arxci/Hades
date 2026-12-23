#include "ModularWeaponDefinition.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Factories/Factory.h"
#include "Misc/AutomationTest.h"
#include "Misc/DataValidation.h"
#include "UObject/Package.h"
#include "UObject/UObjectHash.h"
#include "UObject/UObjectIterator.h"

#include "Actions/ModularWeaponAction.h"
#include "ModularDamageTestTypes.h"
#include "ModularWeaponsSettings.h"
#include "ModularWeaponsTags.h"
#include "Parts/ModularWeaponCost.h"
#include "Parts/ModularWeaponDelivery.h"
#include "Parts/ModularWeaponRecoil.h"
#include "Parts/ModularWeaponTrigger.h"
#include "Projectiles/ModularProjectile.h"

/** The entries under Add > Weapons in the Content Browser. */
BEGIN_DEFINE_SPEC(FModularWeaponStartingPointsSpec, "ModularWeapons.StartingPoints", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TEnumAsByte<ECollisionChannel> OldWeaponChannel;

	/** Every entry that makes a weapon, found as the menu finds them. */
	static TArray<UFactory*> FindEntries()
	{
		TArray<UFactory*> Entries;
		for (UClass* Class : TObjectRange<UClass>())
		{
			if (Class->IsChildOf<UFactory>() && !Class->HasAnyClassFlags(CLASS_Abstract))
			{
				UFactory* Factory = Class->GetDefaultObject<UFactory>();
				if (Factory->GetSupportedClass() == UModularWeaponDefinition::StaticClass())
				{
					Entries.Add(Factory);
				}
			}
		}
		return Entries;
	}

	/** The weapon asset an entry makes, as the Content Browser asks for it. */
	static UModularWeaponDefinition& MakeWeapon(UFactory& Entry)
	{
		UObject* Weapon = Entry.FactoryCreateNew(UModularWeaponDefinition::StaticClass(), GetTransientPackage(), NAME_None, RF_Public | RF_Transactional, nullptr, GWarn);
		return *CastChecked<UModularWeaponDefinition>(Weapon);
	}

	/** The weapon of the entry with a name, such as Gun. */
	UModularWeaponDefinition& MakeWeapon(const TCHAR* Name)
	{
		for (UFactory* Entry : FindEntries())
		{
			if (Entry->GetDisplayName().ToString() == Name)
			{
				return MakeWeapon(*Entry);
			}
		}
		AddError(FString::Printf(TEXT("No entry is called %s"), Name));
		return *NewObject<UModularWeaponDefinition>();
	}

	/** The action of a weapon with a tag. */
	template <typename ActionType>
	const ActionType* FindAction(const UModularWeaponDefinition& Weapon, const FGameplayTag& Tag)
	{
		for (const UModularWeaponAction* Action : Weapon.Actions)
		{
			if (Action && Action->Tag == Tag)
			{
				return Cast<ActionType>(Action);
			}
		}
		AddError(FString::Printf(TEXT("It has no action %s"), *Tag.ToString()));
		return nullptr;
	}

	/** Picks what only a project has: its tags, its effect and its projectile. */
	static void PickWhatAGameHas(UModularWeaponDefinition& Weapon)
	{
		for (FModularWeaponMagazine& Magazine : Weapon.Magazines)
		{
			Magazine.Rounds = ModularDamageTestTags::Zone_Head;
		}
		for (UModularWeaponAction* Action : Weapon.Actions)
		{
			Action->InputTag = ModularDamageTestTags::Zone_Head;
			if (UModularWeaponAction_Attack* Attack = Cast<UModularWeaponAction_Attack>(Action))
			{
				for (FModularWeaponHitEffect& HitEffect : Attack->HitEffects)
				{
					HitEffect.Effect = UModularTestEffect_Amount::StaticClass();
				}
				for (UModularWeaponCost* Cost : Attack->Costs)
				{
					if (UModularWeaponCost_Ammo* Ammo = Cast<UModularWeaponCost_Ammo>(Cost))
					{
						Ammo->Ammo = ModularDamageTestTags::Zone_Head;
					}
				}
				if (UModularWeaponDelivery_Projectile* Launcher = Cast<UModularWeaponDelivery_Projectile>(Attack->Delivery))
				{
					Launcher->Projectile = AModularProjectile::StaticClass();
				}
			}
		}
	}

	/** What data validation warns about, all in one line. */
	static FString Validate(const UObject& Object)
	{
		FDataValidationContext Context;
		Object.IsDataValid(Context);
		return FString::JoinBy(Context.GetIssues(), TEXT(" / "), [](const FDataValidationContext::FIssue& Issue) { return Issue.Message.ToString(); });
	}
END_DEFINE_SPEC(FModularWeaponStartingPointsSpec)

void FModularWeaponStartingPointsSpec::Define()
{
	BeforeEach([this]()
	{
		// A channel that characters block, as each project makes one for its weapons.
		OldWeaponChannel = GetDefault<UModularWeaponsSettings>()->WeaponChannel;
		GetMutableDefault<UModularWeaponsSettings>()->WeaponChannel = ECC_Camera;
	});

	AfterEach([this]()
	{
		GetMutableDefault<UModularWeaponsSettings>()->WeaponChannel = OldWeaponChannel;
	});

	Describe("The Add menu", [this]()
	{
		It("offers each once, with a tooltip, in one category", [this]()
		{
			TArray<FString> Names;
			TSet<uint32> Categories;
			for (const UFactory* Entry : FindEntries())
			{
				Names.Add(Entry->GetDisplayName().ToString());
				Categories.Add(Entry->GetMenuCategories());
				TestTrue(TEXT("Shown in the menu"), Entry->ShouldShowInNewMenu());
				TestFalse(TEXT("Without a tooltip"), Entry->GetToolTip().IsEmpty());
			}
			Names.Sort();
			TestEqual(TEXT("Names"), FString::Join(Names, TEXT(", ")), TEXT("Bow, Empty Weapon, Gun, Melee Weapon, Shotgun, Thrown Weapon"));
			TestEqual(TEXT("Categories"), Categories.Num(), 1);
		});
	});

	Describe("A gun", [this]()
	{
		It("fires from a magazine, reloads, and aims better than it fires from the hip", [this]()
		{
			const UModularWeaponDefinition& Gun = MakeWeapon(TEXT("Gun"));
			const UModularWeaponAction_Attack* Attack = FindAction<UModularWeaponAction_Attack>(Gun, ModularWeaponsTags::Weapon_Action_Attack);
			TestEqual(TEXT("Actions"), Gun.Actions.Num(), 3);
			TestEqual(TEXT("Magazines"), Gun.Magazines.Num(), 1);
			TestNotNull(TEXT("Its reload"), FindAction<UModularWeaponAction_Reload>(Gun, ModularWeaponsTags::Weapon_Action_Reload));
			TestNotNull(TEXT("Its aim"), FindAction<UModularWeaponAction_Aim>(Gun, ModularWeaponsTags::Weapon_Action_Aim));
			if (TestNotNull(TEXT("Its attack"), Attack))
			{
				TestTrue(TEXT("Fires once for each press"), Attack->Trigger && Attack->Trigger->IsA<UModularWeaponTrigger_Press>());
				TestTrue(TEXT("Hits at once"), Attack->Delivery && Attack->Delivery->IsA<UModularWeaponDelivery_Trace>());
				TestTrue(TEXT("Kicks"), Attack->Recoil != nullptr);
				TestEqual(TEXT("Costs"), Attack->Costs.Num(), 1);
				TestTrue(TEXT("Aiming tightens its spread"), Attack->Spread.Multipliers.Num() == 1 && Attack->Spread.Multipliers[0].Tag == ModularWeaponsTags::Weapon_Action_Aim
					&& Attack->Spread.Multipliers[0].Multiplier < 1.0f);
			}
		});
	});

	Describe("A shotgun", [this]()
	{
		It("does with all its pellets together what a gun does with one bullet", [this]()
		{
			const UModularWeaponAction_Attack* Gun = FindAction<UModularWeaponAction_Attack>(MakeWeapon(TEXT("Gun")), ModularWeaponsTags::Weapon_Action_Attack);
			const UModularWeaponAction_Attack* Shotgun = FindAction<UModularWeaponAction_Attack>(MakeWeapon(TEXT("Shotgun")), ModularWeaponsTags::Weapon_Action_Attack);
			const UModularWeaponDelivery_Trace* Trace = Shotgun ? Cast<UModularWeaponDelivery_Trace>(Shotgun->Delivery) : nullptr;
			if (TestNotNull(TEXT("The gun's attack"), Gun) && TestNotNull(TEXT("The shotgun's trace"), Trace))
			{
				TestEqual(TEXT("Pellets"), Trace->Rays.Value, 8.0f);
				TestEqual(TEXT("All pellets together"), Shotgun->HitEffects[0].Amount * Trace->Rays.Value, Gun->HitEffects[0].Amount);
			}
		});

		It("takes one shell at a time, until an attack stops it", [this]()
		{
			const UModularWeaponAction_Reload* Reload = FindAction<UModularWeaponAction_Reload>(MakeWeapon(TEXT("Shotgun")), ModularWeaponsTags::Weapon_Action_Reload);
			if (TestNotNull(TEXT("Its reload"), Reload))
			{
				TestTrue(TEXT("One at a time"), Reload->Style == EModularReloadStyle::OneAtATime);
				TestTrue(TEXT("An attack stops it"), Reload->bAttackStopsIt);
			}
		});
	});

	Describe("Each of them", [this]()
	{
		It("keeps its parts in the asset, so that they are saved with it and Undo knows them", [this]()
		{
			for (UFactory* Entry : FindEntries())
			{
				const UModularWeaponDefinition& Weapon = MakeWeapon(*Entry);
				TArray<UObject*> Parts;
				GetObjectsWithOuter(&Weapon, Parts, true);
				for (const UModularWeaponAction* Action : Weapon.Actions)
				{
					TestTrue(TEXT("An action is in its weapon"), Parts.Contains(Action));
				}
				for (const UObject* Part : Parts)
				{
					TestTrue(*FString::Printf(TEXT("%s can be undone"), *Part->GetName()), Part->HasAnyFlags(RF_Transactional));
				}
			}
		});

		It("only waits for what a game has to pick itself", [this]()
		{
			for (const TCHAR* Name : { TEXT("Gun"), TEXT("Shotgun"), TEXT("Bow"), TEXT("Melee Weapon"), TEXT("Thrown Weapon") })
			{
				UModularWeaponDefinition& Weapon = MakeWeapon(Name);
				PickWhatAGameHas(Weapon);
				TestEqual(Name, Validate(Weapon), FString());
			}
			TestTrue(TEXT("An empty one has to get its actions"), Validate(MakeWeapon(TEXT("Empty Weapon"))).Contains(TEXT("Actions")));
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
