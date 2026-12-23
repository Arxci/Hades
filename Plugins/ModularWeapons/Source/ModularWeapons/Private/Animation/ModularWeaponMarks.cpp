#include "Animation/ModularWeaponMarks.h"

#include "Animation/AnimComposite.h"
#include "Animation/AnimMontage.h"

#include "Animation/ModularWeaponNotifies.h"

namespace
{
	/** Unreal can move the ends of a notify by a tiny bit, in seconds, so two that only touch can seem to overlap by less than this. */
	constexpr float OverlapTolerance = 0.001f;

	/**
	 * Goes through the notifies of an animation, and through those of every animation inside it, as often as each one plays there. Start and End are
	 * when a notify comes in the outer animation's own time.
	 */
	void VisitNotifies(const UAnimSequenceBase& Animation, TFunctionRef<void(const FAnimNotifyEvent& Notify, float Start, float End)> Visit)
	{
		for (const FAnimNotifyEvent& Notify : Animation.Notifies)
		{
			Visit(Notify, Notify.GetTriggerTime(), Notify.GetEndTriggerTime());
		}

		TArray<const FAnimTrack*> Tracks;
		if (const UAnimMontage* Montage = Cast<UAnimMontage>(&Animation))
		{
			for (const FSlotAnimationTrack& Slot : Montage->SlotAnimTracks)
			{
				Tracks.Add(&Slot.AnimTrack);
			}
		}
		else if (const UAnimComposite* Composite = Cast<UAnimComposite>(&Animation))
		{
			Tracks.Add(&Composite->AnimationTrack);
		}

		for (const FAnimTrack* Track : Tracks)
		{
			for (const FAnimSegment& Segment : Track->AnimSegments)
			{
				if (!Segment.IsNotifyAvailable())
				{
					continue;
				}

				const float Rate = Segment.GetValidPlayRate();
				const float Speed = FMath::Abs(Rate);
				const float LoopLength = (Segment.AnimEndTime - Segment.AnimStartTime) / Speed;
				VisitNotifies(*Segment.GetAnimReference(), [&Segment, &Visit, Rate, Speed, LoopLength](const FAnimNotifyEvent& Notify, float Start, float End)
				{
					// The part of the animation that was cut off never plays. One right at its start doesn't come either, as in Unreal.
					const bool bPlays = Rate > 0.0f
						? Start <= Segment.AnimEndTime && End > Segment.AnimStartTime
						: Start < Segment.AnimEndTime && End >= Segment.AnimStartTime;
					if (!bPlays)
					{
						return;
					}

					// Played backwards, its end comes first.
					const float PlayedStart = FMath::Max(Start, Segment.AnimStartTime);
					const float PlayedEnd = FMath::Min(End, Segment.AnimEndTime);
					const float TimeBefore = (Rate > 0.0f ? PlayedStart - Segment.AnimStartTime : Segment.AnimEndTime - PlayedEnd) / Speed;
					const float Duration = (PlayedEnd - PlayedStart) / Speed;
					for (int32 Loop = 0; Loop < FMath::Max(Segment.LoopingCount, 1); ++Loop)
					{
						const float OuterStart = Segment.StartPos + Loop * LoopLength + TimeBefore;
						Visit(Notify, OuterStart, OuterStart + Duration);
					}
				});
			}
		}
	}
}


FModularWeaponMarks::FModularWeaponMarks(const UAnimMontage& Montage)
{
	TArray<FFloatInterval> Marked;
	VisitNotifies(Montage, [this, &Marked](const FAnimNotifyEvent& Notify, float Start, float End)
	{
		// Unreal doesn't send one that comes at exactly 0. The editor puts it a little later by itself.
		if (Start > 0.0f && Cast<UModularAnimNotify_WeaponMoment>(Notify.Notify))
		{
			Moment = FMath::Min(Start, Moment.Get(Start));
		}
		if (Cast<UModularAnimNotifyState_WeaponSwing>(Notify.NotifyStateClass))
		{
			Marked.Emplace(Start, End);
		}
	});
	if (Marked.IsEmpty())
	{
		Marked.Emplace(0.0f, Montage.GetPlayLength());
	}
	Marked.Sort([](const FFloatInterval& First, const FFloatInterval& Second) { return First.Min < Second.Min; });

	for (const FFloatInterval& Mark : Marked)
	{
		// Two that overlap are one swing, such as when two slots play the same animation.
		const float Start = FMath::Max(Mark.Min, Moment.Get(0.0f));
		if (!Swings.IsEmpty() && Start < Swings.Last().Max - OverlapTolerance)
		{
			Swings.Last().Max = FMath::Max(Swings.Last().Max, Mark.Max);
		}
		else if (Start < Mark.Max)
		{
			Swings.Emplace(Start, Mark.Max);
		}
	}
}
