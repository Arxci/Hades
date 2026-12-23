#include "Parts/ModularWeaponDelivery.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Animation/AnimMontage.h"
#include "Misc/AutomationTest.h"
#include "UObject/UObjectGlobals.h"

#include "Actions/ModularWeaponAction.h"
#include "Animation/ModularWeaponNotifies.h"
#include "ModularSwingTestWorld.h"
#include "ModularValidationTest.h"
#include "ModularWeaponDefinition.h"
#include "ModularWeaponsSettings.h"
#include "Parts/ModularWeaponTrigger.h"

BEGIN_DEFINE_SPEC(FModularWeaponSwingValidationSpec, "ModularWeapons.SwingValidation", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FModularSwingTestWorld> World;

	/** The project's Weapon Channel is one that Unreal's characters block, and what it was again after each test. */
	TUniquePtr<TGuardValue<TEnumAsByte<ECollisionChannel>>> WeaponChannel;

	/** A knife with nothing wrong, and what it's made of. */
	UModularWeaponDefinition* Knife = nullptr;
	UModularWeaponAction_Attack* Attack = nullptr;
	UModularWeaponDelivery_Swing* Delivery = nullptr;

	/** Makes it anew. */
	void MakeWellMade();

	/** Gives it a montage in which the blade can hit from 0.2 to 0.5 seconds, and the attack goes off at a time. */
	void AddMontage(float WeaponMoment);
END_DEFINE_SPEC(FModularWeaponSwingValidationSpec)

void FModularWeaponSwingValidationSpec::MakeWellMade()
{
	Knife = &World->MakeKnife();
	Attack = CastChecked<UModularWeaponAction_Attack>(Knife->Actions[0]);
	Delivery = CastChecked<UModularWeaponDelivery_Swing>(Attack->Delivery);
}

void FModularWeaponSwingValidationSpec::AddMontage(float WeaponMoment)
{
	UAnimMontage& Montage = World->MakeSwingMontage(1.0f);
	World->AddNotifyState(Montage, UModularAnimNotifyState_WeaponSwing::StaticClass(), 0.2f, 0.5f);
	World->AddNotify(Montage, UModularAnimNotify_WeaponMoment::StaticClass(), WeaponMoment);
	Attack->Animation.UserMontage = &Montage;
}

void FModularWeaponSwingValidationSpec::Define()
{
	using namespace ModularValidationTest;

	BeforeEach([this]()
	{
		World = MakeUnique<FModularSwingTestWorld>(*this);
		WeaponChannel = MakeUnique<TGuardValue<TEnumAsByte<ECollisionChannel>>>(GetMutableDefault<UModularWeaponsSettings>()->WeaponChannel, ECC_Camera);
		MakeWellMade();
	});

	AfterEach([this]()
	{
		WeaponChannel.Reset();
		World.Reset();
	});

	Describe("An attack with a Swing", [this]()
	{
		It("has nothing wrong when it's well made, with a montage and without", [this]()
		{
			TestNothing(*this, TEXT("A knife with a Time"), *Knife);
			Attack->Animation.Time = 0.0f;
			Attack->Animation.UserMontage = &World->MakeSwingMontage(FModularSwingTestWorld::TimeBetweenSwings);
			TestNothing(*this, TEXT("A knife with a montage"), *Knife);
			AddMontage(0.3f);
			TestNothing(*this, TEXT("A knife with a montage that says when it can hit"), *Knife);
		});

		It("needs both of its sockets", [this]()
		{
			Delivery->StartSocket = NAME_None;
			TestOneThing(*this, TEXT("Warning"), TEXT("Its Start Socket or End Socket is empty"), *Knife);
			MakeWellMade();
			Delivery->EndSocket = NAME_None;
			TestOneThing(*this, TEXT("Warning"), TEXT("Its Start Socket or End Socket is empty"), *Knife);
		});

		It("needs time to swing in", [this]()
		{
			Attack->Animation.Time = 0.0f;
			TestOneThing(*this, TEXT("Warning"), TEXT("The attack's Animation has no User Montage and a Time of 0"), *Knife);
		});

		It("can't go off when nothing of the swing is left", [this]()
		{
			AddMontage(0.8f);
			TestOneThing(*this, TEXT("Warning"), TEXT("nothing of the swing is left after that"), *Knife);
		});

		It("needs enough Time Between Attacks to get through its swing", [this]()
		{
			// The swing is over after 0.5 seconds, and so is the Time Between Attacks.
			AddMontage(0.3f);
			Attack->Animation.Speed = 0.8f;
			TestOneThing(*this, TEXT("Warning"), TEXT("after 0.5 seconds, and this one's swing only ends after 0.625"), *Knife);
			Attack->Trigger->TimeBetweenAttacks = 0.625f;
			TestNothing(*this, TEXT("A slow knife with enough time"), *Knife);

			// It counts how fast the montage itself is, too.
			Attack->Animation.UserMontage.Get()->RateScale = 0.5f;
			TestOneThing(*this, TEXT("Warning"), TEXT("after 0.625 seconds, and this one's swing only ends after 1.25"), *Knife);

			MakeWellMade();
			Attack->Animation.Time = 0.8f;
			TestOneThing(*this, TEXT("Warning"), TEXT("after 0.5 seconds, and this one's swing only ends after 0.8"), *Knife);
			Attack->Trigger = nullptr;
			TestOneThing(*this, TEXT("Warning"), TEXT("Trigger"), *Knife);
		});

		It("needs a Weapon Channel that characters block", [this]()
		{
			GetMutableDefault<UModularWeaponsSettings>()->WeaponChannel = ECC_Visibility;
			TestOneThing(*this, TEXT("Warning"), TEXT("let Visibility through, the project's Weapon Channel"), *Knife);
		});

		It("can't do something only to its user", [this]()
		{
			Attack->HitEffects.AddDefaulted_GetRef().Amount = 5.0f;
			Attack->HitEffects[1].Who = EModularHitWho::User;
			TestOneThing(*this, TEXT("Warning"), TEXT("Hit Effect 1 is only for the user"), *Knife);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
