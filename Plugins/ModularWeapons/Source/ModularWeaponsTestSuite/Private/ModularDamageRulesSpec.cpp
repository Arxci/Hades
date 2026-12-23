#include "ModularDamageRules.h"

#if WITH_DEV_AUTOMATION_TESTS

#include <limits>

#include "Components/BoxComponent.h"
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"

#include "ModularDamageTestTypes.h"

namespace
{
	FModularHitEffect MakeRulesHitEffect(float Amount)
	{
		FModularHitEffect HitEffect;
		HitEffect.Amount = Amount;
		return HitEffect;
	}

	FModularHitZone MakeRulesZone(FGameplayTag Tag, const TArray<FName>& Bones, const TArray<FName>& Components)
	{
		FModularHitZone Zone;
		Zone.Zone = Tag;
		Zone.Bones = Bones;
		Zone.Components = Components;
		return Zone;
	}

	FModularHitAmount MakeRulesAmount(float Amount, FGameplayTag Kind)
	{
		FModularHitAmount HitAmount;
		HitAmount.Effect = UModularTestEffect_Amount::StaticClass();
		HitAmount.Amount = Amount;
		HitAmount.Kinds.AddTag(Kind);
		return HitAmount;
	}

	/** Full up to 2000, half from 4000 on, as By Distance's tooltip describes. */
	FRuntimeFloatCurve MakeFalloff()
	{
		FRuntimeFloatCurve Curve;
		Curve.GetRichCurve()->AddKey(2000.0f, 1.0f);
		Curve.GetRichCurve()->AddKey(4000.0f, 0.5f);
		return Curve;
	}

	/** The bone above a bone, in a small skeleton: pelvis, spine, neck, head, jaw. */
	FName GetTestParentBone(FName Bone)
	{
		const TArray<FName> Bones = { TEXT("pelvis"), TEXT("spine"), TEXT("neck"), TEXT("head"), TEXT("jaw") };
		const int32 Index = Bones.IndexOfByKey(Bone);
		return Index > 0 ? Bones[Index - 1] : FName();
	}

	FGameplayEffectModifierMagnitude MakeSetByCaller(FGameplayTag DataTag)
	{
		FSetByCallerFloat SetByCaller;
		SetByCaller.DataTag = DataTag;
		return FGameplayEffectModifierMagnitude(SetByCaller);
	}

	/** A part with one of Unreal's collision profiles. */
	UBoxComponent& MakePart(FName Profile)
	{
		UBoxComponent* Part = NewObject<UBoxComponent>(GetTransientPackage());
		Part->SetCollisionProfileName(Profile);
		return *Part;
	}

	/** An effect with one modifier of this magnitude. */
	UGameplayEffect* MakeEffect(const FGameplayEffectModifierMagnitude& Magnitude)
	{
		UGameplayEffect* Effect = NewObject<UGameplayEffect>(GetTransientPackage());
		Effect->Modifiers.AddDefaulted_GetRef().ModifierMagnitude = Magnitude;
		return Effect;
	}
}

BEGIN_DEFINE_SPEC(FModularDamageRulesSpec, "ModularDamage.Rules", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FModularDamageRulesSpec)

void FModularDamageRulesSpec::Define()
{
	Describe("Amounts", [this]()
	{
		It("multiplies strength, distance and hit zone", [this]()
		{
			FModularHitEffect HitEffect = MakeRulesHitEffect(10.0f);
			HitEffect.ByDistance = MakeFalloff();
			TestEqual(TEXT("10, half charged, at half the damage, in the head"), ModularDamageRules::GetAmountAtPlace(HitEffect, 0.5f, 5000.0f, 2.0f), 5.0f, 0.001f);
		});

		It("leaves the hit zone out when Use Hit Zones is off", [this]()
		{
			FModularHitEffect HitEffect = MakeRulesHitEffect(10.0f);
			HitEffect.bUseHitZones = false;
			TestEqual(TEXT("10 in the head"), ModularDamageRules::GetAmountAtPlace(HitEffect, 1.0f, 0.0f, 2.0f), 10.0f, 0.001f);
		});

		It("counts an amount below 0, or one that isn't a number, as 0", [this]()
		{
			TestEqual(TEXT("-5"), ModularDamageRules::ClampAmount(-5.0f), 0.0f);
			TestEqual(TEXT("Not a number"), ModularDamageRules::ClampAmount(std::numeric_limits<float>::quiet_NaN()), 0.0f);
			TestEqual(TEXT("An Amount below 0"), ModularDamageRules::GetAmountAtPlace(MakeRulesHitEffect(-10.0f), 1.0f, 0.0f, 1.0f), 0.0f);
			TestEqual(TEXT("An Amount and a Strength below 0"), ModularDamageRules::GetAmountAtPlace(MakeRulesHitEffect(-10.0f), -1.0f, 0.0f, 1.0f), 0.0f);
		});

		It("keeps an endless amount a number, so twice the damage never becomes none", [this]()
		{
			const float Largest = TNumericLimits<float>::Max();
			TestEqual(TEXT("The largest number, in the head"), ModularDamageRules::GetAmountAtPlace(MakeRulesHitEffect(Largest), 1.0f, 0.0f, 2.0f), Largest);
		});
	});

	Describe("By Distance", [this]()
	{
		It("keeps the full amount at any distance for an empty curve", [this]()
		{
			TestEqual(TEXT("At 100000"), ModularDamageRules::GetDistanceMultiplier(FRuntimeFloatCurve(), 100000.0f), 1.0f, 0.001f);
		});

		It("follows the curve, and its ends beyond them", [this]()
		{
			const FRuntimeFloatCurve Falloff = MakeFalloff();
			TestEqual(TEXT("At 0"), ModularDamageRules::GetDistanceMultiplier(Falloff, 0.0f), 1.0f, 0.001f);
			TestEqual(TEXT("At 3000, halfway"), ModularDamageRules::GetDistanceMultiplier(Falloff, 3000.0f), 0.75f, 0.001f);
			TestEqual(TEXT("At 9000"), ModularDamageRules::GetDistanceMultiplier(Falloff, 9000.0f), 0.5f, 0.001f);
		});
	});

	Describe("Chance", [this]()
	{
		It("always works at 1, and never at 0", [this]()
		{
			TestTrue(TEXT("1, for the highest roll there is"), ModularDamageRules::PassesChance(1.0f, 1.0f));
			TestFalse(TEXT("0, for the lowest roll there is"), ModularDamageRules::PassesChance(0.0f, 0.0f));
		});

		It("works for a roll below it", [this]()
		{
			TestTrue(TEXT("0.2, for 0.19"), ModularDamageRules::PassesChance(0.2f, 0.19f));
			TestFalse(TEXT("0.2, for 0.2"), ModularDamageRules::PassesChance(0.2f, 0.2f));
		});
	});

	Describe("Who", [this]()
	{
		It("takes in whom each setting says", [this]()
		{
			struct FRow
			{
				EModularHitWho Who;
				bool bUser;
				bool bFriend;
				bool bEnemy;
			};
			const TArray<FRow> Rows = {
				{ EModularHitWho::Anyone, true, true, true },
				{ EModularHitWho::AnyoneButUser, false, true, true },
				{ EModularHitWho::Enemies, false, false, true },
				{ EModularHitWho::Friends, true, true, false },
				{ EModularHitWho::User, true, false, false }
			};
			for (const FRow& Row : Rows)
			{
				const FString Who = UEnum::GetValueAsString(Row.Who);
				TestEqual(Who + TEXT(" for the user, who has no team"), ModularDamageRules::MatchesWho(Row.Who, true, false), Row.bUser);
				TestEqual(Who + TEXT(" for the user, on their own team"), ModularDamageRules::MatchesWho(Row.Who, true, true), Row.bUser);
				TestEqual(Who + TEXT(" for a friend"), ModularDamageRules::MatchesWho(Row.Who, false, true), Row.bFriend);
				TestEqual(Who + TEXT(" for an enemy"), ModularDamageRules::MatchesWho(Row.Who, false, false), Row.bEnemy);
			}
		});
	});

	Describe("Hit zones", [this]()
	{
		It("finds a component by its name or one of its tags", [this]()
		{
			const TArray<FModularHitZone> Zones = {
				MakeRulesZone(ModularDamageTestTags::Zone_Body, {}, { TEXT("Breastplate") }),
				MakeRulesZone(ModularDamageTestTags::Zone_Head, {}, { TEXT("Armor.Head") })
			};
			TestEqual(TEXT("By name"), ModularDamageRules::FindZoneByComponent(Zones, TEXT("Breastplate"), {}), 0);
			TestEqual(TEXT("By tag"), ModularDamageRules::FindZoneByComponent(Zones, TEXT("Helmet"), { TEXT("Metal"), TEXT("Armor.Head") }), 1);
			TestEqual(TEXT("Neither"), ModularDamageRules::FindZoneByComponent(Zones, TEXT("Helmet"), { TEXT("Metal") }), INDEX_NONE);
		});

		It("doesn't take an entry without a name for a component without one", [this]()
		{
			const TArray<FModularHitZone> Zones = { MakeRulesZone(ModularDamageTestTags::Zone_Body, {}, { FName() }) };
			TestEqual(TEXT("A tag left empty"), ModularDamageRules::FindZoneByComponent(Zones, TEXT("Helmet"), { FName() }), INDEX_NONE);
		});

		It("finds a bone, or the nearest one above it", [this]()
		{
			const TArray<FModularHitZone> Zones = {
				MakeRulesZone(ModularDamageTestTags::Zone_Body, { TEXT("spine") }, {}),
				MakeRulesZone(ModularDamageTestTags::Zone_Head, { TEXT("head") }, {})
			};
			TestEqual(TEXT("The bone itself"), ModularDamageRules::FindZoneByBone(Zones, TEXT("head"), &GetTestParentBone), 1);
			TestEqual(TEXT("The jaw is in the head"), ModularDamageRules::FindZoneByBone(Zones, TEXT("jaw"), &GetTestParentBone), 1);
			TestEqual(TEXT("The neck is in the body"), ModularDamageRules::FindZoneByBone(Zones, TEXT("neck"), &GetTestParentBone), 0);
			TestEqual(TEXT("The pelvis is above every zone"), ModularDamageRules::FindZoneByBone(Zones, TEXT("pelvis"), &GetTestParentBone), INDEX_NONE);
			TestEqual(TEXT("No bone at all"), ModularDamageRules::FindZoneByBone(Zones, FName(), &GetTestParentBone), INDEX_NONE);
		});
	});

	Describe("Amounts that come down to 0", [this]()
	{
		It("tells them from the ones that started there", [this]()
		{
			const TArray<FModularHitAmount> Started = { MakeRulesAmount(20.0f, ModularDamageTestTags::Kind_Fire), MakeRulesAmount(0.0f, ModularDamageTestTags::Kind_Stun) };
			TestTrue(TEXT("Fire that is 0 now"), ModularDamageRules::CameDownToZero(MakeRulesAmount(0.0f, ModularDamageTestTags::Kind_Fire), Started));
			TestFalse(TEXT("Fire that still does something"), ModularDamageRules::CameDownToZero(MakeRulesAmount(1.0f, ModularDamageTestTags::Kind_Fire), Started));
			TestFalse(TEXT("The same effect of another kind, which started at 0"), ModularDamageRules::CameDownToZero(MakeRulesAmount(0.0f, ModularDamageTestTags::Kind_Stun), Started));
			TestTrue(TEXT("Fire that is 0 now, and another kind since"), ModularDamageRules::CameDownToZero(MakeRulesAmount(0.0f, ModularDamageTestTags::Kind_Cut), Started));

			FModularHitAmount Added = MakeRulesAmount(0.0f, ModularDamageTestTags::Kind_Fire);
			Added.Effect = UModularTestEffect_Stun::StaticClass();
			TestFalse(TEXT("An effect that was added at 0"), ModularDamageRules::CameDownToZero(Added, Started));
		});
	});

	Describe("Triggers", [this]()
	{
		It("tells a trigger from a body", [this]()
		{
			// With Unreal's own profiles, as that's what designers pick.
			for (const FName Profile : { TEXT("Trigger"), TEXT("OverlapAll"), TEXT("OverlapAllDynamic"), TEXT("OverlapOnlyPawn") })
			{
				TestTrue(FString::Printf(TEXT("%s is a trigger"), *Profile.ToString()), ModularDamageRules::IsTrigger(MakePart(Profile)));
			}
			for (const FName Profile : { TEXT("Pawn"), TEXT("CharacterMesh"), TEXT("BlockAll"), TEXT("BlockAllDynamic"), TEXT("PhysicsActor"), TEXT("Ragdoll") })
			{
				TestFalse(FString::Printf(TEXT("%s is a trigger"), *Profile.ToString()), ModularDamageRules::IsTrigger(MakePart(Profile)));
			}
		});

		It("takes the capsule of someone whom other pawns can walk through for a body", [this]()
		{
			UBoxComponent& Capsule = MakePart(TEXT("Pawn"));
			Capsule.SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			Capsule.SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
			TestFalse(TEXT("Blocks the world, overlaps pawns"), ModularDamageRules::IsTrigger(Capsule));
		});

		It("takes a hit box that only answers a project's own channel for a body", [this]()
		{
			UBoxComponent& HitBox = MakePart(TEXT("OverlapAllDynamic"));
			HitBox.SetCollisionResponseToAllChannels(ECR_Ignore);
			HitBox.SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Block);
			TestFalse(TEXT("Blocks a project's channel, ignores the rest"), ModularDamageRules::IsTrigger(HitBox));
		});
	});

	Describe("Effects that can't take the amount", [this]()
	{
		It("finds an effect with only fixed modifiers", [this]()
		{
			TestTrue(TEXT("A fixed 30"), ModularDamageRules::IgnoresAmount(*MakeEffect(FScalableFloat(30.0f))));
			TestTrue(TEXT("A Set By Caller with another tag"), ModularDamageRules::IgnoresAmount(*MakeEffect(MakeSetByCaller(ModularDamageTestTags::Kind_Fire))));
		});

		It("leaves out every effect that might take it", [this]()
		{
			const FGameplayTag HitAmount = ModularDamageTags::Hit_Amount;
			TestFalse(TEXT("A Set By Caller with Hit.Amount"), ModularDamageRules::IgnoresAmount(*MakeEffect(MakeSetByCaller(HitAmount))));
			TestFalse(TEXT("A Custom Calculation Class"), ModularDamageRules::IgnoresAmount(*MakeEffect(FCustomCalculationBasedFloat())));

			UGameplayEffect* Lasting = MakeEffect(FScalableFloat(30.0f));
			Lasting->DurationPolicy = EGameplayEffectDurationType::HasDuration;
			TestTrue(TEXT("A fixed duration"), ModularDamageRules::IgnoresAmount(*Lasting));
			Lasting->DurationMagnitude = MakeSetByCaller(HitAmount);
			TestFalse(TEXT("A duration by the amount"), ModularDamageRules::IgnoresAmount(*Lasting));
			Lasting->DurationPolicy = EGameplayEffectDurationType::Instant;
			TestTrue(TEXT("A duration that no longer counts"), ModularDamageRules::IgnoresAmount(*Lasting));

			UGameplayEffect* Executing = MakeEffect(FScalableFloat(30.0f));
			Executing->Executions.AddDefaulted();
			TestFalse(TEXT("An Execution"), ModularDamageRules::IgnoresAmount(*Executing));

			TestFalse(TEXT("No modifiers"), ModularDamageRules::IgnoresAmount(*NewObject<UGameplayEffect>(GetTransientPackage())));
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
