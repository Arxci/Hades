#pragma once

#include "CoreMinimal.h"

#include "GameplayTagContainer.h"
#include "Math/RandomStream.h"

#include "ModularVitalTypes.h"


/**
 * The heart that the condition panel, the low-health look and the heartbeat sound share: it beats at a rate that can change without the beat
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
	 * as agitation times Mess At Critical, and Random picks by how much. Returns how many spikes it passed, each of them a beat to hear.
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


/**
 * The beats of the heart that the player hears: a few of them, each softer than the one before, and then none. Kept apart from the Condition
 * Component so it can be tested.
 */
struct HADES_API FHadesAudibleBeats
{
	/** The next Num beats can be heard, however many were left. 0 for none. */
	void Start(int32 Num);

	/** Counts a beat, and returns how loud it is: 1 for the first, less for each one after it, and 0 once none is left. */
	float Next();

private:
	int32 NumStarted = 0;
	int32 NumLeft = 0;
};


/** How much there is of each part of the low-health look, from 0 to 1. Kept apart from the Condition Component so it can be tested. */
struct HADES_API FHadesLowHealth
{
	/** The blood at the screen's edges. */
	float Blood = 0.0f;

	/** The red light at the screen's edges. */
	float RedLight = 0.0f;

	/** How gray, dark and blurred the picture is. */
	float Strength = 0.0f;

	/** Moves toward Wanted over Delta Time real seconds. More comes quickly, and less goes slowly. */
	void EaseToward(const FHadesLowHealth& Wanted, float DeltaTime);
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
	HADES_API float GetLookBeat(double Phase, float BeatsPerMinute);

	/**
	 * The health fraction under which the status with this tag shows: where the next status up begins, or 1 for the highest. 0 when none of
	 * Statuses has the tag, so it never shows.
	 */
	HADES_API float GetStatusLimit(TConstArrayView<FModularVitalStatus> Statuses, const FGameplayTag& Tag);

	/**
	 * What the low-health look shows at a health fraction: nothing from Wounded Below up, a little of it from there down, and much more of it
	 * under Critical Below. It grows a little as health drops, and it jumps where Critical begins, so the player sees that something changed.
	 * Rush, from 0 to 1, is what Get Rush gives, and makes it stronger at critical health.
	 */
	HADES_API FHadesLowHealth GetLowHealth(float Fraction, float WoundedBelow, float CriticalBelow, float Rush);

	/** The rush of the first moments at critical health, this many seconds after they began: 1 for 1.4 seconds, then down to 0 at 3.4 seconds. */
	HADES_API float GetRush(float Seconds);

	/**
	 * The side a hit came from, as the player looks: X is -1 left to 1 right, and Y is 1 ahead to -1 behind. A source straight above or below
	 * the view, or right at it, gives (0, 0), which shows at every edge of the screen.
	 */
	HADES_API FVector2D GetHitSide(const FVector& ViewLocation, const FRotator& ViewRotation, const FVector& SourceLocation);

	/**
	 * Which of the healing items to use, by the health each gives back and the health missing: the smallest that is enough, or when none is,
	 * the largest. The first wins a tie. INDEX_NONE when there are none.
	 */
	HADES_API int32 ChooseHealingItem(TConstArrayView<float> Amounts, float MissingHealth);
}
