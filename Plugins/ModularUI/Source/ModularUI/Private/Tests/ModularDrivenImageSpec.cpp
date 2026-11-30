#include "Widgets/ModularDrivenImage.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

BEGIN_DEFINE_SPEC(FModularDrivenImageSpec, "ModularUI.DrivenImage", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	static constexpr float Frame = 1.0f / 60.0f;
END_DEFINE_SPEC(FModularDrivenImageSpec)

void FModularDrivenImageSpec::Define()
{
	Describe("Driven time", [this]()
	{
		It("runs at exactly the speed without irregularity", [this]()
		{
			FModularDrivenTime Driven;
			for (int32 Index = 0; Index < 120; ++Index)
			{
				Driven.Advance(Frame, 0.5f, 0.0f, 2.0f);
			}
			TestEqual(TEXT("Two seconds at half speed"), Driven.Time, 1.0, 0.0001);
			TestEqual(TEXT("At an even pace"), Driven.LastPace, 1.0f);
		});

		It("never jumps when the speed changes", [this]()
		{
			FModularDrivenTime Driven;
			for (int32 Index = 0; Index < 120; ++Index)
			{
				Driven.Advance(Frame, 0.3f, 0.5f, 2.0f);
			}

			// One frame at ten times the speed moves it on by no more than one frame at that speed, at the fastest pace there is.
			const double Before = Driven.Time;
			Driven.Advance(Frame, 3.0f, 0.5f, 2.0f);
			const double FastestStep = 3.0 * (1.0 + 0.95 + 2.8) * Frame;
			TestTrue(TEXT("Moved on"), Driven.Time > Before);
			TestTrue(TEXT("By no more than one frame at the new speed"), Driven.Time - Before <= FastestStep + 0.000001);
		});

		It("never runs backwards or stops, however irregular", [this]()
		{
			FModularDrivenTime Driven;
			double Last = Driven.Time;
			bool bWentBack = false;
			bool bStopped = false;
			float SlowestPace = TNumericLimits<float>::Max();
			float FastestPace = 0.0f;
			for (int32 Index = 0; Index < 6000; ++Index)
			{
				Driven.Advance(Frame, 1.0f, 1.0f, 3.5f);
				bWentBack |= Driven.Time < Last;
				bStopped |= Driven.Time <= Last;
				SlowestPace = FMath::Min(SlowestPace, Driven.LastPace);
				FastestPace = FMath::Max(FastestPace, Driven.LastPace);
				Last = Driven.Time;
			}
			TestFalse(TEXT("Never went back"), bWentBack);
			TestFalse(TEXT("Never stood still"), bStopped);
			TestTrue(TEXT("Slowed below its speed"), SlowestPace < 1.0f);
			TestTrue(TEXT("Went faster than its speed"), FastestPace > 1.0f);
		});
	});

	Describe("Eased values", [this]()
	{
		It("reach their target without going past it", [this]()
		{
			float Value = 0.0f;
			bool bWentPast = false;
			int32 Frames = 0;
			while (Value != 1.0f && Frames < 600)
			{
				const float Next = ModularUI::EaseToward(Value, 1.0f, 4.0f, Frame);
				bWentPast |= Next > 1.0f || Next < Value;
				Value = Next;
				++Frames;
			}
			TestEqual(TEXT("Reached it"), Value, 1.0f);
			TestFalse(TEXT("Never went past it, or back"), bWentPast);
		});

		It("ease down as well as up", [this]()
		{
			const float Next = ModularUI::EaseToward(1.0f, 0.25f, 2.0f, Frame);
			TestTrue(TEXT("Moved down"), Next < 1.0f);
			TestTrue(TEXT("Not past the target"), Next > 0.25f);
		});

		It("arrive at once without an ease rate", [this]()
		{
			TestEqual(TEXT("Rate 0"), ModularUI::EaseToward(0.2f, 0.9f, 0.0f, Frame), 0.9f);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
