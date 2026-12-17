#include "ModularVitalRules.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

#include "ModularVitalDefinition.h"
#include "ModularVitalSets.h"
#include "ModularVitalsTags.h"

namespace
{
	FModularVitalStatus MakeStatus(float MinFraction)
	{
		FModularVitalStatus Status;
		Status.MinFraction = MinFraction;
		return Status;
	}

	/** Stamina's statuses in a survival game, listed out of order: Rested from 70%, Winded from 30%, Exhausted from 0. */
	TArray<FModularVitalStatus> MakeStaminaStatuses()
	{
		return { MakeStatus(0.3f), MakeStatus(0.7f), MakeStatus(0.0f) };
	}
}

BEGIN_DEFINE_SPEC(FModularVitalRulesSpec, "ModularVitals.Rules", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FModularVitalRulesSpec)

void FModularVitalRulesSpec::Define()
{
	Describe("Limits (R1)", [this]()
	{
		It("keeps the maximum at 1 or more", [this]()
		{
			TestEqual(TEXT("0 becomes 1"), ModularVitalRules::ClampMaxValue(0.0f), 1.0f, 0.001f);
			TestEqual(TEXT("A negative maximum becomes 1"), ModularVitalRules::ClampMaxValue(-20.0f), 1.0f, 0.001f);
			TestEqual(TEXT("150 stays 150"), ModularVitalRules::ClampMaxValue(150.0f), 150.0f, 0.001f);
		});

		It("keeps the value within 0 and the maximum", [this]()
		{
			TestEqual(TEXT("Below 0 becomes 0"), ModularVitalRules::ClampValue(-10.0f, 100.0f, false), 0.0f, 0.001f);
			TestEqual(TEXT("Above the maximum becomes the maximum"), ModularVitalRules::ClampValue(150.0f, 100.0f, false), 100.0f, 0.001f);
			TestEqual(TEXT("Within stays"), ModularVitalRules::ClampValue(42.5f, 100.0f, false), 42.5f, 0.001f);
		});
	});

	Describe("Gain and loss (R2)", [this]()
	{
		It("adds a gain and takes a loss", [this]()
		{
			TestEqual(TEXT("A heal of 30 from 50"), ModularVitalRules::ApplyAmount(50.0f, 30.0f, 100.0f, false), 80.0f, 0.001f);
			TestEqual(TEXT("A hit of 30 from 50"), ModularVitalRules::ApplyAmount(50.0f, -30.0f, 100.0f, false), 20.0f, 0.001f);
		});

		It("keeps the result within the limits", [this]()
		{
			TestEqual(TEXT("A heal of 80 from 50 stops at the maximum"), ModularVitalRules::ApplyAmount(50.0f, 80.0f, 100.0f, false), 100.0f, 0.001f);
			TestEqual(TEXT("A hit of 70 from 50 stops at 0"), ModularVitalRules::ApplyAmount(50.0f, -70.0f, 100.0f, false), 0.0f, 0.001f);
		});
	});

	Describe("Stays empty (R5)", [this]()
	{
		It("keeps a locked vital at 0 whatever is written", [this]()
		{
			TestEqual(TEXT("A direct write of 50"), ModularVitalRules::ClampValue(50.0f, 100.0f, true), 0.0f, 0.001f);
			TestEqual(TEXT("A heal of 50"), ModularVitalRules::ApplyAmount(0.0f, 50.0f, 100.0f, true), 0.0f, 0.001f);
		});

		It("stops regeneration while locked", [this]()
		{
			TestFalse(TEXT("Locked"), ModularVitalRules::ShouldRegenerate(0.0f, 100.0f, 5.0f, true, false, false));
		});
	});

	Describe("When the maximum changes (R6)", [this]()
	{
		It("Keep Value only brings the value down when it is above the new maximum", [this]()
		{
			TestEqual(TEXT("100 to 150 keeps 50"), ModularVitalRules::ValueAfterMaxChange(EModularVitalMaxChange::KeepValue, 50.0f, 100.0f, 150.0f), 50.0f, 0.001f);
			TestEqual(TEXT("100 to 60 brings 80 down to 60"), ModularVitalRules::ValueAfterMaxChange(EModularVitalMaxChange::KeepValue, 80.0f, 100.0f, 60.0f), 60.0f, 0.001f);
			TestEqual(TEXT("100 to 60 keeps 40"), ModularVitalRules::ValueAfterMaxChange(EModularVitalMaxChange::KeepValue, 40.0f, 100.0f, 60.0f), 40.0f, 0.001f);
		});

		It("Keep Fraction keeps the same part of the maximum, up or down", [this]()
		{
			TestEqual(TEXT("Half of 100 becomes half of 200"), ModularVitalRules::ValueAfterMaxChange(EModularVitalMaxChange::KeepFraction, 50.0f, 100.0f, 200.0f), 100.0f, 0.001f);
			TestEqual(TEXT("Half of 100 becomes half of 50"), ModularVitalRules::ValueAfterMaxChange(EModularVitalMaxChange::KeepFraction, 50.0f, 100.0f, 50.0f), 25.0f, 0.001f);
			TestEqual(TEXT("Full stays full"), ModularVitalRules::ValueAfterMaxChange(EModularVitalMaxChange::KeepFraction, 100.0f, 100.0f, 130.0f), 130.0f, 0.001f);
		});

		It("Add Difference adds a rise and only brings the value down when it is above a lower maximum", [this]()
		{
			TestEqual(TEXT("100 to 150 adds 50"), ModularVitalRules::ValueAfterMaxChange(EModularVitalMaxChange::AddDifference, 50.0f, 100.0f, 150.0f), 100.0f, 0.001f);
			TestEqual(TEXT("100 to 80 brings 90 down to 80"), ModularVitalRules::ValueAfterMaxChange(EModularVitalMaxChange::AddDifference, 90.0f, 100.0f, 80.0f), 80.0f, 0.001f);
			TestEqual(TEXT("100 to 80 keeps 50"), ModularVitalRules::ValueAfterMaxChange(EModularVitalMaxChange::AddDifference, 50.0f, 100.0f, 80.0f), 50.0f, 0.001f);
		});
	});

	Describe("Regeneration", [this]()
	{
		It("waits its delay after a loss, and never before the first", [this]()
		{
			TestFalse(TEXT("No loss yet"), ModularVitalRules::IsWaitingAfterLoss(false, 0.0, 3.0f));
			TestTrue(TEXT("1 second after a loss, with a 3 second delay"), ModularVitalRules::IsWaitingAfterLoss(true, 1.0, 3.0f));
			TestFalse(TEXT("3 seconds after a loss, with a 3 second delay"), ModularVitalRules::IsWaitingAfterLoss(true, 3.0, 3.0f));
			TestFalse(TEXT("No delay"), ModularVitalRules::IsWaitingAfterLoss(true, 0.0, 0.0f));
		});

		It("takes a step only when it has somewhere to go", [this]()
		{
			TestTrue(TEXT("Below the maximum"), ModularVitalRules::ShouldRegenerate(50.0f, 100.0f, 5.0f, false, false, false));
			TestFalse(TEXT("At the maximum"), ModularVitalRules::ShouldRegenerate(100.0f, 100.0f, 5.0f, false, false, false));
			TestTrue(TEXT("Draining above 0"), ModularVitalRules::ShouldRegenerate(50.0f, 100.0f, -5.0f, false, false, false));
			TestFalse(TEXT("Draining at 0"), ModularVitalRules::ShouldRegenerate(0.0f, 100.0f, -5.0f, false, false, false));
			TestFalse(TEXT("A rate of 0"), ModularVitalRules::ShouldRegenerate(50.0f, 100.0f, 0.0f, false, false, false));
		});

		It("pauses for a blocking tag and during the delay", [this]()
		{
			TestFalse(TEXT("Blocked by a tag"), ModularVitalRules::ShouldRegenerate(50.0f, 100.0f, 5.0f, false, true, false));
			TestFalse(TEXT("Waiting after a loss"), ModularVitalRules::ShouldRegenerate(50.0f, 100.0f, 5.0f, false, false, true));
		});

		It("moves by the rate times the time, within the limits", [this]()
		{
			TestEqual(TEXT("10 a second for half a second"), ModularVitalRules::RegenerationStep(50.0f, 100.0f, 10.0f, 0.5f), 55.0f, 0.001f);
			TestEqual(TEXT("Stops at the maximum"), ModularVitalRules::RegenerationStep(98.0f, 100.0f, 10.0f, 1.0f), 100.0f, 0.001f);
			TestEqual(TEXT("A drain stops at 0"), ModularVitalRules::RegenerationStep(2.0f, 100.0f, -5.0f, 1.0f), 0.0f, 0.001f);
		});
	});

	Describe("Statuses", [this]()
	{
		It("shows the one with the highest Min Fraction the fill meets", [this]()
		{
			const TArray<FModularVitalStatus> Statuses = MakeStaminaStatuses();
			TestEqual(TEXT("Full shows Rested"), ModularVitalRules::FindStatus(Statuses, 1.0f), 1);
			TestEqual(TEXT("70% shows Rested"), ModularVitalRules::FindStatus(Statuses, 0.7f), 1);
			TestEqual(TEXT("50% shows Winded"), ModularVitalRules::FindStatus(Statuses, 0.5f), 0);
			TestEqual(TEXT("Empty shows Exhausted"), ModularVitalRules::FindStatus(Statuses, 0.0f), 2);
		});

		It("shows none when no status is met", [this]()
		{
			const TArray<FModularVitalStatus> Statuses = { MakeStatus(0.25f) };
			TestEqual(TEXT("10% meets none"), ModularVitalRules::FindStatus(Statuses, 0.1f), static_cast<int32>(INDEX_NONE));
			TestEqual(TEXT("No statuses"), ModularVitalRules::FindStatus(TArray<FModularVitalStatus>(), 0.5f), static_cast<int32>(INDEX_NONE));
		});

		It("shows the first of two with the same Min Fraction", [this]()
		{
			const TArray<FModularVitalStatus> Statuses = { MakeStatus(0.5f), MakeStatus(0.5f) };
			TestEqual(TEXT("The first"), ModularVitalRules::FindStatus(Statuses, 0.8f), 0);
		});

		It("finds the same status through a definition", [this]()
		{
			TStrongObjectPtr<UModularVitalDefinition> Definition(NewObject<UModularVitalDefinition>(GetTransientPackage()));
			Definition->Statuses = MakeStaminaStatuses();
			TestTrue(TEXT("50% shows Winded"), Definition->FindStatus(0.5f) == &Definition->Statuses[0]);
			Definition->Statuses = { MakeStatus(0.25f) };
			TestTrue(TEXT("10% shows none"), Definition->FindStatus(0.1f) == nullptr);
		});

		It("works out the fill from the value and the maximum", [this]()
		{
			TestEqual(TEXT("50 of 100"), ModularVitalRules::GetFraction(50.0f, 100.0f), 0.5f, 0.001f);
			TestEqual(TEXT("A maximum of 0"), ModularVitalRules::GetFraction(5.0f, 0.0f), 0.0f, 0.001f);
			TestEqual(TEXT("Above the maximum"), ModularVitalRules::GetFraction(150.0f, 100.0f), 1.0f, 0.001f);
		});
	});

	Describe("Console arguments", [this]()
	{
		It("matches a vital by its full tag or its last part, in any case", [this]()
		{
			TestTrue(TEXT("Full tag"), ModularVitalRules::MatchesVitalName(TEXT("Vital.Health"), TEXT("Vital.Health")));
			TestTrue(TEXT("Last part, lower case"), ModularVitalRules::MatchesVitalName(TEXT("Vital.Health"), TEXT("health")));
			TestFalse(TEXT("First part"), ModularVitalRules::MatchesVitalName(TEXT("Vital.Health"), TEXT("Vital")));
			TestFalse(TEXT("Part of a word"), ModularVitalRules::MatchesVitalName(TEXT("Vital.Health"), TEXT("Heal")));
			TestFalse(TEXT("Nothing"), ModularVitalRules::MatchesVitalName(TEXT("Vital.Health"), TEXT("")));
		});

		It("finds the vital an argument names among an actor's vitals", [this]()
		{
			FGameplayTagContainer Vitals;
			Vitals.AddTag(ModularVitalsTags::Vital_Health);
			Vitals.AddTag(ModularVitalsTags::Vital_Stamina);
			TestTrue(TEXT("stamina"), ModularVitalRules::FindVitalByName(Vitals, TEXT("stamina")) == FGameplayTag(ModularVitalsTags::Vital_Stamina));
			TestFalse(TEXT("A vital the actor doesn't have"), ModularVitalRules::FindVitalByName(Vitals, TEXT("Mana")).IsValid());
		});

		It("takes numbers and refuses anything else", [this]()
		{
			TestTrue(TEXT("30"), ModularVitalRules::IsNumberArgument(TEXT("30")));
			TestTrue(TEXT("-12.5"), ModularVitalRules::IsNumberArgument(TEXT("-12.5")));
			TestTrue(TEXT("+5"), ModularVitalRules::IsNumberArgument(TEXT("+5")));
			TestTrue(TEXT(".5"), ModularVitalRules::IsNumberArgument(TEXT(".5")));
			TestFalse(TEXT("abc"), ModularVitalRules::IsNumberArgument(TEXT("abc")));
			TestFalse(TEXT("-"), ModularVitalRules::IsNumberArgument(TEXT("-")));
			TestFalse(TEXT("Nothing"), ModularVitalRules::IsNumberArgument(TEXT("")));
			TestFalse(TEXT("1-2"), ModularVitalRules::IsNumberArgument(TEXT("1-2")));
			TestFalse(TEXT("1.2.3"), ModularVitalRules::IsNumberArgument(TEXT("1.2.3")));
		});
	});

	Describe("Numbers a widget shows", [this]()
	{
		It("rounds values up, so a sliver never reads as none", [this]()
		{
			TestEqual(TEXT("0.2"), ModularVitalRules::RoundUpForDisplay(0.2f), 1);
			TestEqual(TEXT("99.1"), ModularVitalRules::RoundUpForDisplay(99.1f), 100);
			TestEqual(TEXT("100"), ModularVitalRules::RoundUpForDisplay(100.0f), 100);
			TestEqual(TEXT("0"), ModularVitalRules::RoundUpForDisplay(0.0f), 0);
		});

		It("rounds the percent up, and reads 100 when full and 0 when empty", [this]()
		{
			TestEqual(TEXT("A sliver"), ModularVitalRules::PercentForDisplay(0.001f), 1);
			TestEqual(TEXT("Half"), ModularVitalRules::PercentForDisplay(0.5f), 50);
			TestEqual(TEXT("Full"), ModularVitalRules::PercentForDisplay(1.0f), 100);
			TestEqual(TEXT("Empty"), ModularVitalRules::PercentForDisplay(0.0f), 0);
		});
	});

	Describe("Vital sets", [this]()
	{
		It("declare each vital with its value, maximum, gain and loss", [this]()
		{
			const FModularVitalAttributes* Health = GetDefault<UModularHealthSet>()->FindVital(ModularVitalsTags::Vital_Health);
			TestTrue(TEXT("Health is declared"), Health != nullptr);
			if (Health)
			{
				TestTrue(TEXT("Value"), Health->Value == UModularHealthSet::GetHealthAttribute());
				TestTrue(TEXT("Maximum"), Health->Max == UModularHealthSet::GetMaxHealthAttribute());
				TestTrue(TEXT("Gain"), Health->Gain == UModularHealthSet::GetHealingAttribute());
				TestTrue(TEXT("Loss"), Health->Loss == UModularHealthSet::GetDamageAttribute());
			}
			TestTrue(TEXT("Stamina"), GetDefault<UModularStaminaSet>()->FindVital(ModularVitalsTags::Vital_Stamina) != nullptr);
			TestTrue(TEXT("Mana"), GetDefault<UModularManaSet>()->FindVital(ModularVitalsTags::Vital_Mana) != nullptr);
			TestTrue(TEXT("Oxygen"), GetDefault<UModularOxygenSet>()->FindVital(ModularVitalsTags::Vital_Oxygen) != nullptr);
			TestTrue(TEXT("The stamina set holds no health"), GetDefault<UModularStaminaSet>()->FindVital(ModularVitalsTags::Vital_Health) == nullptr);
		});

		It("find the set class that declares a vital", [this]()
		{
			const UClass* HealthClass = UModularVitalSet::FindSetClassFor(ModularVitalsTags::Vital_Health);
			TestTrue(TEXT("Health"), HealthClass && HealthClass->IsChildOf(UModularHealthSet::StaticClass()));
			const UClass* OxygenClass = UModularVitalSet::FindSetClassFor(ModularVitalsTags::Vital_Oxygen);
			TestTrue(TEXT("Oxygen"), OxygenClass && OxygenClass->IsChildOf(UModularOxygenSet::StaticClass()));
			TestTrue(TEXT("No vital"), UModularVitalSet::FindSetClassFor(FGameplayTag()) == nullptr);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
