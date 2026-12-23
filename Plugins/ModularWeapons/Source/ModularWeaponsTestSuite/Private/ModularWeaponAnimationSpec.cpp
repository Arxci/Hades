#include "ModularWeaponComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Animation/AnimComposite.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "Misc/AutomationTest.h"

#include "ModularWeapon.h"
#include "ModularWeaponAnimationTestWorld.h"
#include "ModularWeaponDefinition.h"

BEGIN_DEFINE_SPEC(FModularWeaponAnimationSpec, "ModularWeapons.Animation", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FModularWeaponAnimationTestWorld> World;

	/** Gives someone a weapon, and tests how long it takes until it's ready, to a frame. */
	void TestDraw(const FString& What, UModularTestWeaponComponent& User, const UModularWeaponDefinition& Weapon, double Expected);

	/** Someone with a mesh that has no Anim Class, such as a turret. */
	UModularTestWeaponComponent& AddTurret();

	/** The mesh of what someone holds. The test fails without one. */
	USkeletalMeshComponent* FindSlide(const UModularTestWeaponComponent& User);
END_DEFINE_SPEC(FModularWeaponAnimationSpec)

void FModularWeaponAnimationSpec::TestDraw(const FString& What, UModularTestWeaponComponent& User, const UModularWeaponDefinition& Weapon, double Expected)
{
	const UModularWeapon* Drawn = User.EquipWeapon(&Weapon);
	const double Time = World->GetTimeUntil([Drawn]() { return Drawn->GetState() == EModularWeaponState::Ready; });
	TestEqual(What, Time, Expected, 0.02);
}

UModularTestWeaponComponent& FModularWeaponAnimationSpec::AddTurret()
{
	AActor& Turret = World->AddCharacter();
	World->AddMesh(Turret, NAME_None, nullptr);
	return World->AddWeaponComponent(Turret);
}

USkeletalMeshComponent* FModularWeaponAnimationSpec::FindSlide(const UModularTestWeaponComponent& User)
{
	const TArray<AActor*> Looks = World->GetLooks(User);
	const AModularTestLook* Look = Looks.IsEmpty() ? nullptr : Cast<AModularTestLook>(Looks[0]);
	TestNotNull(TEXT("What the user holds"), Look);
	return Look ? Look->Slide : nullptr;
}

void FModularWeaponAnimationSpec::Define()
{
	using namespace ModularWeaponTestTags;

	BeforeEach([this]()
	{
		World = MakeUnique<FModularWeaponAnimationTestWorld>(*this);
	});

	AfterEach([this]()
	{
		World.Reset();
	});

	Describe("A User Montage", [this]()
	{
		It("plays on the user, and it all takes as long as it does", [this]()
		{
			UModularWeaponDefinition& Rifle = World->MakeWeapon(TEXT("Rifle"));
			UAnimMontage& Montage = World->MakeMontage(0.5f);
			Rifle.Draw.UserMontage = &Montage;
			UModularTestWeaponComponent& Hero = World->AddAnimatedUser();

			Hero.EquipWeapon(&Rifle);
			TestTrue(TEXT("It plays"), World->IsPlaying(Hero, Montage));
			TestEqual(TEXT("The weapon at first"), World->DescribeWeapons(Hero), TEXT("Rifle Drawing"));
			World->TickFor(0.45);
			TestEqual(TEXT("The weapon a moment before the end"), World->DescribeWeapons(Hero), TEXT("Rifle Drawing"));
			World->TickFor(0.07);
			TestEqual(TEXT("The weapon after it"), World->DescribeWeapons(Hero), TEXT("Rifle Ready"));
		});

		It("takes as long when it holds its last pose, or only blends out after its end", [this]()
		{
			UModularWeaponDefinition& Rifle = World->MakeWeapon(TEXT("Rifle"));
			UAnimMontage& Holds = World->MakeMontage(0.5f);
			Holds.bEnableAutoBlendOut = false;
			Rifle.Draw.UserMontage = &Holds;
			TestDraw(TEXT("One that holds its last pose"), World->AddAnimatedUser(), Rifle, 0.5);

			UAnimMontage& BlendsLate = World->MakeMontage(0.5f);
			BlendsLate.BlendOutTriggerTime = 0.0f;
			Rifle.Draw.UserMontage = &BlendsLate;
			TestDraw(TEXT("One that blends out after its end"), World->AddAnimatedUser(), Rifle, 0.5);
		});

		It("does what it's for at its Weapon Moment, and plays on", [this]()
		{
			UModularWeaponDefinition& Rifle = World->MakeWeapon(TEXT("Rifle"));
			UAnimMontage& Montage = World->MakeMontage(0.5f, { 0.2f });
			Rifle.Draw.UserMontage = &Montage;
			UModularTestWeaponComponent& Hero = World->AddAnimatedUser();

			TestDraw(TEXT("Until the moment"), Hero, Rifle, 0.2);
			TestTrue(TEXT("It still plays then"), World->IsPlaying(Hero, Montage));
			World->TickFor(0.6);
			TestFalse(TEXT("It ends by itself"), World->IsPlaying(Hero, Montage));
			TestEqual(TEXT("The weapon after that"), World->DescribeWeapons(Hero), TEXT("Rifle Ready"));
		});

		It("can have its Weapon Moment in an animation inside it, or as a branching point", [this]()
		{
			UModularWeaponDefinition& Rifle = World->MakeWeapon(TEXT("Rifle"));
			Rifle.Draw.UserMontage = &World->MakeMontageOf(World->MakeAnimation(0.5f, { 0.2f }));
			TestDraw(TEXT("In an animation inside it"), World->AddAnimatedUser(), Rifle, 0.2);

			UAnimMontage& Montage = World->MakeMontage(0.5f);
			World->AddMoment(Montage, 0.2f, EMontageNotifyTickType::BranchingPoint);
			Rifle.Draw.UserMontage = &Montage;
			TestDraw(TEXT("As a branching point"), World->AddAnimatedUser(), Rifle, 0.2);
		});

		It("does it at the end when the moment never came, such as one with a chance of 0", [this]()
		{
			UModularWeaponDefinition& Rifle = World->MakeWeapon(TEXT("Rifle"));
			UAnimMontage& Montage = World->MakeMontage(0.5f);
			World->AddMoment(Montage, 0.2f, EMontageNotifyTickType::Queued, 0.0f);
			Rifle.Draw.UserMontage = &Montage;

			TestDraw(TEXT("Until the end"), World->AddAnimatedUser(), Rifle, 0.5);
		});

		It("listens to its own Weapon Moment only, and not to one of the game's own montages", [this]()
		{
			UModularWeaponDefinition& Rifle = World->MakeWeapon(TEXT("Rifle"));
			UAnimMontage& Montage = World->MakeMontage(0.5f);
			Rifle.Draw.UserMontage = &Montage;
			UModularTestWeaponComponent& Hero = World->AddAnimatedUser();
			USkeletalMeshComponent& Other = World->AddMesh(*Hero.GetOwner());

			Hero.EquipWeapon(&Rifle);
			Other.GetAnimInstance()->Montage_Play(&World->MakeMontage(0.5f, { 0.1f }));
			World->TickFor(0.3);

			TestEqual(TEXT("The weapon after the other moment"), World->DescribeWeapons(Hero), TEXT("Rifle Drawing"));
		});

		It("is over at once when something cuts it short", [this]()
		{
			UModularWeaponDefinition& Rifle = World->MakeWeapon(TEXT("Rifle"));
			UAnimMontage& Montage = World->MakeMontage(0.5f);
			Rifle.Draw.UserMontage = &Montage;
			UModularTestWeaponComponent& Hero = World->AddAnimatedUser();
			UModularTestWeaponComponent& Enemy = World->AddAnimatedUser();
			UAnimInstance* HeroAnim = Hero.GetOwner()->FindComponentByClass<USkeletalMeshComponent>()->GetAnimInstance();
			UAnimInstance* EnemyAnim = Enemy.GetOwner()->FindComponentByClass<USkeletalMeshComponent>()->GetAnimInstance();

			Hero.EquipWeapon(&Rifle);
			Enemy.EquipWeapon(&Rifle);
			World->TickFor(0.2);
			TestEqual(TEXT("The hero's weapon before it"), World->DescribeWeapons(Hero), TEXT("Rifle Drawing"));
			HeroAnim->Montage_Stop(0.1f, &Montage);
			EnemyAnim->Montage_Play(&World->MakeMontage(1.0f));
			World->Tick();

			TestEqual(TEXT("The hero's, once it was stopped"), World->DescribeWeapons(Hero), TEXT("Rifle Ready"));
			TestEqual(TEXT("The enemy's, once a stagger took its place"), World->DescribeWeapons(Enemy), TEXT("Rifle Ready"));
		});

		It("stops when the weapon does something else, also when that has no montage", [this]()
		{
			UModularWeaponDefinition& Rifle = World->MakeWeapon(TEXT("Rifle"));
			UAnimMontage& Montage = World->MakeMontage(1.0f);
			Rifle.Draw.UserMontage = &Montage;
			Rifle.PutAway.Time = 0.5f;
			UModularTestWeaponComponent& Hero = World->AddAnimatedUser();

			Hero.EquipWeapon(&Rifle);
			World->TickFor(0.2);
			TestTrue(TEXT("It plays before that"), World->IsPlaying(Hero, Montage));
			Hero.PutAwayWeapon();
			TestFalse(TEXT("It plays after it"), World->IsPlaying(Hero, Montage));
		});

		It("goes by what a long frame passes, such as one of 0.4 seconds", [this]()
		{
			UModularWeaponDefinition& Rifle = World->MakeWeapon(TEXT("Rifle"));
			Rifle.Draw.UserMontage = &World->MakeMontage(0.5f);
			UModularWeaponDefinition& Pistol = World->MakeWeapon(TEXT("Pistol"));
			Pistol.Draw.UserMontage = &World->MakeMontage(0.5f, { 0.2f });
			UModularTestWeaponComponent& Hero = World->AddAnimatedUser();
			UModularTestWeaponComponent& Enemy = World->AddAnimatedUser();

			Hero.EquipWeapon(&Rifle);
			Enemy.EquipWeapon(&Pistol);
			World->Tick(0.4f);
			TestEqual(TEXT("The hero's, which isn't over yet"), World->DescribeWeapons(Hero), TEXT("Rifle Drawing"));
			TestEqual(TEXT("The enemy's, which passed its Weapon Moment"), World->DescribeWeapons(Enemy), TEXT("Pistol Ready"));
			World->Tick(0.4f);
			TestEqual(TEXT("The hero's after another one"), World->DescribeWeapons(Hero), TEXT("Rifle Ready"));
		});

		It("is safe from what the game does as its own montage gives way", [this]()
		{
			UModularWeaponDefinition& Rifle = World->MakeWeapon(TEXT("Rifle"));
			UAnimMontage& Montage = World->MakeMontage(0.5f);
			Rifle.Draw.UserMontage = &Montage;
			UModularTestWeaponComponent& Hero = World->AddAnimatedUser();
			UAnimInstance* AnimInstance = Hero.GetOwner()->FindComponentByClass<USkeletalMeshComponent>()->GetAnimInstance();
			UAnimMontage& Wave = World->MakeMontage(5.0f);
			AnimInstance->Montage_Play(&Wave);
			FOnMontageBlendingOutStarted TakeItAway = FOnMontageBlendingOutStarted::CreateLambda([&Hero](UAnimMontage*, bool) { Hero.UnequipWeapon(Hero.GetDrawnWeapon()); });
			AnimInstance->Montage_SetBlendingOutDelegate(TakeItAway, &Wave);

			TestNull(TEXT("What Equip Weapon gives when the wave's end takes the weapon away"), Hero.EquipWeapon(&Rifle));
			TestFalse(TEXT("Its Draw plays"), World->IsPlaying(Hero, Montage));
			TestEqual(TEXT("What happened"), Hero.TakeEvents(), TEXT("Rifle equipped, Rifle unequipped"));
		});

		It("doesn't leave the weapon stuck when the user's Anim Class changes meanwhile", [this]()
		{
			UModularWeaponDefinition& Rifle = World->MakeWeapon(TEXT("Rifle"));
			Rifle.Draw.UserMontage = &World->MakeMontage(5.0f);
			UModularTestWeaponComponent& Hero = World->AddAnimatedUser();

			Hero.EquipWeapon(&Rifle);
			World->TickFor(0.2);
			Hero.GetOwner()->FindComponentByClass<USkeletalMeshComponent>()->SetAnimInstanceClass(UModularTestAnimLayer::StaticClass());
			World->Tick();

			TestEqual(TEXT("The weapon"), World->DescribeWeapons(Hero), TEXT("Rifle Ready"));
		});

		It("stands still when nobody sees the user and their mesh only moves while it's seen, which is said once", [this]()
		{
			AddExpectedMessagePlain(TEXT("as nobody sees them and their mesh only moves while it's seen"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			UModularWeaponDefinition& Rifle = World->MakeWeapon(TEXT("Rifle"));
			Rifle.Draw.UserMontage = &World->MakeMontage(0.5f);
			UModularTestWeaponComponent& Hero = World->AddAnimatedUser();
			UModularTestWeaponComponent& Guard = World->AddAnimatedUser();
			UModularTestWeaponComponent& OtherGuard = World->AddAnimatedUser();
			for (const UModularTestWeaponComponent* Unseen : { &Guard, &OtherGuard })
			{
				Unseen->GetOwner()->FindComponentByClass<USkeletalMeshComponent>()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
			}
			World->TickFor(1.5);

			for (UModularTestWeaponComponent* User : { &Hero, &Guard, &OtherGuard })
			{
				User->EquipWeapon(&Rifle);
			}
			World->TickFor(0.6);

			TestEqual(TEXT("With the option a character has"), World->DescribeWeapons(Hero), TEXT("Rifle Ready"));
			TestEqual(TEXT("With the one that needs to be seen"), World->DescribeWeapons(Guard), TEXT("Rifle Drawing"));
		});

		It("counts as none when the user can't play it, which is said once for each weapon asset", [this]()
		{
			AddExpectedMessagePlain(TEXT("so it takes its Time instead"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 2);
			UModularWeaponDefinition& Rifle = World->MakeWeapon(TEXT("Rifle"));
			Rifle.Draw.UserMontage = &World->MakeMontage(0.5f);
			Rifle.Draw.Time = 0.2f;
			TestDraw(TEXT("On a mesh without an Anim Class"), AddTurret(), Rifle, 0.2);
			TestDraw(TEXT("On another one"), AddTurret(), Rifle, 0.2);

			UModularWeaponDefinition& Knife = World->MakeWeapon(TEXT("Knife"));
			Knife.Draw = Rifle.Draw;
			TestDraw(TEXT("Without a mesh, and with another weapon"), World->AddUser(), Knife, 0.2);
		});
	});

	Describe("An animation without a User Montage", [this]()
	{
		It("takes its Time, or none at all", [this]()
		{
			UModularWeaponDefinition& Rifle = World->MakeWeapon(TEXT("Rifle"));
			TestDraw(TEXT("With a Time of 0"), World->AddUser(), Rifle, 0.0);
			Rifle.Draw.Time = 0.3f;
			TestDraw(TEXT("With a Time of 0.3"), World->AddUser(), Rifle, 0.3);
		});
	});

	Describe("Speed", [this]()
	{
		It("makes it shorter, and a stat can change it", [this]()
		{
			UModularWeaponDefinition& Rifle = World->MakeWeapon(TEXT("Rifle"));
			World->AddStat(Rifle, Stat_Speed, 2.0f);
			Rifle.Draw.Time = 0.6f;
			Rifle.Draw.Speed = 2.0f;
			TestDraw(TEXT("A Time, at Speed 2"), World->AddUser(), Rifle, 0.3);
			Rifle.Draw.Speed = World->MakeNumber(1.5f, Stat_Speed);
			TestDraw(TEXT("A Time, at 1.5 times a stat of 2"), World->AddUser(), Rifle, 0.2);

			Rifle.Draw.UserMontage = &World->MakeMontage(0.6f);
			Rifle.Draw.Speed = 1.0f;
			TestDraw(TEXT("A montage, at Speed 1"), World->AddAnimatedUser(), Rifle, 0.6);
			Rifle.Draw.Speed = World->MakeNumber(1.5f, Stat_Speed);
			TestDraw(TEXT("A montage, at 1.5 times a stat of 2"), World->AddAnimatedUser(), Rifle, 0.2);
		});

		It("never comes to a stop, even at 0", [this]()
		{
			UModularWeaponDefinition& Rifle = World->MakeWeapon(TEXT("Rifle"));
			UAnimMontage& Montage = World->MakeMontage(0.5f);
			Rifle.Draw.UserMontage = &Montage;
			Rifle.Draw.Speed = 0.0f;
			UModularTestWeaponComponent& Hero = World->AddAnimatedUser();

			Hero.EquipWeapon(&Rifle);

			TestEqual(TEXT("How fast it plays"), Hero.GetOwner()->FindComponentByClass<USkeletalMeshComponent>()->GetAnimInstance()->Montage_GetPlayRate(&Montage), 0.01f);
		});
	});

	Describe("The User Mesh", [this]()
	{
		It("is the user's first skeletal mesh, or the one with its name or component tag", [this]()
		{
			AActor& Pawn = World->AddCharacter();
			const USkeletalMeshComponent& Body = World->AddMesh(Pawn, TEXT("Body"));
			USkeletalMeshComponent& Arms = World->AddMesh(Pawn, TEXT("Arms"));
			Arms.ComponentTags.Add(TEXT("FirstPerson"));
			UModularTestWeaponComponent& Hero = World->AddWeaponComponent(Pawn);
			TestTrue(TEXT("Left empty"), Hero.FindUserMesh() == &Body);

			Hero.UserMesh = TEXT("Arms");
			TestTrue(TEXT("By name"), Hero.FindUserMesh() == &Arms);
			Hero.UserMesh = TEXT("FirstPerson");
			TestTrue(TEXT("By component tag"), Hero.FindUserMesh() == &Arms);

			UAnimMontage& Montage = World->MakeMontage(0.5f);
			UModularWeaponDefinition& Rifle = World->MakeWeapon(TEXT("Rifle"));
			Rifle.Draw.UserMontage = &Montage;
			Hero.EquipWeapon(&Rifle);
			TestTrue(TEXT("The montage plays on it"), Arms.GetAnimInstance()->Montage_IsActive(&Montage));
			TestFalse(TEXT("And on no other"), Body.GetAnimInstance()->Montage_IsActive(&Montage));
		});

		It("is a character's own mesh, whatever else they have", [this]()
		{
			ACharacter& Character = World->AddActor<ACharacter>();
			World->AddAbilitySystem(Character);
			World->AddMesh(Character);

			TestTrue(TEXT("The mesh"), World->AddWeaponComponent(Character).FindUserMesh() == Character.GetMesh());
		});

		It("is the usual one when nothing has its name, which is said once", [this]()
		{
			AddExpectedMessagePlain(TEXT("has no skeletal mesh with the name or component tag Arms"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			AActor& Pawn = World->AddCharacter();
			const USkeletalMeshComponent& Body = World->AddMesh(Pawn, TEXT("Body"));
			UModularTestWeaponComponent& Hero = World->AddWeaponComponent(Pawn);

			Hero.UserMesh = TEXT("Arms");
			TestTrue(TEXT("The first time"), Hero.FindUserMesh() == &Body);
			TestTrue(TEXT("The second time"), Hero.FindUserMesh() == &Body);
		});

		It("is none for someone without a skeletal mesh", [this]()
		{
			TestNull(TEXT("The mesh"), World->AddUser().FindUserMesh());
		});
	});

	Describe("A Weapon Animation", [this]()
	{
		It("plays on the weapon's own mesh at the same Speed, to its end", [this]()
		{
			UModularWeaponDefinition& Rifle = World->MakeWeapon(TEXT("Rifle"));
			UAnimComposite& Animation = World->MakeAnimation(1.0f);
			Rifle.Look.Actor = AModularTestLook::StaticClass();
			Rifle.Draw.WeaponAnimation = &Animation;
			Rifle.Draw.Time = 0.6f;
			Rifle.Draw.Speed = 2.0f;
			UModularTestWeaponComponent& Hero = World->AddAnimatedUser();

			Hero.EquipWeapon(&Rifle);
			USkeletalMeshComponent* Slide = FindSlide(Hero);
			UAnimSingleNodeInstance* Player = Slide ? Slide->GetSingleNodeInstance() : nullptr;
			if (TestNotNull(TEXT("What plays it"), Player))
			{
				TestTrue(TEXT("It plays"), Player->GetCurrentAsset() == &Animation && Player->IsPlaying());
				TestEqual(TEXT("How fast"), Player->GetPlayRate(), 2.0f);
				World->TickFor(0.4);
				TestEqual(TEXT("The weapon once the Time is over"), World->DescribeWeapons(Hero), TEXT("Rifle Ready"));
				TestEqual(TEXT("How far it is then"), Player->GetCurrentTime(), 0.8f, 0.05f);
				World->TickFor(0.2);
				TestEqual(TEXT("How far it is at last"), Player->GetCurrentTime(), 1.0f, 0.001f);
			}
		});

		It("can be a montage, for a mesh with an Anim Class", [this]()
		{
			UModularWeaponDefinition& Rifle = World->MakeWeapon(TEXT("Rifle"));
			UAnimMontage& Montage = World->MakeMontage(1.0f);
			Rifle.Look.Actor = AModularTestLook_Animated::StaticClass();
			Rifle.Draw.WeaponAnimation = &Montage;
			Rifle.Draw.Time = 0.3f;
			Rifle.Draw.Speed = 1.5f;
			UModularTestWeaponComponent& Hero = World->AddAnimatedUser();

			Hero.EquipWeapon(&Rifle);
			if (const USkeletalMeshComponent* Slide = FindSlide(Hero))
			{
				TestTrue(TEXT("It plays"), Slide->GetAnimInstance()->Montage_IsActive(&Montage));
				TestEqual(TEXT("How fast"), Slide->GetAnimInstance()->Montage_GetPlayRate(&Montage), 1.5f);
				TestFalse(TEXT("It doesn't play on the user"), World->IsPlaying(Hero, Montage));
			}
		});

		It("starts over when it plays again", [this]()
		{
			UModularWeaponDefinition& Rifle = World->MakeWeapon(TEXT("Rifle"));
			UAnimComposite& Animation = World->MakeAnimation(1.0f);
			Rifle.Look.Actor = AModularTestLook::StaticClass();
			Rifle.Draw.WeaponAnimation = &Animation;
			Rifle.Draw.Time = 1.0f;
			Rifle.PutAway = Rifle.Draw;
			UModularTestWeaponComponent& Hero = World->AddAnimatedUser();

			Hero.EquipWeapon(&Rifle);
			World->TickFor(0.5);
			Hero.PutAwayWeapon();
			World->TickFor(0.1);
			USkeletalMeshComponent* Slide = FindSlide(Hero);
			if (UAnimSingleNodeInstance* Player = Slide ? Slide->GetSingleNodeInstance() : nullptr)
			{
				TestTrue(TEXT("It plays"), Player->IsPlaying());
				TestEqual(TEXT("How far it is"), Player->GetCurrentTime(), 0.1f, 0.02f);
			}
		});

		It("is cut short along with the rest", [this]()
		{
			UModularWeaponDefinition& Rifle = World->MakeWeapon(TEXT("Rifle"));
			Rifle.Look.Actor = AModularTestLook::StaticClass();
			Rifle.Draw.WeaponAnimation = &World->MakeAnimation(1.0f);
			Rifle.Draw.Time = 1.0f;
			Rifle.PutAway.Time = 0.5f;
			UModularWeaponDefinition& Pistol = World->MakeWeapon(TEXT("Pistol"));
			UAnimMontage& Montage = World->MakeMontage(1.0f);
			Pistol.Look.Actor = AModularTestLook_Animated::StaticClass();
			Pistol.Draw.WeaponAnimation = &Montage;
			Pistol.Draw.Time = 1.0f;
			Pistol.PutAway.Time = 0.5f;
			UModularTestWeaponComponent& Hero = World->AddAnimatedUser();
			UModularTestWeaponComponent& Enemy = World->AddAnimatedUser();

			Hero.EquipWeapon(&Rifle);
			Enemy.EquipWeapon(&Pistol);
			World->TickFor(0.2);
			Hero.PutAwayWeapon();
			Enemy.PutAwayWeapon();

			USkeletalMeshComponent* Slide = FindSlide(Hero);
			if (UAnimSingleNodeInstance* Player = Slide ? Slide->GetSingleNodeInstance() : nullptr)
			{
				TestFalse(TEXT("The rifle's still plays"), Player->IsPlaying());
				TestEqual(TEXT("Where the rifle's goes back to"), Player->GetCurrentTime(), 0.0f);
			}
			if (const USkeletalMeshComponent* EnemySlide = FindSlide(Enemy))
			{
				TestFalse(TEXT("The pistol's still plays"), EnemySlide->GetAnimInstance()->Montage_IsActive(&Montage));
			}
		});

		It("is left out where it can't play, which is said once for each weapon asset", [this]()
		{
			AddExpectedMessagePlain(TEXT("has no Anim Class to play the montage"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			AddExpectedMessagePlain(TEXT("has an Anim Class, which plays only montages"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			AddExpectedMessagePlain(TEXT("has no skeletal mesh to play it on"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			const auto Draw = [this](TSubclassOf<AActor> Look, UAnimationAsset& Animation)
			{
				UModularWeaponDefinition& Rifle = World->MakeWeapon(TEXT("Rifle"));
				Rifle.Look.Actor = Look.Get();
				Rifle.Draw.WeaponAnimation = &Animation;
				Rifle.Draw.Time = 0.2f;
				TestDraw(TEXT("It takes its Time all the same"), World->AddAnimatedUser(), Rifle, 0.2);
				TestDraw(TEXT("The second time too"), World->AddAnimatedUser(), Rifle, 0.2);
			};

			Draw(AModularTestLook::StaticClass(), World->MakeMontage(0.5f));
			Draw(AModularTestLook_Animated::StaticClass(), World->MakeAnimation(0.5f));
			Draw(AModularTestLook_Plain::StaticClass(), World->MakeAnimation(0.5f));
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
