#include "ModularDamageSet.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "ModularDamageTestTypes.h"
#include "ModularDamageTestWorld.h"

BEGIN_DEFINE_SPEC(FModularDamageSetSpec, "ModularDamage.DamageSet", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	static TArray<FGameplayAttribute> GetAttributes()
	{
		return {
			UModularDamageSet::GetDamageDealtAttribute(), UModularDamageSet::GetDamageTakenAttribute(),
			UModularDamageSet::GetHealingDealtAttribute(), UModularDamageSet::GetHealingTakenAttribute()
		};
	}

	TUniquePtr<FModularDamageTestWorld> World;
END_DEFINE_SPEC(FModularDamageSetSpec)

void FModularDamageSetSpec::Define()
{
	BeforeEach([this]()
	{
		World = MakeUnique<FModularDamageTestWorld>(*this);
	});

	AfterEach([this]()
	{
		World.Reset();
	});

	It("starts at 1 for everything", [this]()
	{
		const UAbilitySystemComponent& AbilitySystem = World->GetAbilitySystem(World->AddCharacter());
		for (const FGameplayAttribute& Attribute : GetAttributes())
		{
			TestEqual(Attribute.GetName(), AbilitySystem.GetNumericAttribute(Attribute), 1.0f);
		}
	});

	It("never goes below 0, so no hit turns into its opposite", [this]()
	{
		AActor& Character = World->AddCharacter();
		UAbilitySystemComponent& AbilitySystem = World->GetAbilitySystem(Character);
		for (const FGameplayAttribute& Attribute : GetAttributes())
		{
			World->AddMultiplier(Character, Attribute, -2.0f);
			TestEqual(Attribute.GetName() + TEXT(", with an effect of x -2"), AbilitySystem.GetNumericAttribute(Attribute), 0.0f);
			AbilitySystem.SetNumericAttributeBase(Attribute, -3.0f);
			TestEqual(Attribute.GetName() + TEXT(", set to -3"), AbilitySystem.GetNumericAttributeBase(Attribute), 0.0f);
		}
	});

	It("does no damage for multipliers below 0 that only count for some hits, not even for two of them", [this]()
	{
		AActor& User = World->AddCharacter();
		AActor& Target = World->AddCharacter();
		World->AddMultiplier(User, UModularDamageSet::GetDamageDealtAttribute(), -2.0f, ModularDamageTestTags::Kind_Fire);
		World->AddMultiplier(Target, UModularDamageSet::GetDamageTakenAttribute(), -2.0f, ModularDamageTestTags::Kind_Fire);
		World->TestAmount(TEXT("20 fire, x -2 x -2"), 0.0f, Target, World->MakeHitEffect(20.0f, ModularDamageTestTags::Kind_Fire), World->MakeSource(User));
		World->TestAmount(TEXT("20 by a blade"), 20.0f, Target, World->MakeHitEffect(20.0f, ModularDamageTestTags::Kind_Cut), World->MakeSource(User));
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
