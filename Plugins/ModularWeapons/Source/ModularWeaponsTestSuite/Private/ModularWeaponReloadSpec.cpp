#include "Actions/ModularWeaponAction.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
#include "Animation/AnimComposite.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Misc/AutomationTest.h"

#include "ModularWeapon.h"
#include "ModularWeaponActionTestTypes.h"
#include "ModularWeaponAnimationTestWorld.h"
#include "ModularWeaponAttackTestTypes.h"
#include "ModularWeaponDefinition.h"
#include "ModularWeaponPartTestTypes.h"
#include "ModularWeaponsTags.h"

BEGIN_DEFINE_SPEC(FModularWeaponReloadSpec, "ModularWeapons.Reload", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FModularWeaponAnimationTestWorld> World;

	/** Makes a weapon asset with a magazine, an attack that the input Fire starts and that costs a round, and a reload. */
	template <typename TTrigger = UModularWeaponTrigger_Press, typename TReload = UModularWeaponAction_Reload>
	UModularWeaponDefinition& MakeGun(float MagazineSize, FName Name = TEXT("Rifle"))
	{
		UModularWeaponDefinition& Gun = World->MakeGun(Name, MagazineSize);
		UModularWeaponAction_Attack& Attack = World->AddAction<UModularWeaponAction_Attack>(Gun);
		Attack.InputTag = ModularWeaponTestTags::Input_Fire;
		Attack.Trigger = &World->MakePart<TTrigger>(Attack);
		Attack.Trigger->TimeBetweenAttacks = 0.1f;
		Attack.Costs.Add(&World->MakePart<UModularWeaponCost_Ammo>(Attack));
		World->AddAction<TReload>(Gun).InputTag = ModularWeaponTestTags::Input_Reload;
		return Gun;
	}

	/** The attack and the reload of a weapon asset, to set them up. */
	static UModularWeaponAction_Attack& AttackOf(UModularWeaponDefinition& Gun);
	static UModularWeaponAction_Reload& ReloadOf(UModularWeaponDefinition& Gun);

	/** The reload of one of someone's weapons. */
	UModularWeaponAction_Reload& GetReload(const UModularWeaponComponent& User, int32 WeaponIndex = 0);

	/** The rounds in one of someone's weapons. */
	float CountRounds(const UModularWeaponComponent& User, int32 WeaponIndex = 0);
	void SetRounds(const UModularWeaponComponent& User, float Count, int32 WeaponIndex = 0);

	/** Leaves someone with only this many rounds besides those loaded. */
	static void SetSpareRounds(UModularTestWeaponComponent& User, int32 Count);

	/** Makes a montage to load round by round, with Weapon Moments at these times. Its Loop goes from 0.2 to 0.5 seconds, and its End to 0.7. */
	UAnimMontage& MakeRoundsMontage(const TArray<float>& Moments = {});

	/** A Motion that takes a weapon down by 10 centimeters in a tenth of a second, and maybe back up in the next one. */
	static FModularWeaponMotion MakeDip(bool bComesBack);

	/** Tests how far someone's weapon is above them. */
	void TestHeight(const TCHAR* When, const UModularWeaponComponent& User, double Expected);

	static void Tap(const UModularWeaponComponent& User);
END_DEFINE_SPEC(FModularWeaponReloadSpec)

UModularWeaponAction_Attack& FModularWeaponReloadSpec::AttackOf(UModularWeaponDefinition& Gun)
{
	return *CastChecked<UModularWeaponAction_Attack>(Gun.Actions[0]);
}

UModularWeaponAction_Reload& FModularWeaponReloadSpec::ReloadOf(UModularWeaponDefinition& Gun)
{
	return *CastChecked<UModularWeaponAction_Reload>(Gun.Actions[1]);
}

UModularWeaponAction_Reload& FModularWeaponReloadSpec::GetReload(const UModularWeaponComponent& User, int32 WeaponIndex)
{
	return *CastChecked<UModularWeaponAction_Reload>(World->GetWeapon(User, WeaponIndex).GetActions()[1]);
}

float FModularWeaponReloadSpec::CountRounds(const UModularWeaponComponent& User, int32 WeaponIndex)
{
	return World->GetWeapon(User, WeaponIndex).GetWeaponValue(ModularWeaponTestTags::Rounds);
}

void FModularWeaponReloadSpec::SetRounds(const UModularWeaponComponent& User, float Count, int32 WeaponIndex)
{
	World->GetWeapon(User, WeaponIndex).SetWeaponValue(ModularWeaponTestTags::Rounds, Count);
}

void FModularWeaponReloadSpec::SetSpareRounds(UModularTestWeaponComponent& User, int32 Count)
{
	User.bEndlessSpareAmmo = false;
	User.SpareAmmo = { { ModularWeaponTestTags::Ammo_Bullet, Count } };
}

UAnimMontage& FModularWeaponReloadSpec::MakeRoundsMontage(const TArray<float>& Moments)
{
	UAnimMontage& Montage = World->MakeMontage(0.7f, Moments);
	Montage.CompositeSections.Reset();
	Montage.AddAnimCompositeSection(TEXT("Start"), 0.0f);
	Montage.AddAnimCompositeSection(TEXT("Loop"), 0.2f);
	Montage.AddAnimCompositeSection(TEXT("End"), 0.5f);
	return Montage;
}

FModularWeaponMotion FModularWeaponReloadSpec::MakeDip(bool bComesBack)
{
	FModularWeaponMotion Dip;
	Dip.ReturnTime = 0.1f;
	FModularWeaponTimedPose& Down = Dip.Poses.AddDefaulted_GetRef();
	Down.Time = 0.1f;
	Down.Move.Z = -10.0;
	if (bComesBack)
	{
		Dip.Poses.AddDefaulted_GetRef().Time = 0.2f;
	}
	return Dip;
}

void FModularWeaponReloadSpec::TestHeight(const TCHAR* When, const UModularWeaponComponent& User, double Expected)
{
	const TArray<AActor*> Looks = World->GetLooks(User);
	TestEqual(When, Looks.Num() == 1 ? Looks[0]->GetActorLocation().Z : UE_BIG_NUMBER, Expected, 0.01);
}

void FModularWeaponReloadSpec::Tap(const UModularWeaponComponent& User)
{
	ModularWeaponTestInput::Press(User, ModularWeaponTestTags::Input_Fire);
	ModularWeaponTestInput::Release(User, ModularWeaponTestTags::Input_Fire);
}

void FModularWeaponReloadSpec::Define()
{
	using namespace ModularWeaponsTags;
	using namespace ModularWeaponTestTags;
	using namespace ModularWeaponTestInput;

	BeforeEach([this]()
	{
		World = MakeUnique<FModularWeaponAnimationTestWorld>(*this);
	});

	AfterEach([this]()
	{
		World.Reset();
	});

	Describe("What a reload can load", [this]()
	{
		It("is what's missing, as far as the user has rounds for it", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeGun(10.0f)) });
			const UModularWeaponAction_Reload& Reload = GetReload(Hero);
			const auto Check = [this, &Reload](const TCHAR* When, int32 Count)
			{
				TestEqual(FString(When) + TEXT(", rounds to load"), Reload.CountRoundsToLoad(), Count);
				TestEqual(FString(When) + TEXT(", it can start"), Reload.CanStart(), Count > 0);
			};

			Check(TEXT("Full"), 0);
			SetRounds(Hero, 3.0f);
			Check(TEXT("With 3 of 10, and no end of spare ones"), 7);
			SetSpareRounds(Hero, 4);
			Check(TEXT("With 4 spare ones"), 4);
			SetSpareRounds(Hero, 0);
			Check(TEXT("Without a spare one"), 0);
			SetSpareRounds(Hero, 100);
			SetRounds(Hero, 12.0f);
			Check(TEXT("With more than fit, such as after a smaller magazine"), 0);
		});

		It("goes into the magazine it names, or else into the first one", [this]()
		{
			for (const FGameplayTag& Name : { FGameplayTag(), Rounds, Rounds_Shells, Stat_Damage })
			{
				UModularWeaponDefinition& Rifle = MakeGun(10.0f);
				World->AddMagazine(Rifle, Rounds_Shells, 4.0f, Ammo_Shell);
				ReloadOf(Rifle).Magazine = Name;
				UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
				World->GetWeapon(Hero).SetWeaponValue(Rounds, 0.0f);
				World->GetWeapon(Hero).SetWeaponValue(Rounds_Shells, 0.0f);

				const FModularWeaponMagazine* Magazine = GetReload(Hero).FindMagazine();
				const FString Who = FString::Printf(TEXT("With %s"), *Name.ToString());
				TestEqual(Who + TEXT(", the magazine"), Magazine ? Magazine->Rounds : FGameplayTag(), Name == Stat_Damage ? FGameplayTag() : Name == Rounds_Shells ? Rounds_Shells : Rounds);
				TestEqual(Who + TEXT(", rounds to load"), GetReload(Hero).CountRoundsToLoad(), Name == Stat_Damage ? 0 : Name == Rounds_Shells ? 4 : 10);
			}
		});

		It("is nothing for a weapon without a magazine", [this]()
		{
			UModularWeaponDefinition& Knife = World->MakeWeapon(TEXT("Knife"));
			World->AddAction<UModularWeaponAction_Reload>(Knife);
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Knife) });
			const UModularWeaponAction_Reload& Reload = *CastChecked<UModularWeaponAction_Reload>(World->GetWeapon(Hero).GetActions()[0]);

			TestNull(TEXT("Its magazine"), Reload.FindMagazine());
			TestFalse(TEXT("It can start"), Reload.CanStart());
			TestFalse(TEXT("That of the asset itself can start"), CastChecked<UModularWeaponAction_Reload>(Knife.Actions[0])->CanStart());
		});

		It("is nothing for a magazine without a name for its rounds, as those would be lost", [this]()
		{
			for (const FGameplayTag& Name : { Rounds, FGameplayTag() })
			{
				UModularWeaponDefinition& Rifle = MakeGun(10.0f);
				Rifle.Magazines[0].Rounds = Name;
				ReloadOf(Rifle).Animation.Time = 0.2f;
				UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
				SetRounds(Hero, 0.0f);
				SetSpareRounds(Hero, 25);

				const FString Who = Name.IsValid() ? TEXT("With a name") : TEXT("Without one");
				TestEqual(Who + TEXT(", it starts"), Hero.StartAction(Weapon_Action_Reload), Name.IsValid());
				World->TickFor(0.3);
				TestEqual(Who + TEXT(", rounds besides"), Hero.GetSpareRounds(), Name.IsValid() ? 15 : 25);
			}
		});
	});

	Describe("All At Once", [this]()
	{
		It("puts in what's missing at the Weapon Moment, or else at the end", [this]()
		{
			struct FCase
			{
				const TCHAR* Name;
				UAnimMontage* Montage;
				double When;
			};
			for (const FCase& Case : { FCase{ TEXT("With a Weapon Moment"), &World->MakeMontage(1.0f, { 0.5f }), 0.5 }, FCase{ TEXT("With a montage without one"), &World->MakeMontage(1.0f), 1.0 }, FCase{ TEXT("With a Time alone"), nullptr, 0.8 } })
			{
				UModularWeaponDefinition& Rifle = MakeGun(10.0f);
				ReloadOf(Rifle).Animation.UserMontage = Case.Montage;
				ReloadOf(Rifle).Animation.Time = 0.8f;
				UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(Rifle) });
				SetRounds(Hero, 3.0f);
				Hero.TakeEvents();

				Press(Hero, Input_Reload);
				World->TickFor(Case.When - 0.1);
				TestEqual(FString(Case.Name) + TEXT(", before that"), CountRounds(Hero), 3.0f);
				World->TickFor(0.2);
				TestEqual(FString(Case.Name) + TEXT(", after it"), CountRounds(Hero), 10.0f);
				World->TickFor(0.6);
				TestEqual(FString(Case.Name) + TEXT(", what happened"), Hero.TakeEvents(), TEXT("Rifle Reload started, Rifle Reload ended"));
			}
		});

		It("takes them out of what the user has besides", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeGun(10.0f);
			ReloadOf(Rifle).Animation.Time = 0.2f;
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
			SetRounds(Hero, 3.0f);
			SetSpareRounds(Hero, 11);

			Hero.StartAction(Weapon_Action_Reload);
			World->TickFor(0.3);
			TestEqual(TEXT("Rounds in it"), CountRounds(Hero), 10.0f);
			TestEqual(TEXT("Rounds besides"), Hero.GetSpareRounds(), 4);
			SetRounds(Hero, 0.0f);
			Hero.StartAction(Weapon_Action_Reload);
			World->TickFor(0.3);
			TestEqual(TEXT("Rounds in it, with too few besides"), CountRounds(Hero), 4.0f);
			TestEqual(TEXT("Rounds besides after that"), Hero.GetSpareRounds(), 0);
			TestFalse(TEXT("It starts once more"), Hero.CanStartAction(Weapon_Action_Reload) || Hero.StartAction(Weapon_Action_Reload));
		});

		It("puts nothing in when it's cut short before that, and leaves in what went in before it was", [this]()
		{
			for (const double When : { 0.4, 0.6 })
			{
				UModularWeaponDefinition& Rifle = MakeGun(10.0f);
				ReloadOf(Rifle).Animation.UserMontage = &World->MakeMontage(1.0f, { 0.5f });
				UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(Rifle) });
				SetRounds(Hero, 3.0f);

				Hero.StartAction(Weapon_Action_Reload);
				World->TickFor(When);
				TestTrue(TEXT("It was running"), Hero.CancelAction(Weapon_Action_Reload));
				World->TickFor(1.0);

				TestEqual(FString::Printf(TEXT("After %.1f of 0.5 seconds"), When), CountRounds(Hero), When < 0.5 ? 3.0f : 10.0f);
			}
		});

		It("is cut short as well when something else plays on the user", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeGun(10.0f);
			ReloadOf(Rifle).Animation.UserMontage = &World->MakeMontage(1.0f, { 0.5f });
			UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(Rifle) });
			SetRounds(Hero, 3.0f);
			Hero.TakeEvents();

			Hero.StartAction(Weapon_Action_Reload);
			World->TickFor(0.2);
			Hero.FindUserMesh()->GetAnimInstance()->Montage_Play(&World->MakeMontage(1.0f));
			World->TickFor(1.0);

			TestEqual(TEXT("What happened"), Hero.TakeEvents(), TEXT("Rifle Reload started, Rifle Reload interrupted"));
			TestEqual(TEXT("Rounds"), CountRounds(Hero), 3.0f);
		});
	});

	Describe("One At A Time", [this]()
	{
		It("puts a round in after each Time without a montage, until it's full or none are left", [this]()
		{
			for (const int32 SpareRounds : { 100, 2 })
			{
				UModularWeaponDefinition& Rifle = MakeGun(10.0f);
				ReloadOf(Rifle).Style = EModularReloadStyle::OneAtATime;
				ReloadOf(Rifle).Animation.Time = 0.2f;
				UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
				SetRounds(Hero, 7.0f);
				SetSpareRounds(Hero, SpareRounds);
				const FString Who = FString::Printf(TEXT("With %d besides"), SpareRounds);

				Hero.StartAction(Weapon_Action_Reload);
				World->TickFor(0.15);
				TestEqual(Who + TEXT(", at 0.15 seconds"), CountRounds(Hero), 7.0f);
				World->TickFor(0.1);
				TestEqual(Who + TEXT(", at 0.25 seconds"), CountRounds(Hero), 8.0f);
				World->TickFor(0.2);
				TestEqual(Who + TEXT(", at 0.45 seconds"), CountRounds(Hero), 9.0f);
				TestEqual(Who + TEXT(", at 0.45 seconds, it runs"), GetReload(Hero).IsRunning(), SpareRounds > 2);
				World->TickFor(0.2);
				TestEqual(Who + TEXT(", at 0.65 seconds"), CountRounds(Hero), SpareRounds > 2 ? 10.0f : 9.0f);
				TestFalse(Who + TEXT(", at 0.65 seconds, it runs"), GetReload(Hero).IsRunning());
			}
		});

		It("plays the Loop of its montage once for each round, with a Weapon Moment in it or without one", [this]()
		{
			for (const bool bHasMoment : { true, false })
			{
				UModularWeaponDefinition& Rifle = MakeGun(10.0f);
				ReloadOf(Rifle).Style = EModularReloadStyle::OneAtATime;
				ReloadOf(Rifle).Animation.UserMontage = &MakeRoundsMontage(bHasMoment ? TArray<float>({ 0.3f }) : TArray<float>());
				UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(Rifle) });
				SetRounds(Hero, 7.0f);
				const FString Who = bHasMoment ? TEXT("With one") : TEXT("Without one");
				Hero.TakeEvents();

				// The first round goes in at 0.3 seconds, or at 0.5 at the end of its Loop. The End begins at 1.1 seconds.
				Hero.StartAction(Weapon_Action_Reload);
				World->TickFor(bHasMoment ? 0.2 : 0.4);
				TestEqual(Who + TEXT(", before the first round"), CountRounds(Hero), 7.0f);
				World->TickFor(0.2);
				TestEqual(Who + TEXT(", after it"), CountRounds(Hero), 8.0f);
				World->TickFor(0.3);
				TestEqual(Who + TEXT(", after the second one"), CountRounds(Hero), 9.0f);
				World->TickFor(0.3);
				TestEqual(Who + TEXT(", after the third one"), CountRounds(Hero), 10.0f);
				TestTrue(Who + TEXT(", its End plays, or is about to"), GetReload(Hero).IsRunning());
				World->TickFor(0.5);
				TestEqual(Who + TEXT(", what happened"), Hero.TakeEvents(), TEXT("Rifle Reload started, Rifle Reload ended"));
				TestEqual(Who + TEXT(", in the end"), CountRounds(Hero), 10.0f);
			}
		});

		It("puts in a round at each Weapon Moment in the Loop, and at none before it", [this]()
		{
			struct FCase
			{
				const TCHAR* Name;
				TArray<float> Moments;
				float RoundsAfterOneLoop;
			};
			for (const FCase& Case : { FCase{ TEXT("Two in the Loop"), { 0.3f, 0.4f }, 9.0f }, FCase{ TEXT("One in the Start and one in the Loop"), { 0.1f, 0.3f }, 8.0f }, FCase{ TEXT("One in the Start alone"), { 0.1f }, 8.0f } })
			{
				UModularWeaponDefinition& Rifle = MakeGun(10.0f);
				ReloadOf(Rifle).Style = EModularReloadStyle::OneAtATime;
				ReloadOf(Rifle).Animation.UserMontage = &MakeRoundsMontage(Case.Moments);
				UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(Rifle) });
				SetRounds(Hero, 7.0f);
				const FString Who = Case.Name;

				Hero.StartAction(Weapon_Action_Reload);
				World->TickFor(0.25);
				TestEqual(Who + TEXT(", after the Start"), CountRounds(Hero), 7.0f);
				World->TickFor(0.3);
				TestEqual(Who + TEXT(", after the first Loop"), CountRounds(Hero), Case.RoundsAfterOneLoop);
				World->TickFor(1.0);
				TestEqual(Who + TEXT(", in the end"), CountRounds(Hero), 10.0f);
				TestFalse(Who + TEXT(", in the end, it runs"), GetReload(Hero).IsRunning());
			}
		});

		It("begins with the Start of its montage, wherever that is", [this]()
		{
			// Its Loop takes the first 0.3 seconds of the montage, then comes its End, and its Start takes the last 0.2.
			UAnimMontage& Montage = World->MakeMontage(0.7f, { 0.1f });
			Montage.CompositeSections.Reset();
			Montage.AddAnimCompositeSection(TEXT("Loop"), 0.0f);
			Montage.AddAnimCompositeSection(TEXT("End"), 0.3f);
			Montage.AddAnimCompositeSection(TEXT("Start"), 0.5f);
			UModularWeaponDefinition& Rifle = MakeGun(10.0f);
			ReloadOf(Rifle).Style = EModularReloadStyle::OneAtATime;
			ReloadOf(Rifle).Animation.UserMontage = &Montage;
			UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(Rifle) });
			SetRounds(Hero, 8.0f);

			Hero.StartAction(Weapon_Action_Reload);
			World->TickFor(0.25);
			TestEqual(TEXT("Rounds after the Start"), CountRounds(Hero), 8.0f);
			World->TickFor(0.1);
			TestEqual(TEXT("Rounds in the first Loop"), CountRounds(Hero), 9.0f);
			World->TickFor(0.8);
			TestEqual(TEXT("Rounds in the end"), CountRounds(Hero), 10.0f);
			TestFalse(TEXT("It runs in the end"), GetReload(Hero).IsRunning());
		});

		It("leaves a round that turns up during the End for the next reload", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeGun(10.0f);
			ReloadOf(Rifle).Style = EModularReloadStyle::OneAtATime;
			ReloadOf(Rifle).Animation.UserMontage = &MakeRoundsMontage({ 0.3f, 0.6f });
			UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(Rifle) });
			SetRounds(Hero, 7.0f);
			SetSpareRounds(Hero, 1);

			// The End begins at 0.5 seconds, and has a Weapon Moment at 0.6.
			Hero.StartAction(Weapon_Action_Reload);
			World->TickFor(0.55);
			SetSpareRounds(Hero, 1);
			World->TickFor(0.3);
			TestFalse(TEXT("It runs after the End"), GetReload(Hero).IsRunning());
			TestEqual(TEXT("Rounds after the End"), CountRounds(Hero), 8.0f);
			Hero.StartAction(Weapon_Action_Reload);
			World->TickFor(0.35);
			TestEqual(TEXT("Rounds in the next reload"), CountRounds(Hero), 9.0f);
		});

		It("plays the End when it's finished before that, and puts nothing more in", [this]()
		{
			for (const double When : { 0.25, 0.35 })
			{
				// Unreal's own 0.25 seconds are longer than its End, which would then blend out from its first frame on.
				UAnimMontage& Montage = MakeRoundsMontage({ 0.3f });
				Montage.BlendOut.SetBlendTime(0.05f);
				UModularWeaponDefinition& Rifle = MakeGun(10.0f);
				ReloadOf(Rifle).Style = EModularReloadStyle::OneAtATime;
				ReloadOf(Rifle).Animation.UserMontage = &Montage;
				UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(Rifle) });
				SetRounds(Hero, 4.0f);
				const FString Who = FString::Printf(TEXT("Finished after %.2f seconds"), When);

				// A Loop whose round is in plays to its end first.
				Hero.StartAction(Weapon_Action_Reload);
				World->TickFor(When);
				GetReload(Hero).Finish();
				World->TickFor(0.1);
				TestTrue(Who + TEXT(", its montage plays on"), World->IsPlaying(Hero, Montage));
				TestEqual(Who + TEXT(", where it is"), Hero.FindUserMesh()->GetAnimInstance()->Montage_GetCurrentSection(&Montage), FName(When < 0.3 ? TEXT("End") : TEXT("Loop")));
				World->TickFor(0.5);
				TestFalse(Who + TEXT(", its montage plays in the end"), World->IsPlaying(Hero, Montage));
				TestEqual(Who + TEXT(", its rounds"), CountRounds(Hero), When < 0.3 ? 4.0f : 5.0f);
			}
		});

		It("goes to the End of its montage as soon as there's nothing left to put in", [this]()
		{
			for (const bool bRunsOut : { true, false })
			{
				UModularWeaponDefinition& Rifle = MakeGun(10.0f);
				ReloadOf(Rifle).Style = EModularReloadStyle::OneAtATime;
				ReloadOf(Rifle).Animation.UserMontage = &MakeRoundsMontage({ 0.4f });
				UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(Rifle) });
				SetRounds(Hero, 7.0f);
				SetSpareRounds(Hero, 100);
				const FString Who = bRunsOut ? TEXT("When someone takes the rest") : TEXT("Otherwise");

				// In the middle of its first Loop, before the round goes in.
				Hero.StartAction(Weapon_Action_Reload);
				World->TickFor(0.3);
				if (bRunsOut)
				{
					SetSpareRounds(Hero, 0);
				}
				World->TickFor(0.35);
				TestEqual(Who + TEXT(", it runs"), GetReload(Hero).IsRunning(), !bRunsOut);
				TestEqual(Who + TEXT(", its rounds"), CountRounds(Hero), bRunsOut ? 7.0f : 8.0f);
			}
		});

		It("leaves in each round that went in before it was cut short", [this]()
		{
			for (const bool bHasMontage : { true, false })
			{
				for (int32 Count = 0; Count <= 3; ++Count)
				{
					UModularWeaponDefinition& Rifle = MakeGun(10.0f);
					ReloadOf(Rifle).Style = EModularReloadStyle::OneAtATime;
					ReloadOf(Rifle).Animation.Time = 0.3f;
					if (bHasMontage)
					{
						ReloadOf(Rifle).Animation.UserMontage = &MakeRoundsMontage({ 0.3f });
					}
					UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(Rifle) });
					SetRounds(Hero, 4.0f);

					Hero.StartAction(Weapon_Action_Reload);
					World->TickFor(0.15 + 0.3 * Count);
					Hero.CancelAction(Weapon_Action_Reload);
					World->TickFor(1.0);

					TestEqual(FString::Printf(TEXT("%s, after %d"), bHasMontage ? TEXT("With a montage") : TEXT("Without one"), Count), CountRounds(Hero), 4.0f + Count);
				}
			}
		});

		It("puts in a single round with a montage without those sections, which plays once", [this]()
		{
			for (const bool bHasMoment : { true, false })
			{
				UModularWeaponDefinition& Rifle = MakeGun(10.0f);
				ReloadOf(Rifle).Style = EModularReloadStyle::OneAtATime;
				ReloadOf(Rifle).Animation.UserMontage = &World->MakeMontage(1.0f, bHasMoment ? TArray<float>({ 0.5f }) : TArray<float>());
				UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(Rifle) });
				SetRounds(Hero, 7.0f);
				Hero.TakeEvents();

				Hero.StartAction(Weapon_Action_Reload);
				World->TickFor(2.0);

				TestEqual(TEXT("What happened"), Hero.TakeEvents(), TEXT("Rifle Reload started, Rifle Reload ended"));
				TestEqual(bHasMoment ? TEXT("With a Weapon Moment") : TEXT("Without one"), CountRounds(Hero), 8.0f);
			}
		});

		It("puts them all in at once when it takes no time", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeGun(10.0f);
			ReloadOf(Rifle).Style = EModularReloadStyle::OneAtATime;
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
			SetRounds(Hero, 7.0f);
			Hero.TakeEvents();

			TestTrue(TEXT("It started"), Hero.StartAction(Weapon_Action_Reload));

			TestEqual(TEXT("Rounds"), CountRounds(Hero), 10.0f);
			TestEqual(TEXT("What happened"), Hero.TakeEvents(), TEXT("Rifle Reload started, Rifle Reload ended"));
		});

		It("puts in as many in a long frame as were due", [this]()
		{
			for (const bool bHasMontage : { true, false })
			{
				UModularWeaponDefinition& Rifle = MakeGun(10.0f);
				ReloadOf(Rifle).Style = EModularReloadStyle::OneAtATime;
				ReloadOf(Rifle).Animation.Time = 0.1f;
				if (bHasMontage)
				{
					ReloadOf(Rifle).Animation.UserMontage = &MakeRoundsMontage({ 0.3f });
				}
				UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(Rifle) });
				SetRounds(Hero, 5.0f);
				const FString Who = bHasMontage ? TEXT("With a montage") : TEXT("Without one");

				// With the montage, one goes in every 0.3 seconds.
				Hero.StartAction(Weapon_Action_Reload);
				World->Tick(0.35f);
				TestEqual(Who + TEXT(", at 0.35 seconds"), CountRounds(Hero), bHasMontage ? 6.0f : 8.0f);
				World->Tick(0.4f);
				TestEqual(Who + TEXT(", at 0.75 seconds"), CountRounds(Hero), bHasMontage ? 7.0f : 10.0f);
				World->Tick(0.4f);
				World->Tick(0.4f);
				TestEqual(Who + TEXT(", at 1.55 seconds"), CountRounds(Hero), 10.0f);
				World->TickFor(0.6);
				TestFalse(Who + TEXT(", it runs in the end"), GetReload(Hero).IsRunning());
			}
		});

		It("lets the weapon's own montage go through its sections along with it", [this]()
		{
			for (const bool bUserPlays : { true, false })
			{
				UAnimMontage& WeaponMontage = MakeRoundsMontage();
				UModularWeaponDefinition& Rifle = MakeGun(10.0f);
				Rifle.Look.Actor = AModularTestLook_Animated::StaticClass();
				ReloadOf(Rifle).Style = EModularReloadStyle::OneAtATime;
				ReloadOf(Rifle).Animation.WeaponAnimation = &WeaponMontage;
				ReloadOf(Rifle).Animation.Time = 0.3f;
				if (bUserPlays)
				{
					ReloadOf(Rifle).Animation.UserMontage = &MakeRoundsMontage({ 0.3f });
				}
				UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(Rifle) });
				SetRounds(Hero, 7.0f);
				const FString Who = bUserPlays ? TEXT("With one on the user") : TEXT("Without one");
				const USkeletalMeshComponent* Mesh = World->GetWeapon(Hero).FindSkeletalMesh();
				const UAnimInstance* Player = Mesh ? Mesh->GetAnimInstance() : nullptr;
				if (!TestNotNull(Who + TEXT(", what plays it"), Player))
				{
					continue;
				}

				Hero.StartAction(Weapon_Action_Reload);
				World->TickFor(0.65);
				TestEqual(Who + TEXT(", during the second round"), Player->Montage_GetCurrentSection(&WeaponMontage), FName(TEXT("Loop")));
				World->TickFor(1.0);
				TestFalse(Who + TEXT(", it still plays in the end"), Player->Montage_IsPlaying(&WeaponMontage));
			}
		});

		It("plays a plain animation on the weapon again with each round", [this]()
		{
			for (const bool bUserPlays : { true, false })
			{
				UModularWeaponDefinition& Rifle = MakeGun(10.0f);
				Rifle.Look.Actor = AModularTestLook::StaticClass();
				ReloadOf(Rifle).Style = EModularReloadStyle::OneAtATime;
				ReloadOf(Rifle).Animation.WeaponAnimation = &World->MakeAnimation(0.3f);
				ReloadOf(Rifle).Animation.Time = 0.3f;
				if (bUserPlays)
				{
					ReloadOf(Rifle).Animation.UserMontage = &MakeRoundsMontage({ 0.4f });
				}
				UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(Rifle) });
				SetRounds(Hero, 8.0f);
				const FString Who = bUserPlays ? TEXT("With a montage on the user") : TEXT("Without one");

				Hero.StartAction(Weapon_Action_Reload);
				const USkeletalMeshComponent* Mesh = World->GetWeapon(Hero).FindSkeletalMesh();
				const UAnimSingleNodeInstance* Player = Mesh ? Mesh->GetSingleNodeInstance() : nullptr;
				if (!TestNotNull(Who + TEXT(", what plays it"), Player))
				{
					continue;
				}

				// The montage's Start takes 0.2 seconds, and its first round begins after that.
				if (bUserPlays)
				{
					World->TickFor(0.1);
					TestFalse(Who + TEXT(", it plays during the Start"), Player->IsPlaying());
					World->TickFor(0.1);
				}
				World->TickFor(0.2);
				TestEqual(Who + TEXT(", how far it is in the first round"), Player->GetCurrentTime(), 0.2f, 0.04f);
				World->TickFor(0.2);
				TestTrue(Who + TEXT(", it plays in the second round"), Player->IsPlaying());
				TestEqual(Who + TEXT(", how far it is in the second round"), Player->GetCurrentTime(), 0.1f, 0.04f);
				World->TickFor(1.0);
				TestFalse(Who + TEXT(", it plays in the end"), Player->IsPlaying());
				TestEqual(Who + TEXT(", how far it is in the end"), Player->GetCurrentTime(), 0.3f, 0.001f);
				TestEqual(Who + TEXT(", its rounds"), CountRounds(Hero), 10.0f);
			}
		});

		It("puts the last round in when one long frame passes all the rest of its montage", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeGun(10.0f);
			ReloadOf(Rifle).Style = EModularReloadStyle::OneAtATime;
			ReloadOf(Rifle).Animation.UserMontage = &MakeRoundsMontage({ 0.4f });
			UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(Rifle) });
			SetRounds(Hero, 9.0f);

			// The long frame begins right before the Weapon Moment. The montage has ended already when Unreal tells of that.
			Hero.StartAction(Weapon_Action_Reload);
			World->TickFor(0.38);
			TestEqual(TEXT("Rounds before it"), CountRounds(Hero), 9.0f);
			World->Tick(0.35f);
			TestEqual(TEXT("Rounds after it"), CountRounds(Hero), 10.0f);
			World->Tick();
			TestFalse(TEXT("It runs in the end"), GetReload(Hero).IsRunning());
		});

		It("isn't lost when another weapon's reload plays instead, such as with a pistol in each hand", [this]()
		{
			struct FCase
			{
				const TCHAR* Name;
				EModularReloadStyle Style;
				bool bHasSections;
				float First;
				float Second;
				float InTheEnd;
			};
			for (const FCase& Case : { FCase{ TEXT("All at once"), EModularReloadStyle::AllAtOnce, false, 10.0f, 8.0f, 10.0f },
				FCase{ TEXT("One at a time"), EModularReloadStyle::OneAtATime, true, 9.0f, 9.0f, 10.0f },
				FCase{ TEXT("One at a time, without sections for it"), EModularReloadStyle::OneAtATime, false, 9.0f, 8.0f, 9.0f } })
			{
				UModularWeaponDefinition& Pistol = MakeGun(10.0f, TEXT("Pistol"));
				ReloadOf(Pistol).Style = Case.Style;
				ReloadOf(Pistol).Animation.UserMontage = Case.bHasSections ? &MakeRoundsMontage({ 0.4f }) : &World->MakeMontage(1.0f, { 0.8f });
				UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(Pistol), World->MakeStart(Pistol) });
				SetRounds(Hero, 8.0f, 0);
				SetRounds(Hero, 8.0f, 1);
				const FString Who = Case.Name;

				// Unreal plays one of the two at a time. The first goes on without its montage from 0.3 seconds on.
				Hero.StartAction(Weapon_Action_Reload, &World->GetWeapon(Hero, 0));
				World->TickFor(0.3);
				Hero.StartAction(Weapon_Action_Reload, &World->GetWeapon(Hero, 1));
				World->TickFor(0.1);
				TestTrue(Who + TEXT(", both run"), GetReload(Hero, 0).IsRunning() && GetReload(Hero, 1).IsRunning());

				World->TickFor(0.45);
				TestEqual(Who + TEXT(", rounds in the first at 0.85 seconds"), CountRounds(Hero, 0), Case.First);
				TestEqual(Who + TEXT(", rounds in the second at 0.85 seconds"), CountRounds(Hero, 1), Case.Second);

				World->TickFor(1.5);
				TestFalse(Who + TEXT(", one of them still runs"), GetReload(Hero, 0).IsRunning() || GetReload(Hero, 1).IsRunning());
				TestEqual(Who + TEXT(", rounds in the first in the end"), CountRounds(Hero, 0), Case.InTheEnd);
				TestEqual(Who + TEXT(", rounds in the second in the end"), CountRounds(Hero, 1), Case.InTheEnd);
			}
		});

		It("ends when its rounds don't go in, such as for a child that forgets its parent", [this]()
		{
			for (const bool bHasMontage : { true, false })
			{
				UModularWeaponDefinition& Rifle = MakeGun<UModularWeaponTrigger_Press, UModularTestReload_Forgetful>(10.0f);
				ReloadOf(Rifle).Style = EModularReloadStyle::OneAtATime;
				if (bHasMontage)
				{
					ReloadOf(Rifle).Animation.UserMontage = &MakeRoundsMontage({ 0.3f });
				}
				UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(Rifle) });
				SetRounds(Hero, 7.0f);
				const FString Who = bHasMontage ? TEXT("With a montage") : TEXT("Without one");

				Hero.StartAction(Weapon_Action_Reload);
				World->TickFor(2.0);

				TestFalse(Who + TEXT(", it runs"), GetReload(Hero).IsRunning());
				TestEqual(Who + TEXT(", how often it tried"), CastChecked<UModularTestReload_Forgetful>(&GetReload(Hero))->Moments, 1);
			}
		});
	});

	Describe("A reload and an attack", [this]()
	{
		It("take turns: it waits for the time between two attacks, and one that's held goes on after it", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeGun<UModularWeaponTrigger_Hold>(10.0f);
			AttackOf(Rifle).Trigger->TimeBetweenAttacks = 0.3f;
			ReloadOf(Rifle).Animation.Time = 0.5f;
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
			Hero.TakeEvents();

			Press(Hero, Input_Fire);
			World->TickFor(0.1);
			TestTrue(TEXT("It can start, and starts, although it has to wait"), Hero.CanStartAction(Weapon_Action_Reload) && Hero.StartAction(Weapon_Action_Reload));
			World->TickFor(0.15);
			TestEqual(TEXT("Before the next attack is possible"), Hero.TakeEvents(), TEXT("Rifle Attack started, Rifle attacks"));
			World->TickFor(0.1);
			TestEqual(TEXT("When it is"), Hero.TakeEvents(), TEXT("Rifle Attack interrupted, Rifle Reload started"));
			World->TickFor(0.4);
			TestEqual(TEXT("During the reload"), Hero.TakeEvents(), FString());
			World->TickFor(0.2);
			TestEqual(TEXT("After it"), Hero.TakeEvents(), TEXT("Rifle Reload ended, Rifle Attack started, Rifle attacks"));
			TestEqual(TEXT("Rounds"), CountRounds(Hero), 9.0f);
		});

		It("take turns after a whole burst, and after a Weapon Moment that's still to come", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeGun<UModularWeaponTrigger_Burst>(10.0f);
			ReloadOf(Rifle).Animation.Time = 1.0f;
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
			Hero.TakeEvents();
			Tap(Hero);
			Hero.StartAction(Weapon_Action_Reload);
			World->TickFor(0.25);
			TestEqual(TEXT("After the last attack of the burst"), Hero.TakeEvents(), TEXT("Rifle Attack started, Rifle attacks, Rifle attacks, Rifle attacks"));
			World->TickFor(0.1);
			TestEqual(TEXT("When the time between two attacks is over"), Hero.TakeEvents(), TEXT("Rifle Attack ended, Rifle Reload started"));

			UModularWeaponDefinition& Grenade = MakeGun(10.0f, TEXT("Grenade"));
			AttackOf(Grenade).Animation.UserMontage = &World->MakeMontage(1.0f, { 0.5f });
			ReloadOf(Grenade).Animation.Time = 1.0f;
			UModularTestWeaponComponent& Enemy = World->AddAnimatedUser({ World->MakeStart(Grenade) });
			SetRounds(Enemy, 5.0f);
			Enemy.TakeEvents();
			Tap(Enemy);
			Enemy.StartAction(Weapon_Action_Reload);
			World->TickFor(0.45);
			TestEqual(TEXT("Before the Weapon Moment"), Enemy.TakeEvents(), TEXT("Grenade Attack started"));
			World->TickFor(0.1);
			TestEqual(TEXT("After it"), Enemy.TakeEvents(), TEXT("Grenade attacks, Grenade Attack ended, Grenade Reload started"));
		});

		It("take turns the other way as well, unless Attack Stops It is on and there's a round to fire", [this]()
		{
			for (const bool bAttackStopsIt : { true, false })
			{
				UModularWeaponDefinition& Rifle = MakeGun(4.0f);
				ReloadOf(Rifle).Style = EModularReloadStyle::OneAtATime;
				ReloadOf(Rifle).Animation.Time = 0.3f;
				ReloadOf(Rifle).bAttackStopsIt = bAttackStopsIt;
				UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
				SetRounds(Hero, 0.0f);
				const FString Who = bAttackStopsIt ? TEXT("On") : TEXT("Off");
				Hero.TakeEvents();

				Hero.StartAction(Weapon_Action_Reload);
				World->Tick();
				TestFalse(Who + TEXT(", without a round, it can start"), Hero.CanStartAction(Weapon_Action_Attack));
				Tap(Hero);
				World->TickFor(0.35);
				TestEqual(Who + TEXT(", without a round"), Hero.TakeEvents(), TEXT("Rifle Reload started"));
				Tap(Hero);
				World->Tick();
				TestEqual(Who + TEXT(", with the first round in it"), Hero.TakeEvents(), bAttackStopsIt ? TEXT("Rifle Reload interrupted, Rifle Attack started, Rifle attacks") : TEXT(""));
				World->TickFor(1.5);
				TestEqual(Who + TEXT(", in the end"), Hero.TakeEvents(), bAttackStopsIt ? TEXT("Rifle Attack ended") : TEXT("Rifle Reload ended"));
				TestEqual(Who + TEXT(", rounds"), CountRounds(Hero), bAttackStopsIt ? 0.0f : 4.0f);
			}
		});

		It("take turns also with Attack Stops It when the attack was held already, but not with a new press", [this]()
		{
			for (const bool bPressedAgain : { true, false })
			{
				UModularWeaponDefinition& Rifle = MakeGun<UModularWeaponTrigger_Hold>(10.0f);
				ReloadOf(Rifle).Style = EModularReloadStyle::OneAtATime;
				ReloadOf(Rifle).Animation.Time = 0.3f;
				ReloadOf(Rifle).bAttackStopsIt = true;
				UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
				SetRounds(Hero, 8.0f);
				const FString Who = bPressedAgain ? TEXT("Pressed again") : TEXT("Held on");

				Press(Hero, Input_Fire);
				World->Tick();
				Hero.StartAction(Weapon_Action_Reload);
				World->TickFor(0.2);
				TestTrue(Who + TEXT(", the reload runs"), GetReload(Hero).IsRunning());
				const int32 AttacksBefore = Hero.Attacks.Num();
				if (bPressedAgain)
				{
					Release(Hero, Input_Fire);
					World->Tick();
					Press(Hero, Input_Fire);
				}
				World->TickFor(0.1);
				TestEqual(Who + TEXT(", the reload runs on"), GetReload(Hero).IsRunning(), !bPressedAgain);
				TestEqual(Who + TEXT(", it attacks"), Hero.Attacks.Num() > AttacksBefore, bPressedAgain);
				World->TickFor(2.0);
				TestTrue(Who + TEXT(", it attacks in the end"), Hero.Attacks.Num() > AttacksBefore);
			}
		});

		It("take turns with Attack Stops It: a press during the reload waits for the first round, and one from before it for the last", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeGun<UModularWeaponTrigger_Hold>(3.0f);
			AttackOf(Rifle).bReloadWhenEmpty = true;
			ReloadOf(Rifle).Style = EModularReloadStyle::OneAtATime;
			ReloadOf(Rifle).Animation.Time = 0.3f;
			ReloadOf(Rifle).bAttackStopsIt = true;
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
			SetRounds(Hero, 0.0f);
			Hero.TakeEvents();

			Hero.StartAction(Weapon_Action_Reload);
			World->TickFor(0.1);
			Press(Hero, Input_Fire);
			World->TickFor(0.15);
			TestEqual(TEXT("Pressed without a round"), Hero.TakeEvents(), TEXT("Rifle Reload started"));
			World->TickFor(0.1);
			TestEqual(TEXT("With the first round"), Hero.TakeEvents(), TEXT("Rifle Reload interrupted, Rifle Attack started, Rifle attacks"));

			// It's still held as the magazine runs empty again at 0.4 seconds. The next reload puts its rounds in at 0.7, 1.0 and 1.3.
			World->TickFor(0.45);
			TestEqual(TEXT("Held on, with a round again"), Hero.TakeEvents(), TEXT("Rifle empty, Rifle Attack ended, Rifle Reload started"));
			TestEqual(TEXT("Its rounds"), CountRounds(Hero), 1.0f);
			World->TickFor(0.55);
			TestEqual(TEXT("With all of its rounds"), Hero.TakeEvents(), TEXT("Rifle Reload ended, Rifle Attack started, Rifle attacks"));
		});

		It("take turns with the attack of a weapon that's attached", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeGun<UModularWeaponTrigger_Hold>(100.0f);
			UModularWeaponDefinition& Launcher = MakeGun(5.0f, TEXT("Launcher"));
			AttackOf(Launcher).Tag = Action_Heavy;
			AttackOf(Launcher).InputTag = Input_Aim;
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
			Hero.AddWeapon(NewObject<UModularWeapon>(&Hero), &Launcher, 1, false, &World->GetWeapon(Hero));
			World->Tick();
			Hero.TakeEvents();

			Press(Hero, Input_Fire);
			World->Tick();
			Press(Hero, Input_Aim);
			Release(Hero, Input_Aim);
			World->TickFor(0.3);
			TestFalse(TEXT("While the rifle fires, the launcher does"), Hero.TakeEvents().Contains(TEXT("Launcher")));
			Release(Hero, Input_Fire);
			World->TickFor(0.2);
			Hero.TakeEvents();
			Press(Hero, Input_Aim);
			TestEqual(TEXT("After that"), Hero.TakeEvents(), TEXT("Launcher Heavy started, Launcher attacks"));
			TestFalse(TEXT("The rifle can meanwhile"), Hero.StartAction(Weapon_Action_Attack) && World->GetWeapon(Hero).GetActions()[0]->IsRunning());
		});
	});

	Describe("Reload When Empty", [this]()
	{
		It("reloads when it runs dry while it's held, each time, with one click for the press", [this]()
		{
			for (const bool bReloads : { true, false })
			{
				UModularWeaponDefinition& Rifle = MakeGun<UModularWeaponTrigger_Hold>(2.0f);
				AttackOf(Rifle).bReloadWhenEmpty = bReloads;
				ReloadOf(Rifle).Animation.Time = 0.3f;
				UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
				const FString Who = bReloads ? TEXT("On") : TEXT("Off");
				Hero.TakeEvents();

				Press(Hero, Input_Fire);
				World->TickFor(0.35);
				const FString Dry = TEXT("Rifle Attack started, Rifle attacks, Rifle attacks, Rifle empty, Rifle Attack ended");
				TestEqual(Who + TEXT(", when it runs dry"), Hero.TakeEvents(), bReloads ? Dry + TEXT(", Rifle Reload started") : Dry);
				World->TickFor(0.5);
				TestEqual(Who + TEXT(", after that"), Hero.TakeEvents(), bReloads ? TEXT("Rifle Reload ended, Rifle Attack started, Rifle attacks, Rifle attacks, Rifle Attack ended, Rifle Reload started") : TEXT(""));
			}
		});

		It("reloads when it's pressed without a round, if there are any to load", [this]()
		{
			for (const int32 SpareRounds : { 5, 0 })
			{
				UModularWeaponDefinition& Rifle = MakeGun(2.0f);
				AttackOf(Rifle).bReloadWhenEmpty = true;
				ReloadOf(Rifle).Animation.Time = 0.3f;
				UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
				SetRounds(Hero, 0.0f);
				SetSpareRounds(Hero, SpareRounds);
				Hero.TakeEvents();

				Tap(Hero);
				World->TickFor(0.5);

				const FString Click = TEXT("Rifle Attack started, Rifle empty, Rifle Attack ended");
				TestEqual(FString::Printf(TEXT("With %d besides"), SpareRounds), Hero.TakeEvents(), SpareRounds > 0 ? Click + TEXT(", Rifle Reload started, Rifle Reload ended") : Click);
				TestEqual(TEXT("Rounds"), CountRounds(Hero), SpareRounds > 0 ? 2.0f : 0.0f);
			}
		});

		It("doesn't reload for a cost that isn't a round", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeGun(5.0f);
			AttackOf(Rifle).bReloadWhenEmpty = true;
			AttackOf(Rifle).Costs.Add(&World->MakePart<UModularTestCost_Jam>(AttackOf(Rifle)));
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
			CastChecked<UModularTestCost_Jam>(CastChecked<UModularWeaponAction_Attack>(World->GetWeapon(Hero).GetActions()[0])->Costs[1])->bJams = true;
			SetRounds(Hero, 1.0f);
			Hero.TakeEvents();

			Tap(Hero);
			World->TickFor(0.5);
			TestEqual(TEXT("What happened"), Hero.TakeEvents(), TEXT("Rifle Attack started, Rifle empty, Rifle Attack ended"));
		});

		It("fills the magazine that ran out", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeGun(5.0f);
			World->AddMagazine(Rifle, Rounds_Shells, 4.0f, Ammo_Shell);
			World->AddAction<UModularWeaponAction_Reload>(Rifle).Magazine = Rounds_Shells;
			AttackOf(Rifle).bReloadWhenEmpty = true;
			CastChecked<UModularWeaponCost_Ammo>(AttackOf(Rifle).Costs[0])->Magazine = Rounds_Shells;
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
			SetRounds(Hero, 0.0f);
			World->GetWeapon(Hero).SetWeaponValue(Rounds_Shells, 0.0f);

			Tap(Hero);
			World->TickFor(0.5);
			TestEqual(TEXT("Shells"), World->GetWeapon(Hero).GetWeaponValue(Rounds_Shells), 4.0f);
			TestEqual(TEXT("Rounds of the other magazine"), CountRounds(Hero), 0.0f);
		});
	});

	Describe("An Empty Animation", [this]()
	{
		It("limits how fast an empty gun clicks, however fast it's pressed", [this]()
		{
			for (const bool bWithMontage : { true, false })
			{
				UModularWeaponDefinition& Rifle = MakeGun(2.0f);
				AttackOf(Rifle).EmptyAnimation.Time = bWithMontage ? 0.0f : 0.4f;
				AttackOf(Rifle).EmptyAnimation.UserMontage = bWithMontage ? &World->MakeMontage(0.4f) : nullptr;
				UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(Rifle) });
				SetRounds(Hero, 0.0f);
				Hero.TakeEvents();

				for (int32 Press = 0; Press < 19; ++Press)
				{
					Tap(Hero);
					World->TickFor(0.1);
				}
				TArray<FString> Events;
				Hero.TakeEvents().ParseIntoArray(Events, TEXT(", "));
				const int32 NumClicks = Events.FilterByPredicate([](const FString& Event) { return Event == TEXT("Rifle empty"); }).Num();
				TestEqual(bWithMontage ? TEXT("Clicks in 1.9 seconds, with a montage of 0.4") : TEXT("Clicks in 1.9 seconds, with a Time of 0.4"), NumClicks, 5);
			}
		});

		It("lets a press shortly before its end count, and none that comes earlier", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeGun(2.0f);
			AttackOf(Rifle).EmptyAnimation.Time = 0.4f;
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
			SetRounds(Hero, 0.0f);
			Hero.TakeEvents();

			Tap(Hero);
			World->TickFor(0.1);
			TestEqual(TEXT("After the first press"), Hero.TakeEvents(), TEXT("Rifle Attack started, Rifle empty"));
			Tap(Hero);
			World->TickFor(0.4);
			TestEqual(TEXT("After one in the middle"), Hero.TakeEvents(), TEXT("Rifle Attack ended"));

			Tap(Hero);
			World->TickFor(0.3);
			Tap(Hero);
			World->TickFor(0.05);
			TestEqual(TEXT("Shortly before the end"), Hero.TakeEvents(), TEXT("Rifle Attack started, Rifle empty"));
			World->TickFor(0.1);
			TestEqual(TEXT("Shortly after it"), Hero.TakeEvents(), TEXT("Rifle empty"));
		});

		It("comes before the reload of Reload When Empty", [this]()
		{
			for (const bool bHolds : { false, true })
			{
				UModularWeaponDefinition& Rifle = bHolds ? MakeGun<UModularWeaponTrigger_Hold>(1.0f) : MakeGun(1.0f);
				AttackOf(Rifle).bReloadWhenEmpty = true;
				AttackOf(Rifle).EmptyAnimation.Time = 0.4f;
				ReloadOf(Rifle).Animation.Time = 0.3f;
				UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
				SetRounds(Hero, bHolds ? 1.0f : 0.0f);
				Hero.TakeEvents();
				const FString Who = bHolds ? TEXT("Held until it runs dry") : TEXT("Pressed without a round");

				Press(Hero, Input_Fire);
				World->TickFor(bHolds ? 0.45 : 0.35);
				TestEqual(Who + TEXT(", before its end"), Hero.TakeEvents(), bHolds ? TEXT("Rifle Attack started, Rifle attacks, Rifle empty") : TEXT("Rifle Attack started, Rifle empty"));
				Release(Hero, Input_Fire);
				World->TickFor(0.1);
				TestEqual(Who + TEXT(", at its end"), Hero.TakeEvents(), TEXT("Rifle Attack ended, Rifle Reload started"));
				World->TickFor(0.3);
				TestEqual(Who + TEXT(", rounds after the reload"), CountRounds(Hero), 1.0f);
			}
		});

		It("gives way to a reload by hand", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeGun(2.0f);
			AttackOf(Rifle).bReloadWhenEmpty = true;
			AttackOf(Rifle).EmptyAnimation.Time = 0.4f;
			ReloadOf(Rifle).Animation.Time = 0.2f;
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
			SetRounds(Hero, 0.0f);
			Hero.TakeEvents();

			Tap(Hero);
			World->TickFor(0.1);
			Press(Hero, Input_Reload);
			World->TickFor(0.6);
			TestEqual(TEXT("What happened"), Hero.TakeEvents(), TEXT("Rifle Attack started, Rifle empty, Rifle Attack ended, Rifle Reload started, Rifle Reload ended"));
		});

		It("moves the weapon with its Motion", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeGun(2.0f);
			Rifle.Look.Actor = AModularTestLook::StaticClass();
			AttackOf(Rifle).EmptyAnimation.Time = 0.4f;
			AttackOf(Rifle).EmptyAnimation.Motion = MakeDip(true);
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
			SetRounds(Hero, 0.0f);

			Tap(Hero);
			World->TickFor(0.1);
			TestHeight(TEXT("At its pose"), Hero, -10.0);
			World->TickFor(0.1);
			TestHeight(TEXT("After it"), Hero, 0.0);
		});
	});

	Describe("The Motion of a reload round by round", [this]()
	{
		It("goes through its poses with each round", [this]()
		{
			UModularWeaponDefinition& Shotgun = MakeGun(8.0f, TEXT("Shotgun"));
			Shotgun.Look.Actor = AModularTestLook::StaticClass();
			ReloadOf(Shotgun).Style = EModularReloadStyle::OneAtATime;
			ReloadOf(Shotgun).Animation.Time = 0.2f;
			ReloadOf(Shotgun).Animation.Motion = MakeDip(true);
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Shotgun) });
			SetRounds(Hero, 6.0f);

			Hero.StartAction(Weapon_Action_Reload);
			for (const TCHAR* Round : { TEXT("first"), TEXT("second") })
			{
				World->TickFor(0.1);
				TestHeight(*FString::Printf(TEXT("In the middle of the %s round"), Round), Hero, -10.0);
				World->TickFor(0.1);
				TestHeight(*FString::Printf(TEXT("At the end of the %s round"), Round), Hero, 0.0);
			}
			World->TickFor(0.1);
			TestHeight(TEXT("After the last one"), Hero, 0.0);
		});

		It("waits for the Loop of a montage, and goes back with its End", [this]()
		{
			UModularWeaponDefinition& Shotgun = MakeGun(8.0f, TEXT("Shotgun"));
			Shotgun.Look.Actor = AModularTestLook::StaticClass();
			ReloadOf(Shotgun).Style = EModularReloadStyle::OneAtATime;
			ReloadOf(Shotgun).Animation.UserMontage = &MakeRoundsMontage();
			ReloadOf(Shotgun).Animation.Motion = MakeDip(false);
			UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(Shotgun) });
			SetRounds(Hero, 6.0f);

			Hero.StartAction(Weapon_Action_Reload);
			World->TickFor(0.15);
			TestHeight(TEXT("In its Start"), Hero, 0.0);
			World->TickFor(0.25);
			TestHeight(TEXT("In its first Loop"), Hero, -10.0);
			World->TickFor(0.3);
			TestHeight(TEXT("In its second one"), Hero, -10.0);
			World->TickFor(0.25);
			TestHeight(TEXT("In its End"), Hero, 0.0);
			TestTrue(TEXT("It still reloads then"), GetReload(Hero).IsRunning());
		});
	});

	Describe("Whoever goes first", [this]()
	{
		It("is the weapon, and then what's attached to it, unless that one ran out itself", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeGun(10.0f);
			UModularWeaponDefinition& Launcher = MakeGun(1.0f, TEXT("Launcher"));
			AttackOf(Launcher).Tag = Action_Heavy;
			AttackOf(Launcher).InputTag = Input_Aim;
			AttackOf(Launcher).bReloadWhenEmpty = true;
			ReloadOf(Rifle).Animation.Time = 0.2f;
			ReloadOf(Launcher).Animation.Time = 0.2f;
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
			Hero.AddWeapon(NewObject<UModularWeapon>(&Hero), &Launcher, 1, false, &World->GetWeapon(Hero));
			World->Tick();
			SetRounds(Hero, 5.0f);
			SetRounds(Hero, 0.0f, 1);
			Hero.TakeEvents();

			Press(Hero, Input_Reload);
			World->TickFor(0.3);
			TestEqual(TEXT("With rounds missing in both"), Hero.TakeEvents(), TEXT("Rifle Reload started, Rifle Reload ended"));
			Release(Hero, Input_Reload);
			World->Tick();
			Press(Hero, Input_Reload);
			World->TickFor(0.3);
			TestEqual(TEXT("With the rifle full"), Hero.TakeEvents(), TEXT("Launcher Reload started, Launcher Reload ended"));

			SetRounds(Hero, 5.0f);
			SetRounds(Hero, 0.0f, 1);
			Press(Hero, Input_Aim);
			World->TickFor(0.3);
			TestEqual(TEXT("When the launcher is fired without a round"), Hero.TakeEvents(), TEXT("Launcher Heavy started, Launcher empty, Launcher Heavy ended, Launcher Reload started, Launcher Reload ended"));
		});

		It("is a reload that waits, and not an attack that starts again as the last one ends", [this]()
		{
			// Such as an AI that fires again whenever an attack has ended.
			for (const bool bAttackStopsIt : { false, true })
			{
				UModularWeaponDefinition& Rifle = MakeGun(1.0f);
				AttackOf(Rifle).bReloadWhenEmpty = true;
				ReloadOf(Rifle).Animation.Time = 0.2f;
				ReloadOf(Rifle).bAttackStopsIt = bAttackStopsIt;
				UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
				const FString Who = bAttackStopsIt ? TEXT("With Attack Stops It") : TEXT("Without it");
				Hero.React = [&Hero](const FString& Event, UModularWeapon& Weapon)
				{
					if (Event == TEXT("Rifle Attack ended"))
					{
						Hero.StartAction(Weapon_Action_Attack);
					}
				};

				Hero.StartAction(Weapon_Action_Attack);
				World->TickFor(0.2);
				TestTrue(Who + TEXT(", it reloads"), GetReload(Hero).IsRunning());
				World->TickFor(0.3);
				TestEqual(Who + TEXT(", rounds after that"), CountRounds(Hero), 1.0f);
			}
		});

		It("doesn't matter for an Aim, which goes along with an attack, and comes back after a reload that lowered it", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeGun(10.0f);
			World->AddAction<UModularWeaponAction_Aim>(Rifle).InputTag = Input_Aim;
			ReloadOf(Rifle).StopsAbilities.AddTag(Weapon_Action_Aim);
			ReloadOf(Rifle).Animation.Time = 0.3f;
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
			SetRounds(Hero, 5.0f);
			const auto IsAiming = [&Hero]() { return Hero.GetAbilitySystem()->HasMatchingGameplayTag(Weapon_Action_Aim); };

			Press(Hero, Input_Aim);
			Tap(Hero);
			TestTrue(TEXT("It aims and attacks"), IsAiming() && Hero.Attacks.Num() == 1);
			World->TickFor(0.2);
			Hero.StartAction(Weapon_Action_Reload);
			World->TickFor(0.2);
			TestFalse(TEXT("It aims during the reload"), IsAiming());
			World->TickFor(0.2);
			TestTrue(TEXT("It aims after the reload"), IsAiming());
		});
	});

	Describe("Whoever hears of a reload", [this]()
	{
		It("hears of its rounds once for each weapon that uses them, with all of them in", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeGun(10.0f)), World->MakeStart(MakeGun(8.0f, TEXT("Pistol")), false) });
			SetRounds(Hero, 3.0f);
			SetSpareRounds(Hero, 20);
			UModularTestAmmoListener& Listener = *NewObject<UModularTestAmmoListener>(&Hero);
			Listener.Listen(Hero);
			TArray<FString> Told;
			Listener.React = [this, &Hero, &Told](UModularWeapon& Weapon)
			{
				Told.Add(FString::Printf(TEXT("%d: %d rounds, %d spare"), Hero.GetWeapons().Find(&Weapon), FMath::RoundToInt32(CountRounds(Hero)), Hero.GetSpareRounds()));
			};

			Hero.StartAction(Weapon_Action_Reload);
			World->TickFor(0.5);
			TestEqual(TEXT("What they heard"), FString::Join(Told, TEXT("; ")), FString(TEXT("0: 10 rounds, 13 spare; 1: 10 rounds, 13 spare")));
		});

		It("can start it as they hear that the weapon is empty", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeGun(1.0f);
			ReloadOf(Rifle).Animation.Time = 0.2f;
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
			SetRounds(Hero, 0.0f);
			Hero.TakeEvents();
			Hero.React = [&Hero](const FString& Event, UModularWeapon& Weapon)
			{
				if (Event == TEXT("Rifle empty"))
				{
					Hero.StartAction(Weapon_Action_Reload);
				}
			};

			Tap(Hero);
			World->TickFor(0.3);
			TestEqual(TEXT("What happened"), Hero.TakeEvents(), TEXT("Rifle Attack started, Rifle empty, Rifle Attack ended, Rifle Reload started, Rifle Reload ended"));
		});

		It("can take the weapon away as its rounds go in, or as one goes out", [this]()
		{
			for (const bool bReloads : { true, false })
			{
				UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeGun(10.0f)) });
				SetRounds(Hero, 5.0f);
				SetSpareRounds(Hero, 100);
				UModularWeapon& Weapon = World->GetWeapon(Hero);
				UModularTestAmmoListener& Listener = *NewObject<UModularTestAmmoListener>(&Hero);
				Listener.Listen(Hero);
				Listener.React = [&Hero](UModularWeapon& Told)
				{
					Hero.UnequipWeapon(&Told);
				};
				const FString Who = bReloads ? TEXT("Reloading") : TEXT("Attacking");
				Hero.TakeEvents();

				Hero.StartAction(bReloads ? Weapon_Action_Reload : Weapon_Action_Attack);
				World->TickFor(0.5);

				TestTrue(Who + TEXT(", it's gone"), Hero.GetWeapons().IsEmpty());
				TestEqual(Who + TEXT(", its rounds"), Weapon.GetWeaponValue(Rounds), bReloads ? 10.0f : 4.0f);
				TestEqual(Who + TEXT(", attacks"), Hero.Attacks.Num(), bReloads ? 0 : 1);
			}
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
