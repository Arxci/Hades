#include "HudTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "ModularWeapon.h"
#include "ModularWeaponDefinition.h"
#include "ModularWeaponsTags.h"
#include "ModularWeaponTypes.h"


BEGIN_DEFINE_SPEC(FModularAmmoWidgetSpec, "ModularWeapons.UI.Ammo", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	/** The pawn takes a weapon out, until it's ready. */
	UModularWeapon* TakeOut(const UModularWeaponDefinition* Weapon);

	/** The pawn takes a weapon out in place of the one it has out, until it's ready. */
	UModularWeapon* SwitchTo(const UModularWeaponDefinition* Weapon);

	/** The pawn puts away what it has out, until it's away. */
	void PutAway();

	/** One shot, until the next one could go off. Empty is the weapon that is out. */
	void Fire(UModularWeapon* Weapon = nullptr);

	void Reload();

	void TestReads(const FString& When, const FString& Text);
	void TestVisibility(const FString& When, ESlateVisibility Visibility);

	/** On Ammo Shown came so often until now. */
	void TestTimesTold(const FString& When, int32 Times);

	/** What On Ammo Shown told last. */
	void TestToldLast(const FString& When, const UModularWeapon* Weapon, int32 Loaded, int32 Size, int32 Spare);

	TUniquePtr<FHudTestWorld> World;

	/** Someone with 24 spare rounds for a handgun, 90 for a rifle, and 12 arrows. */
	AHudTestPawn* Pawn = nullptr;

	/** A gun with 8 rounds, one with 30, and a bow. */
	UModularWeaponDefinition* Handgun = nullptr;
	UModularWeaponDefinition* Rifle = nullptr;
	UModularWeaponDefinition* Bow = nullptr;

	UHudTestAmmo* Ammo = nullptr;

END_DEFINE_SPEC(FModularAmmoWidgetSpec)

namespace
{
	/** Gives a pawn the spare ammo these tests go by. */
	void GiveSpareAmmo(AHudTestPawn& NewPawn)
	{
		NewPawn.Weapons->bEndlessSpareAmmo = false;
		NewPawn.Weapons->SpareAmmo.Add(HudTestTags::Ammo_Handgun, 24);
		NewPawn.Weapons->SpareAmmo.Add(HudTestTags::Ammo_Rifle, 90);
		NewPawn.Weapons->SpareAmmo.Add(HudTestTags::Ammo_Arrow, 12);
	}
}

UModularWeapon* FModularAmmoWidgetSpec::TakeOut(const UModularWeaponDefinition* Weapon)
{
	UModularWeapon* Equipped = Pawn->Weapons->EquipWeapon(Weapon);
	World->Run(0.6f);
	return Equipped;
}

UModularWeapon* FModularAmmoWidgetSpec::SwitchTo(const UModularWeaponDefinition* Weapon)
{
	UModularWeapon* Equipped = Pawn->Weapons->EquipWeapon(Weapon);
	World->Run(1.2f);
	return Equipped;
}

void FModularAmmoWidgetSpec::PutAway()
{
	Pawn->Weapons->PutAwayWeapon();
	World->Run(0.6f);
}

void FModularAmmoWidgetSpec::Fire(UModularWeapon* Weapon)
{
	TestTrue(TEXT("It fires"), Pawn->Weapons->StartAction(ModularWeaponsTags::Weapon_Action_Attack, Weapon));
	Pawn->Weapons->StopAction(ModularWeaponsTags::Weapon_Action_Attack, Weapon);
	World->Run(0.4f);
}

void FModularAmmoWidgetSpec::Reload()
{
	TestTrue(TEXT("It reloads"), Pawn->Weapons->StartAction(ModularWeaponsTags::Weapon_Action_Reload));
	World->Run(0.6f);
}

void FModularAmmoWidgetSpec::TestReads(const FString& When, const FString& Text)
{
	TestEqual(FString::Printf(TEXT("%s: what the player reads"), *When), Ammo->Read(), Text);
}

void FModularAmmoWidgetSpec::TestVisibility(const FString& When, ESlateVisibility Visibility)
{
	TestEqual(FString::Printf(TEXT("%s: its visibility"), *When), UEnum::GetValueAsString(Ammo->GetVisibility()), UEnum::GetValueAsString(Visibility));
}

void FModularAmmoWidgetSpec::TestTimesTold(const FString& When, int32 Times)
{
	TestEqual(FString::Printf(TEXT("%s: how often On Ammo Shown came"), *When), Ammo->Told.Num(), Times);
}

void FModularAmmoWidgetSpec::TestToldLast(const FString& When, const UModularWeapon* Weapon, int32 Loaded, int32 Size, int32 Spare)
{
	if (TestTrue(FString::Printf(TEXT("%s: On Ammo Shown came"), *When), Ammo->Told.Num() > 0))
	{
		const UHudTestAmmo::FRounds& Last = Ammo->Told.Last();
		TestTrue(FString::Printf(TEXT("%s: it's about the right weapon"), *When), Last.Weapon.Get() == Weapon);
		TestEqual(FString::Printf(TEXT("%s: its rounds"), *When), Last.Loaded, Loaded);
		TestEqual(FString::Printf(TEXT("%s: its magazine's size"), *When), Last.Size, Size);
		TestEqual(FString::Printf(TEXT("%s: the spare rounds"), *When), Last.Spare, Spare);
	}
}

void FModularAmmoWidgetSpec::Define()
{
	BeforeEach([this]()
	{
		World = MakeUnique<FHudTestWorld>(*this);
		Handgun = World->MakeGun(TEXT("Handgun"), 8, HudTestTags::Ammo_Handgun);
		Rifle = World->MakeGun(TEXT("Rifle"), 30, HudTestTags::Ammo_Rifle);
		Bow = World->MakeBow(TEXT("Bow"), HudTestTags::Ammo_Arrow);
		Pawn = &World->SpawnPawn([](AHudTestPawn& NewPawn) { GiveSpareAmmo(NewPawn); });
		World->Possess(Pawn);

		Ammo = &World->MakeWidget<UHudTestAmmo>();
		Ammo->MakeText();
	});

	AfterEach([this]()
	{
		Ammo = nullptr;
		Pawn = nullptr;
		Handgun = Rifle = Bow = nullptr;
		World.Reset();
	});

	Describe("It says", [this]()
	{
		BeforeEach([this]()
		{
			World->AddToScreen(*Ammo);
		});

		It("how many rounds are loaded and how many are left, such as 8 and 24", [this]()
		{
			TakeOut(Handgun);
			TestReads(TEXT("With the handgun"), TEXT("8 / 24"));
		});

		It("one round less after a shot", [this]()
		{
			TakeOut(Handgun);
			Fire();
			TestReads(TEXT("After a shot"), TEXT("7 / 24"));
			Fire();
			TestReads(TEXT("After another one"), TEXT("6 / 24"));
		});

		It("a full magazine after a reload, and what that took from the spare rounds", [this]()
		{
			TakeOut(Handgun);
			Fire();
			Reload();
			TestReads(TEXT("After the reload"), TEXT("8 / 23"));
		});

		It("more spare rounds when some come", [this]()
		{
			TakeOut(Handgun);
			Pawn->Weapons->AddSpareAmmo(HudTestTags::Ammo_Handgun, 10);
			World->RunFrame();
			TestReads(TEXT("With 10 more"), TEXT("8 / 34"));
		});

		It("the numbers of another gun after a switch, and back", [this]()
		{
			UModularWeapon* First = TakeOut(Handgun);
			Fire();
			SwitchTo(Rifle);
			TestReads(TEXT("With the rifle"), TEXT("30 / 90"));

			Pawn->Weapons->SwitchToWeapon(First);
			World->Run(1.2f);
			TestReads(TEXT("With the handgun again"), TEXT("7 / 24"));
		});

		It("two zeros when nothing is left at all", [this]()
		{
			Pawn->Weapons->SpareAmmo.Empty();
			TakeOut(World->MakeGun(TEXT("FlareGun"), 1, HudTestTags::Ammo_Handgun));
			TestReads(TEXT("With its only round"), TEXT("1 / 0"));
			Fire();
			TestReads(TEXT("After its only shot"), TEXT("0 / 0"));
		});
	});

	It("says it at once for a gun that's out already", [this]()
	{
		TakeOut(Handgun);
		World->AddToScreen(*Ammo);
		TestReads(TEXT("As it's added"), TEXT("8 / 24"));
	});

	Describe("Ammo Format", [this]()
	{
		It("can leave out the spare rounds, such as in 7 of 8", [this]()
		{
			Ammo->AmmoFormat = INVTEXT("{Rounds} of {Size}");
			World->AddToScreen(*Ammo);
			TakeOut(Handgun);
			TestReads(TEXT("With a full magazine"), TEXT("8 of 8"));
			Fire();
			TestReads(TEXT("After a shot"), TEXT("7 of 8"));
		});

		It("can have all three in any order", [this]()
		{
			Ammo->AmmoFormat = INVTEXT("{Spare} + {Rounds} ({Size})");
			World->AddToScreen(*Ammo);
			TakeOut(Handgun);
			Fire();
			TestReads(TEXT("After a shot"), TEXT("24 + 7 (8)"));
		});
	});

	Describe("Spare ammo that never runs out", [this]()
	{
		BeforeEach([this]()
		{
			Pawn->Weapons->bEndlessSpareAmmo = true;
		});

		It("is the sign for endless", [this]()
		{
			World->AddToScreen(*Ammo);
			TakeOut(Handgun);
			TestReads(TEXT("With the handgun"), TEXT("8 / \u221E"));
		});

		It("is what Endless Text says", [this]()
		{
			Ammo->EndlessText = INVTEXT("lots");
			World->AddToScreen(*Ammo);
			TakeOut(Handgun);
			TestReads(TEXT("With the handgun"), TEXT("8 / lots"));
		});

		It("is still endless after a reload", [this]()
		{
			World->AddToScreen(*Ammo);
			TakeOut(Handgun);
			Fire();
			TestReads(TEXT("After a shot"), TEXT("7 / \u221E"));
			Reload();
			TestReads(TEXT("After the reload"), TEXT("8 / \u221E"));
		});
	});

	Describe("A weapon without a magazine", [this]()
	{
		It("only says what is left, such as 12 for a bow", [this]()
		{
			World->AddToScreen(*Ammo);
			TakeOut(Bow);
			TestReads(TEXT("With the bow"), TEXT("12"));
			Fire();
			TestReads(TEXT("After an arrow"), TEXT("11"));
			Pawn->Weapons->AddSpareAmmo(HudTestTags::Ammo_Arrow, 5);
			World->RunFrame();
			TestReads(TEXT("With 5 more"), TEXT("16"));
		});

		It("says it whatever Ammo Format is", [this]()
		{
			Ammo->AmmoFormat = INVTEXT("{Rounds} of {Size}");
			World->AddToScreen(*Ammo);
			TakeOut(Bow);
			TestReads(TEXT("With the bow"), TEXT("12"));
		});

		It("says Endless Text when it never runs out", [this]()
		{
			Pawn->Weapons->bEndlessSpareAmmo = true;
			World->AddToScreen(*Ammo);
			TakeOut(Bow);
			TestReads(TEXT("With the bow"), TEXT("\u221E"));
		});
	});

	Describe("It's hidden", [this]()
	{
		BeforeEach([this]()
		{
			World->AddToScreen(*Ammo);
		});

		It("with empty hands, from the start and once a gun is away", [this]()
		{
			World->RunFrame();
			TestVisibility(TEXT("From the start"), ESlateVisibility::Collapsed);

			TakeOut(Handgun);
			TestVisibility(TEXT("With the handgun"), ESlateVisibility::HitTestInvisible);

			PutAway();
			TestVisibility(TEXT("Once it's away"), ESlateVisibility::Collapsed);
		});

		It("when the gun is taken away from the pawn", [this]()
		{
			UModularWeapon* Weapon = TakeOut(Handgun);
			Pawn->Weapons->UnequipWeapon(Weapon);
			World->RunFrame();
			TestVisibility(TEXT("Without it"), ESlateVisibility::Collapsed);
		});

		It("for a weapon that uses no ammo, such as a sword", [this]()
		{
			TakeOut(World->MakeWeapon(TEXT("Sword")));
			TestVisibility(TEXT("With the sword"), ESlateVisibility::Collapsed);

			SwitchTo(Handgun);
			TestVisibility(TEXT("With the handgun"), ESlateVisibility::HitTestInvisible);
			TestReads(TEXT("With the handgun"), TEXT("8 / 24"));

			SwitchTo(World->MakeWeapon(TEXT("Knife")));
			TestVisibility(TEXT("With the knife"), ESlateVisibility::Collapsed);
		});
	});

	Describe("Set Visibility", [this]()
	{
		It("called before it's on the screen applies once there are rounds to show", [this]()
		{
			Ammo->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
			World->AddToScreen(*Ammo);
			World->RunFrame();
			TestVisibility(TEXT("With empty hands"), ESlateVisibility::Collapsed);

			TakeOut(Handgun);
			TestVisibility(TEXT("With the handgun"), ESlateVisibility::SelfHitTestInvisible);
		});

		It("called while there are rounds to show comes back after it was hidden", [this]()
		{
			World->AddToScreen(*Ammo);
			UModularWeapon* Weapon = TakeOut(Handgun);
			Ammo->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
			TestVisibility(TEXT("At once"), ESlateVisibility::SelfHitTestInvisible);

			PutAway();
			TestVisibility(TEXT("Once the handgun is away"), ESlateVisibility::Collapsed);

			Pawn->Weapons->SwitchToWeapon(Weapon);
			World->Run(0.6f);
			TestVisibility(TEXT("With the handgun again"), ESlateVisibility::SelfHitTestInvisible);
		});

		It("with Hidden hides it, and it stays so through a switch", [this]()
		{
			World->AddToScreen(*Ammo);
			TakeOut(Handgun);
			Ammo->SetVisibility(ESlateVisibility::Hidden);
			TestVisibility(TEXT("At once"), ESlateVisibility::Hidden);

			Pawn->Weapons->EquipWeapon(Rifle);
			int32 FramesShown = 0;
			for (int32 Frame = 0; Frame < 60; ++Frame)
			{
				World->RunFrame();
				FramesShown += Ammo->IsVisible() ? 1 : 0;
			}
			TestEqual(TEXT("Frames in which it was shown"), FramesShown, 0);
			TestVisibility(TEXT("With the rifle"), ESlateVisibility::Hidden);
		});

		It("shows it again after Hidden, with the numbers by then", [this]()
		{
			World->AddToScreen(*Ammo);
			TakeOut(Handgun);
			Ammo->SetVisibility(ESlateVisibility::Hidden);
			Fire();
			SwitchTo(Rifle);
			Fire();

			Ammo->SetVisibility(ESlateVisibility::HitTestInvisible);
			World->RunFrame();
			TestReads(TEXT("Shown again"), TEXT("29 / 90"));
		});

		It("called while it's hidden anyway applies once there are rounds to show, and not before", [this]()
		{
			World->AddToScreen(*Ammo);
			World->RunFrame();
			Ammo->SetVisibility(ESlateVisibility::Visible);
			TestVisibility(TEXT("At once"), ESlateVisibility::Collapsed);
			World->Run(0.5f);
			TestVisibility(TEXT("Half a second later"), ESlateVisibility::Collapsed);

			TakeOut(Handgun);
			TestVisibility(TEXT("With the handgun"), ESlateVisibility::Visible);
		});

		It("with Hidden while it's hidden anyway keeps it hidden when there are rounds to show", [this]()
		{
			World->AddToScreen(*Ammo);
			World->RunFrame();
			Ammo->SetVisibility(ESlateVisibility::Hidden);
			TakeOut(Handgun);
			TestVisibility(TEXT("With the handgun"), ESlateVisibility::Hidden);
		});
	});

	Describe("On Ammo Shown", [this]()
	{
		It("comes as it first shows, with the weapon and its numbers", [this]()
		{
			World->AddToScreen(*Ammo);
			UModularWeapon* Weapon = TakeOut(Handgun);
			TestTimesTold(TEXT("With the handgun"), 1);
			TestToldLast(TEXT("With the handgun"), Weapon, 8, 8, 24);
		});

		It("comes at once for a gun that's out already", [this]()
		{
			UModularWeapon* Weapon = TakeOut(Handgun);
			World->AddToScreen(*Ammo);
			TestTimesTold(TEXT("As it's added"), 1);
			TestToldLast(TEXT("As it's added"), Weapon, 8, 8, 24);

			World->Run(0.5f);
			TestTimesTold(TEXT("Half a second later"), 1);
		});

		It("comes again when a number changes, and only then", [this]()
		{
			World->AddToScreen(*Ammo);
			UModularWeapon* Weapon = TakeOut(Handgun);
			World->Run(0.5f);
			TestTimesTold(TEXT("While nothing happens"), 1);

			Fire();
			TestTimesTold(TEXT("After a shot"), 2);
			TestToldLast(TEXT("After a shot"), Weapon, 7, 8, 24);

			Pawn->Weapons->AddSpareAmmo(HudTestTags::Ammo_Handgun, 10);
			World->Run(0.5f);
			TestTimesTold(TEXT("With 10 more"), 3);
			TestToldLast(TEXT("With 10 more"), Weapon, 7, 8, 34);

			Reload();
			TestToldLast(TEXT("After the reload"), Weapon, 8, 8, 33);

			// A reload changes two numbers, so whether it's told of once or twice is open. Telling the same twice isn't.
			for (int32 Index = 1; Index < Ammo->Told.Num(); ++Index)
			{
				const UHudTestAmmo::FRounds& Before = Ammo->Told[Index - 1];
				const UHudTestAmmo::FRounds& Now = Ammo->Told[Index];
				TestFalse(FString::Printf(TEXT("On Ammo Shown %d told the same as the one before"), Index + 1),
					Now.Weapon == Before.Weapon && Now.Loaded == Before.Loaded && Now.Size == Before.Size && Now.Spare == Before.Spare);
			}
		});

		It("comes again for another weapon with the same numbers", [this]()
		{
			World->AddToScreen(*Ammo);
			TakeOut(Handgun);
			UModularWeapon* Other = SwitchTo(World->MakeGun(TEXT("OtherHandgun"), 8, HudTestTags::Ammo_Handgun));
			TestTimesTold(TEXT("With the other one"), 2);
			TestToldLast(TEXT("With the other one"), Other, 8, 8, 24);
		});

		It("says -1 for spare rounds that never run out", [this]()
		{
			Pawn->Weapons->bEndlessSpareAmmo = true;
			World->AddToScreen(*Ammo);
			UModularWeapon* Weapon = TakeOut(Handgun);
			TestToldLast(TEXT("With the handgun"), Weapon, 8, 8, -1);
		});

		It("comes for a weapon without a magazine too", [this]()
		{
			World->AddToScreen(*Ammo);
			UModularWeapon* Weapon = TakeOut(Bow);
			TestTimesTold(TEXT("With the bow"), 1);
			TestToldLast(TEXT("With the bow"), Weapon, 0, 0, 12);
			Fire();
			TestTimesTold(TEXT("After an arrow"), 2);
			TestToldLast(TEXT("After an arrow"), Weapon, 0, 0, 11);
		});

		It("doesn't come for the gun in the other hand", [this]()
		{
			// Two that start out are both out at once, one in each hand. The first one is the one shown.
			Pawn = &World->SpawnPawn([this](AHudTestPawn& NewPawn)
			{
				GiveSpareAmmo(NewPawn);
				NewPawn.Weapons->StartingWeapons.AddDefaulted_GetRef().Weapon = Handgun;
				NewPawn.Weapons->StartingWeapons.AddDefaulted_GetRef().Weapon = Rifle;
			});
			World->Possess(Pawn);
			World->Run(0.6f);
			World->AddToScreen(*Ammo);

			UModularWeapon* Shown = Pawn->Weapons->GetDrawnWeapon();
			const TArray<UModularWeapon*> Both = Pawn->Weapons->GetWeapons();
			if (TestEqual(TEXT("How many weapons the pawn has"), Both.Num(), 2) && TestTrue(TEXT("The handgun is the one shown"), Shown == Both[0]))
			{
				TestReads(TEXT("With both"), TEXT("8 / 24"));
				TestTimesTold(TEXT("With both"), 1);

				Fire(Both[1]);
				TestEqual(TEXT("What the rifle has left"), Pawn->Weapons->GetRounds(Both[1]), 29);
				TestReads(TEXT("After a shot of the rifle"), TEXT("8 / 24"));
				TestTimesTold(TEXT("After a shot of the rifle"), 1);

				Fire(Both[0]);
				TestReads(TEXT("After a shot of the handgun"), TEXT("7 / 24"));
				TestTimesTold(TEXT("After a shot of the handgun"), 2);
			}
		});

		It("doesn't come for spare rounds of another gun", [this]()
		{
			World->AddToScreen(*Ammo);
			TakeOut(Handgun);
			Pawn->Weapons->AddSpareAmmo(HudTestTags::Ammo_Rifle, 10);
			World->Run(0.5f);
			TestTimesTold(TEXT("With more for the rifle"), 1);
			TestReads(TEXT("With more for the rifle"), TEXT("8 / 24"));
		});

		It("doesn't come with empty hands or for a weapon that uses no ammo", [this]()
		{
			World->AddToScreen(*Ammo);
			World->Run(0.5f);
			TestTimesTold(TEXT("With empty hands"), 0);
			TakeOut(World->MakeWeapon(TEXT("Sword")));
			TestTimesTold(TEXT("With a sword"), 0);
		});
	});

	Describe("Removed and added again", [this]()
	{
		It("it says what is loaded by then, and goes on from there", [this]()
		{
			TakeOut(Handgun);
			World->AddToScreen(*Ammo);
			World->RemoveFromScreen(*Ammo);
			Fire();

			World->AddToScreen(*Ammo);
			TestReads(TEXT("Added again"), TEXT("7 / 24"));
			Fire();
			TestReads(TEXT("After a shot"), TEXT("6 / 24"));
		});

		It("it shows another gun that came out meanwhile", [this]()
		{
			TakeOut(Handgun);
			World->AddToScreen(*Ammo);
			World->RemoveFromScreen(*Ammo);
			SwitchTo(Rifle);

			World->AddToScreen(*Ammo);
			TestReads(TEXT("Added again"), TEXT("30 / 90"));
		});

		It("it's hidden when the hands are empty by then, and comes back with the next gun", [this]()
		{
			TakeOut(Handgun);
			World->AddToScreen(*Ammo);
			World->RemoveFromScreen(*Ammo);
			PutAway();

			World->AddToScreen(*Ammo);
			World->RunFrame();
			TestVisibility(TEXT("Added again"), ESlateVisibility::Collapsed);

			TakeOut(Rifle);
			TestVisibility(TEXT("With the rifle"), ESlateVisibility::HitTestInvisible);
			TestReads(TEXT("With the rifle"), TEXT("30 / 90"));
		});

		It("it shows when it was hidden before and a gun is out by then", [this]()
		{
			World->AddToScreen(*Ammo);
			World->RunFrame();
			World->RemoveFromScreen(*Ammo);
			TakeOut(Handgun);

			World->AddToScreen(*Ammo);
			World->RunFrame();
			TestVisibility(TEXT("Added again"), ESlateVisibility::HitTestInvisible);
			TestReads(TEXT("Added again"), TEXT("8 / 24"));
		});

		It("it's still hidden when the game hid it", [this]()
		{
			TakeOut(Handgun);
			World->AddToScreen(*Ammo);
			Ammo->SetVisibility(ESlateVisibility::Hidden);
			World->RemoveFromScreen(*Ammo);

			World->AddToScreen(*Ammo);
			World->RunFrame();
			TestVisibility(TEXT("Added again"), ESlateVisibility::Hidden);
		});
	});
}

#endif
