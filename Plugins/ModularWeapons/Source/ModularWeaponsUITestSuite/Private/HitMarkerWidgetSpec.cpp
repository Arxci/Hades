#include "HudTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Animation/WidgetAnimation.h"
#include "Misc/AutomationTest.h"

#include "ModularHitTypes.h"
#include "ModularWeapon.h"
#include "ModularWeaponDefinition.h"


BEGIN_DEFINE_SPEC(FModularHitMarkerSpec, "ModularWeapons.UI.HitMarker", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	/** This one plays now, and the other one doesn't. */
	void TestPlays(const FString& When, const UWidgetAnimation* Playing);

	/** Neither plays, and neither did since the start of the test. */
	void TestNothingPlayed(const FString& When);

	/** On Hit Landed came once for each of these, in this order, and for no one else. */
	void TestTold(const TArray<const AActor*>& Targets);

	/** Paints the screen now, and tests how well the mark of each animation can be seen. */
	void TestMarks(const FString& When, float HitMark, float ZoneMark);

	TUniquePtr<FHudTestWorld> World;
	AHudTestPawn* Pawn = nullptr;
	AHudTestTarget* Target = nullptr;
	UModularWeapon* Rifle = nullptr;
	UHudTestHitMarker* HitMarker = nullptr;

	/** The two animations. Each takes a second, and its mark fades from 1 to 0.5 meanwhile. */
	UWidgetAnimation* OnHit = nullptr;
	UWidgetAnimation* OnZone = nullptr;

END_DEFINE_SPEC(FModularHitMarkerSpec)

void FModularHitMarkerSpec::TestPlays(const FString& When, const UWidgetAnimation* Playing)
{
	TestEqual(FString::Printf(TEXT("%s: Hit Animation plays"), *When), HitMarker->IsAnimationPlaying(OnHit), Playing == OnHit);
	TestEqual(FString::Printf(TEXT("%s: Zone Animation plays"), *When), HitMarker->IsAnimationPlaying(OnZone), Playing == OnZone);
}

void FModularHitMarkerSpec::TestNothingPlayed(const FString& When)
{
	TestPlays(When, nullptr);
	TestEqual(FString::Printf(TEXT("%s: how often Hit Animation started"), *When), HitMarker->CountStarts(OnHit), 0);
	TestEqual(FString::Printf(TEXT("%s: how often Zone Animation started"), *When), HitMarker->CountStarts(OnZone), 0);
}

void FModularHitMarkerSpec::TestTold(const TArray<const AActor*>& Targets)
{
	if (TestEqual(TEXT("How often On Hit Landed came"), HitMarker->Told.Num(), Targets.Num()))
	{
		for (int32 Index = 0; Index < Targets.Num(); ++Index)
		{
			TestTrue(FString::Printf(TEXT("On Hit Landed %d was about the right one"), Index + 1), HitMarker->Told[Index].Get() == Targets[Index]);
		}
	}
}

void FModularHitMarkerSpec::TestMarks(const FString& When, float HitMark, float ZoneMark)
{
	World->Paint(0.0f);
	TestNearlyEqual(FString::Printf(TEXT("%s: the mark of Hit Animation"), *When), HitMarker->BodyMark->GetSeenOpacity(), HitMark, 0.01f);
	TestNearlyEqual(FString::Printf(TEXT("%s: the mark of Zone Animation"), *When), HitMarker->ZoneMark->GetSeenOpacity(), ZoneMark, 0.01f);
}

void FModularHitMarkerSpec::Define()
{
	BeforeEach([this]()
	{
		World = MakeUnique<FHudTestWorld>(*this);
		Pawn = &World->SpawnPawn();
		World->Possess(Pawn);
		Rifle = Pawn->Weapons->EquipWeapon(World->MakeWeapon(TEXT("Rifle")));
		World->Run(0.6f);
		Target = &World->SpawnTarget();

		HitMarker = &World->MakeWidget<UHudTestHitMarker>();
		HitMarker->MakeMarks();
		OnHit = HitMarker->MakeAnimation(TEXT("HitAnimation"), 1.0f, *HitMarker->BodyMark);
		OnZone = HitMarker->MakeAnimation(TEXT("ZoneAnimation"), 1.0f, *HitMarker->ZoneMark);
		HitMarker->HitAnimation = OnHit;
		HitMarker->ZoneAnimation = OnZone;
		World->AddToScreen(*HitMarker);
	});

	AfterEach([this]()
	{
		OnHit = nullptr;
		OnZone = nullptr;
		HitMarker = nullptr;
		Rifle = nullptr;
		Target = nullptr;
		Pawn = nullptr;
		World.Reset();
	});

	It("plays nothing before anything is hit", [this]()
	{
		World->Run(0.5f);
		TestNothingPlayed(TEXT("Without a hit"));
		TestTold({});
	});

	Describe("A hit on someone else", [this]()
	{
		It("plays Hit Animation when it does damage", [this]()
		{
			World->LandHit(Rifle, *Target, Target->Chest);
			TestPlays(TEXT("After damage"), OnHit);
			TestTold({ Target });
		});

		It("plays Hit Animation when it heals them", [this]()
		{
			World->LandHit(Rifle, *Target, Target->Chest, 25.0f, EModularHitType::Healing);
			TestPlays(TEXT("After healing"), OnHit);
			TestTold({ Target });
		});

		It("plays Hit Animation when its amount counts as neither, such as a push", [this]()
		{
			World->LandHit(Rifle, *Target, Target->Chest, 25.0f, EModularHitType::Neither);
			TestPlays(TEXT("After a push"), OnHit);
			TestTold({ Target });
		});

		It("plays nothing on someone immune, and still tells of it", [this]()
		{
			Target->Receiver->bImmune = true;
			World->LandHit(Rifle, *Target, Target->Chest);
			TestNothingPlayed(TEXT("In the chest"));
			World->RunFrame();
			World->LandHit(Rifle, *Target, Target->Head);
			TestNothingPlayed(TEXT("In the head"));
			TestTold({ Target, Target });
		});

		It("plays nothing without an amount, such as a stun, and still tells of it", [this]()
		{
			World->LandHit(Rifle, *Target, Target->Chest, 0.0f);
			TestNothingPlayed(TEXT("In the chest"));
			World->RunFrame();
			World->LandHit(Rifle, *Target, Target->Head, 0.0f);
			TestNothingPlayed(TEXT("In the head"));
			TestTold({ Target, Target });
		});

		It("counts once the weapon is away too, such as one of a grenade", [this]()
		{
			Pawn->Weapons->PutAwayWeapon();
			World->Run(0.6f);
			TestTrue(TEXT("The weapon is away"), Rifle->GetState() == EModularWeaponState::PutAway);

			World->LandHit(Rifle, *Target, Target->Chest);
			TestPlays(TEXT("With empty hands"), OnHit);
			TestTold({ Target });
		});
	});

	Describe("A hit on the pawn itself", [this]()
	{
		It("plays nothing and isn't told of", [this]()
		{
			World->LandHit(Rifle, *Pawn, nullptr);
			TestEqual(TEXT("How many hits the pawn took"), Pawn->HitsTaken, 1);
			TestNothingPlayed(TEXT("After it hit itself"));
			TestTold({});
		});

		It("doesn't take away from someone else who is hit with it, such as by a blast", [this]()
		{
			World->LandHit(Rifle, *Target, Target->Chest);
			World->LandHit(Rifle, *Pawn, nullptr);
			TestPlays(TEXT("After both were hit"), OnHit);
			TestTold({ Target });
		});
	});

	Describe("In a hit zone", [this]()
	{
		It("that counts more, such as a head, Zone Animation plays instead", [this]()
		{
			World->LandHit(Rifle, *Target, Target->Head);
			TestPlays(TEXT("In the head"), OnZone);
			TestEqual(TEXT("How often Hit Animation started"), HitMarker->CountStarts(OnHit), 0);
			TestTold({ Target });
		});

		It("that counts as it is, Hit Animation plays", [this]()
		{
			World->LandHit(Rifle, *Target, Target->Chest);
			TestPlays(TEXT("In the chest"), OnHit);
			TestEqual(TEXT("How often Zone Animation started"), HitMarker->CountStarts(OnZone), 0);
		});

		It("that counts less, such as an arm, Hit Animation plays", [this]()
		{
			World->LandHit(Rifle, *Target, Target->Arm);
			TestPlays(TEXT("In the arm"), OnHit);
			TestEqual(TEXT("How often Zone Animation started"), HitMarker->CountStarts(OnZone), 0);
		});

		It("that counts more, Zone Animation also plays when the hit destroys whoever has it", [this]()
		{
			Target->bDiesOfHits = true;
			World->LandHit(Rifle, *Target, Target->Head);
			TestFalse(TEXT("The target is still there"), IsValid(Target));
			TestPlays(TEXT("In the head"), OnZone);
			TestEqual(TEXT("How often On Hit Landed came"), HitMarker->Told.Num(), 1);
		});

		It("Hit Animation plays for a hit that doesn't go by zones, such as one of gas", [this]()
		{
			World->LandHit(Rifle, *Target, Target->Head, 25.0f, EModularHitType::Damage, false);
			TestPlays(TEXT("In the head"), OnHit);
			TestEqual(TEXT("How often Zone Animation started"), HitMarker->CountStarts(OnZone), 0);
		});

		It("Hit Animation plays for every one of them without a Zone Animation", [this]()
		{
			HitMarker->ZoneAnimation = nullptr;
			int32 Hits = 0;
			for (UPrimitiveComponent* Part : TArray<UPrimitiveComponent*>({ Target->Head, Target->Chest, Target->Arm }))
			{
				World->LandHit(Rifle, *Target, Part);
				TestPlays(Part->GetName(), OnHit);
				TestEqual(FString::Printf(TEXT("%s: how often Hit Animation started"), *Part->GetName()), HitMarker->CountStarts(OnHit), ++Hits);
				World->RunFrame();
			}
		});
	});

	It("plays Hit Animation outside every hit zone", [this]()
	{
		World->LandHit(Rifle, *Target, Target->Legs);
		TestPlays(TEXT("In the legs"), OnHit);
		TestTold({ Target });
	});

	Describe("A new hit", [this]()
	{
		It("starts Hit Animation again from the beginning", [this]()
		{
			World->LandHit(Rifle, *Target, Target->Chest);
			HitMarker->PassTime(0.4f);
			TestNearlyEqual(TEXT("How far it got"), HitMarker->GetAnimationCurrentTime(OnHit), 0.4f, 0.01f);

			World->RunFrame();
			World->LandHit(Rifle, *Target, Target->Chest);
			TestPlays(TEXT("After the second hit"), OnHit);
			TestNearlyEqual(TEXT("Where it is after the second hit"), HitMarker->GetAnimationCurrentTime(OnHit), 0.0f, 0.01f);
			TestEqual(TEXT("How often it started"), HitMarker->CountStarts(OnHit), 2);

			HitMarker->PassTime(0.3f);
			TestNearlyEqual(TEXT("How far it got from there"), HitMarker->GetAnimationCurrentTime(OnHit), 0.3f, 0.01f);
		});

		It("starts Zone Animation again from the beginning", [this]()
		{
			World->LandHit(Rifle, *Target, Target->Head);
			HitMarker->PassTime(0.4f);
			TestNearlyEqual(TEXT("How far it got"), HitMarker->GetAnimationCurrentTime(OnZone), 0.4f, 0.01f);

			World->RunFrame();
			World->LandHit(Rifle, *Target, Target->Head);
			TestPlays(TEXT("After the second hit"), OnZone);
			TestNearlyEqual(TEXT("Where it is after the second hit"), HitMarker->GetAnimationCurrentTime(OnZone), 0.0f, 0.01f);
			TestEqual(TEXT("How often it started"), HitMarker->CountStarts(OnZone), 2);
		});

		It("plays the animation again when it's over", [this]()
		{
			World->LandHit(Rifle, *Target, Target->Chest);
			HitMarker->PassTime(1.5f);
			TestPlays(TEXT("Once it's over"), nullptr);

			World->RunFrame();
			World->LandHit(Rifle, *Target, Target->Chest);
			TestPlays(TEXT("After the second hit"), OnHit);
		});

		It("in a head stops Hit Animation", [this]()
		{
			World->LandHit(Rifle, *Target, Target->Chest);
			HitMarker->PassTime(0.2f);
			World->RunFrame();
			World->LandHit(Rifle, *Target, Target->Head);
			TestPlays(TEXT("After the head"), OnZone);
		});

		It("in a chest stops Zone Animation", [this]()
		{
			World->LandHit(Rifle, *Target, Target->Head);
			HitMarker->PassTime(0.2f);
			World->RunFrame();
			World->LandHit(Rifle, *Target, Target->Chest);
			TestPlays(TEXT("After the chest"), OnHit);
		});

		It("on someone immune leaves what plays alone", [this]()
		{
			AHudTestTarget& Immune = World->SpawnTarget();
			Immune.Receiver->bImmune = true;
			World->LandHit(Rifle, *Target, Target->Head);
			HitMarker->PassTime(0.2f);
			World->RunFrame();

			World->LandHit(Rifle, Immune, Immune.Chest);
			TestPlays(TEXT("After the one who is immune"), OnZone);
			TestEqual(TEXT("How often it started"), HitMarker->CountStarts(OnZone), 1);
			TestTold({ Target, &Immune });
		});
	});

	Describe("One shot that hits two", [this]()
	{
		It("shows Zone Animation when the head comes first and an arm after it", [this]()
		{
			AHudTestTarget& Other = World->SpawnTarget();
			World->LandHit(Rifle, *Target, Target->Head);
			World->LandHit(Rifle, Other, Other.Arm);
			TestPlays(TEXT("After both"), OnZone);
			TestTold({ Target, &Other });
		});

		It("shows Zone Animation when an arm comes first and the head after it", [this]()
		{
			AHudTestTarget& Other = World->SpawnTarget();
			World->LandHit(Rifle, Other, Other.Arm);
			World->LandHit(Rifle, *Target, Target->Head);
			TestPlays(TEXT("After both"), OnZone);
			TestTold({ &Other, Target });
		});

		It("doesn't keep the next shot from showing Hit Animation, a frame later", [this]()
		{
			AHudTestTarget& Other = World->SpawnTarget();
			World->LandHit(Rifle, *Target, Target->Head);
			World->LandHit(Rifle, Other, Other.Arm);
			World->RunFrame();
			World->LandHit(Rifle, Other, Other.Arm);
			TestPlays(TEXT("After the next shot"), OnHit);
			TestTold({ Target, &Other, &Other });
		});
	});

	It("starts an animation once for all the targets of one shot, and tells of each", [this]()
	{
		AHudTestTarget& Second = World->SpawnTarget();
		AHudTestTarget& Third = World->SpawnTarget();
		World->LandHit(Rifle, *Target, Target->Chest);
		World->LandHit(Rifle, Second, Second.Arm);
		World->LandHit(Rifle, Third, Third.Legs);
		TestPlays(TEXT("After three"), OnHit);
		TestEqual(TEXT("How often Hit Animation started"), HitMarker->CountStarts(OnHit), 1);
		TestTold({ Target, &Second, &Third });

		World->RunFrame();
		World->LandHit(Rifle, *Target, Target->Head);
		World->LandHit(Rifle, Second, Second.Head);
		World->LandHit(Rifle, Third, Third.Head);
		TestPlays(TEXT("After three heads"), OnZone);
		TestEqual(TEXT("How often Zone Animation started"), HitMarker->CountStarts(OnZone), 1);
	});

	Describe("The mark on the screen", [this]()
	{
		It("does what its animation says, and is gone when that's over", [this]()
		{
			TestMarks(TEXT("Before anything is hit"), 0.0f, 0.0f);
			World->LandHit(Rifle, *Target, Target->Chest);
			HitMarker->PassTime(0.2f);
			TestMarks(TEXT("0.2 seconds after the chest"), 0.9f, 0.0f);
			HitMarker->PassTime(1.0f);
			TestMarks(TEXT("Once it's over"), 0.0f, 0.0f);

			World->RunFrame();
			World->LandHit(Rifle, *Target, Target->Head);
			HitMarker->PassTime(0.4f);
			TestMarks(TEXT("0.4 seconds after the head"), 0.0f, 0.8f);
			HitMarker->PassTime(1.0f);
			TestMarks(TEXT("Once that's over"), 0.0f, 0.0f);
		});

		It("of a chest is gone as soon as a head is hit", [this]()
		{
			World->LandHit(Rifle, *Target, Target->Chest);
			HitMarker->PassTime(0.2f);
			World->RunFrame();
			World->LandHit(Rifle, *Target, Target->Head);
			HitMarker->PassTime(0.2f);
			TestMarks(TEXT("0.2 seconds after the head"), 0.0f, 0.9f);
			HitMarker->PassTime(1.0f);
			TestMarks(TEXT("Once it's over"), 0.0f, 0.0f);
		});

		It("of a head is gone as soon as a chest is hit", [this]()
		{
			World->LandHit(Rifle, *Target, Target->Head);
			HitMarker->PassTime(0.2f);
			World->RunFrame();
			World->LandHit(Rifle, *Target, Target->Chest);
			HitMarker->PassTime(0.2f);
			TestMarks(TEXT("0.2 seconds after the chest"), 0.9f, 0.0f);
			HitMarker->PassTime(1.0f);
			TestMarks(TEXT("Once it's over"), 0.0f, 0.0f);
		});

		It("of an arm never shows when the same shot hits a head after it", [this]()
		{
			AHudTestTarget& Other = World->SpawnTarget();
			World->LandHit(Rifle, Other, Other.Arm);
			World->LandHit(Rifle, *Target, Target->Head);
			HitMarker->FlushAnimations();
			TestMarks(TEXT("In that frame"), 0.0f, 1.0f);
			HitMarker->PassTime(0.2f);
			TestMarks(TEXT("0.2 seconds later"), 0.0f, 0.9f);
			HitMarker->PassTime(1.0f);
			TestMarks(TEXT("Once it's over"), 0.0f, 0.0f);
		});

		It("starts anew with the next hit, and is gone after it as well", [this]()
		{
			World->LandHit(Rifle, *Target, Target->Chest);
			HitMarker->PassTime(0.4f);
			TestMarks(TEXT("0.4 seconds after the first"), 0.8f, 0.0f);

			World->RunFrame();
			World->LandHit(Rifle, *Target, Target->Chest);
			HitMarker->PassTime(0.2f);
			TestMarks(TEXT("0.2 seconds after the second"), 0.9f, 0.0f);
			HitMarker->PassTime(1.0f);
			TestMarks(TEXT("Once it's over"), 0.0f, 0.0f);
		});
	});

	It("only tells of a hit without any animation", [this]()
	{
		HitMarker->HitAnimation = nullptr;
		HitMarker->ZoneAnimation = nullptr;
		World->LandHit(Rifle, *Target, Target->Chest);
		World->RunFrame();
		World->LandHit(Rifle, *Target, Target->Head);
		TestNothingPlayed(TEXT("Without any"));
		TestFalse(TEXT("Something plays"), HitMarker->IsAnyAnimationPlaying());
		TestTold({ Target, Target });
	});
}

#endif
