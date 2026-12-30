#include "ModularUIReveal.h"
#include "ModularUITransition.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/Border.h"
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

BEGIN_DEFINE_SPEC(FModularUITransitionSpec, "ModularUI.Transition", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TStrongObjectPtr<UBorder> Root;
	TStrongObjectPtr<UBorder> Panel;
	FModularUITransitionPlayer Player;

	static FModularUITransition MakeSlide()
	{
		FModularUITransition Transition;
		Transition.Duration = 5.0f / 60.0f;
		Transition.Easing = EEasingFunc::Linear;
		Transition.bFade = true;
		Transition.FadeFrom = 0.0f;
		Transition.bSlide = true;
		Transition.SlideDistance = 20.0f;
		Transition.SlideFrom = EModularUISlide::FromOrigin;
		Transition.bScale = false;
		return Transition;
	}

	/** One frame at 60 fps. True while the transition still plays. */
	bool Step()
	{
		return Player.Advance(1.0f / 60.0f);
	}

	float GetOffsetX() const { return static_cast<float>(Panel->GetRenderTransform().Translation.X); }
	float GetOffsetY() const { return static_cast<float>(Panel->GetRenderTransform().Translation.Y); }
	float GetScaleX() const { return static_cast<float>(Panel->GetRenderTransform().Scale.X); }
	float GetPivotX() const { return static_cast<float>(Panel->GetRenderTransformPivot().X); }
	float GetOpacity() const { return Root->GetRenderOpacity(); }
END_DEFINE_SPEC(FModularUITransitionSpec)

void FModularUITransitionSpec::Define()
{
	BeforeEach([this]()
	{
		Root.Reset(NewObject<UBorder>(GetTransientPackage()));
		Panel.Reset(NewObject<UBorder>(GetTransientPackage()));
		Player = FModularUITransitionPlayer();
		Player.Init(Root.Get(), Panel.Get());

		// Opened on an item's right, level with its top.
		Player.SetOrigin(FVector2D(1.0, 0.0), FVector2D(0.0, 0.0));
	});

	AfterEach([this]()
	{
		Root.Reset();
		Panel.Reset();
	});

	Describe("Coming out of the origin", [this]()
	{
		It("starts toward the origin, unseen, and slides out at an even pace as it fades in", [this]()
		{
			Player.PlayIn(MakeSlide());
			TestEqual(TEXT("Starts toward the origin"), GetOffsetX(), -20.0f, 0.01f);
			TestEqual(TEXT("Starts unseen"), GetOpacity(), 0.0f, 0.01f);

			const float Offsets[] = { -16.0f, -12.0f, -8.0f, -4.0f, 0.0f };
			for (int32 Frame = 0; Frame < 5; ++Frame)
			{
				const bool bPlaying = Step();
				TestEqual(*FString::Printf(TEXT("Offset on frame %d"), Frame + 1), GetOffsetX(), Offsets[Frame], 0.01f);
				TestEqual(*FString::Printf(TEXT("Opacity on frame %d"), Frame + 1), GetOpacity(), (Frame + 1) / 5.0f, 0.01f);
				TestTrue(*FString::Printf(TEXT("Plays until the last frame, after frame %d"), Frame + 1), bPlaying == (Frame < 4));
			}
			TestEqual(TEXT("Only moves sideways"), GetOffsetY(), 0.0f, 0.01f);
		});

		It("closes by going back the way it came", [this]()
		{
			Player.PlayIn(MakeSlide());
			while (Step())
			{
			}

			Player.ReverseIn();
			TestTrue(TEXT("Closing plays"), Player.IsPlaying());
			const float Offsets[] = { -4.0f, -8.0f, -12.0f, -16.0f, -20.0f };
			for (int32 Frame = 0; Frame < 5; ++Frame)
			{
				Step();
				TestEqual(*FString::Printf(TEXT("Offset on frame %d"), Frame + 1), GetOffsetX(), Offsets[Frame], 0.01f);
			}
			TestFalse(TEXT("Closing has ended"), Player.IsPlaying());
			TestEqual(TEXT("Ends unseen"), GetOpacity(), 0.0f, 0.01f);
		});

		It("goes back from wherever it got to when it closes while opening", [this]()
		{
			Player.PlayIn(MakeSlide());
			Step();
			Step();
			Player.ReverseIn();

			Step();
			TestEqual(TEXT("One frame back"), GetOffsetX(), -16.0f, 0.01f);
			TestFalse(TEXT("Back where it started a frame later"), Step());
			TestEqual(TEXT("Hidden again"), GetOffsetX(), -20.0f, 0.01f);
		});

		It("drops down from a cursor it opened below", [this]()
		{
			Player.SetOrigin(FVector2D(0.0, 1.0), FVector2D(0.0, 0.0));
			Player.PlayIn(MakeSlide());
			TestEqual(TEXT("Starts above, toward the cursor"), GetOffsetY(), -20.0f, 0.01f);
			TestEqual(TEXT("Doesn't start to one side"), GetOffsetX(), 0.0f, 0.01f);
		});
	});

	Describe("Delay", [this]()
	{
		It("stays hidden until its delay has passed, then plays", [this]()
		{
			FModularUITransition Delayed = MakeSlide();
			Delayed.Delay = 2.0f / 60.0f;
			Player.PlayIn(Delayed);

			TestTrue(TEXT("Waiting counts as playing"), Step());
			TestEqual(TEXT("Hidden while it waits"), GetOpacity(), 0.0f, 0.01f);
			Step();
			TestEqual(TEXT("Still where it starts once the delay is up"), GetOffsetX(), -20.0f, 0.01f);
			Step();
			TestEqual(TEXT("Moves on the frame after"), GetOffsetX(), -16.0f, 0.01f);
			TestEqual(TEXT("Fades on the frame after"), GetOpacity(), 0.2f, 0.01f);
		});

		It("stops at once, hidden, when closed before its delay has passed", [this]()
		{
			FModularUITransition Delayed = MakeSlide();
			Delayed.Delay = 0.5f;
			Player.PlayIn(Delayed);
			Step();

			Player.ReverseIn();
			TestFalse(TEXT("Nothing to play back"), Player.IsPlaying());
			TestEqual(TEXT("Hidden"), GetOpacity(), 0.0f, 0.01f);
		});

		It("pops in once its delay has passed when it takes no time", [this]()
		{
			FModularUITransition Pop = MakeSlide();
			Pop.Duration = 0.0f;
			Pop.Delay = 1.0f / 60.0f;
			Player.PlayIn(Pop);
			TestEqual(TEXT("Hidden at first"), GetOpacity(), 0.0f, 0.01f);

			Step();
			Step();
			TestFalse(TEXT("Done"), Player.IsPlaying());
			TestEqual(TEXT("Shown"), GetOpacity(), 1.0f, 0.01f);
			TestEqual(TEXT("In place"), GetOffsetX(), 0.0f, 0.01f);
		});
	});

	Describe("Close Transition", [this]()
	{
		It("goes from however the widget looks, keeps what it doesn't change, and is quicker the less shown the widget was", [this]()
		{
			Player.PlayIn(MakeSlide());
			Step();
			Step();
			Step();

			FModularUITransition FadeOut;
			FadeOut.Duration = 0.1f;
			FadeOut.Easing = EEasingFunc::Linear;
			FadeOut.bSlide = false;
			Player.PlayOut(FadeOut);

			int32 Frames = 1;
			while (Step())
			{
				++Frames;
				TestEqual(TEXT("The slide holds where it was"), GetOffsetX(), -8.0f, 0.01f);
			}
			TestEqual(TEXT("Frames to close, from 60% shown"), Frames, 4);
			TestEqual(TEXT("Ends unseen"), GetOpacity(), 0.0f, 0.01f);
		});
	});

	Describe("Turning round", [this]()
	{
		// Two of its five frames out: 60% of it shows, and it's 8 of the 20 pixels away.
		const auto GoPartWayOut = [this]()
		{
			Player.PlayIn(MakeSlide());
			Player.Finish();
			Player.PlayOut(MakeSlide());
			Step();
			Step();
		};
		const auto MakeDelayed = []()
		{
			FModularUITransition Delayed = MakeSlide();
			Delayed.Delay = 0.5f;
			return Delayed;
		};

		It("comes in from however it looks on its way out, without its delay, and quicker the more of it shows", [this, GoPartWayOut, MakeDelayed]()
		{
			GoPartWayOut();
			Player.PlayIn(MakeDelayed(), /*bFromHere*/ true);
			TestEqual(TEXT("The opacity doesn't jump"), GetOpacity(), 0.6f, 0.01f);
			TestEqual(TEXT("The place doesn't jump"), GetOffsetX(), -8.0f, 0.01f);

			// 40% of its five frames are left: two.
			Step();
			TestEqual(TEXT("The opacity half way back"), GetOpacity(), 0.8f, 0.01f);
			TestEqual(TEXT("The place half way back"), GetOffsetX(), -4.0f, 0.01f);
			Step();
			TestEqual(TEXT("The opacity in the end"), GetOpacity(), 1.0f, 0.01f);
			TestEqual(TEXT("The place in the end"), GetOffsetX(), 0.0f, 0.01f);
			Step();
			TestFalse(TEXT("It still plays"), Player.IsPlaying());
		});

		It("goes out again from there, as quick as the part of it that shows", [this, GoPartWayOut, MakeDelayed]()
		{
			GoPartWayOut();
			Player.PlayIn(MakeDelayed(), /*bFromHere*/ true);
			Step();

			// 80% of it shows, so four of its five frames are left.
			Player.PlayOut(MakeSlide());
			const float Opacities[] = { 0.6f, 0.4f, 0.2f, 0.0f };
			for (int32 Frame = 0; Frame < 4; ++Frame)
			{
				Step();
				TestEqual(*FString::Printf(TEXT("Opacity on frame %d"), Frame + 1), GetOpacity(), Opacities[Frame], 0.01f);
			}
			TestEqual(TEXT("The place in the end"), GetOffsetX(), -20.0f, 0.01f);
		});

		It("goes all the way out when it's sent back the way it came", [this, GoPartWayOut, MakeDelayed]()
		{
			GoPartWayOut();
			Player.PlayIn(MakeDelayed(), /*bFromHere*/ true);
			Step();

			Player.ReverseIn();
			Step();
			TestEqual(TEXT("The opacity a frame back"), GetOpacity(), 0.6f, 0.01f);
			TestEqual(TEXT("The place a frame back"), GetOffsetX(), -8.0f, 0.01f);
			Step();
			Step();
			Step();
			Step();
			TestFalse(TEXT("It still plays"), Player.IsPlaying());
			TestEqual(TEXT("The opacity in the end"), GetOpacity(), 0.0f, 0.01f);
			TestEqual(TEXT("The place in the end"), GetOffsetX(), -20.0f, 0.01f);
		});

		It("comes in as usual once it's gone", [this, MakeDelayed]()
		{
			Player.PlayIn(MakeSlide());
			Player.Finish();
			FModularUITransition FadeOut = MakeSlide();
			FadeOut.bSlide = false;
			Player.PlayOut(FadeOut);
			Player.Finish();

			Player.PlayIn(MakeDelayed(), /*bFromHere*/ true);
			TestEqual(TEXT("The opacity it starts with"), GetOpacity(), 0.0f, 0.01f);
			TestEqual(TEXT("The place it starts from"), GetOffsetX(), -20.0f, 0.01f);
			Step();
			TestEqual(TEXT("The opacity while it waits"), GetOpacity(), 0.0f, 0.01f);
			TestTrue(TEXT("It plays"), Player.IsPlaying());
		});

		It("changes nothing when all of it shows", [this, MakeDelayed]()
		{
			Player.PlayIn(MakeSlide());
			Player.Finish();
			Player.PlayIn(MakeDelayed(), /*bFromHere*/ true);
			TestFalse(TEXT("It plays"), Player.IsPlaying());
			TestEqual(TEXT("The opacity"), GetOpacity(), 1.0f, 0.01f);
			TestEqual(TEXT("The place"), GetOffsetX(), 0.0f, 0.01f);
		});

		It("goes on growing from the corner that it shrank to", [this]()
		{
			FModularUITransition Shrink;
			Shrink.Duration = 0.1f;
			Shrink.bSlide = false;
			Shrink.bScale = true;
			Shrink.ScaleFrom = FVector2D(0.5, 0.5);
			Player.PlayOut(Shrink);
			Step();
			const float Scale = GetScaleX();
			TestTrue(TEXT("It shrank"), Scale < 0.99f);

			// This one doesn't grow, but what shrank before has to come back.
			Player.PlayIn(MakeSlide(), /*bFromHere*/ true);
			TestEqual(TEXT("The size doesn't jump"), GetScaleX(), Scale, 0.001f);
			TestEqual(TEXT("The corner it grows from"), GetPivotX(), 0.0f, 0.01f);
			while (Step())
			{
			}
			TestEqual(TEXT("The size in the end"), GetScaleX(), 1.0f, 0.001f);
		});
	});

	Describe("Without effect", [this]()
	{
		It("shows and hides at once", [this]()
		{
			FModularUITransition Instant;
			Instant.Duration = 0.0f;
			Player.PlayIn(Instant);
			TestFalse(TEXT("Nothing plays as it opens"), Player.IsPlaying());
			TestEqual(TEXT("Shown"), GetOpacity(), 1.0f, 0.01f);
			TestEqual(TEXT("In place"), GetOffsetX(), 0.0f, 0.01f);

			Player.ReverseIn();
			TestFalse(TEXT("Nothing plays as it closes"), Player.IsPlaying());
		});
	});

	Describe("Finish", [this]()
	{
		It("jumps to where coming in ends, shown and in place, from partway", [this]()
		{
			Player.PlayIn(MakeSlide());
			Step();
			Step();
			Player.Finish();
			TestFalse(TEXT("Nothing left to play"), Player.IsPlaying());
			TestEqual(TEXT("Shown"), GetOpacity(), 1.0f, 0.01f);
			TestEqual(TEXT("In place"), GetOffsetX(), 0.0f, 0.01f);
		});

		It("jumps to hidden when going back the way it came", [this]()
		{
			Player.PlayIn(MakeSlide());
			Step();
			Step();
			Player.ReverseIn();
			Player.Finish();
			TestFalse(TEXT("Nothing left to play"), Player.IsPlaying());
			TestEqual(TEXT("Hidden"), GetOpacity(), 0.0f, 0.01f);
			TestEqual(TEXT("Back toward the origin"), GetOffsetX(), -20.0f, 0.01f);
		});

		It("leaves a finished transition as it is", [this]()
		{
			Player.PlayIn(MakeSlide());
			while (Step())
			{
			}
			Player.Finish();
			TestEqual(TEXT("Still shown"), GetOpacity(), 1.0f, 0.01f);
		});
	});

	Describe("Designer values", [this]()
	{
		It("adds to the opacity, offset and pivot set in the designer, growing from the corner nearest the origin", [this]()
		{
			Root->SetRenderOpacity(0.8f);
			FWidgetTransform Designed;
			Designed.Translation = FVector2D(5.0, 7.0);
			Panel->SetRenderTransform(Designed);
			Panel->SetRenderTransformPivot(FVector2D(0.25, 0.25));
			Player.Init(Root.Get(), Panel.Get());

			// Opened on an item's left, in the lower half of the screen: its bottom right corner is nearest the item.
			Player.SetOrigin(FVector2D(-1.0, 0.0), FVector2D(1.0, 1.0));

			FModularUITransition Pop;
			Pop.Duration = 0.1f;
			Pop.bSlide = false;
			Pop.bScale = true;
			Pop.ScaleFrom = FVector2D(0.5, 0.5);
			Pop.ScaleOrigin = EModularUIScaleOrigin::Origin;
			Player.PlayIn(Pop);
			TestEqual(TEXT("Grows from the corner nearest the origin"), GetPivotX(), 1.0f, 0.01f);
			TestEqual(TEXT("Starts at half size"), GetScaleX(), 0.5f, 0.01f);

			while (Step())
			{
			}
			TestEqual(TEXT("The designer's opacity"), GetOpacity(), 0.8f, 0.01f);
			TestEqual(TEXT("The designer's offset"), GetOffsetX(), 5.0f, 0.01f);
			TestEqual(TEXT("Full size"), GetScaleX(), 1.0f, 0.01f);
			TestEqual(TEXT("The designer's pivot once full size"), GetPivotX(), 0.25f, 0.01f);
		});
	});
}


BEGIN_DEFINE_SPEC(FModularUIRevealSpec, "ModularUI.Reveal", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TStrongObjectPtr<UBorder> Panel;
	TStrongObjectPtr<UBorder> Title;
	FModularUIReveal Reveal;

	/** Fades in over five frames at 60 fps, after Frames frames, without moving. */
	static FModularUITransition MakeFade(int32 Frames)
	{
		FModularUITransition Transition;
		Transition.Delay = Frames / 60.0f;
		Transition.Duration = 5.0f / 60.0f;
		Transition.Easing = EEasingFunc::Linear;
		Transition.bSlide = false;
		return Transition;
	}

	bool Step()
	{
		return Reveal.Advance(1.0f / 60.0f);
	}
END_DEFINE_SPEC(FModularUIRevealSpec)

void FModularUIRevealSpec::Define()
{
	BeforeEach([this]()
	{
		Panel.Reset(NewObject<UBorder>(GetTransientPackage()));
		Title.Reset(NewObject<UBorder>(GetTransientPackage()));
		Reveal.Reset();
		Reveal.Add(*Panel, MakeFade(0));
		Reveal.Add(*Title, MakeFade(3));
	});

	AfterEach([this]()
	{
		Panel.Reset();
		Title.Reset();
	});

	It("brings each part in once its own delay has passed", [this]()
	{
		Reveal.PlayIn();
		TestEqual(TEXT("The panel starts hidden"), Panel->GetRenderOpacity(), 0.0f, 0.01f);
		TestEqual(TEXT("The title starts hidden"), Title->GetRenderOpacity(), 0.0f, 0.01f);

		Step();
		Step();
		Step();
		TestEqual(TEXT("The panel is partly in"), Panel->GetRenderOpacity(), 0.6f, 0.01f);
		TestEqual(TEXT("The title is still waiting"), Title->GetRenderOpacity(), 0.0f, 0.01f);

		Step();
		TestEqual(TEXT("The title starts once its delay is up"), Title->GetRenderOpacity(), 0.2f, 0.01f);

		while (Step())
		{
		}
		TestEqual(TEXT("The panel ends shown"), Panel->GetRenderOpacity(), 1.0f, 0.01f);
		TestEqual(TEXT("The title ends shown"), Title->GetRenderOpacity(), 1.0f, 0.01f);
	});

	It("sends every part back together, from wherever each got to", [this]()
	{
		Reveal.PlayIn();
		Step();
		Step();
		Reveal.ReverseIn();
		TestTrue(TEXT("The panel goes back"), Reveal.IsPlaying());

		Step();
		TestEqual(TEXT("The panel is one frame back"), Panel->GetRenderOpacity(), 0.2f, 0.01f);
		TestEqual(TEXT("The title never came in"), Title->GetRenderOpacity(), 0.0f, 0.01f);

		TestFalse(TEXT("Everything is back a frame later"), Step());
		TestEqual(TEXT("The panel is hidden again"), Panel->GetRenderOpacity(), 0.0f, 0.01f);
	});

	It("turns every part round at once when it plays in again on the way back", [this]()
	{
		Reveal.PlayIn();
		while (Step())
		{
		}
		Reveal.ReverseIn();
		Step();
		Step();
		TestEqual(TEXT("The panel is on its way back"), Panel->GetRenderOpacity(), 0.6f, 0.01f);
		TestEqual(TEXT("So is the title"), Title->GetRenderOpacity(), 0.6f, 0.01f);

		Reveal.PlayIn();
		TestEqual(TEXT("The panel stays as it looks"), Panel->GetRenderOpacity(), 0.6f, 0.01f);
		TestEqual(TEXT("So does the title"), Title->GetRenderOpacity(), 0.6f, 0.01f);
		Step();
		TestTrue(TEXT("The panel comes in from there"), Panel->GetRenderOpacity() > 0.61f);
		TestTrue(TEXT("So does the title, without its delay"), Title->GetRenderOpacity() > 0.61f);

		while (Step())
		{
		}
		TestEqual(TEXT("The panel ends shown"), Panel->GetRenderOpacity(), 1.0f, 0.01f);
		TestEqual(TEXT("The title ends shown"), Title->GetRenderOpacity(), 1.0f, 0.01f);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
