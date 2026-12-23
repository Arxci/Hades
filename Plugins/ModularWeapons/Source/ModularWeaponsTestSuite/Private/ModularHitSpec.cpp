#include "ModularDamageLibrary.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
#include "Components/PrimitiveComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "GameplayEffectComponents/AssetTagsGameplayEffectComponent.h"
#include "Misc/AutomationTest.h"

#include "ModularDamageSet.h"
#include "ModularDamageTestTypes.h"
#include "ModularDamageTestWorld.h"

BEGIN_DEFINE_SPEC(FModularHitSpec, "ModularDamage.Hits", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	/** Hits someone with the Blueprint node, with only its first pins connected. */
	bool HitWithNode(AActor& Target, const TArray<FModularHitEffect>& HitEffects, AActor& Causer)
	{
		return UModularDamageLibrary::ApplyHitToTarget(&Target, HitEffects, &Causer, nullptr, FHitResult(), FGameplayTagContainer());
	}

	TUniquePtr<FModularDamageTestWorld> World;
END_DEFINE_SPEC(FModularHitSpec)

void FModularHitSpec::Define()
{
	BeforeEach([this]()
	{
		World = MakeUnique<FModularDamageTestWorld>(*this);
	});

	AfterEach([this]()
	{
		World.Reset();
	});

	Describe("A trap", [this]()
	{
		It("hurts whoever walks into it, and knows where it touched them", [this]()
		{
			AActor& Hero = World->AddCharacter(FVector(-300.0, 0.0, 0.0));
			const UModularTestHitReceiver& Receiver = World->AddReceiver(Hero);
			const TSharedRef<TArray<FGameplayEffectSpec>> Effects = World->RecordEffects(Hero);
			AModularTestTrap& Trap = World->AddActor<AModularTestTrap>();
			Trap.HitEffects = { World->MakeHitEffect(20.0f) };

			Hero.SetActorLocation(FVector::ZeroVector, true);
			TestEqual(TEXT("What the hero got"), World->GetSum(Hero), 20.0f, 0.001f);

			if (TestEqual(TEXT("Effects"), Effects->Num(), 1))
			{
				const FGameplayEffectContextHandle& Context = (*Effects)[0].GetContext();
				TestTrue(TEXT("The trap gets the credit"), Context.GetInstigator() == &Trap);
				const FHitResult* HitResult = Context.GetHitResult();
				if (TestNotNull(TEXT("The place"), HitResult))
				{
					TestEqual(TEXT("The place, at the trap's edge"), HitResult->ImpactPoint.X, -50.0, 1.0);
					TestTrue(TEXT("Unreal's cues use the place"), HitResult->bBlockingHit);
				}
			}
			if (TestEqual(TEXT("Hits"), Receiver.Received.Num(), 1))
			{
				TestTrue(TEXT("It landed on the hero, not on the trap"), Receiver.Received[0].HitResult.GetActor() == &Hero);
			}
		});

		It("gives no place for someone who appears in it, so cues play at them", [this]()
		{
			AActor& Hero = World->AddCharacter(FVector(-300.0, 0.0, 0.0));
			const TSharedRef<TArray<FGameplayEffectSpec>> Effects = World->RecordEffects(Hero);
			AModularTestTrap& Trap = World->AddActor<AModularTestTrap>();
			Trap.HitEffects = { World->MakeHitEffect(20.0f) };

			Hero.SetActorLocation(FVector::ZeroVector, false);
			if (TestEqual(TEXT("Effects"), Effects->Num(), 1))
			{
				TestNull(TEXT("The place"), (*Effects)[0].GetContext().GetHitResult());
			}
		});
	});

	Describe("A target", [this]()
	{
		It("needs an ability system or a Hit Receiver", [this]()
		{
			AActor& User = World->AddCharacter();
			AActor& Wall = World->AddActor();
			World->AddBox(Wall, FVector::ZeroVector, FVector(50.0));
			TestFalse(TEXT("A wall"), HitWithNode(Wall, { World->MakeHitEffect(20.0f) }, User));

			World->AddReceiver(Wall);
			TestTrue(TEXT("A wall with a Hit Receiver"), HitWithNode(Wall, { World->MakeHitEffect(20.0f) }, User));
		});

		It("has to be there", [this]()
		{
			AActor& User = World->AddCharacter();
			TestFalse(TEXT("No one"), UModularDamageLibrary::ApplyHitToTarget(nullptr, { World->MakeHitEffect(20.0f) }, &User, nullptr, FHitResult(), FGameplayTagContainer()));

			AActor& Gone = World->AddCharacter();
			const UModularTestHitReceiver& Receiver = World->AddReceiver(Gone);
			Gone.Destroy();
			TestFalse(TEXT("Someone who was destroyed"), HitWithNode(Gone, { World->MakeHitEffect(20.0f) }, User));
			TestEqual(TEXT("Hits"), Receiver.Received.Num(), 0);
			TestEqual(TEXT("A preview for someone who was destroyed"),
				UModularDamageLibrary::PreviewHitAmount(&Gone, World->MakeHitEffect(20.0f), &User, nullptr, FHitResult(), FGameplayTagContainer()), 0.0f);
		});

		It("can have its ability system on its player state, and so can the user", [this]()
		{
			AModularTestPlayer& User = World->AddPlayer();
			AModularTestPlayer& Target = World->AddPlayer();
			World->AddMultiplier(User, UModularDamageSet::GetDamageDealtAttribute(), 2.0f);
			World->AddMultiplier(Target, UModularDamageSet::GetDamageTakenAttribute(), 0.25f);
			World->TestAmount(TEXT("20, x 2 x 0.25"), 10.0f, Target, World->MakeHitEffect(20.0f), World->MakeSource(User));
		});
	});

	Describe("Who", [this]()
	{
		It("takes in whom each setting says, with teams", [this]()
		{
			AModularTestTeamActor& User = World->AddCharacter<AModularTestTeamActor>();
			AModularTestTeamActor& Friend = World->AddCharacter<AModularTestTeamActor>();
			AModularTestTeamActor& Enemy = World->AddCharacter<AModularTestTeamActor>();
			AActor& Loner = World->AddCharacter();
			User.SetGenericTeamId(FGenericTeamId(1));
			Friend.SetGenericTeamId(FGenericTeamId(1));
			Enemy.SetGenericTeamId(FGenericTeamId(2));

			struct FRow
			{
				EModularHitWho Who;
				bool bUser;
				bool bFriend;
				bool bEnemy;
				bool bLoner;
			};
			const TArray<FRow> Rows = {
				{ EModularHitWho::Anyone, true, true, true, true },
				{ EModularHitWho::AnyoneButUser, false, true, true, true },
				{ EModularHitWho::Enemies, false, false, true, true },
				{ EModularHitWho::Friends, true, true, false, false },
				{ EModularHitWho::User, true, false, false, false }
			};
			for (const FRow& Row : Rows)
			{
				FModularHitEffect HitEffect = World->MakeHitEffect(1.0f);
				HitEffect.Who = Row.Who;
				const FString Who = UEnum::GetValueAsString(Row.Who);
				TestEqual(Who + TEXT(" for the user"), HitWithNode(User, { HitEffect }, User), Row.bUser);
				TestEqual(Who + TEXT(" for a friend"), HitWithNode(Friend, { HitEffect }, User), Row.bFriend);
				TestEqual(Who + TEXT(" for an enemy"), HitWithNode(Enemy, { HitEffect }, User), Row.bEnemy);
				TestEqual(Who + TEXT(" for someone without a team"), HitWithNode(Loner, { HitEffect }, User), Row.bLoner);
			}
		});

		It("takes everyone but the user for an enemy, without teams", [this]()
		{
			AActor& User = World->AddCharacter();
			AActor& Other = World->AddCharacter();

			struct FRow
			{
				EModularHitWho Who;
				bool bUser;
				bool bOther;
			};
			const TArray<FRow> Rows = {
				{ EModularHitWho::Anyone, true, true },
				{ EModularHitWho::AnyoneButUser, false, true },
				{ EModularHitWho::Enemies, false, true },
				{ EModularHitWho::Friends, true, false },
				{ EModularHitWho::User, true, false }
			};
			for (const FRow& Row : Rows)
			{
				FModularHitEffect HitEffect = World->MakeHitEffect(1.0f);
				HitEffect.Who = Row.Who;
				const FString Who = UEnum::GetValueAsString(Row.Who);
				TestEqual(Who + TEXT(" for the user"), HitWithNode(User, { HitEffect }, User), Row.bUser);
				TestEqual(Who + TEXT(" for someone else"), HitWithNode(Other, { HitEffect }, User), Row.bOther);
			}
		});

		It("finds the team of an AI's pawn on its controller", [this]()
		{
			AModularTestTeamActor& Hero = World->AddCharacter<AModularTestTeamActor>();
			Hero.SetGenericTeamId(FGenericTeamId(1));
			APawn& Ally = World->AddCharacter<APawn>();
			World->AddController(Ally, 1);
			APawn& Enemy = World->AddCharacter<APawn>();
			World->AddController(Enemy, 2);

			FModularHitEffect Healing = World->MakeHitEffect(1.0f);
			Healing.Who = EModularHitWho::Friends;
			TestTrue(TEXT("The hero heals an ally"), HitWithNode(Ally, { Healing }, Hero));
			TestTrue(TEXT("An ally heals the hero"), HitWithNode(Hero, { Healing }, Ally));
			TestFalse(TEXT("The hero heals an enemy"), HitWithNode(Enemy, { Healing }, Hero));

			FModularHitEffect Damage = World->MakeHitEffect(1.0f);
			Damage.Who = EModularHitWho::Enemies;
			TestFalse(TEXT("The hero hurts an ally"), HitWithNode(Ally, { Damage }, Hero));
			TestTrue(TEXT("The hero hurts an enemy"), HitWithNode(Enemy, { Damage }, Hero));
		});

		It("takes a player state or a controller for its pawn, as abilities and Unreal's own damage name those", [this]()
		{
			AModularTestPlayer& Hero = World->AddPlayer();
			World->AddController(Hero, 1);
			AModularTestTeamActor& Friend = World->AddCharacter<AModularTestTeamActor>();
			Friend.SetGenericTeamId(FGenericTeamId(1));
			AActor& Grenade = World->AddActor();

			FModularHitEffect HitEffect = World->MakeHitEffect(1.0f);
			for (AActor* User : TArray<AActor*>{ Hero.GetPlayerState(), Hero.GetController() })
			{
				const auto HitWithGrenade = [&Grenade, &HitEffect, User](AActor& Target)
				{
					return UModularDamageLibrary::ApplyHitToTarget(&Target, { HitEffect }, &Grenade, User, FHitResult(), FGameplayTagContainer());
				};
				HitEffect.Who = EModularHitWho::Enemies;
				TestFalse(User->GetClass()->GetName() + TEXT(" as the user hurts a friend"), HitWithGrenade(Friend));
				HitEffect.Who = EModularHitWho::AnyoneButUser;
				TestFalse(User->GetClass()->GetName() + TEXT(" as the user hurts their own pawn"), HitWithGrenade(Hero));
				TestTrue(User->GetClass()->GetName() + TEXT(" as the user hurts someone else"), HitWithGrenade(Friend));
			}
		});
	});

	Describe("Which hit effects work", [this]()
	{
		It("goes by the target's own tags, one by one", [this]()
		{
			AActor& User = World->AddCharacter();
			AActor& Living = World->AddCharacter();
			AActor& Undead = World->AddCharacter();
			World->GetAbilitySystem(Undead).AddLooseGameplayTag(ModularDamageTestTags::Character_Undead);

			FModularHitEffect Holy = World->MakeHitEffect(5.0f);
			Holy.TargetRequirements.RequireTags.AddTag(ModularDamageTestTags::Character_Undead);
			TestTrue(TEXT("A blade with holy damage, on someone living"), HitWithNode(Living, { World->MakeHitEffect(20.0f), Holy }, User));
			TestTrue(TEXT("A blade with holy damage, on the undead"), HitWithNode(Undead, { World->MakeHitEffect(20.0f), Holy }, User));
			TestEqual(TEXT("What someone living got"), World->GetSum(Living), 20.0f, 0.001f);
			TestEqual(TEXT("What the undead got"), World->GetSum(Undead), 25.0f, 0.001f);
			TestFalse(TEXT("Only holy damage, on someone living"), HitWithNode(Living, { Holy }, User));
			TestEqual(TEXT("A preview of holy damage, on someone living"),
				UModularDamageLibrary::PreviewHitAmount(&Living, Holy, &User, nullptr, FHitResult(), FGameplayTagContainer()), 0.0f);
		});

		It("goes by the tags of something without an ability system too, when it keeps some", [this]()
		{
			AActor& User = World->AddCharacter();
			AModularTestTaggedActor& Grave = World->AddActor<AModularTestTaggedActor>();
			World->AddReceiver(Grave);
			FModularHitEffect Holy = World->MakeHitEffect(5.0f);
			Holy.TargetRequirements.RequireTags.AddTag(ModularDamageTestTags::Character_Undead);

			TestFalse(TEXT("Holy damage, on a grave without tags"), HitWithNode(Grave, { Holy }, User));
			Grave.OwnTags.AddTag(ModularDamageTestTags::Character_Undead);
			TestTrue(TEXT("Holy damage, on a grave of the undead"), HitWithNode(Grave, { Holy }, User));
		});

		It("rolls Chance once for a target, so all rays of a shot work or none do", [this]()
		{
			AActor& User = World->AddCharacter();
			AActor& Target = World->AddCharacter();
			TArray<FHitResult> Rays;
			Rays.Init(World->MakeRay(*CastChecked<UPrimitiveComponent>(Target.GetRootComponent())), 8);
			FModularHitEffect HitEffect = World->MakeHitEffect(1.0f);
			HitEffect.Chance = 0.5f;

			int32 WithAll = 0;
			int32 WithNone = 0;
			for (int32 Shot = 0; Shot < 60; ++Shot)
			{
				const float SumBefore = World->GetSum(Target);
				FModularHit Hit;
				UModularDamageLibrary::ApplyHit(World->MakeSource(User), { HitEffect }, &Target, Rays, Hit);
				const float Got = World->GetSum(Target) - SumBefore;
				WithAll += FMath::IsNearlyEqual(Got, 8.0f, 0.01f) ? 1 : 0;
				WithNone += FMath::IsNearlyZero(Got, 0.01f) ? 1 : 0;
			}
			TestEqual(TEXT("Shots where all rays worked, or none"), WithAll + WithNone, 60);
			TestTrue(TEXT("Some worked"), WithAll > 0);
			TestTrue(TEXT("Some didn't"), WithNone > 0);

			HitEffect.Chance = 0.0f;
			TestEqual(TEXT("A preview, which leaves out Chance"), UModularDamageLibrary::PreviewHitAmount(&Target, HitEffect, &User, nullptr, FHitResult(), FGameplayTagContainer()), 1.0f, 0.001f);
		});
	});

	Describe("Rays", [this]()
	{
		It("make one hit, and each counts its own distance and hit zone", [this]()
		{
			AActor& User = World->AddCharacter();
			AActor& Target = World->AddCharacter();
			UPrimitiveComponent& Body = *CastChecked<UPrimitiveComponent>(Target.GetRootComponent());
			UPrimitiveComponent& Head = World->AddBox(Target, FVector(0.0, 0.0, 110.0), FVector(20.0), TEXT("BlockAllDynamic"), TEXT("Head"));
			const UModularTestHitReceiver& Receiver = World->AddReceiver(Target, { World->MakeZone(ModularDamageTestTags::Zone_Head, 2.0f, {}, { TEXT("Head") }) });

			FModularHitEffect HitEffect = World->MakeHitEffect(10.0f);
			HitEffect.ByDistance = World->MakeFading();
			const TArray<FHitResult> Rays = {
				World->MakeRay(Body), World->MakeRay(Body), World->MakeRay(Body),
				World->MakeRay(Body, 500.0f), World->MakeRay(Body, 500.0f), World->MakeRay(Body, 500.0f),
				World->MakeRay(Head), World->MakeRay(Head)
			};
			World->TestAmount(TEXT("Three rays at 10, three at 5 from afar, and two at 20 in the head"), 85.0f, Target, HitEffect, World->MakeSource(User), Rays);

			if (TestEqual(TEXT("Hits"), Receiver.Received.Num(), 1))
			{
				TestTrue(TEXT("It landed where the rays did the most"), Receiver.Received[0].Zone == ModularDamageTestTags::Zone_Head);
				TestTrue(TEXT("It has the place of such a ray"), Receiver.Received[0].HitResult.GetComponent() == &Head);
				TestEqual(TEXT("It tells how much that place counted"), Receiver.Received[0].ZoneMultiplier, 2.0f);
			}
		});

		It("make a hit that tells how much its hit zone counted", [this]()
		{
			AActor& User = World->AddCharacter();
			AActor& Target = World->AddCharacter();
			UPrimitiveComponent& Body = *CastChecked<UPrimitiveComponent>(Target.GetRootComponent());
			UPrimitiveComponent& Head = World->AddBox(Target, FVector(0.0, 0.0, 110.0), FVector(20.0), TEXT("BlockAllDynamic"), TEXT("Head"));
			World->AddReceiver(Target, { World->MakeZone(ModularDamageTestTags::Zone_Head, 2.0f, {}, { TEXT("Head") }) });

			const FModularHitEffect InZones = World->MakeHitEffect(10.0f);
			FModularHitEffect NoZones = InZones;
			NoZones.bUseHitZones = false;
			FModularHitEffect NeverWorks = InZones;
			NeverWorks.Chance = 0.0f;

			const auto Land = [this, &User, &Target](const TArray<FModularHitEffect>& HitEffects, UPrimitiveComponent& Place)
			{
				FModularHit Hit;
				TestTrue(TEXT("It landed"), UModularDamageLibrary::ApplyHit(World->MakeSource(User), HitEffects, &Target, { World->MakeRay(Place) }, Hit));
				return Hit.ZoneMultiplier;
			};
			TestEqual(TEXT("In the head"), Land({ InZones }, Head), 2.0f);
			TestEqual(TEXT("In the body"), Land({ InZones }, Body), 1.0f);
			TestEqual(TEXT("In the head, with Use Hit Zones off"), Land({ NoZones }, Head), 1.0f);
			TestEqual(TEXT("In the head, with it on for one of two"), Land({ NoZones, InZones }, Head), 2.0f);
			TestEqual(TEXT("In the head, with it on only for one that doesn't work this time"), Land({ NoZones, NeverWorks }, Head), 1.0f);
		});
	});

	Describe("Bonuses and resistances", [this]()
	{
		It("halve fire for a fire resistance, and nothing else", [this]()
		{
			AActor& User = World->AddCharacter();
			AActor& Target = World->AddCharacter();
			World->AddMultiplier(Target, UModularDamageSet::GetDamageTakenAttribute(), 0.5f, ModularDamageTestTags::Kind_Fire);

			const FModularHitSource Source = World->MakeSource(User);
			World->TestAmount(TEXT("20 fire"), 10.0f, Target, World->MakeHitEffect(20.0f, ModularDamageTestTags::Kind_Fire), Source);
			World->TestAmount(TEXT("20 of a kind of fire"), 10.0f, Target, World->MakeHitEffect(20.0f, ModularDamageTestTags::Kind_Fire_Magic), Source);
			World->TestAmount(TEXT("20 by a blade"), 20.0f, Target, World->MakeHitEffect(20.0f, ModularDamageTestTags::Kind_Cut), Source);
			World->TestAmount(TEXT("20 of no kind"), 20.0f, Target, World->MakeHitEffect(20.0f), Source);

			const float SumBefore = World->GetSum(Target);
			HitWithNode(Target, { World->MakeHitEffect(20.0f, ModularDamageTestTags::Kind_Fire), World->MakeHitEffect(20.0f, ModularDamageTestTags::Kind_Cut) }, User);
			TestEqual(TEXT("A burning blade, 20 fire and 20 cut"), World->GetSum(Target) - SumBefore, 30.0f, 0.001f);
		});

		It("count the asset tags an effect has on its own as kinds too", [this]()
		{
			FInheritedTagContainer AssetTags;
			AssetTags.Added.AddTag(ModularDamageTestTags::Kind_Fire);
			GetMutableDefault<UModularTestEffect_OwnKind>()->FindOrAddComponent<UAssetTagsGameplayEffectComponent>().SetAndApplyAssetTagChanges(AssetTags);

			AActor& User = World->AddCharacter();
			AActor& Target = World->AddCharacter();
			World->AddMultiplier(Target, UModularDamageSet::GetDamageTakenAttribute(), 0.5f, ModularDamageTestTags::Kind_Fire);
			const UModularTestHitReceiver& Receiver = World->AddReceiver(Target);
			World->TestAmount(TEXT("20 by an effect that is fire"), 10.0f, Target, World->MakeHitEffect(20.0f, FGameplayTag(), UModularTestEffect_OwnKind::StaticClass()), World->MakeSource(User));
			if (TestEqual(TEXT("Hits"), Receiver.Received.Num(), 1))
			{
				TestTrue(TEXT("The target hears that it's fire"), UModularDamageLibrary::HitHasKind(Receiver.Received[0], ModularDamageTestTags::Kind_Fire));
			}
		});

		It("count a bonus on handguns for a handgun, and for no other weapon", [this]()
		{
			AActor& User = World->AddCharacter();
			AActor& Target = World->AddCharacter();
			World->AddMultiplier(User, UModularDamageSet::GetDamageDealtAttribute(), 1.5f, ModularDamageTestTags::Weapon_Handgun);

			World->TestAmount(TEXT("20 by a handgun"), 30.0f, Target, World->MakeHitEffect(20.0f), World->MakeSource(User, ModularDamageTestTags::Weapon_Handgun));
			World->TestAmount(TEXT("20 by a rifle"), 20.0f, Target, World->MakeHitEffect(20.0f), World->MakeSource(User, ModularDamageTestTags::Weapon_Rifle));
		});

		It("count a bonus on headshots for the rays in the head, and for no other", [this]()
		{
			AActor& User = World->AddCharacter();
			AActor& Target = World->AddCharacter();
			UPrimitiveComponent& Body = *CastChecked<UPrimitiveComponent>(Target.GetRootComponent());
			UPrimitiveComponent& Head = World->AddBox(Target, FVector(0.0, 0.0, 110.0), FVector(20.0), TEXT("BlockAllDynamic"), TEXT("Head"));
			World->AddReceiver(Target, { World->MakeZone(ModularDamageTestTags::Zone_Head, 3.0f, {}, { TEXT("Head") }) });
			World->AddMultiplier(User, UModularDamageSet::GetDamageDealtAttribute(), 2.0f, ModularDamageTestTags::Zone_Head);

			const TArray<FHitResult> Rays = { World->MakeRay(Body), World->MakeRay(Head) };
			FModularHitEffect HitEffect = World->MakeHitEffect(10.0f);
			World->TestAmount(TEXT("10 in the body, and 10 x 3 x 2 in the head"), 70.0f, Target, HitEffect, World->MakeSource(User), Rays);

			HitEffect.bUseHitZones = false;
			World->TestAmount(TEXT("10 for each, with Use Hit Zones off"), 20.0f, Target, HitEffect, World->MakeSource(User), Rays);
		});

		It("count a bonus against the undead by the tags of whoever is hit", [this]()
		{
			AActor& User = World->AddCharacter();
			AActor& Living = World->AddCharacter();
			AActor& Undead = World->AddCharacter();
			World->GetAbilitySystem(Undead).AddLooseGameplayTag(ModularDamageTestTags::Character_Undead);
			World->AddMultiplier(User, UModularDamageSet::GetDamageDealtAttribute(), 2.0f, FGameplayTag(), ModularDamageTestTags::Character_Undead);

			World->TestAmount(TEXT("20 on someone living"), 20.0f, Living, World->MakeHitEffect(20.0f), World->MakeSource(User));
			World->TestAmount(TEXT("20 on the undead"), 40.0f, Undead, World->MakeHitEffect(20.0f), World->MakeSource(User));
		});

		It("count a resistance against the undead by the tags of whoever hits", [this]()
		{
			AActor& Living = World->AddCharacter();
			AActor& Undead = World->AddCharacter();
			AActor& Target = World->AddCharacter();
			World->GetAbilitySystem(Undead).AddLooseGameplayTag(ModularDamageTestTags::Character_Undead);
			World->AddMultiplier(Target, UModularDamageSet::GetDamageTakenAttribute(), 0.5f, ModularDamageTestTags::Character_Undead);

			World->TestAmount(TEXT("20 by someone living"), 20.0f, Target, World->MakeHitEffect(20.0f), World->MakeSource(Living));
			World->TestAmount(TEXT("20 by the undead"), 10.0f, Target, World->MakeHitEffect(20.0f), World->MakeSource(Undead));
		});

		It("keep damage and healing apart, and leave alone what is neither", [this]()
		{
			AActor& User = World->AddCharacter();
			AActor& Target = World->AddCharacter();
			World->AddMultiplier(User, UModularDamageSet::GetDamageDealtAttribute(), 2.0f);
			World->AddMultiplier(Target, UModularDamageSet::GetDamageTakenAttribute(), 3.0f);
			World->AddMultiplier(User, UModularDamageSet::GetHealingDealtAttribute(), 5.0f);
			World->AddMultiplier(Target, UModularDamageSet::GetHealingTakenAttribute(), 7.0f);

			FModularHitEffect HitEffect = World->MakeHitEffect(1.0f);
			World->TestAmount(TEXT("1 damage, x 2 x 3"), 6.0f, Target, HitEffect, World->MakeSource(User));
			HitEffect.CountsAs = EModularHitType::Healing;
			World->TestAmount(TEXT("1 healing, x 5 x 7"), 35.0f, Target, HitEffect, World->MakeSource(User));
			HitEffect.CountsAs = EModularHitType::Neither;
			World->TestAmount(TEXT("1 of neither"), 1.0f, Target, HitEffect, World->MakeSource(User));
		});

		It("are 1 for someone without a Damage Set, and for a trap without an ability system", [this]()
		{
			AActor& Trap = World->AddActor();
			AActor& User = World->AddActor();
			AActor& Target = World->AddActor();
			World->AddAbilitySystem(User, false);
			World->AddAbilitySystem(Target, false);
			World->TestAmount(TEXT("20 by someone without the set"), 20.0f, Target, World->MakeHitEffect(20.0f), World->MakeSource(User));
			World->TestAmount(TEXT("20 by a trap"), 20.0f, Target, World->MakeHitEffect(20.0f), World->MakeSource(Trap));
		});

		It("count both ways for someone who hits themselves", [this]()
		{
			AActor& User = World->AddCharacter();
			World->AddMultiplier(User, UModularDamageSet::GetDamageDealtAttribute(), 2.0f);
			World->AddMultiplier(User, UModularDamageSet::GetDamageTakenAttribute(), 0.25f);
			FModularHitEffect HitEffect = World->MakeHitEffect(20.0f);
			HitEffect.Who = EModularHitWho::Anyone;
			World->TestAmount(TEXT("20, x 2 x 0.25"), 10.0f, User, HitEffect, World->MakeSource(User));
		});

		It("count together with Strength", [this]()
		{
			AActor& User = World->AddCharacter();
			AActor& Target = World->AddCharacter();
			World->AddMultiplier(Target, UModularDamageSet::GetDamageTakenAttribute(), 0.5f);
			FModularHitSource Source = World->MakeSource(User);
			Source.Strength = 0.4f;
			World->TestAmount(TEXT("A shot of 20 at 0.4 of its charge, x 0.5"), 4.0f, Target, World->MakeHitEffect(20.0f), Source);
		});
	});

	Describe("An amount that comes down to 0", [this]()
	{
		It("doesn't set someone immune to fire on fire, but still stuns them", [this]()
		{
			AActor& User = World->AddCharacter();
			AActor& Immune = World->AddCharacter();
			AActor& Other = World->AddCharacter();
			World->AddMultiplier(Immune, UModularDamageSet::GetDamageTakenAttribute(), 0.0f, ModularDamageTestTags::Kind_Fire);
			const UModularTestHitReceiver& Receiver = World->AddReceiver(Immune);

			const TArray<FModularHitEffect> HitEffects = {
				World->MakeHitEffect(5.0f, ModularDamageTestTags::Kind_Fire, UModularTestEffect_Burn::StaticClass()),
				World->MakeHitEffect(0.0f, ModularDamageTestTags::Kind_Stun, UModularTestEffect_Stun::StaticClass())
			};
			TestEqual(TEXT("A preview of the burn"), UModularDamageLibrary::PreviewHitAmount(&Immune, HitEffects[0], &User, nullptr, FHitResult(), FGameplayTagContainer()), 0.0f);
			TestTrue(TEXT("It lands on someone immune to fire"), HitWithNode(Immune, HitEffects, User));
			TestEqual(TEXT("Their burns"), World->CountEffects(Immune, UModularTestEffect_Burn::StaticClass()), 0);
			TestEqual(TEXT("Their stuns"), World->CountEffects(Immune, UModularTestEffect_Stun::StaticClass()), 1);
			TestEqual(TEXT("Hits they heard of"), Receiver.Received.Num(), 1);

			HitWithNode(Other, HitEffects, User);
			TestEqual(TEXT("Burns of someone who isn't immune"), World->CountEffects(Other, UModularTestEffect_Burn::StaticClass()), 1);
			TestEqual(TEXT("Stuns of someone who isn't immune"), World->CountEffects(Other, UModularTestEffect_Stun::StaticClass()), 1);
		});

		It("still landed, so the target hears of it", [this]()
		{
			AActor& User = World->AddCharacter();
			AActor& Target = World->AddCharacter();
			World->AddMultiplier(Target, UModularDamageSet::GetDamageTakenAttribute(), 0.0f);
			const UModularTestHitReceiver& Receiver = World->AddReceiver(Target);
			const TSharedRef<TArray<FGameplayEffectSpec>> Effects = World->RecordEffects(Target);

			TestTrue(TEXT("20 on someone who takes no damage"), HitWithNode(Target, { World->MakeHitEffect(20.0f) }, User));
			TestEqual(TEXT("Effects"), Effects->Num(), 0);
			if (TestEqual(TEXT("Hits"), Receiver.Received.Num(), 1))
			{
				TestEqual(TEXT("Its damage"), UModularDamageLibrary::GetHitDamage(Receiver.Received[0]), 0.0f);
			}
		});
	});

	Describe("An effect that is refused", [this]()
	{
		It("counts as 0, when it's by the target's ability system, such as for an immunity", [this]()
		{
			AActor& User = World->AddCharacter();
			AActor& Target = World->AddCharacter();
			const UModularTestHitReceiver& Receiver = World->AddReceiver(Target);
			World->GetAbilitySystem(Target).GameplayEffectApplicationQueries.Add(FGameplayEffectApplicationQuery::CreateLambda([](const FActiveGameplayEffectsContainer&, const FGameplayEffectSpec& Spec)
			{
				return !Spec.Def->IsA<UModularTestEffect_Burn>();
			}));

			FModularHit HitForCaller;
			const TArray<FModularHitEffect> HitEffects = {
				World->MakeHitEffect(5.0f, ModularDamageTestTags::Kind_Fire, UModularTestEffect_Burn::StaticClass()),
				World->MakeHitEffect(20.0f)
			};
			TestTrue(TEXT("It landed"), UModularDamageLibrary::ApplyHit(World->MakeSource(User), HitEffects, &Target, {}, HitForCaller));
			TestEqual(TEXT("Burns"), World->CountEffects(Target, UModularTestEffect_Burn::StaticClass()), 0);
			TestEqual(TEXT("What the target got"), World->GetSum(Target), 20.0f, 0.001f);
			TestEqual(TEXT("The damage its caller hears of"), UModularDamageLibrary::GetHitDamage(HitForCaller), 20.0f, 0.001f);
			if (TestEqual(TEXT("Hits"), Receiver.Received.Num(), 1))
			{
				TestEqual(TEXT("The damage the target hears of"), UModularDamageLibrary::GetHitDamage(Receiver.Received[0]), 20.0f, 0.001f);
			}
		});

		It("counts as 0, when the user's ability system gives out none", [this]()
		{
			AActor& User = World->AddActor();
			UModularTestAbilitySystem* AbilitySystem = NewObject<UModularTestAbilitySystem>(&User);
			AbilitySystem->RegisterComponent();
			AbilitySystem->bRefusesAll = true;
			AActor& Target = World->AddCharacter();

			FModularHit HitForCaller;
			UModularDamageLibrary::ApplyHit(World->MakeSource(User), { World->MakeHitEffect(20.0f) }, &Target, {}, HitForCaller);
			TestEqual(TEXT("What the target got"), World->GetSum(Target), 0.0f);
			TestEqual(TEXT("The damage its caller hears of"), UModularDamageLibrary::GetHitDamage(HitForCaller), 0.0f);
		});
	});

	Describe("Modify Hit", [this]()
	{
		It("starts a new override in Blueprint with the parent's answer, so it doesn't refuse every hit", [this]()
		{
			// Unreal only connects the parent's answer in one for a function that Blueprint can call.
			const UFunction* ModifyHit = UModularHitReceiverComponent::StaticClass()->FindFunctionByName(TEXT("ModifyHit"));
			TestTrue(TEXT("Blueprint can call Modify Hit"), ModifyHit && ModifyHit->HasAnyFunctionFlags(FUNC_BlueprintCallable));
		});

		It("keeps a blocked burn from being applied, also when it gets another kind", [this]()
		{
			AActor& User = World->AddCharacter();
			AActor& Target = World->AddCharacter();
			UModularTestHitReceiver& Receiver = World->AddReceiver(Target);
			Receiver.Modify = [](FModularHit& Hit)
			{
				UModularDamageLibrary::ScaleHitDamage(Hit, 0.0f);
				Hit.Amounts[0].Kinds.AddTag(ModularDamageTestTags::Kind_Cut);
				return true;
			};

			const TArray<FModularHitEffect> HitEffects = {
				World->MakeHitEffect(5.0f, ModularDamageTestTags::Kind_Fire, UModularTestEffect_Burn::StaticClass()),
				World->MakeHitEffect(0.0f, ModularDamageTestTags::Kind_Stun, UModularTestEffect_Stun::StaticClass())
			};
			TestTrue(TEXT("It landed"), HitWithNode(Target, HitEffects, User));
			TestEqual(TEXT("Burns"), World->CountEffects(Target, UModularTestEffect_Burn::StaticClass()), 0);
			TestEqual(TEXT("Stuns"), World->CountEffects(Target, UModularTestEffect_Stun::StaticClass()), 1);
		});

		It("scales the damage for a block, and leaves healing as it is", [this]()
		{
			AActor& User = World->AddCharacter();
			AActor& Target = World->AddCharacter();
			UModularTestHitReceiver& Receiver = World->AddReceiver(Target);
			Receiver.Modify = [](FModularHit& Hit)
			{
				UModularDamageLibrary::ScaleHitDamage(Hit, 0.2f);
				return true;
			};
			const FModularHitEffect Damage = World->MakeHitEffect(20.0f);
			FModularHitEffect Healing = World->MakeHitEffect(10.0f);
			Healing.CountsAs = EModularHitType::Healing;
			TestEqual(TEXT("A preview, which leaves out Modify Hit"), UModularDamageLibrary::PreviewHitAmount(&Target, Damage, &User, nullptr, FHitResult(), FGameplayTagContainer()), 20.0f, 0.001f);

			FModularHit HitForCaller;
			TestTrue(TEXT("It landed"), UModularDamageLibrary::ApplyHit(World->MakeSource(User), { Damage, Healing }, &Target, {}, HitForCaller));
			TestEqual(TEXT("20 damage x 0.2, and 10 healing"), World->GetSum(Target), 14.0f, 0.001f);
			TestEqual(TEXT("The damage its caller hears of"), UModularDamageLibrary::GetHitDamage(HitForCaller), 4.0f, 0.001f);
			if (TestEqual(TEXT("Hits"), Receiver.Received.Num(), 1))
			{
				TestEqual(TEXT("The damage the target hears of"), UModularDamageLibrary::GetHitDamage(Receiver.Received[0]), 4.0f, 0.001f);
				TestEqual(TEXT("The healing the target hears of"), UModularDamageLibrary::GetHitHealing(Receiver.Received[0]), 10.0f, 0.001f);
			}
		});

		It("refuses a hit for a parry: no effect, and On Hit Received stays quiet", [this]()
		{
			AActor& User = World->AddCharacter();
			AActor& Target = World->AddCharacter();
			UModularTestHitReceiver& Receiver = World->AddReceiver(Target);
			Receiver.Modify = [](FModularHit& Hit) { return false; };

			TestFalse(TEXT("It landed"), HitWithNode(Target, { World->MakeHitEffect(20.0f) }, User));
			TestEqual(TEXT("What the target got"), World->GetSum(Target), 0.0f);
			TestEqual(TEXT("Hits"), Receiver.Received.Num(), 0);
		});

		It("adds an amount, which no resistance changes any more", [this]()
		{
			AActor& User = World->AddCharacter();
			AActor& Target = World->AddCharacter();
			World->AddMultiplier(Target, UModularDamageSet::GetDamageTakenAttribute(), 0.5f);
			UModularTestHitReceiver& Receiver = World->AddReceiver(Target);
			Receiver.Modify = [](FModularHit& Hit)
			{
				FModularHitAmount& Oil = Hit.Amounts.AddDefaulted_GetRef();
				Oil.Effect = UModularTestEffect_Burn::StaticClass();
				Oil.Amount = 5.0f;
				return true;
			};

			TestTrue(TEXT("It landed"), HitWithNode(Target, { World->MakeHitEffect(20.0f) }, User));
			TestEqual(TEXT("20 x 0.5, and 5 that were added"), World->GetSum(Target), 15.0f, 0.001f);
			TestEqual(TEXT("Burns"), World->CountEffects(Target, UModularTestEffect_Burn::StaticClass()), 1);
		});

		It("can't turn damage into healing, as an amount below 0 counts as 0", [this]()
		{
			AActor& User = World->AddCharacter();
			AActor& Target = World->AddCharacter();
			UModularTestHitReceiver& Receiver = World->AddReceiver(Target);
			Receiver.Modify = [this](FModularHit& Hit)
			{
				UModularDamageLibrary::ScaleHitDamage(Hit, -1.0f);
				TestEqual(TEXT("20 damage, x -1"), UModularDamageLibrary::GetHitDamage(Hit), 0.0f);

				Hit.Amounts[0].Amount = -20.0f;
				FModularHitAmount& Added = Hit.Amounts.AddDefaulted_GetRef();
				Added.Effect = UModularTestEffect_Burn::StaticClass();
				Added.Amount = -5.0f;
				return true;
			};

			TestTrue(TEXT("It landed"), HitWithNode(Target, { World->MakeHitEffect(20.0f) }, User));
			TestEqual(TEXT("What the target got"), World->GetSum(Target), 0.0f);
			if (TestEqual(TEXT("Hits"), Receiver.Received.Num(), 1))
			{
				TestEqual(TEXT("The damage it was told"), UModularDamageLibrary::GetHitDamage(Receiver.Received[0]), 0.0f);
			}
		});
	});

	Describe("On Hit Received", [this]()
	{
		It("fires once for each hit, after its effects were applied", [this]()
		{
			AActor& User = World->AddCharacter();
			AActor& Target = World->AddCharacter();
			UModularTestHitReceiver& Receiver = World->AddReceiver(Target);
			float SumWhenHeard = 0.0f;
			Receiver.React = [this, &Target, &SumWhenHeard](const FModularHit& Hit) { SumWhenHeard = World->GetSum(Target); };

			HitWithNode(Target, { World->MakeHitEffect(20.0f), World->MakeHitEffect(5.0f) }, User);
			TestEqual(TEXT("Hits"), Receiver.Received.Num(), 1);
			TestEqual(TEXT("What the target had got by then"), SumWhenHeard, 25.0f, 0.001f);
		});

		It("tells a window without an ability system of its hit", [this]()
		{
			AActor& User = World->AddCharacter();
			AActor& Window = World->AddActor();
			const UModularTestHitReceiver& Receiver = World->AddReceiver(Window);

			TestTrue(TEXT("It landed"), HitWithNode(Window, { World->MakeHitEffect(20.0f, ModularDamageTestTags::Kind_Fire_Magic) }, User));
			if (TestEqual(TEXT("Hits"), Receiver.Received.Num(), 1))
			{
				const FModularHit& Hit = Receiver.Received[0];
				TestEqual(TEXT("Its damage"), UModularDamageLibrary::GetHitDamage(Hit), 20.0f, 0.001f);
				TestTrue(TEXT("It's fire"), UModularDamageLibrary::HitHasKind(Hit, ModularDamageTestTags::Kind_Fire));
				TestFalse(TEXT("It's a cut"), UModularDamageLibrary::HitHasKind(Hit, ModularDamageTestTags::Kind_Cut));
				TestTrue(TEXT("Who did it"), Hit.Source.User == &User);
				TestTrue(TEXT("The window"), Hit.HitResult.GetActor() == &Window);
			}
		});

		It("tells soil that it was watered, by a hit effect with no Effect", [this]()
		{
			AActor& WateringCan = World->AddActor();
			AActor& Soil = World->AddCharacter();
			const UModularTestHitReceiver& Receiver = World->AddReceiver(Soil);
			FModularHitEffect Water = World->MakeHitEffect(3.0f, FGameplayTag(), nullptr);
			Water.CountsAs = EModularHitType::Neither;

			TestTrue(TEXT("It landed"), HitWithNode(Soil, { Water }, WateringCan));
			if (TestEqual(TEXT("Hits"), Receiver.Received.Num(), 1))
			{
				TestEqual(TEXT("How much water"), Receiver.Received[0].GetTotal(EModularHitType::Neither), 3.0f, 0.001f);
				TestEqual(TEXT("Its damage"), UModularDamageLibrary::GetHitDamage(Receiver.Received[0]), 0.0f);
			}
		});

		It("stays quiet when none of the hit effects works on the target", [this]()
		{
			AActor& User = World->AddCharacter();
			AActor& Target = World->AddCharacter();
			const UModularTestHitReceiver& Receiver = World->AddReceiver(Target);
			FModularHitEffect Healing = World->MakeHitEffect(20.0f);
			Healing.Who = EModularHitWho::Friends;
			TestFalse(TEXT("It landed"), HitWithNode(Target, { Healing }, User));
			TestEqual(TEXT("Hits"), Receiver.Received.Num(), 0);
		});
	});

	Describe("What an effect gets", [this]()
	{
		It("names who is behind the hit, what did it, its kinds, its level and its place", [this]()
		{
			APawn& Thrower = World->AddCharacter<APawn>();
			AActor& Knife = World->AddActor();
			Knife.SetInstigator(&Thrower);
			AActor& Target = World->AddCharacter();
			const TSharedRef<TArray<FGameplayEffectSpec>> Effects = World->RecordEffects(Target);
			World->AddMultiplier(Thrower, UModularDamageSet::GetDamageDealtAttribute(), 2.0f);

			FHitResult HitResult = World->MakeRay(*CastChecked<UPrimitiveComponent>(Target.GetRootComponent()));
			HitResult.ImpactPoint = FVector(10.0, 20.0, 30.0);
			UModularDamageLibrary::ApplyHitToTarget(&Target, { World->MakeHitEffect(20.0f, ModularDamageTestTags::Kind_Cut) }, &Knife, nullptr, HitResult, FGameplayTagContainer(), 3.0f);

			TestEqual(TEXT("20, with the thrower's bonus"), World->GetSum(Target), 40.0f, 0.001f);
			if (TestEqual(TEXT("Effects"), Effects->Num(), 1))
			{
				const FGameplayEffectSpec& Spec = (*Effects)[0];
				const FGameplayEffectContextHandle& Context = Spec.GetContext();
				TestTrue(TEXT("The Causer's Instigator gets the credit"), Context.GetInstigator() == &Thrower);
				TestTrue(TEXT("The knife did it"), Context.GetEffectCauser() == &Knife);
				TestTrue(TEXT("The knife is the source object"), Context.GetSourceObject() == &Knife);
				if (TestNotNull(TEXT("The place"), Context.GetHitResult()))
				{
					TestEqual(TEXT("The place"), Context.GetHitResult()->ImpactPoint, FVector(10.0, 20.0, 30.0));
				}
				FGameplayTagContainer AssetTags;
				Spec.GetAllAssetTags(AssetTags);
				TestTrue(TEXT("Its kind is an asset tag"), AssetTags.HasTag(ModularDamageTestTags::Kind_Cut));
				TestEqual(TEXT("Its level"), Spec.GetLevel(), 3.0f, 0.001f);
			}
		});

		It("goes through the user's ability system, which hears of it, and whose own class can change it", [this]()
		{
			AActor& User = World->AddActor();
			UModularTestAbilitySystem* AbilitySystem = NewObject<UModularTestAbilitySystem>(&User);
			AbilitySystem->RegisterComponent();
			AActor& Target = World->AddCharacter();
			const TSharedRef<TArray<FGameplayEffectSpec>> Effects = World->RecordEffects(Target);
			int32 Heard = 0;
			AbilitySystem->OnGameplayEffectAppliedDelegateToTarget.AddLambda([&Heard](UAbilitySystemComponent*, const FGameplayEffectSpec&, FActiveGameplayEffectHandle) { ++Heard; });
			HitWithNode(Target, { World->MakeHitEffect(20.0f) }, User);
			TestEqual(TEXT("Effects the user heard of"), Heard, 1);
			if (TestEqual(TEXT("Effects"), Effects->Num(), 1))
			{
				TestEqual(TEXT("Its level, which the user's ability system doubles"), (*Effects)[0].GetLevel(), 2.0f, 0.001f);
			}
		});

		It("does without a Causer, and without anyone behind the hit", [this]()
		{
			AActor& User = World->AddCharacter();
			AActor& Target = World->AddCharacter();
			const TSharedRef<TArray<FGameplayEffectSpec>> Effects = World->RecordEffects(Target);
			TestTrue(TEXT("A fall, with no Causer and no User"),
				UModularDamageLibrary::ApplyHitToTarget(&Target, { World->MakeHitEffect(20.0f) }, nullptr, nullptr, FHitResult(), FGameplayTagContainer()));
			TestTrue(TEXT("A kick, with only a User"),
				UModularDamageLibrary::ApplyHitToTarget(&Target, { World->MakeHitEffect(20.0f) }, nullptr, &User, FHitResult(), FGameplayTagContainer()));
			TestEqual(TEXT("What the target got"), World->GetSum(Target), 40.0f, 0.001f);
			if (TestEqual(TEXT("Effects"), Effects->Num(), 2))
			{
				TestNull(TEXT("Who gets the credit for the fall"), (*Effects)[0].GetContext().GetInstigator());
				TestTrue(TEXT("The user gets the credit for the kick"), (*Effects)[1].GetContext().GetInstigator() == &User);
				TestTrue(TEXT("The user did the kick"), (*Effects)[1].GetContext().GetEffectCauser() == &User);
			}
		});

		It("does without whoever was behind the hit, such as for an arrow whose archer is gone", [this]()
		{
			APawn& Archer = World->AddCharacter<APawn>();
			AActor& Arrow = World->AddActor();
			Arrow.SetInstigator(&Archer);
			AActor& Target = World->AddCharacter();
			const TSharedRef<TArray<FGameplayEffectSpec>> Effects = World->RecordEffects(Target);
			FModularHitSource Source = World->MakeSource(Archer);
			Source.Causer = &Arrow;
			Archer.Destroy();

			FModularHit Hit;
			TestTrue(TEXT("It landed, with the node"), HitWithNode(Target, { World->MakeHitEffect(20.0f) }, Arrow));
			TestTrue(TEXT("It landed, in C++"), UModularDamageLibrary::ApplyHit(Source, { World->MakeHitEffect(20.0f) }, &Target, {}, Hit));
			TestEqual(TEXT("What the target got"), World->GetSum(Target), 40.0f, 0.001f);
			TestNull(TEXT("The user its caller hears of"), Hit.Source.User.Get());
			for (const FGameplayEffectSpec& Spec : *Effects)
			{
				TestTrue(TEXT("The arrow gets the credit"), Spec.GetContext().GetInstigator() == &Arrow);
			}
		});
	});

	Describe("Someone who is destroyed halfway", [this]()
	{
		It("gets no more of the hit, when it's the target", [this]()
		{
			AActor& User = World->AddCharacter();
			AActor& Target = World->AddCharacter();
			UModularTestHitReceiver& Listener = World->AddReceiver(User);
			Listener.ListenTo(World->AddReceiver(Target));
			int32 Effects = 0;
			World->GetAbilitySystem(Target).OnGameplayEffectAppliedDelegateToSelf.AddLambda([&Target, &Effects](UAbilitySystemComponent*, const FGameplayEffectSpec&, FActiveGameplayEffectHandle)
			{
				++Effects;
				Target.Destroy();
			});

			TestTrue(TEXT("It landed"), HitWithNode(Target, { World->MakeHitEffect(20.0f), World->MakeHitEffect(5.0f) }, User));
			TestEqual(TEXT("Effects"), Effects, 1);
			TestEqual(TEXT("Hits that others hear of"), Listener.Received.Num(), 0);
		});

		It("still does the rest of the hit, when it's the user", [this]()
		{
			AActor& User = World->AddCharacter();
			AActor& Target = World->AddCharacter();
			World->GetAbilitySystem(Target).OnGameplayEffectAppliedDelegateToSelf.AddLambda([&User](UAbilitySystemComponent*, const FGameplayEffectSpec&, FActiveGameplayEffectHandle)
			{
				User.Destroy();
			});

			TestTrue(TEXT("It landed"), HitWithNode(Target, { World->MakeHitEffect(20.0f), World->MakeHitEffect(5.0f) }, User));
			TestEqual(TEXT("What the target got"), World->GetSum(Target), 25.0f, 0.001f);
		});

		It("gets no effect, when Modify Hit destroys them", [this]()
		{
			AActor& User = World->AddCharacter();
			AActor& Target = World->AddCharacter();
			UModularTestHitReceiver& Receiver = World->AddReceiver(Target);
			const TSharedRef<TArray<FGameplayEffectSpec>> Effects = World->RecordEffects(Target);
			Receiver.Modify = [&Target](FModularHit& Hit)
			{
				Target.Destroy();
				return true;
			};

			HitWithNode(Target, { World->MakeHitEffect(20.0f) }, User);
			TestEqual(TEXT("Effects"), Effects->Num(), 0);
			TestEqual(TEXT("Hits"), Receiver.Received.Num(), 0);
		});

		It("still gets every effect, when it's only their Hit Receiver", [this]()
		{
			AActor& User = World->AddCharacter();
			AActor& Target = World->AddCharacter();
			UModularTestHitReceiver& Receiver = World->AddReceiver(Target);
			UModularTestHitReceiver& Listener = World->AddReceiver(User);
			Listener.ListenTo(Receiver);
			World->GetAbilitySystem(Target).OnGameplayEffectAppliedDelegateToSelf.AddLambda([&Receiver](UAbilitySystemComponent*, const FGameplayEffectSpec&, FActiveGameplayEffectHandle)
			{
				Receiver.DestroyComponent();
			});

			TestTrue(TEXT("It landed"), HitWithNode(Target, { World->MakeHitEffect(20.0f), World->MakeHitEffect(5.0f) }, User));
			TestEqual(TEXT("What the target got"), World->GetSum(Target), 25.0f, 0.001f);
			TestEqual(TEXT("Hits that others hear of"), Listener.Received.Num(), 0);
		});
	});

	Describe("Hitting back", [this]()
	{
		It("works once, for thorns against someone without any", [this]()
		{
			AActor& User = World->AddCharacter();
			AActor& Target = World->AddCharacter();
			World->AddReceiver(Target).React = [this, &User, &Target](const FModularHit& Hit) { HitWithNode(User, { World->MakeHitEffect(3.0f) }, Target); };

			HitWithNode(Target, { World->MakeHitEffect(20.0f) }, User);
			TestEqual(TEXT("What the target got"), World->GetSum(Target), 20.0f, 0.001f);
			TestEqual(TEXT("What the user got back"), World->GetSum(User), 3.0f, 0.001f);
		});

		It("stops for thorns against thorns, and the next hit works again", [this]()
		{
			AActor& One = World->AddCharacter();
			AActor& Other = World->AddCharacter();
			UModularTestHitReceiver& OneReceiver = World->AddReceiver(One);
			UModularTestHitReceiver& OtherReceiver = World->AddReceiver(Other);
			OneReceiver.React = [this, &One, &Other](const FModularHit& Hit) { HitWithNode(Other, { World->MakeHitEffect(1.0f) }, One); };
			OtherReceiver.React = [this, &One, &Other](const FModularHit& Hit) { HitWithNode(One, { World->MakeHitEffect(1.0f) }, Other); };

			AddExpectedMessagePlain(TEXT("hits answer each other 16 deep"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 2);
			TestTrue(TEXT("The first hit landed"), HitWithNode(Other, { World->MakeHitEffect(1.0f) }, One));
			TestEqual(TEXT("Hits in all"), OneReceiver.Received.Num() + OtherReceiver.Received.Num(), 16);
			TestTrue(TEXT("The next hit landed"), HitWithNode(Other, { World->MakeHitEffect(1.0f) }, One));
			TestEqual(TEXT("Hits in all, after the next"), OneReceiver.Received.Num() + OtherReceiver.Received.Num(), 32);
		});
	});

	Describe("The log", [this]()
	{
		It("warns once about an effect that can't take the amount", [this]()
		{
			AActor& User = World->AddCharacter();
			AActor& Target = World->AddCharacter();
			const FModularHitEffect Fixed = World->MakeHitEffect(20.0f, FGameplayTag(), UModularTestEffect_Fixed::StaticClass());

			AddExpectedMessagePlain(TEXT("ModularTestEffect_Fixed was given an amount of 20, but it can't take it"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			HitWithNode(Target, { Fixed }, User);
			HitWithNode(Target, { Fixed }, User);
			TestEqual(TEXT("The effect still does its 30, twice"), World->GetSum(Target), 60.0f, 0.001f);
		});

		It("doesn't warn about that for a preview, an amount of 0, or an effect that needs none or might take it", [this]()
		{
			AActor& User = World->AddCharacter();
			AActor& Target = World->AddCharacter();
			FModularHitEffect HitEffect = World->MakeHitEffect(20.0f, FGameplayTag(), UModularTestEffect_Fixed::StaticClass());
			TestEqual(TEXT("A preview of 20"), UModularDamageLibrary::PreviewHitAmount(&Target, HitEffect, &User, nullptr, FHitResult(), FGameplayTagContainer()), 20.0f, 0.001f);

			HitEffect.Amount = 0.0f;
			TestTrue(TEXT("A fixed effect with an Amount of 0"), HitWithNode(Target, { HitEffect }, User));
			TestTrue(TEXT("An execution"), HitWithNode(Target, { World->MakeHitEffect(20.0f, FGameplayTag(), UModularTestEffect_Execution::StaticClass()) }, User));
			TestTrue(TEXT("A stun, which has no modifiers"), HitWithNode(Target, { World->MakeHitEffect(20.0f, FGameplayTag(), UModularTestEffect_Stun::StaticClass()) }, User));
		});

		It("warns about empty Hit Effects, once for each class of Causer", [this]()
		{
			AActor& Target = World->AddCharacter();
			AActor& Trap = World->AddActor();
			AActor& OtherTrap = World->AddActor<AModularTestTeamActor>();

			AddExpectedMessagePlain(TEXT("has no Hit Effects, so it does nothing"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 2);
			TestFalse(TEXT("A trap"), HitWithNode(Target, {}, Trap));
			TestFalse(TEXT("The same trap again"), HitWithNode(Target, {}, Trap));
			TestFalse(TEXT("A trap of another class"), HitWithNode(Target, {}, OtherTrap));
		});

		It("warns once about damage without an Effect that nobody hears of", [this]()
		{
			AActor& Trap = World->AddActor();
			AActor& Sprinkler = World->AddActor<AModularTestTeamActor>();
			AActor& Target = World->AddCharacter();
			AActor& Window = World->AddActor();
			World->AddReceiver(Window);
			const FModularHitEffect Forgotten = World->MakeHitEffect(20.0f, FGameplayTag(), nullptr);
			FModularHitEffect Water = Forgotten;
			Water.CountsAs = EModularHitType::Neither;

			TestTrue(TEXT("Water on someone, which only plants care about"), HitWithNode(Target, { Water }, Sprinkler));
			TestTrue(TEXT("Damage on a window, which hears of it"), HitWithNode(Window, { Forgotten }, Trap));
			AddExpectedMessagePlain(TEXT("an amount of 20 without an Effect, so nothing happens"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			HitWithNode(Target, { Forgotten }, Trap);
			HitWithNode(Target, { Forgotten }, Trap);
		});

		It("tells how a hit was worked out once it's turned on, and nothing before", [this]()
		{
			AActor& User = World->AddCharacter();
			AActor& Target = World->AddCharacter();
			UPrimitiveComponent& Body = *CastChecked<UPrimitiveComponent>(Target.GetRootComponent());
			UPrimitiveComponent& Head = World->AddBox(Target, FVector(0.0, 0.0, 110.0), FVector(20.0), TEXT("BlockAllDynamic"), TEXT("Head"));
			World->AddReceiver(Target, { World->MakeZone(ModularDamageTestTags::Zone_Head, 2.0f, {}, { TEXT("Head") }) });
			World->AddMultiplier(Target, UModularDamageSet::GetDamageTakenAttribute(), 0.5f, ModularDamageTestTags::Kind_Fire);
			const FModularHitEffect Fire = World->MakeHitEffect(20.0f, ModularDamageTestTags::Kind_Fire);
			TArray<FHitResult> EightRays;
			EightRays.Init(World->MakeRay(Head), 8);
			FModularHit Hit;

			AddExpectedMessagePlain(TEXT("Strength 1, level 1, no tags."), EAutomationExpectedMessageFlags::Contains, 1);
			AddExpectedMessagePlain(TEXT("Strength 1, level 1, tags: Hit.Test.Weapon.Rifle."), EAutomationExpectedMessageFlags::Contains, 1);
			AddExpectedMessagePlain(FString::Printf(TEXT("ModularTestEffect_Amount (Hit.Test.Kind.Fire): Amount 20, at 312 cm, in no hit zone (component %s, bone jaw), gives 20, x 1 for the user's bonuses, x 0.5 for the target's resistances: 10."), *Body.GetName()),
				EAutomationExpectedMessageFlags::Contains, 1);
			AddExpectedMessagePlain(TEXT("ModularTestEffect_Amount (Hit.Test.Kind.Fire): Amount 20, from 8 rays, in hit zone Hit.Test.Zone.Head, gives 320, x 1 for the user's bonuses, x 0.5 for the target's resistances: 160."),
				EAutomationExpectedMessageFlags::Contains, 1);

			FTestConsoleVariable Log(TEXT("ModularDamage.Log"));
			Log.Set(TEXT("0"));
			UModularDamageLibrary::ApplyHit(World->MakeSource(User), { Fire }, &Target, { World->MakeRay(Body, 312.0f, TEXT("jaw")) }, Hit);
			Log.Set(TEXT("1"));
			UModularDamageLibrary::ApplyHit(World->MakeSource(User), { Fire }, &Target, { World->MakeRay(Body, 312.0f, TEXT("jaw")) }, Hit);
			UModularDamageLibrary::ApplyHit(World->MakeSource(User, ModularDamageTestTags::Weapon_Rifle), { Fire }, &Target, EightRays, Hit);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
