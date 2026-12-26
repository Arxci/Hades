#include "ModularWeaponComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
#include "Animation/AnimMontage.h"
#include "Misc/AutomationTest.h"

#include "Actions/ModularWeaponAction.h"
#include "ModularWeapon.h"
#include "ModularWeaponActionTestTypes.h"
#include "ModularWeaponAnimationTestWorld.h"
#include "ModularWeaponDefinition.h"
#include "ModularWeaponsLibrary.h"
#include "ModularWeaponsTags.h"
#include "Parts/ModularWeaponTrigger.h"

BEGIN_DEFINE_SPEC(FModularWeaponActionsSpec, "ModularWeapons.Actions", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FModularWeaponAnimationTestWorld> World;

	/** Makes a weapon asset with one action, to look it over, which the input Fire starts. */
	UModularWeaponDefinition& MakeWeapon(FName Name, bool bStartsWhileHeld = false);

	/** The same with an ability of the game's own as its action. */
	UModularWeaponDefinition& MakeWeaponWithAbility(FName Name, TSubclassOf<UGameplayAbility> Ability = UModularTestAbility::StaticClass());

	/** One of the actions someone's weapon has. */
	template <typename T = UModularTestAction>
	T& GetAction(const UModularWeaponComponent& User, int32 WeaponIndex = 0, int32 ActionIndex = 0)
	{
		return *CastChecked<T>(World->GetWeapon(User, WeaponIndex).GetActions()[ActionIndex]);
	}

	static bool HasTag(const UModularWeaponComponent& User, FGameplayTag Tag);

	/** Gives someone an ability of the game's own and starts it, such as a stagger. */
	static UModularTestAbility& StartAbility(const UModularWeaponComponent& User, TSubclassOf<UModularTestAbility> Class);

	/** The abilities of one class that someone has. */
	static TArray<FGameplayAbilitySpecHandle> FindAbilities(const UModularWeaponComponent& User, TSubclassOf<UGameplayAbility> Class);

	/** The test ability that came with someone's weapon. */
	static UModularTestAbility& GetAbility(const UModularWeaponComponent& User);

	/** An animation that takes this long, without a montage. */
	static FModularWeaponAnimation MakeTimed(float Seconds);
END_DEFINE_SPEC(FModularWeaponActionsSpec)

UModularWeaponDefinition& FModularWeaponActionsSpec::MakeWeapon(FName Name, bool bStartsWhileHeld)
{
	UModularWeaponDefinition& Weapon = World->MakeWeapon(Name);
	UModularTestAction& Inspect = World->AddAction<UModularTestAction>(Weapon);
	Inspect.Tag = ModularWeaponTestTags::Action_Inspect;
	Inspect.InputTag = ModularWeaponTestTags::Input_Fire;
	Inspect.bStartsWhileHeld = bStartsWhileHeld;
	return Weapon;
}

UModularWeaponDefinition& FModularWeaponActionsSpec::MakeWeaponWithAbility(FName Name, TSubclassOf<UGameplayAbility> Ability)
{
	UModularWeaponDefinition& Weapon = World->MakeWeapon(Name);
	UModularWeaponAction_CustomAbility& Inspect = World->AddAction<UModularWeaponAction_CustomAbility>(Weapon);
	Inspect.Tag = ModularWeaponTestTags::Action_Inspect;
	Inspect.InputTag = ModularWeaponTestTags::Input_Fire;
	Inspect.Ability = Ability.Get();
	return Weapon;
}

bool FModularWeaponActionsSpec::HasTag(const UModularWeaponComponent& User, FGameplayTag Tag)
{
	return User.GetAbilitySystem()->HasMatchingGameplayTag(Tag);
}

UModularTestAbility& FModularWeaponActionsSpec::StartAbility(const UModularWeaponComponent& User, TSubclassOf<UModularTestAbility> Class)
{
	UAbilitySystemComponent& AbilitySystem = *User.GetAbilitySystem();
	const FGameplayAbilitySpecHandle Handle = AbilitySystem.GiveAbility(FGameplayAbilitySpec(Class.Get(), 1));
	AbilitySystem.TryActivateAbility(Handle);
	return *CastChecked<UModularTestAbility>(AbilitySystem.FindAbilitySpecFromHandle(Handle)->GetPrimaryInstance());
}

TArray<FGameplayAbilitySpecHandle> FModularWeaponActionsSpec::FindAbilities(const UModularWeaponComponent& User, TSubclassOf<UGameplayAbility> Class)
{
	TArray<FGameplayAbilitySpecHandle> Handles;
	for (const FGameplayAbilitySpec& Spec : User.GetAbilitySystem()->GetActivatableAbilities())
	{
		if (Spec.Ability->GetClass() == Class)
		{
			Handles.Add(Spec.Handle);
		}
	}
	return Handles;
}

UModularTestAbility& FModularWeaponActionsSpec::GetAbility(const UModularWeaponComponent& User)
{
	return *CastChecked<UModularTestAbility>(User.GetAbilitySystem()->FindAbilitySpecFromHandle(FindAbilities(User, UModularTestAbility::StaticClass())[0])->GetPrimaryInstance());
}

FModularWeaponAnimation FModularWeaponActionsSpec::MakeTimed(float Seconds)
{
	FModularWeaponAnimation Animation;
	Animation.Time = Seconds;
	return Animation;
}

void FModularWeaponActionsSpec::Define()
{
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

	Describe("Starting", [this]()
	{
		It("begins with its input and lasts until it says it's done, with its Tag on the user", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeWeapon(TEXT("Rifle"))) });
			UModularTestAction& Inspect = GetAction(Hero);
			Hero.TakeEvents();
			TestFalse(TEXT("Before, it runs or its tag is there"), Inspect.IsRunning() || HasTag(Hero, Action_Inspect));

			Press(Hero, Input_Fire);
			TestTrue(TEXT("Pressed, it runs and its tag is there"), Inspect.IsRunning() && HasTag(Hero, Action_Inspect));
			Release(Hero, Input_Fire);
			World->TickFor(0.1);
			TestTrue(TEXT("Let go, it runs on"), Inspect.IsRunning());
			TestEqual(TEXT("What it heard until then"), Inspect.TakeCalls(), TEXT("started, released"));

			Inspect.Finish();
			TestFalse(TEXT("Done, it runs or its tag is there"), Inspect.IsRunning() || HasTag(Hero, Action_Inspect));
			TestEqual(TEXT("What it heard at last"), Inspect.TakeCalls(), TEXT("ended"));
			TestEqual(TEXT("What the component told"), Hero.TakeEvents(), TEXT("Rifle Inspect started, Rifle Inspect ended"));
		});

		It("does the same with Start Action and Stop Action", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeWeapon(TEXT("Rifle"))) });
			UModularTestAction& Inspect = GetAction(Hero);
			Hero.TakeEvents();

			TestTrue(TEXT("It started"), Hero.StartAction(Action_Inspect));
			World->TickFor(0.1);
			TestTrue(TEXT("It runs, and its tag is there"), Inspect.IsRunning() && HasTag(Hero, Action_Inspect));
			TestEqual(TEXT("What it heard"), Inspect.TakeCalls(), TEXT("started"));

			Hero.StopAction(Action_Inspect);
			TestEqual(TEXT("What it heard then"), Inspect.TakeCalls(), TEXT("released"));
			Hero.StopAction(Action_Inspect);
			TestEqual(TEXT("What it heard when it was let go already"), Inspect.TakeCalls(), FString());
			TestEqual(TEXT("What the component told"), Hero.TakeEvents(), TEXT("Rifle Inspect started"));
		});

		It("hears every press and every release while it runs", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeWeapon(TEXT("Rifle"))) });
			UModularTestAction& Inspect = GetAction(Hero);

			Press(Hero, Input_Fire);
			Release(Hero, Input_Fire);
			Press(Hero, Input_Fire);
			Release(Hero, Input_Fire);
			TestEqual(TEXT("What it heard of its input"), Inspect.TakeCalls(), TEXT("started, released, pressed, released"));

			TestTrue(TEXT("Start Action says that it runs"), Hero.StartAction(Action_Inspect));
			Hero.StopAction(Action_Inspect);
			TestEqual(TEXT("What it heard of Start and Stop Action"), Inspect.TakeCalls(), TEXT("pressed, released"));
		});

		It("counts as let go at once when nothing holds it", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeWeapon(TEXT("Rifle"))) });

			Hero.GetAbilitySystem()->TryActivateAbility(Hero.GetAbilitySystem()->GetActivatableAbilities()[0].Handle);
			World->TickFor(0.1);

			TestEqual(TEXT("What it heard"), GetAction(Hero).TakeCalls(), TEXT("started, released"));
			TestTrue(TEXT("It runs on"), GetAction(Hero).IsRunning());
		});

		It("hears of each frame while it runs, and of no other", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeWeapon(TEXT("Rifle"))) });
			UModularTestAction& Inspect = GetAction(Hero);

			World->TickFor(0.05);
			TestEqual(TEXT("Frames before"), Inspect.Ticks, 0);
			Hero.StartAction(Action_Inspect);
			World->TickFor(0.05);
			TestEqual(TEXT("Three frames later"), Inspect.Ticks, 3);
			Inspect.Finish();
			World->TickFor(0.05);
			TestEqual(TEXT("Three frames after its end"), Inspect.Ticks, 3);
		});

		It("takes a weapon that is out and ready", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeWeapon(TEXT("Rifle"));
			Rifle.Draw.Time = 0.5f;
			Rifle.PutAway.Time = 0.5f;
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle, false) });
			UModularWeapon& Weapon = World->GetWeapon(Hero);

			TestFalse(TEXT("Put away"), Hero.CanStartAction(Action_Inspect) || Hero.StartAction(Action_Inspect) || Hero.StartAction(Action_Inspect, &Weapon));
			Hero.SwitchToWeapon(&Weapon);
			TestFalse(TEXT("While it's drawn"), Hero.CanStartAction(Action_Inspect) || Hero.StartAction(Action_Inspect));
			World->TickFor(0.55);
			TestTrue(TEXT("Ready"), Hero.CanStartAction(Action_Inspect) && Hero.StartAction(Action_Inspect));
			GetAction(Hero).Finish();
			Hero.PutAwayWeapon();
			TestFalse(TEXT("While it's put away"), Hero.CanStartAction(Action_Inspect) || Hero.StartAction(Action_Inspect));
		});

		It("asks its own Can Start", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeWeapon(TEXT("Rifle"))) });
			UModularTestAction& Inspect = GetAction(Hero);

			Inspect.bCanStart = false;
			TestFalse(TEXT("When it says no"), Hero.CanStartAction(Action_Inspect) || Hero.StartAction(Action_Inspect));
			TestEqual(TEXT("What it heard"), Inspect.TakeCalls(), FString());
			Inspect.bCanStart = true;
			TestTrue(TEXT("When it says yes"), Hero.CanStartAction(Action_Inspect) && Hero.StartAction(Action_Inspect));
		});

		It("goes by its User Requirements", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeWeapon(TEXT("Rifle"));
			Rifle.Actions[0]->UserRequirements.IgnoreTags.AddTag(State_Crouching);
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });

			Hero.GetAbilitySystem()->AddLooseGameplayTag(State_Crouching);
			TestFalse(TEXT("While crouching"), Hero.CanStartAction(Action_Inspect) || Hero.StartAction(Action_Inspect));
			Hero.GetAbilitySystem()->RemoveLooseGameplayTag(State_Crouching);
			TestTrue(TEXT("While standing"), Hero.CanStartAction(Action_Inspect) && Hero.StartAction(Action_Inspect));
		});

		It("goes by exactly its Tag", [this]()
		{
			UModularWeaponDefinition& Rifle = World->MakeWeapon(TEXT("Rifle"));
			World->AddAction<UModularTestAction>(Rifle).Tag = ModularWeaponsTags::Weapon_Action_Attack;
			World->AddAction<UModularTestAction>(Rifle).Tag = Action_Heavy;
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });

			TestFalse(TEXT("With the tag above both"), Hero.CanStartAction(ModularWeaponsTags::Weapon_Action) || Hero.StartAction(ModularWeaponsTags::Weapon_Action));
			TestTrue(TEXT("With the attack's own"), Hero.StartAction(ModularWeaponsTags::Weapon_Action_Attack));
			TestTrue(TEXT("The attack runs"), GetAction(Hero, 0, 0).IsRunning());
			TestFalse(TEXT("The heavy attack runs, whose tag is under it"), GetAction(Hero, 0, 1).IsRunning());
		});

		It("happens on every weapon that is out, or on the one it's asked for", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeWeapon(TEXT("LeftPistol"))), World->MakeStart(MakeWeapon(TEXT("RightPistol"))), World->MakeStart(MakeWeapon(TEXT("Rifle")), false) });

			TestTrue(TEXT("On the right one"), Hero.StartAction(Action_Inspect, &World->GetWeapon(Hero, 1)));
			TestTrue(TEXT("It runs there"), GetAction(Hero, 1).IsRunning());
			TestFalse(TEXT("It runs on the left one"), GetAction(Hero, 0).IsRunning());
			Hero.StopAction(Action_Inspect, &World->GetWeapon(Hero, 1));
			GetAction(Hero, 1).Finish();

			TestTrue(TEXT("On whatever is out"), Hero.StartAction(Action_Inspect));
			TestTrue(TEXT("It runs on both"), GetAction(Hero, 0).IsRunning() && GetAction(Hero, 1).IsRunning());
			TestFalse(TEXT("It runs on the one that's put away"), GetAction(Hero, 2).IsRunning());
		});

		It("answers whether it can without changing anything", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeWeapon(TEXT("Rifle"))) });
			Hero.TakeEvents();
			const TSharedRef<int32> Failures = MakeShared<int32>(0);
			Hero.GetAbilitySystem()->AbilityFailedCallbacks.AddLambda([Failures](const UGameplayAbility* Ability, const FGameplayTagContainer& Reasons) { ++*Failures; });

			TestTrue(TEXT("When it can"), Hero.CanStartAction(Action_Inspect));
			const FGameplayTagContainer Blocked(ModularWeaponsTags::Weapon_Action);
			Hero.GetAbilitySystem()->BlockAbilitiesWithTags(Blocked);
			TestFalse(TEXT("When an ability of the game's own blocks it"), Hero.CanStartAction(Action_Inspect));
			Hero.GetAbilitySystem()->UnBlockAbilitiesWithTags(Blocked);
			TestEqual(TEXT("What the action heard"), GetAction(Hero).TakeCalls(), FString());
			TestEqual(TEXT("What the component told"), Hero.TakeEvents(), FString());
			TestEqual(TEXT("How often Unreal told that an ability failed"), *Failures, 0);

			Hero.StartAction(Action_Inspect);
			TestFalse(TEXT("When it runs already"), Hero.CanStartAction(Action_Inspect));
		});

		It("needs to know which one", [this]()
		{
			AddExpectedMessagePlain(TEXT("was given no action to start. Pick one for Start Action, such as Weapon.Action.Attack."), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			UModularWeaponDefinition& Rifle = World->MakeWeapon(TEXT("Rifle"));
			World->AddAction<UModularTestAction>(Rifle);
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });

			TestFalse(TEXT("Without a tag"), Hero.StartAction(FGameplayTag()));
			TestFalse(TEXT("And again, which isn't told twice"), Hero.StartAction(FGameplayTag()) || Hero.CanStartAction(FGameplayTag()) || Hero.CancelAction(FGameplayTag()));
			TestFalse(TEXT("The action without a Tag runs"), GetAction(Hero).IsRunning());
		});

		It("leaves someone else with the same weapon alone", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeWeapon(TEXT("Rifle"));
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
			UModularTestWeaponComponent& Enemy = World->AddUser({ World->MakeStart(Rifle) }, FVector(500.0, 0.0, 0.0));

			Hero.StartAction(Action_Inspect);
			World->TickFor(0.1);

			TestTrue(TEXT("It runs on hers"), GetAction(Hero).IsRunning());
			TestFalse(TEXT("It runs on theirs"), GetAction(Enemy).IsRunning() || HasTag(Enemy, Action_Inspect));
			TestFalse(TEXT("It runs on the asset"), Rifle.Actions[0]->IsRunning());
		});

		It("works with the ability system on a player state", [this]()
		{
			UModularTestWeaponComponent& Player = World->AddPlayerUser({ World->MakeStart(MakeWeapon(TEXT("Rifle"))) });
			TestTrue(TEXT("It's on another actor"), Player.GetAbilitySystem()->GetOwner() != Player.GetOwner());

			Press(Player, Input_Fire);
			TestTrue(TEXT("It runs, and its tag is there"), GetAction(Player).IsRunning() && HasTag(Player, Action_Inspect));
			Release(Player, Input_Fire);
			TestTrue(TEXT("It was cut short"), Player.CancelAction(Action_Inspect));
			TestEqual(TEXT("What it heard"), GetAction(Player).TakeCalls(), TEXT("started, released, interrupted"));
		});

		It("starts a frame later for a weapon that was equipped while another ability starts, as Unreal keeps new abilities back then", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser();
			UAbilitySystemComponent& AbilitySystem = *Hero.GetAbilitySystem();
			{
				// Unreal holds one of these itself for as long as an ability starts.
				FScopedAbilityListLock Lock(AbilitySystem);
				Hero.EquipWeapon(&MakeWeapon(TEXT("Rifle")));
				TestTrue(TEXT("Start Action"), Hero.StartAction(Action_Inspect));
				TestFalse(TEXT("It runs at once"), GetAction(Hero).IsRunning());
			}
			World->Tick();
			TestTrue(TEXT("It runs in the next frame"), GetAction(Hero).IsRunning());
			Hero.StopAction(Action_Inspect);

			{
				FScopedAbilityListLock Lock(AbilitySystem);
				Hero.EquipWeapon(&MakeWeapon(TEXT("Knife")));
				Hero.StartAction(Action_Inspect, Hero.GetDrawnWeapon());
				Hero.StopAction(Action_Inspect, Hero.GetDrawnWeapon());
			}
			World->Tick();
			TestEqual(TEXT("What one hears that was let go meanwhile"), GetAction(Hero, 1).TakeCalls(), TEXT("started, released"));

			{
				FScopedAbilityListLock Lock(AbilitySystem);
				Hero.EquipWeapon(&MakeWeapon(TEXT("Sword")));
				Hero.StartAction(Action_Inspect, Hero.GetDrawnWeapon());
				TestTrue(TEXT("Cancel Action"), Hero.CancelAction(Action_Inspect, Hero.GetDrawnWeapon()));
			}
			World->Tick();
			TestEqual(TEXT("What one hears that was cut short meanwhile"), GetAction(Hero, 2).TakeCalls(), FString());
		});

		It("leaves no ability behind for a weapon that comes and goes while another ability starts", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser();
			UAbilitySystemComponent& AbilitySystem = *Hero.GetAbilitySystem();
			const int32 AbilitiesBefore = AbilitySystem.GetActivatableAbilities().Num();
			{
				FScopedAbilityListLock Lock(AbilitySystem);
				Hero.UnequipWeapon(Hero.EquipWeapon(&MakeWeapon(TEXT("Rifle"))));
			}
			TestEqual(TEXT("Abilities"), AbilitySystem.GetActivatableAbilities().Num(), AbilitiesBefore);
		});

		It("does nothing for someone without an ability system", [this]()
		{
			AddExpectedMessagePlain(TEXT("has a Weapon Component but no ability system"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			UModularTestWeaponComponent& Barrel = World->AddWeaponComponent(World->AddActor<AActor>());
			UModularWeapon* Rifle = Barrel.EquipWeapon(&MakeWeapon(TEXT("Rifle"), true));

			TestFalse(TEXT("It can start, or starts"), Barrel.CanStartAction(Action_Inspect) || Barrel.StartAction(Action_Inspect));
			World->TickFor(0.1);
			Barrel.StopAction(Action_Inspect);
			TestFalse(TEXT("It was running"), Barrel.CancelAction(Action_Inspect));
			Barrel.UnequipWeapon(Rifle);
			TestEqual(TEXT("What happened"), Barrel.TakeEvents(), TEXT("Rifle equipped, Rifle drawn, Rifle unequipped"));
		});

		It("goes for the actions of something attached to a weapon as well", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(World->MakeWeapon(TEXT("Rifle"))) });
			Hero.AddWeapon(NewObject<UModularWeapon>(&Hero), &MakeWeapon(TEXT("Launcher")), 1, false, &World->GetWeapon(Hero));
			World->Tick();
			Hero.TakeEvents();

			TestTrue(TEXT("It started"), Hero.StartAction(Action_Inspect));
			Hero.PutAwayWeapon();
			TestEqual(TEXT("What happened, also as the rifle was put away"), Hero.TakeEvents(), TEXT("Launcher Inspect started, Launcher Inspect interrupted, Rifle put away"));
		});
	});

	Describe("Ending", [this]()
	{
		It("is up to Cancel Action, which also goes by a tag above its own", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeWeapon(TEXT("Rifle"))) });
			UModularTestAction& Inspect = GetAction(Hero);
			Hero.TakeEvents();

			TestFalse(TEXT("It was running before"), Hero.CancelAction(Action_Inspect));
			for (const FGameplayTag& Tag : { Action_Inspect, FGameplayTag(ModularWeaponsTags::Weapon_Action) })
			{
				Hero.StartAction(Action_Inspect);
				TestFalse(TEXT("An attack was running"), Hero.CancelAction(ModularWeaponsTags::Weapon_Action_Attack));
				TestTrue(TEXT("It runs on"), Inspect.IsRunning());
				TestTrue(FString::Printf(TEXT("It was running until %s was canceled"), *Tag.ToString()), Hero.CancelAction(Tag));
				TestFalse(TEXT("It runs, or its tag is there"), Inspect.IsRunning() || HasTag(Hero, Action_Inspect));
				TestEqual(TEXT("What it heard"), Inspect.TakeCalls(), TEXT("started, interrupted"));
				TestEqual(TEXT("What the component told"), Hero.TakeEvents(), TEXT("Rifle Inspect started, Rifle Inspect interrupted"));
			}
		});

		It("comes at once as its weapon is put away", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeWeapon(TEXT("Rifle"));
			Rifle.PutAway.Time = 0.5f;
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
			Hero.TakeEvents();

			Hero.StartAction(Action_Inspect);
			Hero.PutAwayWeapon();
			TestEqual(TEXT("What the action heard"), GetAction(Hero).TakeCalls(), TEXT("started, interrupted"));
			TestFalse(TEXT("Its tag is there"), HasTag(Hero, Action_Inspect));
			TestEqual(TEXT("What happened while the Put Away plays"), Hero.TakeEvents(), TEXT("Rifle Inspect started, Rifle Inspect interrupted"));
			World->TickFor(0.55);
			TestEqual(TEXT("What happened after it"), Hero.TakeEvents(), TEXT("Rifle put away"));
		});

		It("comes with its weapon being taken away, and so does the end of its ability", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeWeapon(TEXT("Rifle"))) });
			UModularTestAction& Inspect = GetAction(Hero);
			Hero.TakeEvents();
			TestEqual(TEXT("Abilities before"), Hero.GetAbilitySystem()->GetActivatableAbilities().Num(), 1);

			Hero.StartAction(Action_Inspect);
			Hero.UnequipWeapon(&World->GetWeapon(Hero));

			TestEqual(TEXT("What the action heard"), Inspect.TakeCalls(), TEXT("started, interrupted"));
			TestEqual(TEXT("What happened"), Hero.TakeEvents(), TEXT("Rifle Inspect started, Rifle Inspect interrupted, Rifle unequipped"));
			TestFalse(TEXT("Its tag is there"), HasTag(Hero, Action_Inspect));
			TestEqual(TEXT("Abilities after"), Hero.GetAbilitySystem()->GetActivatableAbilities().Num(), 0);
		});

		It("is up to an ability of the game's own that cancels weapon actions", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeWeapon(TEXT("Rifle"))) });

			Hero.StartAction(Action_Inspect);
			StartAbility(Hero, UModularTestAbility_Stagger::StaticClass());

			TestEqual(TEXT("What it heard"), GetAction(Hero).TakeCalls(), TEXT("started, interrupted"));
			TestFalse(TEXT("Its tag is there"), HasTag(Hero, Action_Inspect));
		});

		It("is up to the Stops Abilities of another one, by an action's Tag and by an ability's own tags", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeWeapon(TEXT("Rifle"));
			World->AddAction<UModularTestAction>(Rifle).Tag = Action_Heavy;
			World->AddAction<UModularTestAction>(Rifle).Tag = ModularWeaponsTags::Weapon_Action_Reload;
			for (const FGameplayTag& Tag : { Action_Inspect, Action_Heavy, FGameplayTag(ModularWeaponsTags::Weapon_Action_Aim) })
			{
				Rifle.Actions[0]->StopsAbilities.AddTag(Tag);
			}
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
			Hero.StartAction(Action_Heavy);
			Hero.StartAction(ModularWeaponsTags::Weapon_Action_Reload);
			UModularTestAbility& Ability = StartAbility(Hero, UModularTestAbility::StaticClass());
			Hero.TakeEvents();

			Hero.StartAction(Action_Inspect);

			TestEqual(TEXT("What happened"), Hero.TakeEvents(), TEXT("Rifle Heavy interrupted, Rifle Inspect started"));
			TestTrue(TEXT("The one it doesn't name runs on"), GetAction(Hero, 0, 2).IsRunning());
			TestEqual(TEXT("What the ability heard"), Ability.TakeCalls(), TEXT("started, interrupted"));
			TestTrue(TEXT("It runs itself, although it names its own Tag"), GetAction(Hero).IsRunning());
		});

		It("comes with the end of the ability system, such as that of a player state, and a new one can start it again", [this]()
		{
			for (const bool bOnPlayerState : { false, true })
			{
				const TArray<FModularStartingWeapon> Start = { World->MakeStart(MakeWeapon(TEXT("Rifle"), true)) };
				UModularTestWeaponComponent& User = bOnPlayerState ? World->AddPlayerUser(Start) : World->AddUser(Start);
				UModularTestAction& Inspect = GetAction(User);
				const FString Who = bOnPlayerState ? TEXT("On a player state") : TEXT("On the user");

				User.StartAction(Action_Inspect);
				if (bOnPlayerState)
				{
					User.GetAbilitySystem()->GetOwner()->Destroy();
				}
				else
				{
					User.GetAbilitySystem()->DestroyComponent();
				}
				TestEqual(Who + TEXT(", what it heard"), Inspect.TakeCalls(), TEXT("started, interrupted"));
				World->TickFor(0.1);
				TestFalse(Who + TEXT(", it starts again"), User.StartAction(Action_Inspect) || Inspect.IsRunning());

				UAbilitySystemComponent* NewAbilitySystem = NewObject<UAbilitySystemComponent>(User.GetOwner());
				NewAbilitySystem->RegisterComponent();
				NewAbilitySystem->InitAbilityActorInfo(User.GetOwner(), User.GetOwner());
				User.InitializeWithAbilitySystem(NewAbilitySystem);
				TestTrue(Who + TEXT(", it starts with a new one"), User.StartAction(Action_Inspect) && HasTag(User, Action_Inspect));
			}
		});

		It("comes with the end of the Weapon Component, also of one that hasn't begun play, and its abilities go with it", [this]()
		{
			for (const bool bBeginsPlay : { true, false })
			{
				const UModularTestWeaponComponent& Player = World->AddPlayerUser({});
				UModularTestWeaponComponent* Component = NewObject<UModularTestWeaponComponent>(Player.GetOwner());
				Component->StartingWeapons = { World->MakeStart(MakeWeapon(TEXT("Rifle"))) };
				Component->InitializeWithAbilitySystem(Player.GetAbilitySystem());
				if (bBeginsPlay)
				{
					Component->RegisterComponent();
				}
				const FString Who = bBeginsPlay ? TEXT("One that has begun play") : TEXT("One that hasn't");
				TestEqual(Who, Component->HasBegunPlay(), bBeginsPlay);

				TestTrue(Who + TEXT(", its action starts"), Component->StartAction(Action_Inspect));
				UModularTestAction& Inspect = GetAction(*Component);
				Component->DestroyComponent();
				TestEqual(Who + TEXT(", what it heard"), Inspect.TakeCalls(), TEXT("started, interrupted"));
				TestFalse(Who + TEXT(", its tag is there"), HasTag(Player, Action_Inspect));
				TestEqual(Who + TEXT(", abilities that are left"), Player.GetAbilitySystem()->GetActivatableAbilities().Num(), 0);
			}
		});

		It("comes on every weapon, also when whoever hears that the first one is gone destroys the Weapon Component", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddPlayerUser({ World->MakeStart(MakeWeapon(TEXT("Rifle"))), World->MakeStart(MakeWeapon(TEXT("Knife"))) });
			const UAbilitySystemComponent& AbilitySystem = *Hero.GetAbilitySystem();
			UModularTestAction& InspectRifle = GetAction(Hero, 0);
			UModularTestAction& InspectKnife = GetAction(Hero, 1);
			Hero.StartAction(Action_Inspect);
			Hero.React = [&Hero](const FString& Event, UModularWeapon& Weapon)
			{
				if (Event == TEXT("Rifle unequipped"))
				{
					Hero.DestroyComponent();
				}
			};

			Hero.UninitializeFromAbilitySystem();
			TestFalse(TEXT("The Weapon Component is there"), IsValid(&Hero));
			TestEqual(TEXT("What the rifle's action heard"), InspectRifle.TakeCalls(), TEXT("started, interrupted"));
			TestEqual(TEXT("What the knife's action heard"), InspectKnife.TakeCalls(), TEXT("started, interrupted"));
			TestFalse(TEXT("The user has their tag"), AbilitySystem.HasMatchingGameplayTag(Action_Inspect));
			TestEqual(TEXT("Abilities that are left"), AbilitySystem.GetActivatableAbilities().Num(), 0);
		});

		It("isn't told once Unreal clears the memory of a Weapon Component that nobody destroyed, such as with a whole world", [this]()
		{
			// An event of a Blueprint stops the game then.
			UModularTestWeaponComponent& Hero = World->AddPlayerUser({ World->MakeStart(MakeWeapon(TEXT("Rifle"))) });
			UModularTestAction& Inspect = GetAction(Hero);
			Hero.StartAction(Action_Inspect);
			Hero.TakeEvents();

			Hero.ConditionalBeginDestroy();
			TestEqual(TEXT("What its action heard"), Inspect.TakeCalls(), TEXT("started"));
			TestEqual(TEXT("What the user heard"), Hero.TakeEvents(), FString());
		});
	});

	Describe("Holding", [this]()
	{
		It("starts it by itself once the weapon's Draw has ended, if it's an action that does", [this]()
		{
			for (const bool bStartsWhileHeld : { true, false })
			{
				for (const bool bWithInput : { true, false })
				{
					UModularWeaponDefinition& Rifle = MakeWeapon(TEXT("Rifle"), bStartsWhileHeld);
					Rifle.Draw.Time = 0.5f;
					UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle, false) });
					const FString Who = FString::Printf(TEXT("One that %s, held with %s"), bStartsWhileHeld ? TEXT("starts while held") : TEXT("takes a press"), bWithInput ? TEXT("its input") : TEXT("Start Action"));

					Hero.SwitchToWeapon(&World->GetWeapon(Hero));
					if (bWithInput)
					{
						Press(Hero, Input_Fire);
					}
					else
					{
						TestFalse(Who + TEXT(", started"), Hero.StartAction(Action_Inspect));
					}
					World->TickFor(0.45);
					TestEqual(Who + TEXT(", before the end of the Draw"), GetAction(Hero).TakeCalls(), FString());
					World->TickFor(0.1);
					TestEqual(Who + TEXT(", after it"), GetAction(Hero).TakeCalls(), bStartsWhileHeld ? TEXT("started") : TEXT(""));
				}
			}
		});

		It("brings it back after a stagger, and not before that has ended", [this]()
		{
			for (const bool bHeldOn : { true, false })
			{
				UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeWeapon(TEXT("Rifle"), true)) });
				UModularTestAction& Inspect = GetAction(Hero);
				const FString Who = bHeldOn ? TEXT("Held on") : TEXT("Let go");

				Press(Hero, Input_Fire);
				UModularTestAbility& Stagger = StartAbility(Hero, UModularTestAbility_Stagger::StaticClass());
				TestEqual(Who + TEXT(", what it heard at first"), Inspect.TakeCalls(), TEXT("started, interrupted"));
				if (!bHeldOn)
				{
					Release(Hero, Input_Fire);
				}
				World->TickFor(0.5);
				TestEqual(Who + TEXT(", during the stagger"), Inspect.TakeCalls(), FString());
				Stagger.End();
				World->TickFor(0.1);
				TestEqual(Who + TEXT(", after it"), Inspect.TakeCalls(), bHeldOn ? TEXT("started") : TEXT(""));
			}
		});

		It("waits for the end of a stagger as well when it was still to start", [this]()
		{
			// Such as with fire held during a reload, which the stagger cuts short.
			UModularWeaponDefinition& Rifle = MakeWeapon(TEXT("Rifle"), true);
			World->AddAction<UModularTestAction>(Rifle).Tag = ModularWeaponsTags::Weapon_Action_Reload;
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
			UModularTestAction& Inspect = GetAction(Hero);
			Inspect.bCanStart = false;
			Hero.StartAction(ModularWeaponsTags::Weapon_Action_Reload);
			Press(Hero, Input_Fire);

			UModularTestAbility& Stagger = StartAbility(Hero, UModularTestAbility_Stagger::StaticClass());
			TestFalse(TEXT("The reload runs"), GetAction(Hero, 0, 1).IsRunning());
			Inspect.bCanStart = true;
			World->TickFor(0.5);
			TestEqual(TEXT("What it heard during the stagger"), Inspect.TakeCalls(), FString());
			Stagger.End();
			World->TickFor(0.1);
			TestEqual(TEXT("What it heard after it"), Inspect.TakeCalls(), TEXT("started"));
		});

		It("doesn't hinder a new press during a stagger, which only cancels", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeWeapon(TEXT("Rifle"), true)) });

			Press(Hero, Input_Fire);
			StartAbility(Hero, UModularTestAbility_Stagger::StaticClass());
			Release(Hero, Input_Fire);
			Press(Hero, Input_Fire);

			TestEqual(TEXT("What it heard"), GetAction(Hero).TakeCalls(), TEXT("started, interrupted, started"));
		});

		It("doesn't bring it back after a cancel that isn't by an ability, but a new press does", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeWeapon(TEXT("Rifle"), true)) });
			UModularTestAction& Inspect = GetAction(Hero);

			Press(Hero, Input_Fire);
			const FGameplayTagContainer Tags(ModularWeaponsTags::Weapon_Action);
			Hero.GetAbilitySystem()->CancelAbilities(&Tags);
			World->TickFor(0.5);
			TestEqual(TEXT("While it's held on"), Inspect.TakeCalls(), TEXT("started, interrupted"));
			Release(Hero, Input_Fire);
			World->Tick();
			Press(Hero, Input_Fire);
			TestEqual(TEXT("Pressed again"), Inspect.TakeCalls(), TEXT("started"));
		});

		It("doesn't bring it back after Cancel Action, but a new press does", [this]()
		{
			for (const bool bWithInput : { true, false })
			{
				UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeWeapon(TEXT("Rifle"), true)), World->MakeStart(MakeWeapon(TEXT("Knife"), true), false) });
				UModularTestAction& Inspect = GetAction(Hero);
				const FString Who = bWithInput ? TEXT("With its input") : TEXT("With Start Action");
				const auto Start = [&Hero, bWithInput]()
				{
					if (bWithInput)
					{
						Press(Hero, Input_Fire);
					}
					else
					{
						Hero.StartAction(Action_Inspect);
					}
				};

				Start();
				Hero.CancelAction(Action_Inspect);
				World->TickFor(0.5);
				TestEqual(Who + TEXT(", while it's held on"), Inspect.TakeCalls(), TEXT("started, interrupted"));
				if (bWithInput)
				{
					Release(Hero, Input_Fire);
					World->Tick();
				}
				Start();
				TestEqual(Who + TEXT(", started again"), Inspect.TakeCalls(), TEXT("started"));

				// Canceled is let go for good, also for the weapon that comes out next.
				Hero.CancelAction(Action_Inspect);
				if (!bWithInput)
				{
					Hero.SwitchToWeapon(&World->GetWeapon(Hero, 1));
					World->TickFor(0.1);
					TestFalse(Who + TEXT(", it runs on the knife"), GetAction(Hero, 1).IsRunning());
				}
			}
		});

		It("doesn't bring it back after Stop Action, although its input is still held", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeWeapon(TEXT("Rifle"), true)) });
			UModularTestAction& Inspect = GetAction(Hero);

			Press(Hero, Input_Fire);
			Hero.StopAction(Action_Inspect);
			Inspect.Finish();
			World->TickFor(0.5);
			TestEqual(TEXT("While it's held on"), Inspect.TakeCalls(), TEXT("started, released, ended"));
			Release(Hero, Input_Fire);
			World->Tick();
			Press(Hero, Input_Fire);
			TestEqual(TEXT("Pressed again"), Inspect.TakeCalls(), TEXT("started"));
		});

		It("brings it back once it can start again, when it ended by itself", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeWeapon(TEXT("Rifle"), true)) });
			UModularTestAction& Inspect = GetAction(Hero);

			Press(Hero, Input_Fire);
			Inspect.bCanStart = false;
			Inspect.Finish();
			World->TickFor(0.5);
			TestEqual(TEXT("As long as it can't"), Inspect.TakeCalls(), TEXT("started, ended"));
			Inspect.bCanStart = true;
			World->TickFor(0.1);
			TestEqual(TEXT("As soon as it can"), Inspect.TakeCalls(), TEXT("started"));
		});

		It("goes on with a weapon that comes back out", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeWeapon(TEXT("Rifle"), true)), World->MakeStart(World->MakeWeapon(TEXT("Knife")), false) });
			UModularTestAction& Inspect = GetAction(Hero);

			Press(Hero, Input_Fire);
			Hero.SwitchToWeapon(&World->GetWeapon(Hero, 1));
			World->TickFor(0.5);
			TestEqual(TEXT("While the knife is out"), Inspect.TakeCalls(), TEXT("started, interrupted"));
			Hero.SwitchToWeapon(&World->GetWeapon(Hero, 0));
			World->TickFor(0.1);
			TestEqual(TEXT("Once the rifle is out again"), Inspect.TakeCalls(), TEXT("started"));
		});

		It("lasts from Start Action to Stop Action, whatever weapon comes out, unless it's for one weapon", [this]()
		{
			for (const bool bForAll : { true, false })
			{
				UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeWeapon(TEXT("Rifle"), true)), World->MakeStart(MakeWeapon(TEXT("Knife"), true), false) });
				UModularWeapon* Rifle = &World->GetWeapon(Hero, 0);
				UModularTestAction& KnifeAction = GetAction(Hero, 1);
				const FString Who = bForAll ? TEXT("For every weapon") : TEXT("For the rifle");

				TestTrue(Who + TEXT(", started"), Hero.StartAction(Action_Inspect, bForAll ? nullptr : Rifle));
				Hero.SwitchToWeapon(&World->GetWeapon(Hero, 1));
				World->TickFor(0.1);
				TestEqual(Who + TEXT(", on the knife"), KnifeAction.TakeCalls(), bForAll ? TEXT("started") : TEXT(""));

				Hero.StopAction(Action_Inspect, bForAll ? nullptr : Rifle);
				Hero.SwitchToWeapon(Rifle);
				World->TickFor(0.1);
				TestEqual(Who + TEXT(", on the rifle, after Stop Action"), GetAction(Hero, 0).TakeCalls(), TEXT("started, interrupted"));
			}
		});

		It("lets go of one weapon with Stop Action, and holds on to the others", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeWeapon(TEXT("LeftPistol"), true)), World->MakeStart(MakeWeapon(TEXT("RightPistol"), true)) });

			Hero.StartAction(Action_Inspect);
			Hero.StopAction(Action_Inspect, &World->GetWeapon(Hero, 0));
			GetAction(Hero, 0).Finish();
			GetAction(Hero, 1).Finish();
			World->TickFor(0.1);

			TestEqual(TEXT("What the left one heard"), GetAction(Hero, 0).TakeCalls(), TEXT("started, released, ended"));
			TestEqual(TEXT("What the right one heard"), GetAction(Hero, 1).TakeCalls(), TEXT("started, ended, started"));
		});

		It("ends without a release when its input is taken away", [this]()
		{
			for (const bool bWithInput : { true, false })
			{
				UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeWeapon(TEXT("Rifle"), true)) });
				UModularTestAction& Inspect = GetAction(Hero);
				const FString Who = bWithInput ? TEXT("With its input") : TEXT("With Start Action, which has no input to lose");

				if (bWithInput)
				{
					Press(Hero, Input_Fire);
				}
				else
				{
					Hero.StartAction(Action_Inspect);
				}
				Forget(Hero);
				World->TickFor(0.1);
				TestEqual(Who, Inspect.TakeCalls(), bWithInput ? TEXT("started, interrupted") : TEXT("started"));

				if (bWithInput)
				{
					Press(Hero, Input_Fire);
					TestEqual(Who + TEXT(", pressed again"), Inspect.TakeCalls(), TEXT("started"));
				}
			}
		});

		It("has nothing to lose once it was let go", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeWeapon(TEXT("Rifle"))) });

			Press(Hero, Input_Fire);
			Release(Hero, Input_Fire);
			Forget(Hero);
			World->TickFor(0.1);

			TestEqual(TEXT("What it heard"), GetAction(Hero).TakeCalls(), TEXT("started, released"));
		});

		It("tries quietly for as long as it can't start", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeWeapon(TEXT("Rifle"), true)) });
			const TSharedRef<int32> Failures = MakeShared<int32>(0);
			Hero.GetAbilitySystem()->AbilityFailedCallbacks.AddLambda([Failures](const UGameplayAbility* Ability, const FGameplayTagContainer& Reasons) { ++*Failures; });

			GetAction(Hero).bCanStart = false;
			Press(Hero, Input_Fire);
			World->TickFor(0.5);

			TestEqual(TEXT("How often Unreal told that an ability failed, for one press"), *Failures, 1);
		});
	});

	Describe("Aiming", [this]()
	{
		// The first action is an Aim on the input Aim, the second one lowers the sights, such as a reload.
		const auto MakeWeaponThatAims = [this]() -> UModularWeaponDefinition&
		{
			UModularWeaponDefinition& Rifle = World->MakeWeapon(TEXT("Rifle"));
			World->AddAction<UModularWeaponAction_Aim>(Rifle).InputTag = Input_Aim;
			UModularTestAction& Reload = World->AddAction<UModularTestAction>(Rifle);
			Reload.Tag = ModularWeaponsTags::Weapon_Action_Reload;
			Reload.StopsAbilities.AddTag(ModularWeaponsTags::Weapon_Action_Aim);
			return Rifle;
		};

		It("lasts for as long as its input is held", [this, MakeWeaponThatAims]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeWeaponThatAims()) });
			Hero.TakeEvents();

			Press(Hero, Input_Aim);
			World->TickFor(0.1);
			TestTrue(TEXT("Held"), HasTag(Hero, ModularWeaponsTags::Weapon_Action_Aim));
			Release(Hero, Input_Aim);
			TestFalse(TEXT("Let go"), HasTag(Hero, ModularWeaponsTags::Weapon_Action_Aim));
			TestEqual(TEXT("What happened"), Hero.TakeEvents(), TEXT("Rifle Aim started, Rifle Aim ended"));

			Hero.StartAction(ModularWeaponsTags::Weapon_Action_Aim);
			World->TickFor(0.1);
			TestTrue(TEXT("After Start Action"), HasTag(Hero, ModularWeaponsTags::Weapon_Action_Aim));
			Hero.StopAction(ModularWeaponsTags::Weapon_Action_Aim);
			TestFalse(TEXT("After Stop Action"), HasTag(Hero, ModularWeaponsTags::Weapon_Action_Aim));
		});

		It("lasts until the next press with Toggle Aim", [this, MakeWeaponThatAims]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeWeaponThatAims()) });
			Hero.bToggleAim = true;
			Hero.TakeEvents();

			Press(Hero, Input_Aim);
			Release(Hero, Input_Aim);
			World->TickFor(0.5);
			TestTrue(TEXT("After the first press"), HasTag(Hero, ModularWeaponsTags::Weapon_Action_Aim));
			Press(Hero, Input_Aim);
			World->TickFor(0.5);
			TestFalse(TEXT("After the second, which is still held"), HasTag(Hero, ModularWeaponsTags::Weapon_Action_Aim));
			Release(Hero, Input_Aim);
			World->TickFor(0.1);
			TestEqual(TEXT("What happened"), Hero.TakeEvents(), TEXT("Rifle Aim started, Rifle Aim ended"));
		});

		It("comes back after something that lowered the sights, unless it's toggled", [this, MakeWeaponThatAims]()
		{
			for (const bool bToggled : { false, true })
			{
				UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeWeaponThatAims()) });
				Hero.bToggleAim = bToggled;
				const FString Who = bToggled ? TEXT("Toggled") : TEXT("Held");

				Press(Hero, Input_Aim);
				if (bToggled)
				{
					Release(Hero, Input_Aim);
				}
				Hero.StartAction(ModularWeaponsTags::Weapon_Action_Reload);
				World->TickFor(0.5);
				TestFalse(Who + TEXT(", during it"), HasTag(Hero, ModularWeaponsTags::Weapon_Action_Aim));
				GetAction(Hero, 0, 1).Finish();
				World->TickFor(0.1);
				TestEqual(Who + TEXT(", after it"), HasTag(Hero, ModularWeaponsTags::Weapon_Action_Aim), !bToggled);
			}
		});

		It("comes back only after a stagger, unless it's toggled", [this, MakeWeaponThatAims]()
		{
			for (const bool bToggled : { false, true })
			{
				UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeWeaponThatAims()) });
				Hero.bToggleAim = bToggled;
				const FString Who = bToggled ? TEXT("Toggled") : TEXT("Held");

				// The sights are lowered already as the stagger comes, and what lowered them is cut short by it.
				Press(Hero, Input_Aim);
				if (bToggled)
				{
					Release(Hero, Input_Aim);
				}
				Hero.StartAction(ModularWeaponsTags::Weapon_Action_Reload);
				UModularTestAbility& Stagger = StartAbility(Hero, UModularTestAbility_Stagger::StaticClass());
				World->TickFor(0.5);
				TestFalse(Who + TEXT(", during it"), HasTag(Hero, ModularWeaponsTags::Weapon_Action_Aim));
				Stagger.End();
				World->TickFor(0.1);
				TestEqual(Who + TEXT(", after it"), HasTag(Hero, ModularWeaponsTags::Weapon_Action_Aim), !bToggled);
			}
		});

		It("ends when its input is taken away, unless it's toggled", [this, MakeWeaponThatAims]()
		{
			for (const bool bToggled : { false, true })
			{
				UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeWeaponThatAims()) });
				Hero.bToggleAim = bToggled;

				Press(Hero, Input_Aim);
				Forget(Hero);
				World->TickFor(0.1);

				TestEqual(bToggled ? TEXT("Toggled") : TEXT("Held"), HasTag(Hero, ModularWeaponsTags::Weapon_Action_Aim), bToggled);
			}
		});

		It("tells that the weapon is up once its Raise Time has passed, anew each time it's aimed", [this, MakeWeaponThatAims]()
		{
			using namespace ModularWeaponsTags;

			UModularWeaponDefinition& Rifle = MakeWeaponThatAims();
			UModularTestWeaponComponent& AtOnce = World->AddUser({ World->MakeStart(Rifle) });
			Press(AtOnce, Input_Aim);
			TestTrue(TEXT("Without a Raise Time, it's up at once"), HasTag(AtOnce, Weapon_Action_Aim) && HasTag(AtOnce, Weapon_State_Aimed));
			Release(AtOnce, Input_Aim);
			TestFalse(TEXT("Let go, one of its tags is still there"), HasTag(AtOnce, Weapon_Action_Aim) || HasTag(AtOnce, Weapon_State_Aimed));

			World->AddStat(Rifle, Stat_Speed, 0.5f);
			CastChecked<UModularWeaponAction_Aim>(Rifle.Actions[0])->RaiseTime = World->MakeNumber(0.6f, Stat_Speed);
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
			for (const TCHAR* When : { TEXT("The first time"), TEXT("The second time") })
			{
				Press(Hero, Input_Aim);
				World->TickFor(0.25);
				TestTrue(FString(When) + TEXT(", they aim before 0.6 times 0.5 seconds"), HasTag(Hero, Weapon_Action_Aim));
				TestFalse(FString(When) + TEXT(", it's up before that"), HasTag(Hero, Weapon_State_Aimed));
				World->TickFor(0.1);
				TestTrue(FString(When) + TEXT(", it's up after it"), HasTag(Hero, Weapon_State_Aimed));
				Release(Hero, Input_Aim);
				TestFalse(FString(When) + TEXT(", it's still up when it's let go"), HasTag(Hero, Weapon_State_Aimed));
			}
		});

		It("lets an attack wait until the weapon is up, that needs it", [this, MakeWeaponThatAims]()
		{
			UModularWeaponDefinition& Rifle = MakeWeaponThatAims();
			CastChecked<UModularWeaponAction_Aim>(Rifle.Actions[0])->RaiseTime = 0.3f;
			UModularWeaponAction_Attack& Attack = World->AddAction<UModularWeaponAction_Attack>(Rifle);
			Attack.InputTag = Input_Fire;
			Attack.UserRequirements.RequireTags.AddTag(ModularWeaponsTags::Weapon_State_Aimed);
			UModularWeaponTrigger_Press& Trigger = World->MakePart<UModularWeaponTrigger_Press>(Attack);
			Trigger.TimeBetweenAttacks = 0.1f;
			Trigger.EarlyPressTime = 0.35f;
			Attack.Trigger = &Trigger;
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
			Hero.TakeEvents();

			Press(Hero, Input_Fire);
			World->TickFor(0.5);
			TestEqual(TEXT("Pressed without aiming"), Hero.TakeEvents(), FString());
			Press(Hero, Input_Aim);
			World->TickFor(0.5);
			TestEqual(TEXT("Aimed with it still held"), Hero.TakeEvents(), TEXT("Rifle Aim started"));
			Release(Hero, Input_Fire);
			Release(Hero, Input_Aim);
			Hero.TakeEvents();

			Press(Hero, Input_Aim);
			Press(Hero, Input_Fire);
			World->TickFor(0.25);
			TestEqual(TEXT("Both pressed at once, before it's up"), Hero.TakeEvents(), TEXT("Rifle Aim started"));
			World->TickFor(0.1);
			TestEqual(TEXT("Once it's up"), Hero.TakeEvents(), TEXT("Rifle Attack started, Rifle attacks"));
		});

		It("is stopped by what it is as well, whatever its Tag is", [this, MakeWeaponThatAims]()
		{
			UModularWeaponDefinition& Rifle = MakeWeaponThatAims();
			Rifle.Actions[0]->Tag = Action_Inspect;
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });

			Press(Hero, Input_Aim);
			Hero.StartAction(ModularWeaponsTags::Weapon_Action_Reload);
			World->TickFor(0.5);
			TestFalse(TEXT("During what lowers the sights"), HasTag(Hero, Action_Inspect));
			GetAction(Hero, 0, 1).Finish();
			World->TickFor(0.1);
			TestTrue(TEXT("After it, as it's still held"), HasTag(Hero, Action_Inspect));
		});
	});

	Describe("An ability of the game's own", [this]()
	{
		It("is the user's for as long as the weapon is out", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeWeaponWithAbility(TEXT("Rifle"));
			Rifle.Draw.Time = 0.5f;
			Rifle.PutAway.Time = 0.5f;
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle, false) });
			const auto Count = [&Hero]() { return FindAbilities(Hero, UModularTestAbility::StaticClass()).Num(); };

			TestEqual(TEXT("Put away"), Count(), 0);
			Hero.SwitchToWeapon(&World->GetWeapon(Hero));
			World->TickFor(0.45);
			TestEqual(TEXT("While it's drawn"), Count(), 0);
			World->TickFor(0.1);
			TestEqual(TEXT("Ready"), Count(), 1);
			Hero.PutAwayWeapon();
			TestEqual(TEXT("While it's put away"), Count(), 0);
		});

		It("isn't the user's when the Look of something that gets attached puts the weapon away as it appears", [this]()
		{
			UModularWeaponDefinition& Launcher = MakeWeaponWithAbility(TEXT("Launcher"));
			Launcher.Look.Actor = AModularTestLook::StaticClass();
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(World->MakeWeapon(TEXT("Rifle"))) });

			for (const bool bPutsAway : { false, true })
			{
				if (bPutsAway)
				{
					Hero.ReactToLook = [&Hero]() { Hero.PutAwayWeapon(); };
				}
				UModularWeapon* Attached = NewObject<UModularWeapon>(&Hero);
				Hero.AddWeapon(Attached, &Launcher, 1, false, &World->GetWeapon(Hero));
				TestEqual(bPutsAway ? TEXT("When it does") : TEXT("When it doesn't"), FindAbilities(Hero, UModularTestAbility::StaticClass()).Num(), bPutsAway ? 0 : 1);
				Hero.UnequipWeapon(Attached);
			}
			Hero.ReactToLook = nullptr;
		});

		It("comes back at the end of the Draw as well when the weapon is taken out again while it's put away", [this]()
		{
			// One that can't be canceled ends as well, but later.
			for (const bool bCanBeCanceled : { true, false })
			{
				UModularWeaponDefinition& Rifle = MakeWeaponWithAbility(TEXT("Rifle"));
				Rifle.Draw.Time = 0.5f;
				Rifle.PutAway.Time = 0.5f;
				UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
				const auto Count = [&Hero]() { return FindAbilities(Hero, UModularTestAbility::StaticClass()).Num(); };
				const FString Who = bCanBeCanceled ? TEXT("One that can be canceled") : TEXT("One that can't");
				Hero.React = [&Hero](const FString& Event, UModularWeapon& Weapon)
				{
					if (Event == TEXT("Rifle Inspect interrupted"))
					{
						Hero.SwitchToWeapon(&Weapon);
					}
				};

				Hero.StartAction(Action_Inspect);
				GetAbility(Hero).SetCanBeCanceled(bCanBeCanceled);
				Hero.PutAwayWeapon();
				TestEqual(Who + TEXT(", its weapon"), World->DescribeWeapons(Hero), TEXT("Rifle Drawing"));
				TestEqual(Who + TEXT(", how many there are during the Draw"), Count(), 0);
				World->TickFor(0.55);
				TestEqual(Who + TEXT(", its weapon after the Draw"), World->DescribeWeapons(Hero), TEXT("Rifle Ready"));
				TestEqual(Who + TEXT(", how many there are then"), Count(), 1);
			}
		});

		It("puts the action's Tag on the user while it runs, and knows its weapon", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeWeaponWithAbility(TEXT("Rifle"))) });
			UModularWeaponAction_CustomAbility& Inspect = GetAction<UModularWeaponAction_CustomAbility>(Hero);
			Hero.TakeEvents();

			Press(Hero, Input_Fire);
			TestTrue(TEXT("It runs, and its tag is there"), Inspect.IsRunning() && HasTag(Hero, Action_Inspect));
			TestTrue(TEXT("The ability knows the weapon"), GetAbility(Hero).Weapon == &World->GetWeapon(Hero));
			World->TickFor(0.1);
			GetAbility(Hero).End();
			TestFalse(TEXT("It runs, or its tag is there"), Inspect.IsRunning() || HasTag(Hero, Action_Inspect));
			TestEqual(TEXT("What happened"), Hero.TakeEvents(), TEXT("Rifle Inspect started, Rifle Inspect ended"));
		});

		It("hears Start Action and Stop Action as it hears its input, once each", [this]()
		{
			// Some ability systems tell the tasks that wait for input themselves, others leave that to whoever passes the input on.
			for (const bool bTellsTasks : { false, true })
			{
				AActor& Actor = World->AddActor<AActor>();
				UAbilitySystemComponent* AbilitySystem = bTellsTasks ? NewObject<UModularTestAbilitySystem_TellsTasks>(&Actor) : NewObject<UAbilitySystemComponent>(&Actor);
				AbilitySystem->RegisterComponent();
				AbilitySystem->InitAbilityActorInfo(&Actor, &Actor);
				UModularTestWeaponComponent& Enemy = World->AddWeaponComponent(Actor, { World->MakeStart(MakeWeaponWithAbility(TEXT("Rifle"))) });
				const FString Who = bTellsTasks ? TEXT("One that tells the tasks itself") : TEXT("Unreal's own");

				TestTrue(Who + TEXT(", started"), Enemy.StartAction(Action_Inspect));
				TestTrue(Who + TEXT(", pressed"), Enemy.StartAction(Action_Inspect));
				Enemy.StopAction(Action_Inspect);
				TestEqual(Who + TEXT(", what the ability heard"), GetAbility(Enemy).TakeCalls(), TEXT("started, pressed, (pressed), released, (released)"));
			}
		});

		It("goes by its own rules, and not by the action's", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeWeaponWithAbility(TEXT("Rifle"))) });
			const FGameplayTagContainer Blocked(ModularWeaponsTags::Weapon_Action_Aim);

			Hero.GetAbilitySystem()->BlockAbilitiesWithTags(Blocked);
			TestFalse(TEXT("While its own tag is blocked"), Hero.CanStartAction(Action_Inspect) || Hero.StartAction(Action_Inspect));
			Hero.GetAbilitySystem()->UnBlockAbilitiesWithTags(Blocked);
			TestTrue(TEXT("While it isn't"), Hero.CanStartAction(Action_Inspect) && Hero.StartAction(Action_Inspect));
			TestFalse(TEXT("It can start again while it runs"), Hero.CanStartAction(Action_Inspect));
		});

		It("is canceled as the weapon is put away, and by Cancel Action", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeWeaponWithAbility(TEXT("Rifle"))) });
			UModularTestAbility& Ability = GetAbility(Hero);
			Hero.TakeEvents();

			Hero.StartAction(Action_Inspect);
			TestTrue(TEXT("It was running"), Hero.CancelAction(Action_Inspect));
			TestFalse(TEXT("It was still running"), Hero.CancelAction(Action_Inspect));
			TestEqual(TEXT("What it heard of Cancel Action"), Ability.TakeCalls(), TEXT("started, interrupted"));

			Hero.StartAction(Action_Inspect);
			Hero.PutAwayWeapon();
			TestEqual(TEXT("What it heard as the weapon was put away"), Ability.TakeCalls(), TEXT("started, interrupted"));
			TestEqual(TEXT("What happened"), Hero.TakeEvents(), TEXT("Rifle Inspect started, Rifle Inspect interrupted, Rifle Inspect started, Rifle Inspect interrupted, Rifle put away"));
			TestFalse(TEXT("Its tag is there"), HasTag(Hero, Action_Inspect));
		});

		It("ends with the action's Finish as well", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeWeaponWithAbility(TEXT("Rifle"))) });

			Hero.StartAction(Action_Inspect);
			TestTrue(TEXT("The ability runs before"), GetAbility(Hero).IsActive());
			GetAction<UModularWeaponAction_CustomAbility>(Hero).Finish();

			TestFalse(TEXT("The ability runs"), GetAbility(Hero).IsActive());
			TestFalse(TEXT("The action's tag is there"), HasTag(Hero, Action_Inspect));
		});

		It("runs until its last one ends, when Unreal makes a new one for each start", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeWeaponWithAbility(TEXT("Rifle"), UModularTestAbility_PerStart::StaticClass())) });
			UAbilitySystemComponent& AbilitySystem = *Hero.GetAbilitySystem();
			const FGameplayAbilitySpecHandle Handle = FindAbilities(Hero, UModularTestAbility_PerStart::StaticClass())[0];
			Hero.TakeEvents();

			AbilitySystem.TryActivateAbility(Handle);
			AbilitySystem.TryActivateAbility(Handle);
			const TArray<UGameplayAbility*> Started = AbilitySystem.FindAbilitySpecFromHandle(Handle)->GetAbilityInstances();
			if (!TestEqual(TEXT("How many run"), Started.Num(), 2))
			{
				return;
			}
			CastChecked<UModularTestAbility>(Started[0])->End();
			TestTrue(TEXT("After the first one's end"), HasTag(Hero, Action_Inspect));
			CastChecked<UModularTestAbility>(Started[1])->End();
			TestFalse(TEXT("After the last one's end"), HasTag(Hero, Action_Inspect));
			TestEqual(TEXT("What happened"), Hero.TakeEvents(), TEXT("Rifle Inspect started, Rifle Inspect ended"));
		});

		It("has no weapon when it came with none", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeWeapon(TEXT("Rifle"))) });

			TestNull(TEXT("One of the user's own"), UModularWeaponsLibrary::GetWeaponFromAbility(&StartAbility(Hero, UModularTestAbility::StaticClass())));
			TestNull(TEXT("The class itself, which Unreal asks whether it can start"), UModularWeaponsLibrary::GetWeaponFromAbility(GetDefault<UModularTestAbility>()));
			TestNull(TEXT("None"), UModularWeaponsLibrary::GetWeaponFromAbility(nullptr));
		});
	});

	Describe("Whoever hears of it", [this]()
	{
		It("can take the weapon away as an action starts, which then never gets to begin", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeWeapon(TEXT("Rifle"), true)) });
			UModularTestAction& Inspect = GetAction(Hero);
			Hero.TakeEvents();
			Hero.React = [&Hero](const FString& Event, UModularWeapon& Weapon)
			{
				if (Event == TEXT("Rifle Inspect started"))
				{
					Hero.UnequipWeapon(&Weapon);
				}
			};

			Press(Hero, Input_Fire);
			World->TickFor(0.1);

			TestEqual(TEXT("What happened"), Hero.TakeEvents(), TEXT("Rifle Inspect started, Rifle Inspect interrupted, Rifle unequipped"));
			TestEqual(TEXT("What the action heard"), Inspect.TakeCalls(), FString());
			TestFalse(TEXT("It runs, or its tag is there"), Inspect.IsRunning() || HasTag(Hero, Action_Inspect));
			TestEqual(TEXT("Its abilities"), Hero.GetAbilitySystem()->GetActivatableAbilities().Num(), 0);
		});

		It("can take the weapon away as an action ends", [this]()
		{
			for (const bool bFinishes : { true, false })
			{
				UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeWeapon(TEXT("Rifle"), true)) });
				UModularTestAction& Inspect = GetAction(Hero);
				const FString End = bFinishes ? TEXT("Rifle Inspect ended") : TEXT("Rifle Inspect interrupted");
				Hero.TakeEvents();
				Hero.React = [&Hero, End](const FString& Event, UModularWeapon& Weapon)
				{
					if (Event == End)
					{
						Hero.UnequipWeapon(&Weapon);
					}
				};

				Hero.StartAction(Action_Inspect);
				if (bFinishes)
				{
					Inspect.Finish();
				}
				else
				{
					Hero.CancelAction(Action_Inspect);
				}
				World->TickFor(0.1);

				TestEqual(End + TEXT(", what happened"), Hero.TakeEvents(), TEXT("Rifle Inspect started, ") + End + TEXT(", Rifle unequipped"));
				TestEqual(End + TEXT(", its abilities"), Hero.GetAbilitySystem()->GetActivatableAbilities().Num(), 0);
			}
		});

		It("can take the weapon away as an ability of the game's own ends", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeWeaponWithAbility(TEXT("Rifle"))) });
			Hero.TakeEvents();
			Hero.React = [&Hero](const FString& Event, UModularWeapon& Weapon)
			{
				if (Event == TEXT("Rifle Inspect ended"))
				{
					Hero.UnequipWeapon(&Weapon);
				}
			};

			Hero.StartAction(Action_Inspect);
			GetAbility(Hero).End();

			TestEqual(TEXT("What happened"), Hero.TakeEvents(), TEXT("Rifle Inspect started, Rifle Inspect ended, Rifle unequipped"));
			TestEqual(TEXT("Its abilities"), Hero.GetAbilitySystem()->GetActivatableAbilities().Num(), 0);
		});

		It("can take the weapon away as an ability of the game's own starts", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeWeaponWithAbility(TEXT("Rifle"))) });
			UModularWeaponAction_CustomAbility& Inspect = GetAction<UModularWeaponAction_CustomAbility>(Hero);
			Hero.React = [&Hero](const FString& Event, UModularWeapon& Weapon)
			{
				if (Event == TEXT("Rifle Inspect started"))
				{
					Hero.UnequipWeapon(&Weapon);
				}
			};

			Hero.StartAction(Action_Inspect);

			TestFalse(TEXT("It runs, or its tag is there"), Inspect.IsRunning() || HasTag(Hero, Action_Inspect));
			TestEqual(TEXT("Its abilities"), Hero.GetAbilitySystem()->GetActivatableAbilities().Num(), 0);
		});

		It("can take the weapon away at any moment in which Unreal tells that its ability ends", [this]()
		{
			for (const bool bOwnAbility : { false, true })
			{
				for (const bool bFromAbility : { false, true })
				{
					UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(bOwnAbility ? MakeWeaponWithAbility(TEXT("Rifle")) : MakeWeapon(TEXT("Rifle"))) });
					UModularWeaponAction& Inspect = GetAction<UModularWeaponAction>(Hero);
					UAbilitySystemComponent& AbilitySystem = *Hero.GetAbilitySystem();
					const FString Who = FString::Printf(TEXT("%s, told by %s"), bOwnAbility ? TEXT("An ability of the game's own") : TEXT("An action"), bFromAbility ? TEXT("the ability") : TEXT("the ability system"));
					const auto TakeAway = [&Hero]()
					{
						if (!Hero.GetWeapons().IsEmpty())
						{
							Hero.UnequipWeapon(Hero.GetWeapons()[0]);
						}
					};

					Hero.StartAction(Action_Inspect);
					TestTrue(Who + TEXT(", it runs before"), Inspect.IsRunning());
					if (bFromAbility)
					{
						AbilitySystem.GetActivatableAbilities()[0].GetPrimaryInstance()->OnGameplayAbilityEnded.AddLambda([TakeAway](UGameplayAbility* Ability) { TakeAway(); });
					}
					else
					{
						AbilitySystem.OnAbilityEnded.AddLambda([TakeAway](const FAbilityEndedData& Data) { TakeAway(); });
					}
					if (bOwnAbility)
					{
						GetAbility(Hero).End();
					}
					else
					{
						Inspect.Finish();
					}

					TestFalse(Who + TEXT(", it runs, or its tag is there"), Inspect.IsRunning() || HasTag(Hero, Action_Inspect));
					TestEqual(Who + TEXT(", its abilities"), AbilitySystem.GetActivatableAbilities().Num(), 0);
				}
			}
		});

		It("can start an action again as it ends, but not the action itself in its On Ended", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeWeapon(TEXT("Rifle"))) });
			UModularTestAction& Inspect = GetAction(Hero);
			Hero.React = [&Hero](const FString& Event, UModularWeapon& Weapon)
			{
				if (Event == TEXT("Rifle Inspect ended"))
				{
					Hero.StartAction(Action_Inspect);
				}
			};
			Inspect.React = [this, &Hero](const FString& Call)
			{
				if (Call == TEXT("ended"))
				{
					TestFalse(TEXT("It starts in its own On Ended"), Hero.StartAction(Action_Inspect));
				}
			};

			Hero.StartAction(Action_Inspect);
			Inspect.Finish();

			TestEqual(TEXT("What the action heard"), Inspect.TakeCalls(), TEXT("started, ended, started"));
			TestTrue(TEXT("It runs, and its tag is there"), Inspect.IsRunning() && HasTag(Hero, Action_Inspect));
		});

		It("can end an action as soon as it starts", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeWeapon(TEXT("Rifle"))) });
			UModularTestAction& Inspect = GetAction(Hero);
			Inspect.React = [&Inspect](const FString& Call)
			{
				if (Call == TEXT("started"))
				{
					Inspect.Finish();
				}
			};

			TestTrue(TEXT("It started"), Hero.StartAction(Action_Inspect));
			TestFalse(TEXT("It runs"), Inspect.IsRunning());
			TestEqual(TEXT("What it heard"), Inspect.TakeCalls(), TEXT("started, ended"));
			Hero.StopAction(Action_Inspect);
			Hero.GetAbilitySystem()->TryActivateAbility(Hero.GetAbilitySystem()->GetActivatableAbilities()[0].Handle);
			TestEqual(TEXT("What it heard when nothing held it"), Inspect.TakeCalls(), TEXT("started, ended"));
		});

		It("can stop an action that is about to stop others, or take all weapons away, and then it stops nothing more", [this]()
		{
			for (const bool bTakesAllAway : { false, true })
			{
				UModularWeaponDefinition& Rifle = MakeWeapon(TEXT("Rifle"));
				for (const FGameplayTag& Tag : { Action_Heavy, FGameplayTag(ModularWeaponsTags::Weapon_Action_Reload) })
				{
					World->AddAction<UModularTestAction>(Rifle).Tag = Tag;
					Rifle.Actions[0]->StopsAbilities.AddTag(Tag);
				}
				UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
				Hero.StartAction(Action_Heavy);
				Hero.StartAction(ModularWeaponsTags::Weapon_Action_Reload);
				Hero.TakeEvents();
				Hero.React = [&Hero, bTakesAllAway](const FString& Event, UModularWeapon& Weapon)
				{
					if (Event != TEXT("Rifle Heavy interrupted"))
					{
						return;
					}
					if (bTakesAllAway)
					{
						Hero.UninitializeFromAbilitySystem();
					}
					else
					{
						Hero.CancelAction(Action_Inspect);
					}
				};

				Hero.StartAction(Action_Inspect);
				if (bTakesAllAway)
				{
					TestEqual(TEXT("What happened when it took all away"), Hero.TakeEvents(), TEXT("Rifle Heavy interrupted, Rifle Reload interrupted, Rifle unequipped"));
				}
				else
				{
					TestEqual(TEXT("What happened when it stopped it"), Hero.TakeEvents(), TEXT("Rifle Heavy interrupted"));
					TestTrue(TEXT("The other one runs on"), GetAction(Hero, 0, 2).IsRunning());
				}
			}
		});

		It("can switch back as an action ends because its weapon is put away", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeWeapon(TEXT("Rifle"));
			Rifle.Draw.Time = 0.5f;
			Rifle.PutAway.Time = 0.5f;
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle), World->MakeStart(MakeWeapon(TEXT("Knife")), false) });
			Hero.React = [&Hero](const FString& Event, UModularWeapon& Weapon)
			{
				if (Event == TEXT("Rifle Inspect interrupted"))
				{
					Hero.SwitchToWeapon(&Weapon);
				}
			};

			Hero.StartAction(Action_Inspect);
			Hero.SwitchToWeapon(&World->GetWeapon(Hero, 1));
			TestEqual(TEXT("At once"), World->DescribeWeapons(Hero), TEXT("Rifle Drawing, Knife PutAway"));
			World->TickFor(0.55);
			TestEqual(TEXT("After its Draw"), World->DescribeWeapons(Hero), TEXT("Rifle Ready, Knife PutAway"));
			TestTrue(TEXT("It can start again"), Hero.StartAction(Action_Inspect));
		});
	});

	Describe("An animation of an action", [this]()
	{
		It("tells it of its Weapon Moment and of its end", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeWeapon(TEXT("Rifle"))) });
			UModularTestAction& Inspect = GetAction(Hero);

			Hero.StartAction(Action_Inspect);
			Inspect.PlayWeaponAnimation(MakeTimed(0.5f));
			World->TickFor(0.45);
			TestEqual(TEXT("What it heard until shortly before its end"), Inspect.TakeCalls(), TEXT("started"));
			World->TickFor(0.1);
			TestEqual(TEXT("What it heard then"), Inspect.TakeCalls(), TEXT("moment, animation ended"));
			TestTrue(TEXT("The action runs on"), Inspect.IsRunning());
		});

		It("gives way to the next one without a word", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeWeapon(TEXT("Rifle"))) });
			UModularTestAction& Inspect = GetAction(Hero);

			Hero.StartAction(Action_Inspect);
			Inspect.PlayWeaponAnimation(MakeTimed(0.5f));
			World->TickFor(0.2);
			Inspect.PlayWeaponAnimation(MakeTimed(0.5f));
			World->TickFor(0.45);
			TestEqual(TEXT("What it heard when the first one would have ended long ago"), Inspect.TakeCalls(), TEXT("started"));
			World->TickFor(0.1);
			TestEqual(TEXT("What it heard at the end of the second one"), Inspect.TakeCalls(), TEXT("moment, animation ended"));
		});

		It("is cut short along with the action, and plays on when the action finishes", [this]()
		{
			for (const bool bFinishes : { true, false })
			{
				UAnimMontage& Montage = World->MakeMontage(1.0f, { 0.5f });
				UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(MakeWeapon(TEXT("Rifle"))) });
				UModularTestAction& Inspect = GetAction(Hero);
				FModularWeaponAnimation Animation;
				Animation.UserMontage = &Montage;
				const FString Who = bFinishes ? TEXT("Finished") : TEXT("Canceled");

				Hero.StartAction(Action_Inspect);
				Inspect.PlayWeaponAnimation(Animation);
				World->TickFor(0.1);
				TestTrue(Who + TEXT(", before, it plays"), World->IsPlaying(Hero, Montage));
				if (bFinishes)
				{
					Inspect.Finish();
				}
				else
				{
					Hero.CancelAction(Action_Inspect);
				}
				World->TickFor(0.1);
				TestEqual(Who + TEXT(", after, it plays"), World->IsPlaying(Hero, Montage), bFinishes);
				Inspect.TakeCalls();
				World->TickFor(1.5);
				TestEqual(Who + TEXT(", what the action still heard of it"), Inspect.TakeCalls(), FString());
			}
		});

		It("needs its weapon out", [this]()
		{
			UAnimMontage& Montage = World->MakeMontage(1.0f);
			UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(MakeWeapon(TEXT("Rifle"))) });
			UModularTestAction& Inspect = GetAction(Hero);
			FModularWeaponAnimation Animation;
			Animation.UserMontage = &Montage;

			Hero.PutAwayWeapon();
			Inspect.PlayWeaponAnimation(Animation);
			World->TickFor(0.1);
			TestFalse(TEXT("Put away"), World->IsPlaying(Hero, Montage));
			Hero.SwitchToWeapon(&World->GetWeapon(Hero));
			Inspect.PlayWeaponAnimation(Animation);
			World->TickFor(0.1);
			TestTrue(TEXT("Out again"), World->IsPlaying(Hero, Montage));
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
