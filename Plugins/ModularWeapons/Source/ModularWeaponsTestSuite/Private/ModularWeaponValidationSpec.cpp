#include "ModularWeaponDefinition.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Animation/AnimMontage.h"
#include "Misc/AutomationTest.h"
#include "Misc/DataValidation.h"

#include "Actions/ModularWeaponAction.h"
#include "ModularDamageTestTypes.h"
#include "ModularTargetTestTypes.h"
#include "ModularWeaponActionTestTypes.h"
#include "ModularWeaponAnimationTestWorld.h"
#include "ModularWeaponPartTestTypes.h"
#include "ModularWeaponsSettings.h"
#include "ModularWeaponsTags.h"
#include "Parts/ModularWeaponCost.h"
#include "Parts/ModularWeaponDelivery.h"
#include "Parts/ModularWeaponRecoil.h"
#include "Parts/ModularWeaponTrigger.h"

BEGIN_DEFINE_SPEC(FModularWeaponValidationSpec, "ModularWeapons.Validation", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FModularWeaponAnimationTestWorld> World;
	TEnumAsByte<ECollisionChannel> OldWeaponChannel;

	/** A gun that makes use of everything a gun can have, and what it's made of. */
	UModularWeaponDefinition* Gun = nullptr;
	UModularWeaponAction_Attack* Attack = nullptr;
	UModularWeaponTrigger_Press* Press = nullptr;
	UModularWeaponCost_Ammo* Ammo = nullptr;
	UModularWeaponDelivery_Trace* Trace = nullptr;
	UModularWeaponRecoil_ViewKick* ViewKick = nullptr;
	UModularWeaponAction_Reload* Reload = nullptr;

	/** Makes it anew, with nothing wrong. */
	void MakeWellMadeGun();

	/** Makes a weapon asset with an attack that does 10 damage, and returns the attack. */
	template <typename TriggerType, typename DeliveryType>
	UModularWeaponAction_Attack& MakeAttack(FName Name)
	{
		UModularWeaponAction_Attack& Made = World->AddAction<UModularWeaponAction_Attack>(World->MakeWeapon(Name));
		Made.Trigger = &World->MakePart<TriggerType>(Made);
		Made.Delivery = &World->MakePart<DeliveryType>(Made);
		Made.HitEffects.AddDefaulted_GetRef().Amount = 10.0f;
		return Made;
	}

	template <typename T>
	T& AddCost(UModularWeaponAction_Attack& To)
	{
		T& Cost = World->MakePart<T>(To);
		To.Costs.Add(&Cost);
		return Cost;
	}

	static UModularWeaponDefinition& GetAsset(UModularWeaponAction& Action) { return *CastChecked<UModularWeaponDefinition>(Action.GetOuter()); }

	/** Makes a montage with these sections, a second each. */
	UAnimMontage& MakeMontageWith(const TArray<FName>& Sections);

	/** What data validation warns about. */
	static TArray<FString> Validate(const UObject& Object);

	void TestNoWarning(const TCHAR* What, const UObject& Object);

	/** Tests that data validation has one thing to say, with these words in it. */
	void TestWarning(const TCHAR* Words, const UObject& Object);

	/** The same for the well-made gun, after one thing about it was changed. */
	void TestWarning(const TCHAR* Words, TFunctionRef<void()> Change);

	/** Someone who starts with these weapons. */
	static UModularTestWeaponComponent& MakeComponent(const TArray<FModularStartingWeapon>& StartingWeapons);
END_DEFINE_SPEC(FModularWeaponValidationSpec)

void FModularWeaponValidationSpec::MakeWellMadeGun()
{
	using namespace ModularTargetTestTags;
	using namespace ModularWeaponTestTags;

	Gun = &World->MakeGun(TEXT("Handgun"), 12.0f);
	World->AddStat(*Gun, Stat_Damage, 25.0f);
	Gun->Draw.Time = 0.5f;

	Attack = &World->AddAction<UModularWeaponAction_Attack>(*Gun);
	Attack->InputTag = Input_Fire;
	Press = &World->MakePart<UModularWeaponTrigger_Press>(*Attack);
	Attack->Trigger = Press;
	Ammo = &AddCost<UModularWeaponCost_Ammo>(*Attack);
	Attack->bReloadWhenEmpty = true;
	Trace = &World->MakePart<UModularWeaponDelivery_Trace>(*Attack);
	Attack->Delivery = Trace;
	FModularWeaponHitEffect& Damage = Attack->HitEffects.AddDefaulted_GetRef();
	Damage.Amount = 1.0f;
	Damage.AmountStat = Stat_Damage;
	Attack->Spread.Angle = 1.5f;
	Attack->Spread.AddedPerAttack = 0.5f;
	Attack->Spread.MaxAdded = 3.0f;
	Attack->Spread.RecoveryPerSecond = 5.0f;
	Attack->Spread.Multipliers.AddDefaulted_GetRef().Tag = ModularWeaponsTags::Weapon_Action_Aim;
	ViewKick = &World->MakePart<UModularWeaponRecoil_ViewKick>(*Attack);
	ViewKick->Multipliers.AddDefaulted_GetRef().Tag = State_Crouching;
	Attack->Recoil = ViewKick;
	Attack->Cues.Use = Cue_Use;
	Attack->Cues.Trail = Cue_Trail;
	Attack->Cues.Hit = Cue_Hit;
	Attack->Cues.Empty = Cue_Empty;
	Attack->Noise.Range = 3000.0f;

	Reload = &World->AddAction<UModularWeaponAction_Reload>(*Gun);
	Reload->InputTag = Input_Reload;
	Reload->Animation.Time = 1.5f;
	World->AddAction<UModularWeaponAction_Aim>(*Gun).InputTag = Input_Aim;
}

UAnimMontage& FModularWeaponValidationSpec::MakeMontageWith(const TArray<FName>& Sections)
{
	UAnimMontage& Montage = World->MakeMontage(static_cast<float>(Sections.Num()));
	Montage.CompositeSections.Reset();
	for (int32 Index = 0; Index < Sections.Num(); ++Index)
	{
		Montage.AddAnimCompositeSection(Sections[Index], static_cast<float>(Index));
	}
	return Montage;
}

TArray<FString> FModularWeaponValidationSpec::Validate(const UObject& Object)
{
	FDataValidationContext Context;
	Object.IsDataValid(Context);

	TArray<FString> Messages;
	for (const FDataValidationContext::FIssue& Issue : Context.GetIssues())
	{
		Messages.Add(Issue.Message.ToString());
	}
	return Messages;
}

void FModularWeaponValidationSpec::TestNoWarning(const TCHAR* What, const UObject& Object)
{
	TestEqual(What, FString::Join(Validate(Object), TEXT(" ")), FString());
}

void FModularWeaponValidationSpec::TestWarning(const TCHAR* Words, const UObject& Object)
{
	const TArray<FString> Messages = Validate(Object);
	TestTrue(FString::Printf(TEXT("Only '%s' in: %s"), Words, *FString::Join(Messages, TEXT(" / "))), Messages.Num() == 1 && Messages[0].Contains(Words));
}

void FModularWeaponValidationSpec::TestWarning(const TCHAR* Words, TFunctionRef<void()> Change)
{
	MakeWellMadeGun();
	Change();
	TestWarning(Words, *Gun);
}

UModularTestWeaponComponent& FModularWeaponValidationSpec::MakeComponent(const TArray<FModularStartingWeapon>& StartingWeapons)
{
	UModularTestWeaponComponent* Component = NewObject<UModularTestWeaponComponent>();
	Component->StartingWeapons = StartingWeapons;
	return *Component;
}

void FModularWeaponValidationSpec::Define()
{
	using namespace ModularTargetTestTags;
	using namespace ModularWeaponTestTags;

	BeforeEach([this]()
	{
		World = MakeUnique<FModularWeaponAnimationTestWorld>(*this);

		// One that Unreal's characters block.
		OldWeaponChannel = GetDefault<UModularWeaponsSettings>()->WeaponChannel;
		GetMutableDefault<UModularWeaponsSettings>()->WeaponChannel = ECC_Camera;
	});

	AfterEach([this]()
	{
		GetMutableDefault<UModularWeaponsSettings>()->WeaponChannel = OldWeaponChannel;
		World.Reset();
	});

	Describe("A weapon asset", [this]()
	{
		It("that is well made gets no warning", [this]()
		{
			MakeWellMadeGun();
			TestNoWarning(TEXT("A gun with everything"), *Gun);

			Reload->Style = EModularReloadStyle::OneAtATime;
			TestNoWarning(TEXT("One round at a time without a montage"), *Gun);
			Reload->Animation.UserMontage = &MakeMontageWith({ TEXT("Start"), TEXT("Loop"), TEXT("End") });
			TestNoWarning(TEXT("One round at a time"), *Gun);

			UModularWeaponAction_Attack& Flames = MakeAttack<UModularWeaponTrigger_Hold, UModularWeaponDelivery_Area>(TEXT("Flamethrower"));
			AddCost<UModularWeaponCost_WeaponValue>(Flames).Value = Stat_Durability;
			Flames.Cues.Loop = Cue_Loop;
			TestNoWarning(TEXT("A flamethrower"), GetAsset(Flames));

			UModularWeaponAction_Attack& Beam = MakeAttack<UModularWeaponTrigger_Burst, UModularWeaponDelivery_Trace>(TEXT("Laser"));
			AddCost<UModularWeaponCost_Heat>(Beam);
			TestNoWarning(TEXT("A laser that gets hot"), GetAsset(Beam));

			UModularWeaponAction_Attack& Shot = MakeAttack<UModularWeaponTrigger_Charge, UModularWeaponDelivery_Trace>(TEXT("Bow"));
			UModularWeaponCost_Ammo& Arrows = AddCost<UModularWeaponCost_Ammo>(Shot);
			Arrows.From = EModularAmmoSource::SpareAmmo;
			Arrows.Ammo = Ammo_Bullet;
			Shot.Cues.Charge = Cue_Charge;
			TestNoWarning(TEXT("A bow"), GetAsset(Shot));

			UModularWeaponAction_Attack& Injection = MakeAttack<UModularWeaponTrigger_Press, UModularWeaponDelivery_Self>(TEXT("Syringe"));
			Injection.HitEffects[0].Who = EModularHitWho::User;
			AddCost<UModularWeaponCost_UseUp>(Injection);
			AddCost<UModularWeaponCost_Effect>(Injection).Effect = UModularTestEffect_Tire::StaticClass();
			TestNoWarning(TEXT("A syringe"), GetAsset(Injection));

			UModularWeaponAction_CustomAbility& Custom = World->AddAction<UModularWeaponAction_CustomAbility>(World->MakeWeapon(TEXT("Banner")));
			Custom.Tag = Action_Inspect;
			Custom.Ability = UModularTestAbility::StaticClass();
			TestNoWarning(TEXT("A weapon with an ability of the game's own"), GetAsset(Custom));
		});

		It("can be saved with a warning", [this]()
		{
			MakeWellMadeGun();
			Attack->Trigger = nullptr;
			FDataValidationContext Context;
			TestTrue(TEXT("It's still valid"), Gun->IsDataValid(Context) == EDataValidationResult::Valid);
		});

		It("gets a warning that says which part it's about", [this]()
		{
			MakeWellMadeGun();
			Trace->Range = 0.0f;
			TestTrue(TEXT("A part of an action"), FString::Join(Validate(*Gun), TEXT(" ")).StartsWith(TEXT("Trace of Attack (Weapon.Action.Attack): Range is 0")));

			MakeWellMadeGun();
			Attack->Delivery = nullptr;
			TestTrue(TEXT("The action itself"), FString::Join(Validate(*Gun), TEXT(" ")).StartsWith(TEXT("Attack (Weapon.Action.Attack): ")));
		});

		It("gets one for whatever is missing", [this]()
		{
			TestWarning(TEXT("no Actions"), [this]() { Gun->Actions.Reset(); });
			TestWarning(TEXT("Action 3 is empty"), [this]() { Gun->Actions.Add(nullptr); });
			TestWarning(TEXT("Its Tag is empty"), [this]() { Reload->Tag = FGameplayTag(); });
			TestWarning(TEXT("no Trigger"), [this]() { Attack->Trigger = nullptr; });
			TestWarning(TEXT("no Delivery"), [this]() { Attack->Delivery = nullptr; });
			TestWarning(TEXT("no Hit Effects"), [this]() { Attack->HitEffects.Reset(); });
			TestWarning(TEXT("Cost 1 is empty"), [this]() { Attack->Costs.Add(nullptr); });
			TestWarning(TEXT("Stat 1 has no name"), [this]() { Gun->Stats.AddDefaulted(); });
			TestWarning(TEXT("Magazine 1 has no Rounds"), [this]() { World->AddMagazine(*Gun, FGameplayTag(), 5.0f, Ammo_Shell); });
			TestWarning(TEXT("Its Value is empty"), [this]() { AddCost<UModularWeaponCost_WeaponValue>(*Attack); });
			TestWarning(TEXT("Its Effect is empty"), [this]() { AddCost<UModularWeaponCost_Effect>(*Attack); });
			TestWarning(TEXT("Its Ammo is empty"), [this]() { AddCost<UModularWeaponCost_Ammo>(*Attack).From = EModularAmmoSource::SpareAmmo; });
			TestWarning(TEXT("Its Ability is empty"), [this]() { World->AddAction<UModularWeaponAction_CustomAbility>(*Gun).Tag = Action_Inspect; });
		});

		It("gets one for a name that's there twice", [this]()
		{
			TestWarning(TEXT("Two Actions"), [this]() { World->AddAction<UModularWeaponAction_Reload>(*Gun); });
			TestWarning(TEXT("Two Stats"), [this]() { World->AddStat(*Gun, Stat_Damage, 30.0f); });
			TestWarning(TEXT("Two Magazines"), [this]() { World->AddMagazine(*Gun, Rounds, 5.0f, Ammo_Shell); });
		});

		It("gets one for a magazine it doesn't have", [this]()
		{
			TestWarning(TEXT("no magazine with the Rounds"), [this]() { Ammo->Magazine = Rounds_Shells; });
			TestWarning(TEXT("no magazine with the Rounds"), [this]()
			{
				Reload->Magazine = Rounds_Shells;
				Attack->bReloadWhenEmpty = false;
			});
			TestWarning(TEXT("no Magazines"), [this]()
			{
				Gun->Magazines.Reset();
				Gun->Actions.Remove(Reload);
			});
		});

		It("gets one for a number that makes a part do nothing", [this]()
		{
			TestWarning(TEXT("Size of 0"), [this]() { Gun->Magazines[0].Size = 0.0f; });
			TestWarning(TEXT("Rounds is 0"), [this]() { Ammo->Rounds = 0.0f; });
			TestWarning(TEXT("Heat Per Attack is 0"), [this]() { AddCost<UModularWeaponCost_Heat>(*Attack).HeatPerAttack = 0.0f; });
			TestWarning(TEXT("Cooling Per Second is 0"), [this]() { AddCost<UModularWeaponCost_Heat>(*Attack).CoolingPerSecond = 0.0f; });
			TestWarning(TEXT("Cool Enough is 1"), [this]() { AddCost<UModularWeaponCost_Heat>(*Attack).CoolEnough = 1.0f; });
			TestWarning(TEXT("Amount is 0"), [this]()
			{
				UModularWeaponCost_WeaponValue& Wear = AddCost<UModularWeaponCost_WeaponValue>(*Attack);
				Wear.Value = Stat_Durability;
				Wear.Amount = 0.0f;
			});
			TestWarning(TEXT("Attack Speed is 0"), [this]() { Press->AttackSpeed = 0.0f; });
			TestWarning(TEXT("Draw has a Speed of 0"), [this]() { Gun->Draw.Speed = 0.0f; });
			TestWarning(TEXT("Animation has a Speed of 0"), [this]() { Reload->Animation.Speed = 0.0f; });
			TestWarning(TEXT("Up and Sideways are 0"), [this]()
			{
				ViewKick->Up = 0.0f;
				ViewKick->Sideways = 0.0f;
			});
			TestWarning(TEXT("Chance of 0"), [this]() { Attack->HitEffects[0].Chance = 0.0f; });
			TestWarning(TEXT("Rays is 0"), [this]() { Trace->Rays = 0.0f; });
			TestWarning(TEXT("Max Targets is 0"), [this]() { Trace->MaxTargets = 0.0f; });

			UModularWeaponAction_Attack& Slam = MakeAttack<UModularWeaponTrigger_Press, UModularWeaponDelivery_Area>(TEXT("Hammer"));
			UModularWeaponDelivery_Area* Area = CastChecked<UModularWeaponDelivery_Area>(Slam.Delivery);
			Area->Range = 0.0f;
			TestWarning(TEXT("Range is 0"), GetAsset(Slam));
			Area->Range = 300.0f;
			Area->Angle = 0.0f;
			TestWarning(TEXT("Angle is 0"), GetAsset(Slam));

			UModularWeaponAction_Attack& Shot = MakeAttack<UModularWeaponTrigger_Charge, UModularWeaponDelivery_Trace>(TEXT("Bow"));
			CastChecked<UModularWeaponTrigger_Charge>(Shot.Trigger)->ChargeTime = 0.0f;
			TestWarning(TEXT("Charge Time is 0"), GetAsset(Shot));

			// These two would attack once each frame. A press only attacks once either way.
			UModularWeaponAction_Attack& Flames = MakeAttack<UModularWeaponTrigger_Hold, UModularWeaponDelivery_Area>(TEXT("Flamethrower"));
			Flames.Trigger->TimeBetweenAttacks = 0.0f;
			TestWarning(TEXT("Time Between Attacks is 0"), GetAsset(Flames));
			UModularWeaponAction_Attack& Volley = MakeAttack<UModularWeaponTrigger_Burst, UModularWeaponDelivery_Trace>(TEXT("Rifle"));
			Volley.Trigger->TimeBetweenAttacks = 0.0f;
			TestWarning(TEXT("Time Between Attacks is 0"), GetAsset(Volley));
			MakeWellMadeGun();
			Press->TimeBetweenAttacks = 0.0f;
			TestNoWarning(TEXT("A gun that shoots as fast as it's pressed"), *Gun);
		});

		It("gets one for a stat that is multiplied by 0, also in a part of the game's own", [this]()
		{
			TestWarning(TEXT("Amount of 0"), [this]() { Attack->HitEffects[0].Amount = 0.0f; });
			TestWarning(TEXT("Radius is 0 times"), [this]() { Trace->Radius = World->MakeNumber(0.0f, Stat_Capacity); });
			TestWarning(TEXT("Range is 0 times"), [this]() { Trace->Range = World->MakeNumber(0.0f, Stat_Capacity); });
			TestWarning(TEXT("Magazines > Size is 0 times"), [this]() { Gun->Magazines[0].Size = World->MakeNumber(0.0f, Stat_Capacity); });
			TestWarning(TEXT("Spread > Angle is 0 times"), [this]() { Attack->Spread.Angle = World->MakeNumber(0.0f, Stat_Capacity); });
			TestWarning(TEXT("Odds is 0 times"), [this]() { AddCost<UModularTestCost_Jam>(*Attack).Odds = World->MakeNumber(0.0f, Stat_Capacity); });
		});

		It("gets one for a setting that does nothing without another one", [this]()
		{
			TestWarning(TEXT("Reload When Empty"), [this]() { Ammo->From = EModularAmmoSource::SpareAmmo; Ammo->Ammo = Ammo_Bullet; });
			TestWarning(TEXT("Reload When Empty"), [this]() { Gun->Actions.Remove(Reload); });
			TestWarning(TEXT("Charge cue"), [this]() { Attack->Cues.Charge = Cue_Charge; });
			TestWarning(TEXT("Trail cue"), [this]() { Attack->Delivery = &World->MakePart<UModularWeaponDelivery_Area>(*Attack); });
			TestWarning(TEXT("Empty cue"), [this]()
			{
				Attack->Costs.Reset();
				Attack->bReloadWhenEmpty = false;
			});
			TestWarning(TEXT("Max Added is 0"), [this]() { Attack->Spread.MaxAdded = 0.0f; });
			TestWarning(TEXT("Added Per Attack is 0"), [this]() { Attack->Spread.AddedPerAttack = 0.0f; });
			TestWarning(TEXT("Recovery Per Second is 0"), [this]() { Attack->Spread.RecoveryPerSecond = 0.0f; });
			TestWarning(TEXT("Growth Per Second does nothing"), [this]() { Attack->Spread.GrowthPerSecond = 2.0f; });
			TestWarning(TEXT("Loudness is 0"), [this]() { Attack->Noise.Loudness = 0.0f; });
			TestWarning(TEXT("Look has no Actor"), [this]() { Gun->Look.AttachSocket = TEXT("Hand"); });
			TestWarning(TEXT("Attack (Weapon.Action.Attack): Spread > Multipliers has a multiplier without a Tag"), [this]() { Attack->Spread.Multipliers.AddDefaulted(); });
			TestWarning(TEXT("View Kick of Attack (Weapon.Action.Attack): Multipliers has a multiplier without a Tag"), [this]() { ViewKick->Multipliers[0].Tag = FGameplayTag(); });
		});

		It("gets one for a Loop cue with a trigger that attacks only once for each press", [this]()
		{
			TestWarning(TEXT("Loop cue"), [this]() { Attack->Cues.Loop = Cue_Loop; });

			UModularWeaponAction_Attack& Shot = MakeAttack<UModularWeaponTrigger_Charge, UModularWeaponDelivery_Trace>(TEXT("Bow"));
			Shot.Cues.Loop = Cue_Loop;
			TestWarning(TEXT("Loop cue"), GetAsset(Shot));
			CastChecked<UModularWeaponTrigger_Charge>(Shot.Trigger)->bAttackAtFullCharge = true;
			TestNoWarning(TEXT("One that charges and attacks again and again while it's held"), GetAsset(Shot));

			UModularWeaponAction_Attack& Volley = MakeAttack<UModularWeaponTrigger_Burst, UModularWeaponDelivery_Trace>(TEXT("Rifle"));
			Volley.Cues.Loop = Cue_Loop;
			TestNoWarning(TEXT("A burst"), GetAsset(Volley));
		});

		It("gets one for a cost whose effect lasts", [this]()
		{
			TestWarning(TEXT("isn't an instant effect"), [this]() { AddCost<UModularWeaponCost_Effect>(*Attack).Effect = UModularTestEffect_Burn::StaticClass(); });
		});

		It("gets one for a montage that loops forever where it has to end", [this]()
		{
			// Its last section leads back to the first one.
			const auto MakeLoop = [this]() -> UAnimMontage*
			{
				UAnimMontage& Montage = MakeMontageWith({ TEXT("Start"), TEXT("Loop"), TEXT("End") });
				Montage.CompositeSections.Last().NextSectionName = TEXT("Start");
				return &Montage;
			};
			TestWarning(TEXT("Draw plays"), [this, &MakeLoop]() { Gun->Draw.UserMontage = MakeLoop(); });
			TestWarning(TEXT("Put Away plays"), [this, &MakeLoop]() { Gun->PutAway.UserMontage = MakeLoop(); });
			TestWarning(TEXT("Attack (Weapon.Action.Attack): Animation plays"), [this, &MakeLoop]() { Attack->Animation.UserMontage = MakeLoop(); });
			TestWarning(TEXT("Attack (Weapon.Action.Attack): Empty Animation plays"), [this, &MakeLoop]() { Attack->EmptyAnimation.UserMontage = MakeLoop(); });
			TestWarning(TEXT("Reload (Weapon.Action.Reload): Animation plays"), [this, &MakeLoop]() { Reload->Animation.UserMontage = MakeLoop(); });

			// One round at a time, it's the reload that leaves the loop.
			UAnimMontage& Shells = MakeMontageWith({ TEXT("Start"), TEXT("Loop"), TEXT("End") });
			Shells.CompositeSections[1].NextSectionName = TEXT("Loop");
			MakeWellMadeGun();
			Reload->Animation.UserMontage = &Shells;
			TestWarning(TEXT("loops forever"), *Gun);
			Reload->Style = EModularReloadStyle::OneAtATime;
			TestNoWarning(TEXT("One round at a time"), *Gun);
		});

		It("gets one for an Empty Animation of an attack that costs nothing", [this]()
		{
			TestWarning(TEXT("The Empty Animation only plays when a cost can't be paid"), [this]()
			{
				Attack->Costs.Reset();
				Attack->bReloadWhenEmpty = false;
				Attack->Cues.Empty = FGameplayTag();
				Attack->EmptyAnimation.Time = 0.5f;
			});
		});

		It("gets one for a hit effect that never meets who it's for", [this]()
		{
			TestWarning(TEXT("Hit Effect 1 is only for the user"), [this]()
			{
				FModularWeaponHitEffect& Drain = Attack->HitEffects.AddDefaulted_GetRef();
				Drain.Amount = 5.0f;
				Drain.Who = EModularHitWho::User;
			});

			UModularWeaponAction_Attack& Injection = MakeAttack<UModularWeaponTrigger_Press, UModularWeaponDelivery_Self>(TEXT("Syringe"));
			TestWarning(TEXT("Hit Effect 0 isn't for the user"), GetAsset(Injection));
			Injection.HitEffects[0].Who = EModularHitWho::Enemies;
			TestWarning(TEXT("Hit Effect 0 isn't for the user"), GetAsset(Injection));
			Injection.HitEffects[0].Who = EModularHitWho::Friends;
			TestNoWarning(TEXT("The user is among their friends"), GetAsset(Injection));
		});

		It("gets one for a Weapon Channel that goes through characters, when it traces", [this]()
		{
			GetMutableDefault<UModularWeaponsSettings>()->WeaponChannel = ECC_Visibility;
			TestWarning(TEXT("Weapon Channel"), []() {});
			TestNoWarning(TEXT("An Area has no use for it"), GetAsset(MakeAttack<UModularWeaponTrigger_Press, UModularWeaponDelivery_Area>(TEXT("Hammer"))));
		});

		It("gets one for a montage without the sections of a reload that goes round by round", [this]()
		{
			TestWarning(TEXT("no section named End"), [this]()
			{
				Reload->Style = EModularReloadStyle::OneAtATime;
				Reload->Animation.UserMontage = &MakeMontageWith({ TEXT("Start"), TEXT("Loop") });
			});
			TestWarning(TEXT("no section named Start, Loop"), [this]()
			{
				Reload->Style = EModularReloadStyle::OneAtATime;
				Reload->Animation.UserMontage = &MakeMontageWith({ TEXT("Start"), TEXT("Loop"), TEXT("End") });
				Reload->Animation.WeaponAnimation = &MakeMontageWith({ TEXT("End") });
			});

			MakeWellMadeGun();
			Reload->Animation.UserMontage = &MakeMontageWith({ TEXT("Default") });
			TestNoWarning(TEXT("All at once, it needs none"), *Gun);
		});
	});

	Describe("A Weapon Component", [this]()
	{
		It("gets no warning for well-made Starting Weapons", [this]()
		{
			MakeWellMadeGun();
			TestNoWarning(TEXT("With a gun"), MakeComponent({ World->MakeStart(*Gun) }));
			TestNoWarning(TEXT("With nothing"), MakeComponent({}));
		});

		It("gets one for a Starting Weapon that's empty", [this]()
		{
			TestWarning(TEXT("Starting Weapon 0 is empty"), MakeComponent({ FModularStartingWeapon() }));
		});

		It("gets one for a stat that the weapon asset doesn't have, once for each asset", [this]()
		{
			MakeWellMadeGun();
			Trace->Range = World->MakeNumber(100.0f, Stat_Capacity);
			TestNoWarning(TEXT("The asset itself: an item can still have it"), *Gun);
			TestWarning(TEXT("counts as 1"), MakeComponent({ World->MakeStart(*Gun), World->MakeStart(*Gun, false) }));

			World->AddStat(*Gun, Stat_Capacity, 0.0f);
			TestNoWarning(TEXT("With 0 in its Stats"), MakeComponent({ World->MakeStart(*Gun) }));
		});

		It("gets one for a value the weapon starts without", [this]()
		{
			MakeWellMadeGun();
			AddCost<UModularWeaponCost_WeaponValue>(*Attack).Value = Stat_Durability;
			TestWarning(TEXT("starts at 0"), MakeComponent({ World->MakeStart(*Gun) }));

			World->AddStat(*Gun, Stat_Durability, 50.0f);
			TestNoWarning(TEXT("With one in its Stats"), MakeComponent({ World->MakeStart(*Gun) }));
		});

		It("gets one for two weapons that start out with the same input", [this]()
		{
			UModularWeaponAction_Attack& Left = MakeAttack<UModularWeaponTrigger_Press, UModularWeaponDelivery_Trace>(TEXT("Left"));
			UModularWeaponAction_Attack& Right = MakeAttack<UModularWeaponTrigger_Press, UModularWeaponDelivery_Trace>(TEXT("Right"));
			TestNoWarning(TEXT("Without any input, such as an enemy's"), MakeComponent({ World->MakeStart(GetAsset(Left)), World->MakeStart(GetAsset(Right)) }));

			Left.InputTag = Input_Fire;
			Right.InputTag = Input_Fire;
			const FString Words = FString::Printf(TEXT("%s and %s both start out, so %s uses both"), *GetAsset(Left).GetName(), *GetAsset(Right).GetName(), *Left.InputTag.ToString());
			TestWarning(*Words, MakeComponent({ World->MakeStart(GetAsset(Left)), World->MakeStart(GetAsset(Right)) }));
			TestNoWarning(TEXT("One of them put away"), MakeComponent({ World->MakeStart(GetAsset(Left)), World->MakeStart(GetAsset(Right), false) }));

			Right.InputTag = Input_Aim;
			TestNoWarning(TEXT("With inputs of their own"), MakeComponent({ World->MakeStart(GetAsset(Left)), World->MakeStart(GetAsset(Right)) }));
		});

		It("gets one for a magazine that nothing can fill", [this]()
		{
			MakeWellMadeGun();
			Gun->Magazines[0].Ammo = FGameplayTag();
			UModularTestWeaponComponent& Component = MakeComponent({ World->MakeStart(*Gun) });
			TestNoWarning(TEXT("With Endless Spare Ammo"), Component);

			Component.bEndlessSpareAmmo = false;
			TestWarning(TEXT("has no Ammo"), Component);
		});

		It("is looked at with the actor that has it", [this]()
		{
			UModularTestWeaponComponent& Component = World->AddUser();
			TestNoWarning(TEXT("Without any"), *Component.GetOwner());
			Component.StartingWeapons.AddDefaulted();
			TestWarning(TEXT("Starting Weapon 0 is empty"), *Component.GetOwner());
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
