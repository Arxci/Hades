#include "Animation/ModularWeaponNotifies.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Animation/AnimComposite.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Misc/AutomationTest.h"

#include "Actions/ModularWeaponAction.h"
#include "ModularSwingTestTypes.h"
#include "ModularSwingTestWorld.h"
#include "ModularWeapon.h"
#include "ModularWeaponDefinition.h"
#include "ModularWeaponsTags.h"
#include "Parts/ModularWeaponDelivery.h"

BEGIN_DEFINE_SPEC(FModularWeaponSwingAnimationSpec, "ModularWeapons.SwingAnimation", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FModularSwingTestWorld> World;

	/** A new world, for the next case of a test that has several. */
	void MakeWorld();

	/** Makes a montage in which a blade can hit from one time to another. */
	UAnimMontage& MakeMontage(float Length, float Start, float End);

	/** Adds someone with a knife whose attack plays a montage. */
	UModularTestWeaponComponent& AddPlayingSwinger(UAnimMontage& Montage);

	void StartSwing(UModularTestWeaponComponent& Weapons);

	/**
	 * Lets someone attack while their blade turns evenly from -90 to 90 degrees, and tests that it only hits from 32 to 58 percent of the way. Two
	 * thin targets are just inside that part, and two just outside.
	 */
	void TestPart(const FString& What, UModularTestWeaponComponent& Weapons, double Seconds, double FrameRate);

	/** Two weapons at once, a blade in each hand. The second one's sockets are LeftStart and LeftEnd, and that blade points back. */
	UModularTestWeaponComponent& AddTwoBlades(UAnimMontage& Montage, UAnimMontage& LeftMontage);
	UModularWeapon* GetLeft(const UModularWeaponComponent& Weapons) const;
END_DEFINE_SPEC(FModularWeaponSwingAnimationSpec)

void FModularWeaponSwingAnimationSpec::MakeWorld()
{
	World.Reset();
	World = MakeUnique<FModularSwingTestWorld>(*this);
}

UAnimMontage& FModularWeaponSwingAnimationSpec::MakeMontage(float Length, float Start, float End)
{
	UAnimMontage& Montage = World->MakeSwingMontage(Length);
	World->AddNotifyState(Montage, UModularAnimNotifyState_WeaponSwing::StaticClass(), Start, End);
	return Montage;
}

UModularTestWeaponComponent& FModularWeaponSwingAnimationSpec::AddPlayingSwinger(UAnimMontage& Montage)
{
	UModularWeaponDefinition& Knife = World->MakeKnife();
	CastChecked<UModularWeaponAction_Attack>(Knife.Actions[0])->Animation.UserMontage = &Montage;
	UModularTestWeaponComponent& Hero = World->AddSwinger(Knife);
	World->AddBody(Hero);
	return Hero;
}

void FModularWeaponSwingAnimationSpec::StartSwing(UModularTestWeaponComponent& Weapons)
{
	TestTrue(TEXT("The attack starts"), Weapons.StartAction(ModularWeaponsTags::Weapon_Action_Attack));
}

void FModularWeaponSwingAnimationSpec::TestPart(const FString& What, UModularTestWeaponComponent& Weapons, double Seconds, double FrameRate)
{
	// That part is from -32.4 to 14.4 degrees. The blade and a target are about 4 degrees thick together.
	const FVector Thin = FVector(2.0, 2.0, 20.0);
	World->AddTarget(TEXT("Early"), World->At(-39.0, 110.0), Thin);
	World->AddTarget(TEXT("First"), World->At(-30.0, 110.0), Thin);
	World->AddTarget(TEXT("Last"), World->At(12.0, 110.0), Thin);
	World->AddTarget(TEXT("Late"), World->At(21.0, 110.0), Thin);

	UModularTestMesh& Blade = World->GetBlade(Weapons);
	World->Point(Blade, -90.0);
	StartSwing(Weapons);
	World->Turn(Blade, -90.0, 90.0, Seconds, FrameRate);
	TestEqual(FString::Printf(TEXT("The hits of %s at %g frames a second"), *What, FrameRate), World->TakeHits(Weapons), TEXT("First 10, Last 10"));
}

UModularTestWeaponComponent& FModularWeaponSwingAnimationSpec::AddTwoBlades(UAnimMontage& Montage, UAnimMontage& LeftMontage)
{
	UModularWeaponDefinition& Right = World->MakeKnife(TEXT("Right"));
	CastChecked<UModularWeaponAction_Attack>(Right.Actions[0])->Animation.UserMontage = &Montage;
	UModularWeaponDefinition& Left = World->MakeKnife(TEXT("Left"));
	UModularWeaponAction_Attack& Attack = *CastChecked<UModularWeaponAction_Attack>(Left.Actions[0]);
	Attack.Animation.UserMontage = &LeftMontage;
	UModularWeaponDelivery_Swing& Delivery = *CastChecked<UModularWeaponDelivery_Swing>(Attack.Delivery);
	Delivery.StartSocket = TEXT("LeftStart");
	Delivery.EndSocket = TEXT("LeftEnd");

	UModularTestWeaponComponent& Hero = World->AddShooter({ World->MakeStart(Right), World->MakeStart(Left) });
	AActor& User = *Hero.GetOwner();
	World->AddBody(Hero);
	World->AddBlade(User);
	UModularTestMesh& LeftBlade = World->AddSocket(User, TEXT("LeftStart"), FTransform::Identity);
	LeftBlade.Sockets.Add(TEXT("LeftStart"), FTransform(FVector(-50.0, 0.0, 0.0)));
	LeftBlade.Sockets.Add(TEXT("LeftEnd"), FTransform(FVector(-150.0, 0.0, 0.0)));
	return Hero;
}

UModularWeapon* FModularWeaponSwingAnimationSpec::GetLeft(const UModularWeaponComponent& Weapons) const
{
	return &World->GetWeapon(Weapons, 1);
}

void FModularWeaponSwingAnimationSpec::Define()
{
	using namespace ModularTargetTestTags;

	BeforeEach([this]()
	{
		MakeWorld();
	});

	AfterEach([this]()
	{
		World.Reset();
	});

	Describe("The Weapon Swing of a montage", [this]()
	{
		It("is when the blade can hit, to the frame at any frame rate", [this]()
		{
			for (const double FrameRate : FModularSwingTestWorld::FrameRates)
			{
				MakeWorld();
				TestPart(TEXT("a montage"), AddPlayingSwinger(MakeMontage(1.0f, 0.32f, 0.58f)), 1.0, FrameRate);
			}
		});

		It("counts the same in an animation inside the montage, also when that plays faster", [this]()
		{
			for (const float PlayRate : { 1.0f, 2.0f })
			{
				for (const double FrameRate : FModularSwingTestWorld::FrameRates)
				{
					MakeWorld();
					UAnimComposite& Animation = World->MakeSwingAnimation(1.0f);
					World->AddNotifyState(Animation, UModularAnimNotifyState_WeaponSwing::StaticClass(), 0.32f, 0.58f);
					TestPart(FString::Printf(TEXT("an animation that plays at %g"), PlayRate), AddPlayingSwinger(World->MakeSwingMontageOf(Animation, PlayRate)), 1.0 / PlayRate, FrameRate);
				}
			}
		});

		It("gets shorter with the attack's Speed", [this]()
		{
			for (const double FrameRate : FModularSwingTestWorld::FrameRates)
			{
				MakeWorld();
				UModularTestWeaponComponent& Hero = AddPlayingSwinger(MakeMontage(1.0f, 0.32f, 0.58f));
				World->GetAttack(Hero).Animation.Speed = 2.0f;
				TestPart(TEXT("an attack with a Speed of 2"), Hero, 0.5, FrameRate);
			}
		});

		It("can be there twice, and each can hit everyone once", [this]()
		{
			UAnimMontage& Montage = MakeMontage(1.0f, 0.1f, 0.3f);
			World->AddNotifyState(Montage, UModularAnimNotifyState_WeaponSwing::StaticClass(), 0.5f, 0.7f);
			UModularTestWeaponComponent& Hero = AddPlayingSwinger(Montage);
			World->AddTarget(TEXT("Goblin"), World->At(0.0, 100.0), FVector(15.0));
			StartSwing(Hero);
			World->TickFor(0.4);
			TestEqual(TEXT("The hits of the first one"), World->TakeHits(Hero), TEXT("Goblin 10"));
			World->TickFor(0.6);
			TestEqual(TEXT("The hits of the second one"), World->TakeHits(Hero), TEXT("Goblin 10"));
		});

		It("is a single swing where two of them overlap", [this]()
		{
			UAnimMontage& Montage = MakeMontage(1.0f, 0.1f, 0.4f);
			World->AddNotifyState(Montage, UModularAnimNotifyState_WeaponSwing::StaticClass(), 0.3f, 0.6f);
			UModularTestWeaponComponent& Hero = AddPlayingSwinger(Montage);
			World->AddTarget(TEXT("Goblin"), World->At(0.0, 100.0), FVector(15.0));
			AActor& Troll = World->AddTarget(TEXT("Troll"), World->At(180.0, 100.0), FVector(15.0));
			StartSwing(Hero);
			World->TickFor(0.5);

			// It still can hit in the part that only the second one has.
			Troll.SetActorLocation(World->At(0.0, 130.0));
			World->TickFor(0.5);
			TestEqual(TEXT("Its hits"), World->TakeHits(Hero), TEXT("Goblin 10, Troll 10"));
		});

		It("is a new swing each time a section loops", [this]()
		{
			UAnimMontage& Montage = MakeMontage(0.4f, 0.1f, 0.2f);
			Montage.CompositeSections[0].NextSectionName = Montage.CompositeSections[0].SectionName;
			UModularTestWeaponComponent& Hero = AddPlayingSwinger(Montage);
			World->AddTarget(TEXT("Goblin"), World->At(0.0, 100.0), FVector(15.0));
			StartSwing(Hero);

			// At 0.1, 0.5, 0.9 and 1.3 seconds.
			World->TickFor(1.45);
			TestEqual(TEXT("Its hits"), World->TakeHits(Hero), TEXT("Goblin 10, Goblin 10, Goblin 10, Goblin 10"));
		});

		It("goes on as the same swing after its montage stood still, such as in a hit stop", [this]()
		{
			UAnimMontage& Montage = MakeMontage(1.0f, 0.1f, 0.6f);
			UModularTestWeaponComponent& Hero = AddPlayingSwinger(Montage);
			UAnimInstance& AnimInstance = *Hero.GetOwner()->FindComponentByClass<USkeletalMeshComponent>()->GetAnimInstance();
			World->AddTarget(TEXT("Goblin"), World->At(0.0, 100.0), FVector(15.0));
			AActor& Troll = World->AddTarget(TEXT("Troll"), World->At(180.0, 100.0), FVector(15.0));
			StartSwing(Hero);
			World->TickFor(0.3);
			AnimInstance.Montage_SetPlayRate(&Montage, 0.0f);
			World->TickFor(0.5);

			// The blade is still there meanwhile, and someone walks into it.
			Troll.SetActorLocation(World->At(0.0, 135.0));
			World->TickFor(0.1);
			TestEqual(TEXT("Its hits until then"), World->TakeHits(Hero), TEXT("Goblin 10, Troll 10"));
			AnimInstance.Montage_SetPlayRate(&Montage, 1.0f);
			World->TickFor(0.8);
			TestEqual(TEXT("Its hits as it goes on"), World->TakeHits(Hero), TEXT(""));
		});

		It("counts the blade's way until the game sends the montage to another section", [this]()
		{
			// Next is where nothing hits any more. It goes there in the frame in which the blade passes the goblin.
			UAnimMontage& Montage = MakeMontage(1.0f, 0.2f, 0.5f);
			World->AddSection(Montage, TEXT("Next"), 0.6f);
			World->AddNotify(Montage, UModularTestNotify_GoToNext::StaticClass(), 0.28f);
			UModularTestWeaponComponent& Hero = AddPlayingSwinger(Montage);
			UModularTestMesh& Blade = World->GetBlade(Hero);
			World->AddTarget(TEXT("Goblin"), World->At(0.0, 110.0), FVector(10.0));
			World->AddTarget(TEXT("Troll"), World->At(60.0, 110.0), FVector(10.0));
			World->Point(Blade, -30.0);
			StartSwing(Hero);
			World->TickFor(0.25, 0.05f);
			World->Turn(Blade, -30.0, 30.0, 0.05, 20.0);
			World->Turn(Blade, 30.0, 90.0, 0.05, 20.0);
			TestEqual(TEXT("Its hits"), World->TakeHits(Hero), TEXT("Goblin 10"));
		});

		It("is a new swing each time the game sends the montage back to its start", [this]()
		{
			UAnimMontage& Montage = MakeMontage(1.0f, 0.1f, 0.5f);
			World->AddSection(Montage, TEXT("Next"), 0.1f);
			Montage.CompositeSections[0].NextSectionName = TEXT("Next");
			World->AddNotify(Montage, UModularTestNotify_GoToNext::StaticClass(), 0.3f);
			UModularTestWeaponComponent& Hero = AddPlayingSwinger(Montage);
			UAnimInstance& AnimInstance = *Hero.GetOwner()->FindComponentByClass<USkeletalMeshComponent>()->GetAnimInstance();
			World->AddTarget(TEXT("Goblin"), World->At(0.0, 100.0), FVector(15.0));
			StartSwing(Hero);

			// The notify sends it back right after the montage moved, at about 0.3 and 0.5 seconds.
			World->TickFor(0.65);
			TestEqual(TEXT("Its hits"), World->TakeHits(Hero), TEXT("Goblin 10, Goblin 10, Goblin 10"));

			// Something else does so between two frames.
			AnimInstance.Montage_JumpToSection(TEXT("Next"), &Montage);
			World->Tick();
			TestEqual(TEXT("Its hits after one more"), World->TakeHits(Hero), TEXT("Goblin 10"));
		});

		It("hits nobody before the Weapon Moment, when the montage has one", [this]()
		{
			for (const double FrameRate : FModularSwingTestWorld::FrameRates)
			{
				MakeWorld();
				UAnimMontage& Montage = MakeMontage(1.0f, 0.2f, 0.6f);
				World->AddNotify(Montage, UModularAnimNotify_WeaponMoment::StaticClass(), 0.42f);
				UModularTestWeaponComponent& Hero = AddPlayingSwinger(Montage);
				World->GetAttack(Hero).Cues.Use = Cue_Use;
				double HitAt = 0.0;
				const double Start = World->GetTime();
				World->AddReceiver(World->AddWall(TEXT("Goblin"), World->At(0.0, 100.0), FVector(15.0))).React = [this, &HitAt, Start](const FModularHit&) { HitAt = World->GetTime() - Start; };
				StartSwing(Hero);
				World->TickFor(0.4, static_cast<float>(1.0 / FrameRate));
				TestEqual(TEXT("How many cues played before the moment"), World->GetShooter(Hero).Cues.Num(), 0);
				World->TickFor(0.6, static_cast<float>(1.0 / FrameRate));
				TestEqual(TEXT("How many cues played"), World->GetShooter(Hero).Cues.Num(), 1);
				TestTrue(FString::Printf(TEXT("It hits after %.3f seconds at %g frames a second"), HitAt, FrameRate), HitAt >= 0.419 && HitAt <= 0.421 + 1.0 / FrameRate);
			}
		});
	});

	Describe("A montage without a Weapon Swing", [this]()
	{
		It("lets the blade hit for as long as it plays", [this]()
		{
			for (const bool bTooLate : { false, true })
			{
				MakeWorld();
				UModularTestWeaponComponent& Hero = AddPlayingSwinger(World->MakeSwingMontage(0.7f));
				AActor& Goblin = World->AddTarget(TEXT("Goblin"), World->At(180.0, 100.0), FVector(15.0));
				StartSwing(Hero);
				World->TickFor(bTooLate ? 0.72 : 0.65);
				Goblin.SetActorLocation(World->At(0.0, 100.0));
				World->TickFor(0.2);
				TestEqual(bTooLate ? TEXT("Its hits after the montage") : TEXT("Its hits just before the montage ends"), World->TakeHits(Hero), bTooLate ? TEXT("") : TEXT("Goblin 10"));
			}
		});

		It("counts the blade's way in the frame in which the montage ends", [this]()
		{
			UModularTestWeaponComponent& Hero = AddPlayingSwinger(World->MakeSwingMontage(0.68f));
			UModularTestMesh& Blade = World->GetBlade(Hero);
			World->AddTarget(TEXT("Goblin"), World->At(0.0, 110.0), FVector(10.0));
			World->AddTarget(TEXT("Troll"), World->At(60.0, 110.0), FVector(10.0));
			World->Point(Blade, -30.0);
			StartSwing(Hero);
			World->TickFor(0.65, 0.05f);
			World->Turn(Blade, -30.0, 30.0, 0.05, 20.0);
			World->Turn(Blade, 30.0, 90.0, 0.05, 20.0);
			TestEqual(TEXT("Its hits"), World->TakeHits(Hero), TEXT("Goblin 10"));
		});
	});

	Describe("When another montage takes the place of the attack's", [this]()
	{
		It("the swing is cut short, such as by a hit reaction", [this]()
		{
			UModularTestWeaponComponent& Hero = AddPlayingSwinger(World->MakeSwingMontage(1.0f));
			UModularTestMesh& Blade = World->GetBlade(Hero);
			USkeletalMeshComponent& Body = *Hero.GetOwner()->FindComponentByClass<USkeletalMeshComponent>();
			World->AddTarget(TEXT("Goblin"), World->At(-60.0, 110.0), FVector(10.0));
			World->AddTarget(TEXT("Troll"), World->At(0.0, 110.0), FVector(10.0));
			World->Point(Blade, -90.0);
			StartSwing(Hero);
			World->Turn(Blade, -90.0, -30.0, 0.2);
			TestTrue(TEXT("The hit reaction plays"), Body.GetAnimInstance()->Montage_Play(&World->MakeSwingMontage(1.0f)) > 0.0f);
			World->Turn(Blade, -30.0, 90.0, 0.3);
			TestEqual(TEXT("Its hits"), World->TakeHits(Hero), TEXT("Goblin 10"));
		});

		It("the swing goes on by its time when that's an attack with their other blade", [this]()
		{
			struct FCase
			{
				const TCHAR* Name;
				float Speed;
				bool bStandsStill;
			};
			const FCase Cases[] =
			{
				{ TEXT("a Speed of 1"), 1.0f, false },
				{ TEXT("a Speed of 2"), 2.0f, false },
				{ TEXT("a montage that stands still as the other attack starts, such as in a hit stop"), 1.0f, true },
			};
			for (const FCase& Case : Cases)
			{
				MakeWorld();
				UAnimMontage& Montage = MakeMontage(1.0f, 0.0f, 0.5f);
				UModularTestWeaponComponent& Hero = AddTwoBlades(Montage, World->MakeSwingMontage(1.0f));
				UModularTestMesh& Blade = *CastChecked<UModularTestMesh>(World->GetWeapon(Hero).FindMeshWithSocket(TEXT("BladeStart")));
				World->GetAttack(Hero).Animation.Speed = Case.Speed;
				World->AddTarget(TEXT("Goblin"), World->At(-60.0, 110.0), FVector(10.0));
				World->AddTarget(TEXT("Troll"), World->At(0.0, 110.0), FVector(10.0));
				World->AddTarget(TEXT("Ogre"), World->At(60.0, 110.0), FVector(10.0));

				// With a Speed of 1, the first one can hit until 0.5 seconds. It passes the troll at 0.35, and the ogre at 0.6.
				const double Third = 0.25 / Case.Speed;
				World->Point(Blade, -90.0);
				TestTrue(TEXT("The first attack starts"), Hero.StartAction(ModularWeaponsTags::Weapon_Action_Attack, &World->GetWeapon(Hero)));
				World->Turn(Blade, -90.0, -30.0, Third);
				if (Case.bStandsStill)
				{
					Hero.GetOwner()->FindComponentByClass<USkeletalMeshComponent>()->GetAnimInstance()->Montage_SetPlayRate(&Montage, 0.0f);
				}
				TestTrue(TEXT("The second attack starts"), Hero.StartAction(ModularWeaponsTags::Weapon_Action_Attack, GetLeft(Hero)));
				World->Turn(Blade, -30.0, 30.0, Third);
				World->Turn(Blade, 30.0, 90.0, Third);
				TestEqual(FString::Printf(TEXT("The hits with %s"), Case.Name), World->TakeHits(Hero), TEXT("Goblin 10, Troll 10"));
			}
		});

		It("such a swing only goes on through the sections that its montage goes on to", [this]()
		{
			for (const bool bGoesOn : { false, true })
			{
				// Two swings in one montage, each in a section of its own.
				MakeWorld();
				UAnimMontage& Montage = MakeMontage(1.0f, 0.1f, 0.3f);
				World->AddNotifyState(Montage, UModularAnimNotifyState_WeaponSwing::StaticClass(), 0.52f, 0.8f);
				World->AddSection(Montage, TEXT("Next"), 0.52f);
				Montage.CompositeSections[0].NextSectionName = bGoesOn ? FName(TEXT("Next")) : FName();
				UModularTestWeaponComponent& Hero = AddTwoBlades(Montage, World->MakeSwingMontage(1.0f));
				UModularTestMesh& Blade = *CastChecked<UModularTestMesh>(World->GetWeapon(Hero).FindMeshWithSocket(TEXT("BladeStart")));
				World->AddTarget(TEXT("Goblin"), World->At(-60.0, 110.0), FVector(10.0));
				World->AddTarget(TEXT("Troll"), World->At(60.0, 110.0), FVector(10.0));

				World->Point(Blade, -90.0);
				TestTrue(TEXT("The first attack starts"), Hero.StartAction(ModularWeaponsTags::Weapon_Action_Attack, &World->GetWeapon(Hero)));
				World->TickFor(0.1, 0.05f);
				World->Turn(Blade, -90.0, 0.0, 0.1, 20.0);
				TestTrue(TEXT("The second attack starts"), Hero.StartAction(ModularWeaponsTags::Weapon_Action_Attack, GetLeft(Hero)));
				World->TickFor(0.3, 0.05f);

				// Here, the second section begins in the middle of a frame.
				World->Turn(Blade, 0.0, 90.0, 0.05, 20.0);
				World->Turn(Blade, 90.0, 0.0, 0.1, 20.0);
				TestEqual(bGoesOn ? TEXT("The hits with a next section") : TEXT("The hits without a next section"), World->TakeHits(Hero), bGoesOn ? TEXT("Goblin 10, Troll 10") : TEXT("Goblin 10"));
			}
		});
	});

	Describe("The mesh a blade is on", [this]()
	{
		It("moves its bones while the attack runs, also where nobody sees it, and is as before after that", [this]()
		{
			struct FWay
			{
				const TCHAR* Name;
				void (*End)(UModularTestWeaponComponent& Hero);
			};
			const FWay Ways[] =
			{
				{ TEXT("when it's over"), [](UModularTestWeaponComponent&) {} },
				{ TEXT("when it's cut short"), [](UModularTestWeaponComponent& Hero) { Hero.CancelAction(ModularWeaponsTags::Weapon_Action_Attack); } },
				{ TEXT("when the weapon is taken away"), [](UModularTestWeaponComponent& Hero) { Hero.UnequipWeapon(Hero.GetDrawnWeapon()); } },
			};
			for (const FWay& Way : Ways)
			{
				MakeWorld();
				UModularTestWeaponComponent& Hero = AddPlayingSwinger(MakeMontage(0.5f, 0.1f, 0.4f));
				USkeletalMeshComponent& Body = *Hero.GetOwner()->FindComponentByClass<USkeletalMeshComponent>();
				World->GetBlade(Hero).AttachToComponent(&Body, FAttachmentTransformRules::KeepWorldTransform);
				Body.VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;

				StartSwing(Hero);
				World->TickFor(0.2);
				TestTrue(TEXT("It moves its bones during the attack"), Body.VisibilityBasedAnimTickOption == EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones);
				Way.End(Hero);
				World->TickFor(0.5);
				TestTrue(FString::Printf(TEXT("It has its own setting back %s"), Way.Name), Body.VisibilityBasedAnimTickOption == EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered);
			}
		});

		It("is as before only after the last of two attacks", [this]()
		{
			UModularTestWeaponComponent& Hero = AddTwoBlades(MakeMontage(0.4f, 0.1f, 0.3f), MakeMontage(0.4f, 0.1f, 0.3f));
			USkeletalMeshComponent& Body = *Hero.GetOwner()->FindComponentByClass<USkeletalMeshComponent>();
			for (const TCHAR* Socket : { TEXT("BladeStart"), TEXT("LeftStart") })
			{
				World->GetWeapon(Hero).FindMeshWithSocket(Socket)->AttachToComponent(&Body, FAttachmentTransformRules::KeepWorldTransform);
			}
			Body.VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickMontagesWhenNotRendered;

			TestTrue(TEXT("The first attack starts"), Hero.StartAction(ModularWeaponsTags::Weapon_Action_Attack, &World->GetWeapon(Hero)));
			World->TickFor(0.2);
			TestTrue(TEXT("The second attack starts"), Hero.StartAction(ModularWeaponsTags::Weapon_Action_Attack, GetLeft(Hero)));
			World->TickFor(0.3);
			TestTrue(TEXT("It still moves its bones after the first one"), Body.VisibilityBasedAnimTickOption == EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones);
			World->TickFor(0.5);
			TestTrue(TEXT("It has its own setting back after the second one"), Body.VisibilityBasedAnimTickOption == EVisibilityBasedAnimTickOption::OnlyTickMontagesWhenNotRendered);
		});

		It("can be a character's own, such as with a foot that hits as it moves", [this]()
		{
			const TCHAR* Foot = TEXT("foot_r");
			UAnimSequence* Walk = LoadObject<UAnimSequence>(nullptr, TEXT("/Engine/Tutorial/SubEditors/TutorialAssets/Character/Tutorial_Walk_Fwd.Tutorial_Walk_Fwd"));
			if (!TestNotNull(TEXT("An animation that comes with Unreal"), Walk))
			{
				return;
			}
			UModularWeaponDefinition& Kick = World->MakeKnife(TEXT("Kick"));
			UModularWeaponAction_Attack& Attack = *CastChecked<UModularWeaponAction_Attack>(Kick.Actions[0]);
			Attack.Animation.Time = Walk->GetPlayLength();
			UModularWeaponDelivery_Swing& Delivery = *CastChecked<UModularWeaponDelivery_Swing>(Attack.Delivery);
			Delivery.StartSocket = Foot;
			Delivery.EndSocket = Foot;
			UModularTestWeaponComponent& Hero = World->AddSwinger(Kick);
			USkeletalMeshComponent& Body = World->AddBody(Hero, TEXT("/Engine/Tutorial/SubEditors/TutorialAssets/Character/TutorialTPP.TutorialTPP"));

			// Montages play on another one, such as on arms that only the player sees.
			USkeletalMeshComponent* Arms = NewObject<USkeletalMeshComponent>(Hero.GetOwner(), TEXT("Arms"));
			Arms->RegisterComponent();
			Hero.UserMesh = Arms->GetFName();

			// Where the foot gets on its way, once without an attack.
			Body.VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
			Body.PlayAnimation(Walk, false);
			World->Tick();
			const FVector From = Body.GetSocketLocation(Foot);
			FVector Furthest = From;
			for (double Time = 0.0; Time < Walk->GetPlayLength(); Time += 1.0 / 60.0)
			{
				World->Tick();
				const FVector Place = Body.GetSocketLocation(Foot);
				Furthest = FVector::Dist(Place, From) > FVector::Dist(Furthest, From) ? Place : Furthest;
			}
			TestTrue(FString::Printf(TEXT("The foot moves by %.1f"), FVector::Dist(Furthest, From)), FVector::Dist(Furthest, From) > 15.0);
			World->AddTarget(TEXT("Goblin"), Furthest, FVector(3.0));

			// Nobody sees it, and then a mesh doesn't move its bones by itself.
			Body.VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
			Body.PlayAnimation(Walk, false);
			StartSwing(Hero);
			World->TickFor(Walk->GetPlayLength());
			TestEqual(TEXT("Its hits"), World->TakeHits(Hero), TEXT("Goblin 10"));
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
