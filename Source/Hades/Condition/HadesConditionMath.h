#pragma once

#include "CoreMinimal.h"

#include "Math/RandomStream.h"


/**
 * The heart that the condition panel, the low-health look and a heartbeat sound share: it beats at a rate that can change without the beat
 * jumping, unevenly when the condition is agitated, and it remembers the last hit. Kept apart from the Condition Component so it can be tested.
 */
struct HADES_API FHadesHeart
{
	/**
	 * Where Phase wraps back to 0. It must be the same number as HADES_CONDITION_MONITOR_WRAP in Shaders/ConditionMonitor.ush, as the trace
	 * repeats over this many beats so it doesn't change as the phase wraps.
	 */
	static constexpr double PhaseWrap = 4095.0;

	/** Hit Age when there has been no hit, and the most it counts up to. */
	static constexpr float NoHitAge = 1000.0f;

	/**
	 * Moves the heart on by Delta Time real seconds at Beats Per Minute. Unevenness, 0 to 1, makes each beat come a little early or late, such
	 * as agitation times Mess At Critical, and Random picks by how much. Returns how many spikes it passed, such as for a heartbeat sound each.
	 */
	int32 Advance(float DeltaTime, float BeatsPerMinute, float Unevenness, FRandomStream& Random);

	/** Marks a hit now, for the burst a hit leaves in the trace. */
	void Hit() { HitAge = 0.0f; }

	/** The beats so far. A whole number is the top of a beat's spike. It wraps back to 0 at Phase Wrap. */
	double Phase = 0.3;

	/** How long the beat in progress lasts, as a part of an even beat: above 1 late, below 1 early. */
	float Stretch = 1.0f;

	/** Beats since the last hit, up to No Hit Age, which it also is when there has been none. */
	float HitAge = NoHitAge;

	/** The last whole number Phase + 0.5 reached: the beat whose length was chosen last, half way between two spikes. */
	double LastChosenBeat = 0.0;
};


/** The math of the condition's look, with no world in it, kept apart from the Condition Component and the widgets so it can be tested. */
namespace HadesCondition
{
	/** The condition panel's beat at Phase: 1 at a spike, falling to 0 between spikes. */
	HADES_API float GetPanelBeat(double Phase);

	/**
	 * The low-health look's beat at Phase: a strong pulse just after each spike and, up to 80 to 90 beats a minute, a weaker one after it. It
	 * fades out between 170 and 180 beats a minute, so the look never pulses more than three times a second.
	 */
	HADES_API float GetOverlayBeat(double Phase, float BeatsPerMinute);

	/**
	 * How far the low-health look has come in, from 0 to 1, at a health fraction: 0 from Starts Below up, 1 from Full Strength At down, and
	 * smoothly between.
	 */
	HADES_API float GetOverlayStrength(float Fraction, float StartsBelow, float FullStrengthAt);

	/**
	 * The blend weight of the low-health look's post-processing: exactly Strength at the top of a beat with Screen Effects at 1, dipping a
	 * little between beats as Throb says, and half as strong, without the dip, with Screen Effects at 0.
	 */
	HADES_API float GetLookWeight(float Strength, float OverlayBeat, float Throb, float ScreenEffects);

	/**
	 * The side a hit came from, as the player looks: X is -1 left to 1 right, and Y is 0 ahead down to -1 behind. A source straight ahead, or
	 * straight above or below the view, gives (0, 0), which the overlay draws as a flare on every side.
	 */
	HADES_API FVector2D GetHitSide(const FVector& ViewLocation, const FRotator& ViewRotation, const FVector& SourceLocation);

	/**
	 * Which of the healing items to use, by the health each gives back and the health missing: the smallest that is enough, or when none is,
	 * the largest. The first wins a tie. INDEX_NONE when there are none.
	 */
	HADES_API int32 ChooseHealingItem(TConstArrayView<float> Amounts, float MissingHealth);
}
