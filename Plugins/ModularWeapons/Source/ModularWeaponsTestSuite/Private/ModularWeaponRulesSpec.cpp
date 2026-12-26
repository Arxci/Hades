#include "ModularWeaponRules.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

namespace
{
	/** The attacks of someone who holds the trigger from 0 on, at a frame rate. */
	int32 CountAttacksWhileHeld(double Interval, double FramesPerSecond, double Seconds)
	{
		int32 Attacks = 0;
		double DueTime = 0.0;
		double LastFrameTime = 0.0;
		for (int32 Frame = 0; Frame / FramesPerSecond < Seconds; ++Frame)
		{
			const double Now = Frame / FramesPerSecond;
			while (ModularWeaponRules::IsDue(Now, DueTime))
			{
				DueTime = ModularWeaponRules::GetNextAttackTime(Now, ModularWeaponRules::GetAttackTime(Now, LastFrameTime, DueTime), Interval);
				++Attacks;
			}
			LastFrameTime = Now;
		}
		return Attacks;
	}

	/** How often an amount comes out of a value before there's too little left. */
	int32 CountPayments(float Value, float Amount)
	{
		int32 Payments = 0;
		while (ModularWeaponRules::IsEnough(Value, Amount))
		{
			Value = ModularWeaponRules::TakeAway(Value, Amount);
			++Payments;
		}
		return Payments;
	}

	/** How far something turned after some frames, when it takes its share of what's left in each of them. */
	float TurnInFrames(float Angle, float Seconds, float FrameTime, int32 Frames)
	{
		float Left = Angle;
		float SecondsLeft = Seconds;
		for (int32 Frame = 0; Frame < Frames; ++Frame)
		{
			Left -= Left * ModularWeaponRules::GetShareOfRest(FrameTime, SecondsLeft);
			SecondsLeft -= FrameTime;
		}
		return Angle - Left;
	}
}

BEGIN_DEFINE_SPEC(FModularWeaponRulesSpec, "ModularWeapons.Rules", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FModularWeaponRulesSpec)

void FModularWeaponRulesSpec::Define()
{
	Describe("A number", [this]()
	{
		It("counts as 0 when it isn't one, such as after a division by 0", [this]()
		{
			TestEqual(TEXT("A number"), ModularWeaponRules::MakeSafe(2.5f), 2.5f);
			TestEqual(TEXT("Not a number"), ModularWeaponRules::MakeSafe(std::numeric_limits<float>::quiet_NaN()), 0.0f);
			TestEqual(TEXT("Endless"), ModularWeaponRules::MakeSafe(std::numeric_limits<float>::infinity()), 0.0f);
		});

		It("that a weapon keeps never goes below 0", [this]()
		{
			TestEqual(TEXT("Above 0"), ModularWeaponRules::ClampKeptValue(12.5f), 12.5f);
			TestEqual(TEXT("Below 0"), ModularWeaponRules::ClampKeptValue(-3.0f), 0.0f);
			TestEqual(TEXT("Not a number"), ModularWeaponRules::ClampKeptValue(std::numeric_limits<float>::quiet_NaN()), 0.0f);
		});

		It("that a weapon keeps lasts as often as a designer counts", [this]()
		{
			TestEqual(TEXT("0.1 out of 1"), CountPayments(1.0f, 0.1f), 10);
			TestEqual(TEXT("0.1 out of 10"), CountPayments(10.0f, 0.1f), 100);
			TestEqual(TEXT("A third out of 1"), CountPayments(1.0f, 1.0f / 3.0f), 3);
			TestEqual(TEXT("2 out of 5"), CountPayments(5.0f, 2.0f), 2);
			TestFalse(TEXT("99 is less than 100"), ModularWeaponRules::IsEnough(99.0f, 100.0f));
			TestEqual(TEXT("What is left of 5 after 2"), ModularWeaponRules::TakeAway(5.0f, 2.0f), 3.0f);
			TestEqual(TEXT("What is left of 1 after 2"), ModularWeaponRules::TakeAway(1.0f, 2.0f), 0.0f);
			TestEqual(TEXT("What an amount below 0 adds"), ModularWeaponRules::TakeAway(1.0f, -2.0f), 3.0f);
		});

		It("that is a speed is never 0, so what plays always ends", [this]()
		{
			TestEqual(TEXT("A speed"), ModularWeaponRules::ClampSpeed(1.5f), 1.5f);
			TestEqual(TEXT("0"), ModularWeaponRules::ClampSpeed(0.0f), 0.01f);
			TestEqual(TEXT("Below 0"), ModularWeaponRules::ClampSpeed(-2.0f), 0.01f);
			TestEqual(TEXT("Not a number"), ModularWeaponRules::ClampSpeed(std::numeric_limits<float>::quiet_NaN()), 0.01f);
		});
	});

	Describe("Rounds", [this]()
	{
		It("are whole ones, the nearest", [this]()
		{
			TestEqual(TEXT("30"), ModularWeaponRules::ToCount(30.0f), 30);
			TestEqual(TEXT("A little less than 30, after a multiplication"), ModularWeaponRules::ToCount(29.9999f), 30);
			TestEqual(TEXT("7.4"), ModularWeaponRules::ToCount(7.4f), 7);
			TestEqual(TEXT("Below 0"), ModularWeaponRules::ToCount(-5.0f), 0);
			TestEqual(TEXT("Not a number"), ModularWeaponRules::ToCount(std::numeric_limits<float>::quiet_NaN()), 0);
			TestEqual(TEXT("More than fit in a number"), ModularWeaponRules::ToCount(1.0e20f), MAX_int32);
		});

		It("go in as far as they fit, and as far as the user has them", [this]()
		{
			TestEqual(TEXT("With plenty"), ModularWeaponRules::GetRoundsToLoad(3, 10, 100), 7);
			TestEqual(TEXT("With 4 left"), ModularWeaponRules::GetRoundsToLoad(3, 10, 4), 4);
			TestEqual(TEXT("With none left"), ModularWeaponRules::GetRoundsToLoad(3, 10, 0), 0);
			TestEqual(TEXT("With endless ones"), ModularWeaponRules::GetRoundsToLoad(3, 10, -1), 7);
			TestEqual(TEXT("Into a full magazine"), ModularWeaponRules::GetRoundsToLoad(10, 10, 100), 0);
			TestEqual(TEXT("Into one with more rounds than fit now"), ModularWeaponRules::GetRoundsToLoad(12, 10, 100), 0);
		});
	});

	Describe("The time between attacks", [this]()
	{
		It("is shorter with a higher attack speed", [this]()
		{
			TestEqual(TEXT("At a speed of 1"), ModularWeaponRules::GetInterval(0.2f, 1.0f), 0.2, 0.0001);
			TestEqual(TEXT("At a speed of 2"), ModularWeaponRules::GetInterval(0.2f, 2.0f), 0.1, 0.0001);
			TestEqual(TEXT("At a speed of 0, which is the slowest there is"), ModularWeaponRules::GetInterval(0.2f, 0.0f), 20.0, 0.0001);
			TestEqual(TEXT("Below 0"), ModularWeaponRules::GetInterval(-1.0f, 1.0f), 0.0);
		});

		It("gives 800 attacks a minute at any frame rate", [this]()
		{
			for (const double FramesPerSecond : { 20.0, 30.0, 60.0, 144.0 })
			{
				TestEqual(FString::Printf(TEXT("At %.0f frames a second"), FramesPerSecond), CountAttacksWhileHeld(0.075, FramesPerSecond, 60.0), 800);
			}
		});

		It("gives an attack each frame when it's 0", [this]()
		{
			TestEqual(TEXT("At 30 frames a second"), CountAttacksWhileHeld(0.0, 30.0, 1.0), 30);
			TestEqual(TEXT("At 144 frames a second"), CountAttacksWhileHeld(0.0, 144.0, 1.0), 144);
		});

		It("counts from when an attack was due, or from now when nobody waited for it", [this]()
		{
			TestEqual(TEXT("Due since the last frame"), ModularWeaponRules::GetAttackTime(5.0, 4.9, 4.95), 4.95);
			TestEqual(TEXT("Due for a second"), ModularWeaponRules::GetAttackTime(5.0, 4.9, 4.0), 5.0);
			TestFalse(TEXT("It's due a millisecond early"), ModularWeaponRules::IsDue(4.999, 5.0));
			TestTrue(TEXT("It's due a rounding error early"), ModularWeaponRules::IsDue(4.99999, 5.0));
		});
	});

	Describe("An early press", [this]()
	{
		It("counts when the attack is due soon enough after it", [this]()
		{
			TestTrue(TEXT("0.15 seconds before"), ModularWeaponRules::IsPressInTime(4.85, 5.0, 4.9, 0.15f));
			TestFalse(TEXT("0.16 seconds before"), ModularWeaponRules::IsPressInTime(4.84, 5.0, 4.9, 0.15f));
			TestTrue(TEXT("At the very moment, without any early press time"), ModularWeaponRules::IsPressInTime(5.0, 5.0, 4.9, 0.0f));
			TestFalse(TEXT("A moment before, without any early press time"), ModularWeaponRules::IsPressInTime(4.95, 5.0, 4.9, 0.0f));
		});

		It("counts for as long when nobody knows when the attack is possible, such as during a reload", [this]()
		{
			TestTrue(TEXT("Pressed 0.15 seconds before the last frame"), ModularWeaponRules::IsPressInTime(4.75, 0.0, 4.9, 0.15f));
			TestFalse(TEXT("Pressed 0.16 seconds before the last frame"), ModularWeaponRules::IsPressInTime(4.74, 0.0, 4.9, 0.15f));
		});
	});

	Describe("What goes down by itself, such as spread", [this]()
	{
		It("waits for its delay, and stops at 0", [this]()
		{
			TestEqual(TEXT("During the delay"), ModularWeaponRules::GetLeftAfter(4.0f, 0.4, 0.5f, 2.0f), 4.0f);
			TestEqual(TEXT("A second after the delay"), ModularWeaponRules::GetLeftAfter(4.0f, 1.5, 0.5f, 2.0f), 2.0f);
			TestEqual(TEXT("Long after"), ModularWeaponRules::GetLeftAfter(4.0f, 60.0, 0.5f, 2.0f), 0.0f);
			TestEqual(TEXT("With nothing that takes it away"), ModularWeaponRules::GetLeftAfter(4.0f, 60.0, 0.5f, 0.0f), 4.0f);
		});

		It("can go up by itself instead, and stops at its most", [this]()
		{
			TestEqual(TEXT("After half a second"), ModularWeaponRules::GetGrownAfter(1.0f, 0.5, 2.0f, 4.0f), 2.0f);
			TestEqual(TEXT("Long after"), ModularWeaponRules::GetGrownAfter(1.0f, 60.0, 2.0f, 4.0f), 4.0f);
			TestEqual(TEXT("Past its most already"), ModularWeaponRules::GetGrownAfter(5.0f, 60.0, 2.0f, 4.0f), 5.0f);
			TestEqual(TEXT("With nothing that adds to it"), ModularWeaponRules::GetGrownAfter(1.0f, 60.0, 0.0f, 4.0f), 1.0f);
			TestEqual(TEXT("A moment before it begins"), ModularWeaponRules::GetGrownAfter(1.0f, -0.5, 2.0f, 4.0f), 1.0f);
		});

		It("leaves an aim steady once nothing is left of it", [this]()
		{
			TestEqual(TEXT("With all that can be added"), ModularWeaponRules::GetFocus(2.0f, 2.0f), 0.0f);
			TestEqual(TEXT("With a quarter of it"), ModularWeaponRules::GetFocus(0.5f, 2.0f), 0.75f);
			TestEqual(TEXT("With nothing left"), ModularWeaponRules::GetFocus(0.0f, 2.0f), 1.0f, 0.0f);
			TestEqual(TEXT("With more than can be added now, such as after an attachment lowered it"), ModularWeaponRules::GetFocus(3.0f, 2.0f), 0.0f);
			TestEqual(TEXT("Where nothing can be added"), ModularWeaponRules::GetFocus(0.0f, 0.0f), 1.0f, 0.0f);
		});
	});

	Describe("Heat", [this]()
	{
		It("reaches 1 after as many attacks as a designer counts", [this]()
		{
			float Heat = 0.0f;
			for (int32 Attack = 1; Attack < 20; ++Attack)
			{
				Heat = ModularWeaponRules::AddHeat(Heat, 0.05f);
			}
			TestTrue(TEXT("It's below 1 after 19"), Heat < 1.0f && Heat > 0.9f);
			TestEqual(TEXT("After 20"), ModularWeaponRules::AddHeat(Heat, 0.05f), 1.0f, 0.0f);
			TestEqual(TEXT("With more than that"), ModularWeaponRules::AddHeat(1.0f, 0.05f), 1.0f, 0.0f);
			TestEqual(TEXT("With a cost below 0"), ModularWeaponRules::AddHeat(0.5f, -0.2f), 0.5f);
		});
	});

	Describe("A charge", [this]()
	{
		It("goes from 0 to 1 in its Charge Time", [this]()
		{
			TestEqual(TEXT("At the start"), ModularWeaponRules::GetCharge(0.0, 2.0f), 0.0f);
			TestEqual(TEXT("Halfway"), ModularWeaponRules::GetCharge(1.0, 2.0f), 0.5f);
			TestEqual(TEXT("Held for longer"), ModularWeaponRules::GetCharge(5.0, 2.0f), 1.0f);
			TestEqual(TEXT("Without a Charge Time"), ModularWeaponRules::GetCharge(0.0, 0.0f), 1.0f);
		});

		It("makes the attack stronger, from Strength At No Charge to 1", [this]()
		{
			TestEqual(TEXT("Not charged"), ModularWeaponRules::GetChargeStrength(0.0f, 0.2f), 0.2f);
			TestEqual(TEXT("Halfway"), ModularWeaponRules::GetChargeStrength(0.5f, 0.2f), 0.6f);
			TestEqual(TEXT("Fully"), ModularWeaponRules::GetChargeStrength(1.0f, 0.2f), 1.0f);
		});
	});

	Describe("A blade", [this]()
	{
		It("goes around in an arc from one frame to the next, also when it's a single point", [this]()
		{
			// Each of them turns by 90 degrees around the world's center.
			struct FCase
			{
				const TCHAR* Name;
				ModularWeaponRules::FBlade From;
				ModularWeaponRules::FBlade To;
				ModularWeaponRules::FBlade Halfway;
			};
			constexpr double Half = UE_DOUBLE_HALF_SQRT_2;
			const FQuat Turned = FRotator(0.0, 90.0, 0.0).Quaternion();
			const FCase Cases[] =
			{
				{ TEXT("A sword"), { FVector(50.0, 0.0, 0.0), FVector(150.0, 0.0, 0.0) }, { FVector(0.0, 50.0, 0.0), FVector(0.0, 150.0, 0.0) },
					{ FVector(50.0, 50.0, 0.0) * Half, FVector(150.0, 150.0, 0.0) * Half } },
				{ TEXT("An axe from above"), { FVector(0.0, 0.0, 50.0), FVector(0.0, 0.0, 150.0) }, { FVector(50.0, 0.0, 0.0), FVector(150.0, 0.0, 0.0) },
					{ FVector(50.0, 0.0, 50.0) * Half, FVector(150.0, 0.0, 150.0) * Half } },
				{ TEXT("A fist"), { FVector(100.0, 0.0, 0.0), FVector(100.0, 0.0, 0.0) }, { FVector(0.0, 100.0, 0.0), FVector(0.0, 100.0, 0.0), Turned },
					{ FVector(100.0, 100.0, 0.0) * Half, FVector(100.0, 100.0, 0.0) * Half } },
			};
			for (const FCase& Case : Cases)
			{
				const ModularWeaponRules::FBladeWay Way(Case.From, Case.To);
				TestEqual(FString::Printf(TEXT("%s: how far it turns"), Case.Name), Way.GetAngle(), UE_DOUBLE_HALF_PI, 0.0001);
				TestEqual(FString::Printf(TEXT("%s: its start halfway"), Case.Name), Way.GetBladeAt(0.5).Start, Case.Halfway.Start, 0.001f);
				TestEqual(FString::Printf(TEXT("%s: its end halfway"), Case.Name), Way.GetBladeAt(0.5).End, Case.Halfway.End, 0.001f);
				TestEqual(FString::Printf(TEXT("%s: where it comes from"), Case.Name), Way.GetBladeAt(0.0).End, Case.From.End, 0.001f);
				TestEqual(FString::Printf(TEXT("%s: where it gets to"), Case.Name), Way.GetBladeAt(1.0).End, Case.To.End, 0.001f);
			}
		});

		It("goes straight when it doesn't turn, such as a stab", [this]()
		{
			const ModularWeaponRules::FBladeWay Way({ FVector(0.0, 0.0, 0.0), FVector(100.0, 0.0, 0.0) }, { FVector(50.0, 20.0, 0.0), FVector(150.0, 20.0, 0.0) });
			TestEqual(TEXT("How far it turns"), Way.GetAngle(), 0.0, 0.0001);
			TestEqual(TEXT("Its start halfway"), Way.GetBladeAt(0.5).Start, FVector(25.0, 10.0, 0.0), 0.001f);
			TestEqual(TEXT("Its end halfway"), Way.GetBladeAt(0.5).End, FVector(125.0, 10.0, 0.0), 0.001f);
		});

		It("is checked in as many steps as it takes to miss nobody, and never in more than 90", [this]()
		{
			const double Turn = FMath::DegreesToRadians(87.0);
			TestEqual(TEXT("One that stands still"), ModularWeaponRules::CountSwingSteps(0.0, 0.0, 100.0, 5.0), 1);
			TestEqual(TEXT("A sword"), ModularWeaponRules::CountSwingSteps(Turn, 0.0, 100.0, 5.0), 9);
			TestEqual(TEXT("A thicker one"), ModularWeaponRules::CountSwingSteps(Turn, 0.0, 400.0, 20.0), 9);
			TestEqual(TEXT("A spear"), ModularWeaponRules::CountSwingSteps(Turn, 0.0, 400.0, 5.0), 31);
			TestEqual(TEXT("A giant's"), ModularWeaponRules::CountSwingSteps(Turn, 0.0, 5000.0, 5.0), 44);
			TestEqual(TEXT("A whip that only grows"), ModularWeaponRules::CountSwingSteps(0.0, 185.0, 200.0, 5.0), 19);
			TestEqual(TEXT("One that grows by a mile"), ModularWeaponRules::CountSwingSteps(0.0, 160000.0, 160000.0, 5.0), 90);
		});
	});

	Describe("A kick", [this]()
	{
		It("turns the view as far at any frame rate", [this]()
		{
			TestEqual(TEXT("In one long frame"), TurnInFrames(2.0f, 0.05f, 0.4f, 1), 2.0f);
			TestEqual(TEXT("At 60 frames a second"), TurnInFrames(2.0f, 0.05f, 1.0f / 60.0f, 4), 2.0f);
			TestEqual(TEXT("At 144 frames a second"), TurnInFrames(2.0f, 0.05f, 1.0f / 144.0f, 8), 2.0f);
			TestEqual(TEXT("Halfway"), TurnInFrames(2.0f, 0.05f, 0.005f, 5), 1.0f, 0.001f);
			TestEqual(TEXT("With no time for it"), TurnInFrames(2.0f, 0.0f, 0.01f, 1), 2.0f);
		});

		It("doesn't come back twice where the player corrected it", [this]()
		{
			TestEqual(TEXT("Not corrected"), ModularWeaponRules::GetRecoveryLeft(-1.0, 0.0), -1.0);
			TestEqual(TEXT("Corrected in part"), ModularWeaponRules::GetRecoveryLeft(-1.0, -0.4), -0.6, 0.0001);
			TestEqual(TEXT("Corrected by more than it"), ModularWeaponRules::GetRecoveryLeft(-1.0, -3.0), 0.0);
			TestEqual(TEXT("Turned the other way"), ModularWeaponRules::GetRecoveryLeft(-1.0, 0.4), -1.0);
			TestEqual(TEXT("To a side"), ModularWeaponRules::GetRecoveryLeft(0.5, 0.2), 0.3, 0.0001);
		});
	});

	Describe("A way through places", [this]()
	{
		It("is at each of them at its time, and rests before the first one and after the last one", [this]()
		{
			ModularWeaponRules::FPlaceWay Way(1.0, FVector(5.0, 0.0, 0.0));
			Way.Add(1.2, FVector(10.0, -4.0, 0.0));
			Way.Add(1.6, FVector(20.0, 4.0, 1.0));
			TestEqual(TEXT("Before it starts"), Way.GetPlace(0.5), FVector(5.0, 0.0, 0.0));
			TestEqual(TEXT("At its start"), Way.GetPlace(1.0), FVector(5.0, 0.0, 0.0));
			TestEqual(TEXT("At the second place"), Way.GetPlace(1.2), FVector(10.0, -4.0, 0.0));
			TestEqual(TEXT("At the last one"), Way.GetPlace(1.6), FVector(20.0, 4.0, 1.0));
			TestEqual(TEXT("Long after it"), Way.GetPlace(9.0), FVector(20.0, 4.0, 1.0));
			TestEqual(TEXT("How fast it gets there"), Way.GetSpeed(1.6 - UE_DOUBLE_SMALL_NUMBER), FVector::ZeroVector, 0.001f);
			TestEqual(TEXT("When that is"), Way.GetEndTime(), 1.6);
		});

		It("never goes further than they do, however uneven they are", [this]()
		{
			ModularWeaponRules::FPlaceWay Way;
			Way.Add(0.05, FVector(-10.0, 0.0, 0.0));
			Way.Add(0.5, FVector(-11.0, 0.0, 0.0));
			Way.Add(0.55, FVector(0.0, 0.0, 0.0));
			Way.Add(2.0, FVector(1.0, 0.0, 0.0));
			double Last = 0.0;
			int32 NumWrongWay = 0;
			for (int32 Step = 1; Step <= 2000; ++Step)
			{
				const double Time = Step * 0.001;
				const double Place = Way.GetPlace(Time).X;
				const bool bGoesDown = Time < 0.5005;
				NumWrongWay += (bGoesDown ? Place > Last + UE_DOUBLE_SMALL_NUMBER : Place < Last - UE_DOUBLE_SMALL_NUMBER) ? 1 : 0;
				Last = Place;
			}
			TestEqual(TEXT("Steps the wrong way"), NumWrongWay, 0);
			TestEqual(TEXT("Where it ends"), Last, 1.0, 0.0001);
		});

		It("passes a place on its way without a stop, and turns back at one without a jerk", [this]()
		{
			ModularWeaponRules::FPlaceWay Through;
			Through.Add(1.0, FVector(10.0, 0.0, 0.0));
			Through.Add(2.0, FVector(20.0, 0.0, 0.0));
			TestEqual(TEXT("Its speed a moment before the place"), Through.GetSpeed(0.999).X, 10.0, 0.1);
			TestEqual(TEXT("Its speed a moment after it"), Through.GetSpeed(1.001).X, 10.0, 0.1);

			ModularWeaponRules::FPlaceWay Back;
			Back.Add(1.0, FVector(10.0, 0.0, 0.0));
			Back.Add(2.0, FVector(0.0, 0.0, 0.0));
			TestEqual(TEXT("Its speed a moment before it turns back"), Back.GetSpeed(0.999).X, 0.0, 0.1);
			TestEqual(TEXT("Its speed a moment after that"), Back.GetSpeed(1.001).X, 0.0, 0.1);
		});

		It("stands still between two that are the same", [this]()
		{
			ModularWeaponRules::FPlaceWay Way;
			Way.Add(1.0, FVector(10.0, 0.0, 0.0));
			Way.Add(2.0, FVector(10.0, 0.0, 0.0));
			Way.Add(3.0, FVector(20.0, 0.0, 0.0));
			TestEqual(TEXT("Shortly after the first one"), Way.GetPlace(1.1).X, 10.0);
			TestEqual(TEXT("Shortly before the second one"), Way.GetPlace(1.9).X, 10.0);
		});

		It("is there at once at a time that isn't later than the last one", [this]()
		{
			ModularWeaponRules::FPlaceWay Way(1.0);
			Way.Add(1.0, FVector(10.0, 0.0, 0.0));
			TestEqual(TEXT("At the same time"), Way.GetPlace(1.0).X, 10.0);
			Way.Add(0.5, FVector(20.0, 0.0, 0.0));
			TestEqual(TEXT("At an earlier one"), Way.GetPlace(1.0).X, 20.0);
			Way.Add(2.0, FVector(30.0, 0.0, 0.0));
			TestEqual(TEXT("Halfway to the next one"), Way.GetPlace(1.5).X, 25.0, 0.0001);
		});

		It("goes on as fast as it came, as long as that doesn't lead past the next place", [this]()
		{
			const auto GetFirstSpeed = [](double Speed)
			{
				ModularWeaponRules::FPlaceWay Way(0.0, FVector::ZeroVector, FVector(Speed, 0.0, 0.0));
				Way.Add(1.0, FVector(5.0, 0.0, 0.0));
				return Way.GetSpeed(0.0).X;
			};
			TestEqual(TEXT("Faster than it needs"), GetFirstSpeed(10.0), 10.0);
			TestEqual(TEXT("Too fast"), GetFirstSpeed(100.0), 15.0);
			TestEqual(TEXT("The other way"), GetFirstSpeed(-10.0), 0.0);
		});

		It("can be sent on without a jump, also from the middle of its last bit", [this]()
		{
			ModularWeaponRules::FPlaceWay Way;
			Way.Add(1.0, FVector(10.0, 0.0, 0.0));
			TestFalse(TEXT("It's on that bit before it starts"), Way.IsOnLastBit(0.0));
			TestTrue(TEXT("It's on it halfway"), Way.IsOnLastBit(0.5));

			const double Speed = Way.GetSpeed(0.5).X;
			Way.Add(2.0, FVector(20.0, 0.0, 0.0), Way.IsOnLastBit(0.5));
			TestEqual(TEXT("Where it is halfway"), Way.GetPlace(0.5).X, 5.0, 0.0001);
			TestEqual(TEXT("Its speed there"), Way.GetSpeed(0.5).X, Speed, 0.0001);
			TestEqual(TEXT("Where it is halfway to the new one"), Way.GetPlace(1.5).X, 15.0, 0.0001);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
