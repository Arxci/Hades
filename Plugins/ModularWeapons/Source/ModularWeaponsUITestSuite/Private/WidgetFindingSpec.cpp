#include "HudTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "ModularWeaponDefinition.h"


BEGIN_DEFINE_SPEC(FModularWidgetFindingSpec, "ModularWeapons.UI.Finding", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	/** Whether the widget goes by this Weapon Component now. */
	bool GoesBy(const UModularWeaponComponent* Weapons) const;

	/** How often the widget was told that it goes by this one from then on. */
	int32 CountChangesTo(const UModularWeaponComponent* Weapons) const;

	/** A quarter of a second is how long finding a new component may take. This is that, and a frame or two to get there. */
	const float QuarterSecond = 0.28f;

	TUniquePtr<FHudTestWorld> World;
	UHudTestFinder* Finder = nullptr;

END_DEFINE_SPEC(FModularWidgetFindingSpec)

bool FModularWidgetFindingSpec::GoesBy(const UModularWeaponComponent* Weapons) const
{
	return Finder->GetWeaponComponent() == Weapons;
}

int32 FModularWidgetFindingSpec::CountChangesTo(const UModularWeaponComponent* Weapons) const
{
	int32 Count = 0;
	for (const UHudTestFinder::FChange& Change : Finder->Told)
	{
		Count += Change.To.Get() == Weapons ? 1 : 0;
	}
	return Count;
}

void FModularWidgetFindingSpec::Define()
{
	BeforeEach([this]()
	{
		World = MakeUnique<FHudTestWorld>(*this);
		Finder = &World->MakeWidget<UHudTestFinder>();
	});

	AfterEach([this]()
	{
		Finder = nullptr;
		World.Reset();
	});

	Describe("A widget", [this]()
	{
		It("finds the Weapon Component as soon as the player takes over a pawn", [this]()
		{
			World->AddToScreen(*Finder);
			TestTrue(TEXT("There's none without a pawn"), GoesBy(nullptr));

			AHudTestPawn& Pawn = World->SpawnPawn();
			World->Possess(&Pawn);
			TestTrue(TEXT("It goes by the pawn's at once"), GoesBy(Pawn.Weapons));
		});

		It("finds the Weapon Component of the pawn the player has already", [this]()
		{
			AHudTestPawn& Pawn = World->SpawnPawn();
			World->Possess(&Pawn);
			World->AddToScreen(*Finder);
			TestTrue(TEXT("It goes by the pawn's at once"), GoesBy(Pawn.Weapons));
		});

		It("goes by another pawn's Weapon Component as soon as the player takes that pawn over", [this]()
		{
			AHudTestPawn& FirstPawn = World->SpawnPawn();
			AHudTestPawn& SecondPawn = World->SpawnPawn();
			World->Possess(&FirstPawn);
			World->AddToScreen(*Finder);

			World->Possess(&SecondPawn);
			TestTrue(TEXT("It goes by the second pawn's at once"), GoesBy(SecondPawn.Weapons));

			World->Possess(&FirstPawn);
			TestTrue(TEXT("And back"), GoesBy(FirstPawn.Weapons));
		});

		It("finds a Weapon Component that the pawn only gets a second later", [this]()
		{
			World->AddToScreen(*Finder);

			// At five different moments, so that it isn't found by luck.
			for (const float Wait : { 1.0f, 1.06f, 1.12f, 1.18f, 1.24f })
			{
				AHudTestPawn& Pawn = World->SpawnPawnWithoutWeapons();
				World->Possess(&Pawn);
				World->Run(Wait);
				TestTrue(TEXT("There's none yet"), GoesBy(nullptr));

				Pawn.AddWeaponComponent();
				World->Run(QuarterSecond);
				TestTrue(FString::Printf(TEXT("Found after %.2f seconds without one"), Wait), GoesBy(Pawn.Weapons));
			}
		});

		It("finds a Weapon Component that replaces another", [this]()
		{
			AHudTestPawn& Pawn = World->SpawnPawn();
			World->Possess(&Pawn);
			World->AddToScreen(*Finder);
			World->Run(1.0f);

			Pawn.Weapons->DestroyComponent();
			Pawn.AddWeaponComponent();
			World->Run(QuarterSecond);
			TestTrue(TEXT("It goes by the new one"), GoesBy(Pawn.Weapons));
		});

		It("goes by nothing once the pawn loses its Weapon Component for good, and hears of that once", [this]()
		{
			AHudTestPawn& Pawn = World->SpawnPawn();
			World->Possess(&Pawn);
			World->AddToScreen(*Finder);
			World->Run(1.0f);
			const int32 TimesTold = Finder->Told.Num();

			Pawn.Weapons->DestroyComponent();
			World->Run(QuarterSecond);
			TestTrue(TEXT("There's none"), GoesBy(nullptr));
			TestEqual(TEXT("How often it was told"), Finder->Told.Num(), TimesTold + 1);

			World->Run(1.0f);
			TestEqual(TEXT("How often it was told a second later"), Finder->Told.Num(), TimesTold + 1);
		});

		It("goes by nothing once the player lets go of the pawn", [this]()
		{
			AHudTestPawn& Pawn = World->SpawnPawn();
			World->Possess(&Pawn);
			World->AddToScreen(*Finder);

			World->Possess(nullptr);
			TestTrue(TEXT("There's none"), GoesBy(nullptr));

			World->Run(1.0f);
			TestTrue(TEXT("There's still none a second later"), GoesBy(nullptr));
		});

		It("goes by nothing once the pawn is destroyed, and by the next pawn after that", [this]()
		{
			AHudTestPawn& Pawn = World->SpawnPawn();
			World->Possess(&Pawn);
			World->AddToScreen(*Finder);

			Pawn.Destroy();
			TestTrue(TEXT("There's none"), GoesBy(nullptr));
			World->Run(1.0f);
			TestTrue(TEXT("There's still none a second later"), GoesBy(nullptr));

			AHudTestPawn& NextPawn = World->SpawnPawn();
			World->Possess(&NextPawn);
			TestTrue(TEXT("It goes by the next pawn's"), GoesBy(NextPawn.Weapons));
		});

		It("hears of each change once, from the one it went by to the one it goes by now", [this]()
		{
			AHudTestPawn& FirstPawn = World->SpawnPawn();
			AHudTestPawn& SecondPawn = World->SpawnPawn();
			World->Possess(&FirstPawn);
			World->AddToScreen(*Finder);
			World->Run(1.0f);
			World->Possess(&SecondPawn);
			World->Run(1.0f);

			const UModularWeaponComponent* Before = nullptr;
			for (const UHudTestFinder::FChange& Change : Finder->Told)
			{
				TestTrue(TEXT("Each change starts from the one before"), Change.From.Get() == Before);
				Before = Change.To.Get();
			}
			TestEqual(TEXT("How often it changed to the first pawn's"), CountChangesTo(FirstPawn.Weapons), 1);
			TestEqual(TEXT("How often it changed to the second pawn's"), CountChangesTo(SecondPawn.Weapons), 1);
		});

		It("is told that there's no Weapon Component when it's made without one", [this]()
		{
			World->AddToScreen(*Finder);
			TestEqual(TEXT("How often it was told"), Finder->Told.Num(), 1);
			TestEqual(TEXT("How often it was told that there's none"), CountChangesTo(nullptr), 1);
		});
	});

	Describe("A widget that's removed", [this]()
	{
		It("goes by nothing any more, whoever the player takes over", [this]()
		{
			AHudTestPawn& Pawn = World->SpawnPawn();
			World->Possess(&Pawn);
			World->AddToScreen(*Finder);

			World->RemoveFromScreen(*Finder);
			TestTrue(TEXT("There's none"), GoesBy(nullptr));
			const int32 TimesTold = Finder->Told.Num();

			AHudTestPawn& NextPawn = World->SpawnPawn();
			World->Possess(&NextPawn);
			World->Run(1.0f);
			TestTrue(TEXT("There's still none"), GoesBy(nullptr));
			TestEqual(TEXT("How often it was told"), Finder->Told.Num(), TimesTold);
		});

		It("works again once it's added again", [this]()
		{
			AHudTestPawn& Pawn = World->SpawnPawn();
			World->Possess(&Pawn);
			World->AddToScreen(*Finder);
			World->RemoveFromScreen(*Finder);
			World->Run(1.0f);

			World->AddToScreen(*Finder);
			TestTrue(TEXT("It goes by the pawn's"), GoesBy(Pawn.Weapons));

			AHudTestPawn& NextPawn = World->SpawnPawn();
			World->Possess(&NextPawn);
			TestTrue(TEXT("It goes by the next pawn's"), GoesBy(NextPawn.Weapons));
		});

		It("goes by the new pawn when the player changed pawns before it's added again", [this]()
		{
			AHudTestPawn& Pawn = World->SpawnPawn();
			World->Possess(&Pawn);
			World->AddToScreen(*Finder);
			World->RemoveFromScreen(*Finder);

			AHudTestPawn& NextPawn = World->SpawnPawn();
			World->Possess(&NextPawn);
			World->AddToScreen(*Finder);
			TestTrue(TEXT("It goes by the next pawn's"), GoesBy(NextPawn.Weapons));
		});
	});

	Describe("A hit marker and an ammo counter", [this]()
	{
		It("no longer listen to the old pawn once the player takes over another one", [this]()
		{
			AHudTestPawn& FirstPawn = World->SpawnPawn();
			AHudTestPawn& SecondPawn = World->SpawnPawn();
			World->Possess(&FirstPawn);
			TestFalse(TEXT("Someone listens before there's a widget"), FirstPawn.Weapons->HasListeners());

			UHudTestHitMarker& HitMarker = World->MakeWidget<UHudTestHitMarker>();
			UHudTestAmmo& Ammo = World->MakeWidget<UHudTestAmmo>();
			Ammo.MakeText();
			World->AddToScreen(HitMarker);
			World->AddToScreen(Ammo);
			TestTrue(TEXT("They listen to the first pawn"), FirstPawn.Weapons->HasListeners());

			World->Possess(&SecondPawn);
			TestFalse(TEXT("They still listen to the first pawn"), FirstPawn.Weapons->HasListeners());
			TestTrue(TEXT("They listen to the second pawn"), SecondPawn.Weapons->HasListeners());
		});

		It("don't listen to anyone once they are removed", [this]()
		{
			AHudTestPawn& Pawn = World->SpawnPawn();
			World->Possess(&Pawn);

			UHudTestHitMarker& HitMarker = World->MakeWidget<UHudTestHitMarker>();
			World->AddToScreen(HitMarker);
			TestTrue(TEXT("The hit marker listens"), Pawn.Weapons->HasListeners());
			World->RemoveFromScreen(HitMarker);
			TestFalse(TEXT("The hit marker still listens"), Pawn.Weapons->HasListeners());

			UHudTestAmmo& Ammo = World->MakeWidget<UHudTestAmmo>();
			Ammo.MakeText();
			World->AddToScreen(Ammo);
			TestTrue(TEXT("The ammo counter listens"), Pawn.Weapons->HasListeners());
			World->RemoveFromScreen(Ammo);
			TestFalse(TEXT("The ammo counter still listens"), Pawn.Weapons->HasListeners());
		});

		It("hear of a hit once after they were removed and added again", [this]()
		{
			AHudTestPawn& Pawn = World->SpawnPawn();
			World->Possess(&Pawn);
			UModularWeapon* Rifle = Pawn.Weapons->EquipWeapon(World->MakeWeapon(TEXT("Rifle")));

			UHudTestHitMarker& HitMarker = World->MakeWidget<UHudTestHitMarker>();
			World->AddToScreen(HitMarker);
			World->RemoveFromScreen(HitMarker);
			World->AddToScreen(HitMarker);

			AHudTestTarget& Target = World->SpawnTarget();
			World->LandHit(Rifle, Target, Target.Chest);
			TestEqual(TEXT("How often On Hit Landed came"), HitMarker.Told.Num(), 1);
		});
	});

	Describe("Without a pawn", [this]()
	{
		It("a crosshair shows nothing", [this]()
		{
			UHudTestCrosshair& Crosshair = World->MakeWidget<UHudTestCrosshair>();
			Crosshair.MakeParts();
			World->AddToScreen(Crosshair);
			for (int32 Frame = 0; Frame < 25; ++Frame)
			{
				World->RunFrame();
				World->Paint();
			}
			TestFalse(TEXT("It's shown"), Crosshair.IsCrosshairShown());
			TestFalse(TEXT("A line can be seen"), CastChecked<UHudTestPart>(Crosshair.TopLine)->IsSeen());
			TestFalse(TEXT("The dot can be seen"), CastChecked<UHudTestPart>(Crosshair.Dot)->IsSeen());
		});

		It("a crosshair stops showing when the pawn that had a weapon out is destroyed", [this]()
		{
			AHudTestPawn& Pawn = World->SpawnPawn();
			World->Possess(&Pawn);
			Pawn.Weapons->EquipWeapon(World->MakeWeapon(TEXT("Rifle"), 2.0f));

			UHudTestCrosshair& Crosshair = World->MakeWidget<UHudTestCrosshair>();
			Crosshair.MakeParts();
			World->AddToScreen(Crosshair);
			for (int32 Frame = 0; Frame < 25; ++Frame)
			{
				World->RunFrame();
				World->Paint();
			}
			TestTrue(TEXT("A line can be seen before"), CastChecked<UHudTestPart>(Crosshair.TopLine)->IsSeen());

			Pawn.Destroy();
			for (int32 Frame = 0; Frame < 25; ++Frame)
			{
				World->RunFrame();
				World->Paint();
			}
			TestFalse(TEXT("It's shown"), Crosshair.IsCrosshairShown());
			TestFalse(TEXT("A line can be seen"), CastChecked<UHudTestPart>(Crosshair.TopLine)->IsSeen());
		});

		It("an ammo counter is hidden", [this]()
		{
			UHudTestAmmo& Ammo = World->MakeWidget<UHudTestAmmo>();
			Ammo.MakeText();
			World->AddToScreen(Ammo);
			World->Run(0.5f);
			TestFalse(TEXT("It's shown"), Ammo.IsVisible());
			TestEqual(TEXT("How often On Ammo Shown came"), Ammo.Told.Num(), 0);
		});

		It("an ammo counter hides when the pawn that had a gun out is destroyed", [this]()
		{
			AHudTestPawn& Pawn = World->SpawnPawn();
			World->Possess(&Pawn);
			Pawn.Weapons->EquipWeapon(World->MakeGun(TEXT("Handgun"), 8, HudTestTags::Ammo_Handgun));

			UHudTestAmmo& Ammo = World->MakeWidget<UHudTestAmmo>();
			Ammo.MakeText();
			World->AddToScreen(Ammo);
			World->RunFrame();
			TestTrue(TEXT("It's shown before"), Ammo.IsVisible());

			Pawn.Destroy();
			World->Run(0.5f);
			TestFalse(TEXT("It's shown"), Ammo.IsVisible());
		});
	});

	It("an ammo counter hides when the pawn loses its Weapon Component with a gun out", [this]()
	{
		AHudTestPawn& Pawn = World->SpawnPawn();
		World->Possess(&Pawn);
		Pawn.Weapons->EquipWeapon(World->MakeGun(TEXT("Handgun"), 8, HudTestTags::Ammo_Handgun));

		UHudTestAmmo& Ammo = World->MakeWidget<UHudTestAmmo>();
		Ammo.MakeText();
		World->AddToScreen(Ammo);
		World->RunFrame();
		TestTrue(TEXT("It's shown before"), Ammo.IsVisible());

		Pawn.Weapons->DestroyComponent();
		World->Run(QuarterSecond);
		TestFalse(TEXT("It's shown"), Ammo.IsVisible());
	});

	It("starts as something that never takes a click", [this]()
	{
		TestTrue(TEXT("The crosshair"), GetDefault<UModularCrosshairWidget>()->GetVisibility() == ESlateVisibility::HitTestInvisible);
		TestTrue(TEXT("The hit marker"), GetDefault<UModularHitMarkerWidget>()->GetVisibility() == ESlateVisibility::HitTestInvisible);
		TestTrue(TEXT("The ammo counter"), GetDefault<UModularWeaponAmmoWidget>()->GetVisibility() == ESlateVisibility::HitTestInvisible);
	});
}

#endif
