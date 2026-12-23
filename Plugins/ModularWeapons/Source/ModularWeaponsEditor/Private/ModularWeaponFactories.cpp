#include "ModularWeaponFactories.h"

#include "AssetToolsModule.h"
#include "IAssetTools.h"

#include "Actions/ModularWeaponAction.h"
#include "ModularWeaponDefinition.h"
#include "ModularWeaponsTags.h"
#include "Parts/ModularWeaponCost.h"
#include "Parts/ModularWeaponDelivery.h"
#include "Parts/ModularWeaponRecoil.h"
#include "Parts/ModularWeaponTrigger.h"

#define LOCTEXT_NAMESPACE "ModularWeaponFactories"

namespace
{
	/** A tag of the project, or an empty one when it has none with that name. */
	FGameplayTag FindTag(const TCHAR* Name)
	{
		return FGameplayTag::RequestGameplayTag(Name, false);
	}

	/** Value times a stat of the project, or a plain number when it has no stat with that name. */
	FModularNumber MakeNumber(float Value, const TCHAR* Stat, float WithoutStat)
	{
		FModularNumber Number;
		Number.Stat = FindTag(Stat);
		Number.Value = Number.Stat.IsValid() ? Value : WithoutStat;
		return Number;
	}

	/** What the details panel makes when a part is picked there. */
	template<typename PartType>
	PartType* NewPart(UObject& Outer)
	{
		return NewObject<PartType>(&Outer, NAME_None, Outer.GetMaskedFlags(RF_PropagateToSubObjects));
	}

	template<typename ActionType>
	ActionType& AddAction(UModularWeaponDefinition& Weapon, const FGameplayTag& Tag, const TCHAR* Input)
	{
		ActionType* Action = NewPart<ActionType>(Weapon);
		Action->Tag = Tag;
		Action->InputTag = FindTag(Input);
		Weapon.Actions.Add(Action);
		return *Action;
	}

	/** An attack that does Amount times the weapon's damage. */
	template<typename TriggerType, typename DeliveryType>
	UModularWeaponAction_Attack& AddAttack(UModularWeaponDefinition& Weapon, float TimeBetweenAttacks, float Amount = 1.0f)
	{
		UModularWeaponAction_Attack& Attack = AddAction<UModularWeaponAction_Attack>(Weapon, ModularWeaponsTags::Weapon_Action_Attack, TEXT("Input.Fire"));
		Attack.Trigger = NewPart<TriggerType>(Attack);
		Attack.Trigger->TimeBetweenAttacks = TimeBetweenAttacks;
		Attack.Delivery = NewPart<DeliveryType>(Attack);

		FModularWeaponHitEffect& HitEffect = Attack.HitEffects.AddDefaulted_GetRef();
		const FModularNumber Damage = MakeNumber(Amount, TEXT("Item.Stat.Damage"), Amount * 20.0f);
		HitEffect.Amount = Damage.Value;
		HitEffect.AmountStat = Damage.Stat;
		return Attack;
	}

	void SetSpread(UModularWeaponAction_Attack& Attack, float Angle, float WhileAiming)
	{
		Attack.Spread.Angle = Angle;
		FModularTagMultiplier& Aiming = Attack.Spread.Multipliers.AddDefaulted_GetRef();
		Aiming.Tag = ModularWeaponsTags::Weapon_Action_Aim;
		Aiming.Multiplier = WhileAiming;
	}

	/** What a gun has besides its attack: a magazine that the attack empties and a reload fills, aiming, and a moment to draw it. */
	UModularWeaponAction_Reload& SetUpGun(UModularWeaponDefinition& Weapon, UModularWeaponAction_Attack& Attack, float MagazineSize)
	{
		FModularWeaponMagazine& Magazine = Weapon.Magazines.AddDefaulted_GetRef();
		Magazine.Rounds = FindTag(TEXT("Item.Stat.Rounds"));
		Magazine.Size = MakeNumber(1.0f, TEXT("Item.Stat.Capacity"), MagazineSize);
		Attack.Costs.Add(NewPart<UModularWeaponCost_Ammo>(Attack));
		Attack.Recoil = NewPart<UModularWeaponRecoil_ViewKick>(Attack);

		UModularWeaponAction_Reload& Reload = AddAction<UModularWeaponAction_Reload>(Weapon, ModularWeaponsTags::Weapon_Action_Reload, TEXT("Input.Reload"));
		AddAction<UModularWeaponAction_Aim>(Weapon, ModularWeaponsTags::Weapon_Action_Aim, TEXT("Input.Aim"));
		Weapon.Draw.Time = 0.4f;
		Weapon.PutAway.Time = 0.3f;
		return Reload;
	}
}

UModularWeaponFactory::UModularWeaponFactory()
{
	SupportedClass = UModularWeaponDefinition::StaticClass();
	bCreateNew = true;
	bEditAfterNew = true;
}

UObject* UModularWeaponFactory::FactoryCreateNew(UClass* InClass, UObject* InParent, FName InName, EObjectFlags Flags, UObject* Context, FFeedbackContext* Warn)
{
	UModularWeaponDefinition* Weapon = NewObject<UModularWeaponDefinition>(InParent, InClass, InName, Flags);
	SetUp(*Weapon);
	return Weapon;
}

uint32 UModularWeaponFactory::GetMenuCategories() const
{
	// Registering again returns the category registered the first time.
	IAssetTools& AssetTools = FModuleManager::LoadModuleChecked<FAssetToolsModule>("AssetTools").Get();
	return AssetTools.RegisterAdvancedAssetCategory(TEXT("Weapons"), LOCTEXT("WeaponsCategory", "Weapons"));
}

UModularWeaponFactory_Gun::UModularWeaponFactory_Gun()
{
	DisplayName = LOCTEXT("Gun", "Gun");
	ToolTip = LOCTEXT("GunToolTip", "A gun that fires once for each press: a magazine, a reload and aiming. Pick another Trigger for a rifle that fires while it's held, or in bursts.");
}

void UModularWeaponFactory_Gun::SetUp(UModularWeaponDefinition& Weapon) const
{
	UModularWeaponAction_Attack& Attack = AddAttack<UModularWeaponTrigger_Press, UModularWeaponDelivery_Trace>(Weapon, 0.2f);
	SetSpread(Attack, 1.5f, 0.3f);
	SetUpGun(Weapon, Attack, 12.0f).Animation.Time = 2.0f;
}

UModularWeaponFactory_Shotgun::UModularWeaponFactory_Shotgun()
{
	DisplayName = LOCTEXT("Shotgun", "Shotgun");
	ToolTip = LOCTEXT("ShotgunToolTip", "Eight pellets a shot, and a reload that puts in one shell at a time until an attack stops it.");
}

void UModularWeaponFactory_Shotgun::SetUp(UModularWeaponDefinition& Weapon) const
{
	constexpr float Pellets = 8.0f;
	UModularWeaponAction_Attack& Attack = AddAttack<UModularWeaponTrigger_Press, UModularWeaponDelivery_Trace>(Weapon, 0.9f, 1.0f / Pellets);
	SetSpread(Attack, 4.0f, 0.7f);
	UModularWeaponDelivery_Trace* Trace = CastChecked<UModularWeaponDelivery_Trace>(Attack.Delivery);
	Trace->Rays = Pellets;
	Trace->Range = 2500.0f;

	UModularWeaponAction_Reload& Reload = SetUpGun(Weapon, Attack, 6.0f);
	Reload.Style = EModularReloadStyle::OneAtATime;
	Reload.bAttackStopsIt = true;
	Reload.Animation.Time = 0.6f;
}

UModularWeaponFactory_Bow::UModularWeaponFactory_Bow()
{
	DisplayName = LOCTEXT("Bow", "Bow");
	ToolTip = LOCTEXT("BowToolTip", "Charges while it's held, and launches a projectile when it's let go. Its ammo has no magazine.");
}

void UModularWeaponFactory_Bow::SetUp(UModularWeaponDefinition& Weapon) const
{
	UModularWeaponAction_Attack& Attack = AddAttack<UModularWeaponTrigger_Charge, UModularWeaponDelivery_Projectile>(Weapon, 0.4f);
	UModularWeaponCost_Ammo* Ammo = NewPart<UModularWeaponCost_Ammo>(Attack);
	Ammo->From = EModularAmmoSource::SpareAmmo;
	Attack.Costs.Add(Ammo);
	UModularWeaponDelivery_Projectile* Projectile = CastChecked<UModularWeaponDelivery_Projectile>(Attack.Delivery);
	Projectile->Speed = 4000.0f;
	Projectile->bChargeChangesSpeed = true;
	Attack.Noise.Loudness = 0.2f;

	AddAction<UModularWeaponAction_Aim>(Weapon, ModularWeaponsTags::Weapon_Action_Aim, TEXT("Input.Aim"));
}

UModularWeaponFactory_Melee::UModularWeaponFactory_Melee()
{
	DisplayName = LOCTEXT("Melee", "Melee Weapon");
	ToolTip = LOCTEXT("MeleeToolTip", "A blade or a club: it checks between two sockets as it swings, and can wear down with each hit.");
}

void UModularWeaponFactory_Melee::SetUp(UModularWeaponDefinition& Weapon) const
{
	UModularWeaponAction_Attack& Attack = AddAttack<UModularWeaponTrigger_Press, UModularWeaponDelivery_Swing>(Weapon, 0.6f);
	Attack.Animation.Time = 0.4f;
	Attack.Noise.Loudness = 0.3f;

	// Only for a project where weapons wear down.
	const FGameplayTag Durability = FindTag(TEXT("Item.Stat.Durability"));
	if (Durability.IsValid())
	{
		UModularWeaponCost_WeaponValue* Wear = NewPart<UModularWeaponCost_WeaponValue>(Attack);
		Wear->Value = Durability;
		Wear->PaidFor = EModularValueCostTime::EachHit;
		Attack.Costs.Add(Wear);
	}
}

UModularWeaponFactory_Thrown::UModularWeaponFactory_Thrown()
{
	DisplayName = LOCTEXT("Thrown", "Thrown Weapon");
	ToolTip = LOCTEXT("ThrownToolTip", "A grenade or a throwing knife: it launches itself as a projectile, and is used up.");
}

void UModularWeaponFactory_Thrown::SetUp(UModularWeaponDefinition& Weapon) const
{
	UModularWeaponAction_Attack& Attack = AddAttack<UModularWeaponTrigger_Press, UModularWeaponDelivery_Projectile>(Weapon, 0.8f);
	Attack.Costs.Add(NewPart<UModularWeaponCost_UseUp>(Attack));
	UModularWeaponDelivery_Projectile* Projectile = CastChecked<UModularWeaponDelivery_Projectile>(Attack.Delivery);
	Projectile->Speed = 1200.0f;
	Projectile->UpwardAngle = 10.0f;
	Attack.Noise.Loudness = 0.1f;
}

UModularWeaponFactory_Empty::UModularWeaponFactory_Empty()
{
	DisplayName = LOCTEXT("Empty", "Empty Weapon");
	ToolTip = LOCTEXT("EmptyToolTip", "A weapon without any actions yet.");
}

#undef LOCTEXT_NAMESPACE
