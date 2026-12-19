#include "Hades/Condition/HadesConditionMath.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

BEGIN_DEFINE_SPEC(FHadesConditionSpec, "Hades.Condition", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	static constexpr float StepSeconds = 1.0f / 60.0f;

	/** Moves the heart on for Seconds at Beats Per Minute, a frame at a time, and returns how many spikes it passed. */
	int32 AdvanceFor(FHadesHeart& Heart, float Seconds, float BeatsPerMinute, float Unevenness, FRandomStream& Random) const
	{
		int32 Spikes = 0;
		for (int32 Index = 0; Index < FMath::RoundToInt(Seconds / StepSeconds); ++Index)
		{
			Spikes += Heart.Advance(StepSeconds, BeatsPerMinute, Unevenness, Random);
		}
		return Spikes;
	}
END_DEFINE_SPEC(FHadesConditionSpec)

void FHadesConditionSpec::Define()
{
	Describe("Heart", [this]()
	{
		It("counts a spike once, on the frame that passes it", [this]()
		{
			FRandomStream Random(0x5EED);
			FHadesHeart Heart;
			Heart.Phase = 0.95;
			Heart.LastChosenBeat = 1.0;

			TestEqual(TEXT("The frame that passes the spike"), Heart.Advance(0.1f, 60.0f, 0.0f, Random), 1);
			TestEqual(TEXT("The frame after it"), Heart.Advance(0.1f, 60.0f, 0.0f, Random), 0);
		});

		It("counts one spike a beat over many beats", [this]()
		{
			FRandomStream Random(0x5EED);
			FHadesHeart Heart;
			TestEqual(TEXT("Ten seconds at 60 beats a minute"), AdvanceFor(Heart, 10.0f, 60.0f, 0.0f, Random), 10);
		});

		It("wraps at 4095 and counts the spike there once", [this]()
		{
			FRandomStream Random(0x5EED);
			FHadesHeart Heart;
			Heart.Phase = 4094.95;
			Heart.LastChosenBeat = 4095.0;

			TestEqual(TEXT("The spike at the wrap"), Heart.Advance(0.1f, 60.0f, 0.0f, Random), 1);
			TestEqual(TEXT("Wrapped back to the start"), Heart.Phase, 0.05, 0.000001);
			TestEqual(TEXT("The beat chosen last wrapped with it"), Heart.LastChosenBeat, 0.0, 0.000001);
			TestEqual(TEXT("No spike again after the wrap"), Heart.Advance(0.1f, 60.0f, 0.0f, Random), 0);
			TestEqual(TEXT("The next spike"), AdvanceFor(Heart, 1.0f, 60.0f, 0.0f, Random), 1);
		});

		It("keeps an even beat without unevenness", [this]()
		{
			FRandomStream Random(0x5EED);
			FHadesHeart Heart;
			AdvanceFor(Heart, 5.0f, 120.0f, 0.0f, Random);
			TestEqual(TEXT("Every beat its even length"), Heart.Stretch, 1.0f);
		});

		It("chooses a beat's length half way between spikes, and keeps it for the whole beat", [this]()
		{
			FRandomStream Random(0x5EED);
			FHadesHeart Heart;
			Heart.Phase = 0.45;

			Heart.Advance(0.1f, 60.0f, 1.0f, Random);
			const float Chosen = Heart.Stretch;
			TestTrue(TEXT("At most a little early or late"), Chosen >= 0.72f && Chosen <= 1.28f);

			// Up to just before the next half way point, 1.5.
			while (Heart.Phase + 0.05 / Heart.Stretch < 1.45)
			{
				Heart.Advance(0.05f, 60.0f, 1.0f, Random);
			}
			TestEqual(TEXT("The same length all beat"), Heart.Stretch, Chosen);
		});

		It("counts the beats since the last hit", [this]()
		{
			FRandomStream Random(0x5EED);
			FHadesHeart Heart;
			TestEqual(TEXT("No hit yet"), Heart.HitAge, FHadesHeart::NoHitAge);

			Heart.Hit();
			TestEqual(TEXT("At the hit"), Heart.HitAge, 0.0f);

			AdvanceFor(Heart, 2.0f, 60.0f, 0.0f, Random);
			TestEqual(TEXT("Two beats later"), Heart.HitAge, 2.0f, 0.001f);
		});
	});

	Describe("Beats", [this]()
	{
		It("puts the panel's beat at the spikes", [this]()
		{
			TestEqual(TEXT("At a spike"), HadesCondition::GetPanelBeat(7.0), 1.0f, 0.0001f);
			TestEqual(TEXT("Half way between spikes"), HadesCondition::GetPanelBeat(7.5), 0.0f, 0.0001f);
			TestEqual(TEXT("Just before a spike"), HadesCondition::GetPanelBeat(6.97), 0.832f, 0.001f);
			TestEqual(TEXT("Just after a spike, as just before it"), HadesCondition::GetPanelBeat(7.03), HadesCondition::GetPanelBeat(6.97), 0.0001f);
		});

		It("fades the weak pulse out between 80 and 90 beats a minute", [this]()
		{
			TestEqual(TEXT("At 70"), HadesCondition::GetOverlayBeat(100.36, 70.0f), 0.55f, 0.001f);
			TestEqual(TEXT("At 85"), HadesCondition::GetOverlayBeat(100.36, 85.0f), 0.275f, 0.001f);
			TestEqual(TEXT("At 95"), HadesCondition::GetOverlayBeat(100.36, 95.0f), 0.0f, 0.001f);
		});

		It("fades the whole beat out between 170 and 180 beats a minute", [this]()
		{
			TestEqual(TEXT("At 160"), HadesCondition::GetOverlayBeat(100.08, 160.0f), 1.0f, 0.001f);
			TestEqual(TEXT("At 175"), HadesCondition::GetOverlayBeat(100.08, 175.0f), 0.5f, 0.001f);
			TestEqual(TEXT("At 185"), HadesCondition::GetOverlayBeat(100.08, 185.0f), 0.0f, 0.001f);
		});

		It("is smooth across a beat's start", [this]()
		{
			TestEqual(TEXT("At 120"), HadesCondition::GetOverlayBeat(11.9999, 120.0f), HadesCondition::GetOverlayBeat(12.0001, 120.0f), 0.005f);
			TestEqual(TEXT("At 70"), HadesCondition::GetOverlayBeat(11.9999, 70.0f), HadesCondition::GetOverlayBeat(12.0001, 70.0f), 0.005f);
			TestEqual(TEXT("On the way up to the strong pulse"), HadesCondition::GetOverlayBeat(12.0001, 120.0f), 0.272f, 0.001f);
		});
	});

	Describe("Strength", [this]()
	{
		It("comes in from Starts Below to Full Strength At", [this]()
		{
			TestEqual(TEXT("Above Starts Below"), HadesCondition::GetOverlayStrength(0.9f, 0.6f, 0.2f), 0.0f, 0.0001f);
			TestEqual(TEXT("At Starts Below"), HadesCondition::GetOverlayStrength(0.6f, 0.6f, 0.2f), 0.0f, 0.0001f);
			TestEqual(TEXT("Half way"), HadesCondition::GetOverlayStrength(0.4f, 0.6f, 0.2f), 0.5f, 0.0001f);
			TestEqual(TEXT("At Full Strength At"), HadesCondition::GetOverlayStrength(0.2f, 0.6f, 0.2f), 1.0f, 0.0001f);
			TestEqual(TEXT("Below Full Strength At"), HadesCondition::GetOverlayStrength(0.05f, 0.6f, 0.2f), 1.0f, 0.0001f);
		});

		It("weighs the look by the player's Screen Effects setting", [this]()
		{
			TestEqual(TEXT("Effects 1, at a beat"), HadesCondition::GetLookWeight(0.8f, 1.0f, 0.25f, 1.0f), 0.8f, 0.0001f);
			TestEqual(TEXT("Effects 1, between beats"), HadesCondition::GetLookWeight(1.0f, 0.0f, 0.25f, 1.0f), 0.929f, 0.001f);
			TestEqual(TEXT("Effects 0, at a beat"), HadesCondition::GetLookWeight(0.8f, 1.0f, 0.25f, 0.0f), 0.4f, 0.0001f);
			TestEqual(TEXT("Effects 0, between beats"), HadesCondition::GetLookWeight(0.8f, 0.0f, 0.25f, 0.0f), 0.4f, 0.0001f);
			TestEqual(TEXT("Never above 1"), HadesCondition::GetLookWeight(1.0f, 1.0f, 0.25f, 1.0f), 1.0f, 0.0001f);
		});
	});

	Describe("Hit side", [this]()
	{
		It("tells left, right and behind apart", [this]()
		{
			const FVector View = FVector::ZeroVector;
			const FRotator Ahead = FRotator(0.0, 0.0, 0.0);

			const FVector2D Left = HadesCondition::GetHitSide(View, Ahead, FVector(0.0, -100.0, 0.0));
			TestEqual(TEXT("Left X"), Left.X, -1.0, 0.001);
			TestEqual(TEXT("Left Y"), Left.Y, 0.0, 0.001);

			const FVector2D Right = HadesCondition::GetHitSide(View, Ahead, FVector(0.0, 100.0, 0.0));
			TestEqual(TEXT("Right X"), Right.X, 1.0, 0.001);
			TestEqual(TEXT("Right Y"), Right.Y, 0.0, 0.001);

			const FVector2D Behind = HadesCondition::GetHitSide(View, Ahead, FVector(-100.0, 0.0, 0.0));
			TestEqual(TEXT("Behind X"), Behind.X, 0.0, 0.001);
			TestEqual(TEXT("Behind Y"), Behind.Y, -1.0, 0.001);

			const FVector2D BehindLeft = HadesCondition::GetHitSide(View, Ahead, FVector(-100.0, -100.0, 0.0));
			TestEqual(TEXT("Behind and left X"), BehindLeft.X, -0.7071, 0.001);
			TestEqual(TEXT("Behind and left Y"), BehindLeft.Y, -0.7071, 0.001);
		});

		It("lights every side for a hit from ahead, above or the player's own place", [this]()
		{
			const FVector View(0.0, 0.0, 160.0);
			const FRotator Ahead = FRotator(0.0, 0.0, 0.0);
			TestEqual(TEXT("Ahead"), HadesCondition::GetHitSide(View, Ahead, FVector(100.0, 0.0, 160.0)).Size(), 0.0, 0.001);
			TestEqual(TEXT("Straight above"), HadesCondition::GetHitSide(View, Ahead, FVector(0.0, 0.0, 500.0)).Size(), 0.0, 0.001);
			TestEqual(TEXT("From where the player stands"), HadesCondition::GetHitSide(View, Ahead, View).Size(), 0.0, 0.001);
		});

		It("turns with the view", [this]()
		{
			// Facing along Y, a source along X is on the left.
			const FVector2D Side = HadesCondition::GetHitSide(FVector::ZeroVector, FRotator(0.0, 90.0, 0.0), FVector(100.0, 0.0, 0.0));
			TestEqual(TEXT("X"), Side.X, -1.0, 0.001);
			TestEqual(TEXT("Y"), Side.Y, 0.0, 0.001);
		});
	});

	Describe("Healing choice", [this]()
	{
		It("picks the smallest item that is enough", [this]()
		{
			const TArray<float> Amounts = { 25.0f, 50.0f, 100.0f };
			TestEqual(TEXT("40 missing"), HadesCondition::ChooseHealingItem(Amounts, 40.0f), 1);
			TestEqual(TEXT("Exactly enough"), HadesCondition::ChooseHealingItem(Amounts, 50.0f), 1);
			TestEqual(TEXT("10 missing"), HadesCondition::ChooseHealingItem(Amounts, 10.0f), 0);
		});

		It("picks the largest item when none is enough", [this]()
		{
			const TArray<float> Amounts = { 25.0f, 100.0f, 50.0f };
			TestEqual(TEXT("150 missing"), HadesCondition::ChooseHealingItem(Amounts, 150.0f), 1);
		});

		It("picks the first of equal items", [this]()
		{
			const TArray<float> Enough = { 50.0f, 25.0f, 50.0f };
			TestEqual(TEXT("Two equal items that are enough"), HadesCondition::ChooseHealingItem(Enough, 40.0f), 0);

			const TArray<float> NotEnough = { 30.0f, 30.0f };
			TestEqual(TEXT("Two equal items that aren't enough"), HadesCondition::ChooseHealingItem(NotEnough, 100.0f), 0);
		});

		It("picks nothing from no items", [this]()
		{
			const TArray<float> None;
			TestEqual(TEXT("No items"), HadesCondition::ChooseHealingItem(None, 40.0f), static_cast<int32>(INDEX_NONE));
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
