#include "ModularWeaponTypes.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/MeshComponent.h"
#include "Misc/AutomationTest.h"
#include "UObject/UObjectGlobals.h"

#include "Actions/ModularWeaponAction.h"
#include "ModularWeapon.h"
#include "ModularWeaponActionTestTypes.h"
#include "ModularWeaponAnimationTestWorld.h"
#include "ModularWeaponDefinition.h"
#include "ModularWeaponsTags.h"

BEGIN_DEFINE_SPEC(FModularWeaponMotionSpec, "ModularWeapons.Motion", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FModularWeaponAnimationTestWorld> World;

	/** Makes a weapon asset with a Look, and with an action that a test plays animations for. */
	UModularWeaponDefinition& MakeWeapon(FName Name = TEXT("Rifle"));

	/** A pose this far above the weapon's own place, in centimeters, or below it. */
	static FModularWeaponTimedPose At(float Time, double Height);

	/** An animation that only moves the weapon. */
	static FModularWeaponAnimation MakeMotion(float Time, const TArray<FModularWeaponTimedPose>& Poses, float ReturnTime = 0.2f);

	/** Plays an animation for the action of someone's first weapon. */
	void Play(const UModularTestWeaponComponent& User, const FModularWeaponAnimation& Animation);

	/** The Look of one of someone's weapons. The test fails without it. */
	AModularTestLook* FindLook(const UModularTestWeaponComponent& User, int32 WeaponIndex = 0);

	/** Tests how far one of someone's weapons is above them. */
	void TestHeight(const TCHAR* When, const UModularTestWeaponComponent& User, double Expected, int32 WeaponIndex = 0);

	/** How many components someone has that can be somewhere. */
	static int32 CountComponents(const UModularTestWeaponComponent& User);
END_DEFINE_SPEC(FModularWeaponMotionSpec)

UModularWeaponDefinition& FModularWeaponMotionSpec::MakeWeapon(FName Name)
{
	UModularWeaponDefinition& Weapon = World->MakeWeapon(Name);
	Weapon.Look.Actor = AModularTestLook::StaticClass();
	World->AddAction<UModularTestAction>(Weapon).Tag = ModularWeaponTestTags::Action_Inspect;
	return Weapon;
}

FModularWeaponTimedPose FModularWeaponMotionSpec::At(float Time, double Height)
{
	FModularWeaponTimedPose Pose;
	Pose.Time = Time;
	Pose.Move.Z = Height;
	return Pose;
}

FModularWeaponAnimation FModularWeaponMotionSpec::MakeMotion(float Time, const TArray<FModularWeaponTimedPose>& Poses, float ReturnTime)
{
	FModularWeaponAnimation Animation;
	Animation.Time = Time;
	Animation.Motion.Poses = Poses;
	Animation.Motion.ReturnTime = ReturnTime;
	return Animation;
}

void FModularWeaponMotionSpec::Play(const UModularTestWeaponComponent& User, const FModularWeaponAnimation& Animation)
{
	CastChecked<UModularTestAction>(World->GetWeapon(User).GetActions()[0])->PlayWeaponAnimation(Animation);
}

AModularTestLook* FModularWeaponMotionSpec::FindLook(const UModularTestWeaponComponent& User, int32 WeaponIndex)
{
	const UMeshComponent* Mesh = World->GetWeapon(User, WeaponIndex).FindMeshWithSocket(TEXT("Muzzle"));
	AModularTestLook* Look = Mesh ? Cast<AModularTestLook>(Mesh->GetOwner()) : nullptr;
	TestNotNull(TEXT("What the user holds"), Look);
	return Look;
}

void FModularWeaponMotionSpec::TestHeight(const TCHAR* When, const UModularTestWeaponComponent& User, double Expected, int32 WeaponIndex)
{
	if (const AModularTestLook* Look = FindLook(User, WeaponIndex))
	{
		TestEqual(When, Look->GetActorLocation().Z - User.GetOwner()->GetActorLocation().Z, Expected, 0.01);
	}
}

int32 FModularWeaponMotionSpec::CountComponents(const UModularTestWeaponComponent& User)
{
	return TInlineComponentArray<USceneComponent*>(User.GetOwner()).Num();
}

void FModularWeaponMotionSpec::Define()
{
	using namespace ModularWeaponsTags;
	using namespace ModularWeaponTestTags;

	BeforeEach([this]()
	{
		World = MakeUnique<FModularWeaponAnimationTestWorld>(*this);
	});

	AfterEach([this]()
	{
		World.Reset();
	});

	Describe("A Motion", [this]()
	{
		It("takes the weapon through its poses, each at its Time, and back to its own place", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeWeapon()) });

			// Not listed in their order.
			Play(Hero, MakeMotion(0.5f, { At(0.3f, -20.0), At(0.1f, 10.0), At(0.4f, -20.0) }));
			TestHeight(TEXT("As it starts"), Hero, 0.0);
			World->TickFor(0.1);
			TestHeight(TEXT("At the first pose"), Hero, 10.0);
			World->TickFor(0.2);
			TestHeight(TEXT("At the second one"), Hero, -20.0);
			World->TickFor(0.05);
			TestHeight(TEXT("Between two that are the same"), Hero, -20.0);
			World->TickFor(0.15);
			TestHeight(TEXT("When the animation ends"), Hero, -20.0);
			World->TickFor(0.1);
			TestHeight(TEXT("Halfway back"), Hero, -10.0);
			World->TickFor(0.1);
			TestHeight(TEXT("After it"), Hero, 0.0);
		});

		It("keeps the weapon at its last pose until what it's for is over, such as a reload", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeWeapon()) });

			Play(Hero, MakeMotion(1.0f, { At(0.1f, -20.0) }));
			World->TickFor(0.1);
			CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS);
			World->TickFor(0.85);
			TestHeight(TEXT("Shortly before that"), Hero, -20.0);
			World->TickFor(0.25);
			TestHeight(TEXT("After it"), Hero, 0.0);
		});

		It("goes through all of its poses when what it's for takes no time, such as a shot", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeWeapon()) });

			Play(Hero, MakeMotion(0.0f, { At(0.05f, -8.0), At(0.25f, 2.0) }));
			World->TickFor(0.05);
			TestHeight(TEXT("At the first pose"), Hero, -8.0);
			World->TickFor(0.2);
			TestHeight(TEXT("At the last one"), Hero, 2.0);
			World->TickFor(0.1);
			TestHeight(TEXT("Halfway back"), Hero, 1.0);
			World->TickFor(0.1);
			TestHeight(TEXT("After it"), Hero, 0.0);
		});

		It("goes back from where it is when it's cut short", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeWeapon()) });

			Hero.StartAction(Action_Inspect);
			Play(Hero, MakeMotion(1.0f, { At(0.1f, 10.0), At(0.5f, -20.0) }));
			World->TickFor(0.1);
			Hero.CancelAction(Action_Inspect);
			World->TickFor(0.1);
			TestHeight(TEXT("Halfway back"), Hero, 5.0);
			World->TickFor(0.1);
			TestHeight(TEXT("After it"), Hero, 0.0);
		});

		It("goes on from where the last one has brought the weapon", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeWeapon()) });

			Play(Hero, MakeMotion(1.0f, { At(0.2f, -20.0) }));
			World->TickFor(0.2);
			Play(Hero, MakeMotion(1.0f, { At(0.2f, 10.0) }));
			TestHeight(TEXT("As the next one starts"), Hero, -20.0);
			World->TickFor(0.1);
			TestHeight(TEXT("Halfway to its pose"), Hero, -5.0);
			World->TickFor(0.1);
			TestHeight(TEXT("At its pose"), Hero, 10.0);

			Play(Hero, MakeMotion(1.0f, {}));
			World->TickFor(0.1);
			TestHeight(TEXT("Halfway back, with an animation that moves nothing"), Hero, 5.0);
			World->TickFor(0.1);
			TestHeight(TEXT("After that"), Hero, 0.0);
		});

		It("is as fast as the Speed of its animation", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeWeapon()) });
			FModularWeaponAnimation Animation = MakeMotion(1.0f, { At(0.2f, -20.0) }, 0.4f);
			Animation.Speed = 2.0f;

			Play(Hero, Animation);
			World->TickFor(0.1);
			TestHeight(TEXT("At its pose"), Hero, -20.0);
			World->TickFor(0.4);
			TestHeight(TEXT("At its end"), Hero, -20.0);
			World->TickFor(0.1);
			TestHeight(TEXT("Halfway back"), Hero, -10.0);
			World->TickFor(0.1);
			TestHeight(TEXT("After it"), Hero, 0.0);
		});

		It("turns the weapon, also all the way around, which doesn't come back", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeWeapon()) });
			const AModularTestLook* Look = FindLook(Hero);
			if (!Look)
			{
				return;
			}

			FModularWeaponTimedPose Pose;
			Pose.Time = 0.2f;
			Pose.Turn = FRotator(40.0, 0.0, 0.0);
			Play(Hero, MakeMotion(0.2f, { Pose }));
			World->TickFor(0.1);
			TestEqual(TEXT("Tipped up, halfway"), Look->GetActorRotation(), FRotator(20.0, 0.0, 0.0), 0.01f);
			World->TickFor(0.1);
			TestEqual(TEXT("Tipped up"), Look->GetActorRotation(), FRotator(40.0, 0.0, 0.0), 0.01f);
			World->TickFor(0.2);
			TestEqual(TEXT("After it"), Look->GetActorRotation(), FRotator::ZeroRotator, 0.01f);

			Pose.Turn = FRotator(0.0, 360.0, 0.0);
			Play(Hero, MakeMotion(0.2f, { Pose }));
			World->TickFor(0.1);
			TestEqual(TEXT("To where it points, half the way around"), Look->GetActorForwardVector(), FVector(-1.0, 0.0, 0.0), 0.001f);
			World->TickFor(0.2);
			TestEqual(TEXT("To where it points after it"), Look->GetActorForwardVector(), FVector(1.0, 0.0, 0.0), 0.001f);
		});

		It("moves a giant's weapon as far as the giant is large, whatever the scale of the socket", [this]()
		{
			AActor& Giant = World->AddCharacter();
			Giant.SetActorScale3D(FVector(2.0));
			UModularTestMesh* Hand = NewObject<UModularTestMesh>(&Giant, TEXT("Hand"));
			Hand->Sockets.Add(TEXT("Grip"), FTransform(FQuat::Identity, FVector::ZeroVector, FVector(5.0)));
			Hand->SetupAttachment(Giant.GetRootComponent());
			Hand->RegisterComponent();
			UModularWeaponDefinition& Club = MakeWeapon(TEXT("Club"));
			Club.Look.AttachComponent = TEXT("Hand");
			Club.Look.AttachSocket = TEXT("Grip");
			UModularTestWeaponComponent& Hero = World->AddWeaponComponent(Giant, { World->MakeStart(Club) });

			Play(Hero, MakeMotion(1.0f, { At(0.1f, 10.0) }));
			World->TickFor(0.2);
			TestHeight(TEXT("At its pose"), Hero, 20.0);
			if (const AModularTestLook* Look = FindLook(Hero))
			{
				TestEqual(TEXT("How large the weapon is"), Look->GetActorScale3D(), FVector(2.0), 0.001f);
			}
		});

		It("takes what's attached to the weapon along, but not what hangs elsewhere", [this]()
		{
			AActor& Pawn = World->AddCharacter();
			UModularTestMesh* Belt = NewObject<UModularTestMesh>(&Pawn, TEXT("Belt"));
			Belt->SetupAttachment(Pawn.GetRootComponent());
			Belt->RegisterComponent();
			UModularWeaponDefinition& Holster = MakeWeapon(TEXT("Holster"));
			Holster.Look.AttachComponent = TEXT("Belt");
			UModularTestWeaponComponent& Hero = World->AddWeaponComponent(Pawn, { World->MakeStart(MakeWeapon()) });
			UModularWeapon& Rifle = World->GetWeapon(Hero);
			Hero.AddWeapon(NewObject<UModularWeapon>(&Hero), &MakeWeapon(TEXT("Launcher")), 1, true, &Rifle);
			Hero.AddWeapon(NewObject<UModularWeapon>(&Hero), &Holster, 1, true, &Rifle);
			World->Tick();

			Play(Hero, MakeMotion(1.0f, { At(0.1f, 10.0) }));
			World->TickFor(0.2);
			TestHeight(TEXT("The rifle"), Hero, 10.0, 0);
			TestHeight(TEXT("What's attached to it"), Hero, 10.0, 1);
			TestHeight(TEXT("What hangs elsewhere"), Hero, 0.0, 2);
		});

		It("leaves nothing behind once the weapon is away, and adds nothing without a pose", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeWeapon();
			Rifle.PutAway.Time = 0.2f;
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle, false) });
			const int32 NumAway = CountComponents(Hero);

			Hero.SwitchToWeapon(&World->GetWeapon(Hero));
			Play(Hero, MakeMotion(0.1f, {}));
			World->TickFor(0.2);
			TestEqual(TEXT("Components without a pose"), CountComponents(Hero), NumAway);
			if (const AModularTestLook* Look = FindLook(Hero))
			{
				TestTrue(TEXT("It hangs on its user themselves then"), Look->GetRootComponent()->GetAttachParent() == Hero.GetOwner()->GetRootComponent());
			}

			Play(Hero, MakeMotion(1.0f, { At(0.1f, 10.0) }));
			World->TickFor(0.05);
			TestEqual(TEXT("Components with one"), CountComponents(Hero), NumAway + 1);
			Hero.PutAwayWeapon();
			World->TickFor(0.3);
			TestEqual(TEXT("Components once it's away"), CountComponents(Hero), NumAway);
		});

		It("moves nothing for a weapon without a mesh, and says so once", [this]()
		{
			AddExpectedMessagePlain(TEXT("moves nothing, as the weapon has no mesh of its own"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			UModularWeaponDefinition& Claws = MakeWeapon(TEXT("Claws"));
			Claws.Look.Actor.Reset();
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Claws) });
			const int32 NumBefore = CountComponents(Hero);

			for (int32 Time = 0; Time < 2; ++Time)
			{
				Play(Hero, MakeMotion(0.2f, { At(0.1f, 10.0) }));
				World->TickFor(0.5);
			}
			TestEqual(TEXT("Components"), CountComponents(Hero), NumBefore);
		});
	});

	Describe("The Motions of a Draw and a Put Away", [this]()
	{
		It("bring the weapon up from below the view each time, without a frame in its own place", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeWeapon();
			Rifle.Draw = MakeMotion(0.2f, { At(0.0f, -30.0), At(0.2f, 0.0) });
			Rifle.PutAway = MakeMotion(0.2f, { At(0.2f, -30.0) });
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle, false) });

			for (const TCHAR* Which : { TEXT("The first time"), TEXT("The second time") })
			{
				Hero.SwitchToWeapon(&World->GetWeapon(Hero));
				TestHeight(*FString::Printf(TEXT("%s, as it comes out"), Which), Hero, -30.0);
				World->TickFor(0.1);
				TestHeight(*FString::Printf(TEXT("%s, halfway"), Which), Hero, -15.0);
				World->TickFor(0.1);
				TestHeight(*FString::Printf(TEXT("%s, at the end"), Which), Hero, 0.0);
				Hero.PutAwayWeapon();
				World->TickFor(0.3);
			}
		});

		It("go on from where the weapon is when it's taken out again in the middle", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeWeapon();
			Rifle.Draw = MakeMotion(0.2f, { At(0.0f, -30.0), At(0.2f, 0.0) });
			Rifle.PutAway = MakeMotion(0.2f, { At(0.2f, -30.0) });
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });

			Hero.PutAwayWeapon();
			World->TickFor(0.1);
			TestHeight(TEXT("Halfway down"), Hero, -15.0);
			Hero.SwitchToWeapon(&World->GetWeapon(Hero));
			TestHeight(TEXT("As it's taken out again"), Hero, -15.0);
			World->TickFor(0.2);
			TestHeight(TEXT("After that"), Hero, 0.0);
		});
	});

	Describe("The Raised Pose of an Aim", [this]()
	{
		It("is where the weapon is while it's up, and it gets there in Raise Time, and back in the same", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeWeapon();
			UModularWeaponAction_Aim& Aim = World->AddAction<UModularWeaponAction_Aim>(Rifle);
			Aim.RaiseTime = 0.2f;
			Aim.RaisedPose.Move.Z = 6.0;
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });

			// It moves from the next frame on.
			Hero.StartAction(Weapon_Action_Aim);
			World->Tick();
			World->TickFor(0.1);
			TestHeight(TEXT("Halfway up"), Hero, 3.0);
			World->TickFor(0.1);
			TestHeight(TEXT("Up"), Hero, 6.0);

			Play(Hero, MakeMotion(0.0f, { At(0.1f, 10.0) }, 0.1f));
			World->TickFor(0.1);
			TestHeight(TEXT("Up, with a Motion besides"), Hero, 16.0);
			World->TickFor(0.1);
			TestHeight(TEXT("Up, after that"), Hero, 6.0);

			Hero.CancelAction(Weapon_Action_Aim);
			World->Tick();
			World->TickFor(0.1);
			TestHeight(TEXT("Halfway down"), Hero, 3.0);
			World->TickFor(0.1);
			TestHeight(TEXT("Down"), Hero, 0.0);
		});

		It("can come with what's attached to the weapon, which goes back down when that is taken off", [this]()
		{
			UModularWeaponDefinition& Scope = World->MakeWeapon(TEXT("Scope"));
			UModularWeaponAction_Aim& Aim = World->AddAction<UModularWeaponAction_Aim>(Scope);
			Aim.RaiseTime = 0.2f;
			Aim.RaisedPose.Move.Z = 6.0;
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeWeapon()) });
			Hero.AddWeapon(NewObject<UModularWeapon>(&Hero), &Scope, 1, true, &World->GetWeapon(Hero));
			World->Tick();

			Hero.StartAction(Weapon_Action_Aim);
			World->TickFor(0.3);
			TestHeight(TEXT("Up"), Hero, 6.0);
			Hero.UnequipWeapon(&World->GetWeapon(Hero, 1));
			CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS);
			World->Tick();
			World->TickFor(0.1);
			TestHeight(TEXT("Halfway down"), Hero, 3.0);
			World->TickFor(0.1);
			TestHeight(TEXT("Down"), Hero, 0.0);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
