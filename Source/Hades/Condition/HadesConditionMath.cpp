#include "HadesConditionMath.h"

namespace
{
	/** How wide a pulse of the beat is, in beats. */
	constexpr float BeatPulseWidth = 0.07f;

	/** A pulse of the beat: 1 at Centre, falling smoothly to 0 a little way either side. */
	float BeatPulse(float X, float Centre)
	{
		return FMath::Exp(-FMath::Square((X - Centre) / BeatPulseWidth));
	}
}

int32 FHadesHeart::Advance(float DeltaTime, float BeatsPerMinute, float Unevenness, FRandomStream& Random)
{
	const double OldPhase = Phase;
	const double PhaseStep = FMath::Max(DeltaTime, 0.0f) * FMath::Max(BeatsPerMinute, 0.0f) / 60.0 / Stretch;
	Phase += PhaseStep;
	HitAge = FMath::Min(HitAge + static_cast<float>(PhaseStep), NoHitAge);

	// Half way between two spikes, where the trace is flat, the next beat's length is chosen, so a beat is never cut short.
	const double ChosenBeat = FMath::FloorToDouble(Phase + 0.5);
	if (ChosenBeat > LastChosenBeat)
	{
		LastChosenBeat = ChosenBeat;
		Stretch = 1.0f + (Random.FRand() - 0.5f) * 0.55f * FMath::Clamp(Unevenness, 0.0f, 1.0f);
	}

	// Counted before the wrap, so the spike at the wrap counts once.
	const int32 Spikes = static_cast<int32>(FMath::FloorToDouble(Phase) - FMath::FloorToDouble(OldPhase));

	if (Phase >= PhaseWrap)
	{
		Phase -= PhaseWrap;
		LastChosenBeat -= PhaseWrap;
	}
	return Spikes;
}

float HadesCondition::GetPanelBeat(double Phase)
{
	const float FromSpike = static_cast<float>(Phase - FMath::FloorToDouble(Phase + 0.5));
	return BeatPulse(FromSpike, 0.0f);
}

float HadesCondition::GetOverlayBeat(double Phase, float BeatsPerMinute)
{
	// The second strong pulse is the next beat's, rising before this beat ends, so the beat is smooth where the part of a beat starts again.
	const float InBeat = static_cast<float>(Phase - FMath::FloorToDouble(Phase));
	const float Strong = BeatPulse(InBeat, 0.08f) + BeatPulse(InBeat - 1.0f, 0.08f);
	const float Weak = 0.55f * BeatPulse(InBeat, 0.36f) * (1.0f - FMath::SmoothStep(80.0f, 90.0f, BeatsPerMinute));
	return (Strong + Weak) * (1.0f - FMath::SmoothStep(170.0f, 180.0f, BeatsPerMinute));
}

float HadesCondition::GetOverlayStrength(float Fraction, float StartsBelow, float FullStrengthAt)
{
	const float Span = FMath::Max(0.01f, StartsBelow - FMath::Min(FullStrengthAt, StartsBelow - 0.01f));
	const float Along = FMath::Clamp((StartsBelow - Fraction) / Span, 0.0f, 1.0f);
	return Along * Along * (3.0f - 2.0f * Along);
}

float HadesCondition::GetLookWeight(float Strength, float OverlayBeat, float Throb, float ScreenEffects)
{
	const float Swell = 1.0f + Throb * ScreenEffects * (OverlayBeat * 0.6f - 0.14f);
	const float MaxSwell = 1.0f + Throb * ScreenEffects * 0.46f;
	const float Weight = Strength * FMath::Lerp(0.5f, 1.0f, ScreenEffects) * FMath::Lerp(1.0f, Swell, 0.5f) / FMath::Lerp(1.0f, MaxSwell, 0.5f);
	return FMath::Clamp(Weight, 0.0f, 1.0f);
}

FVector2D HadesCondition::GetHitSide(const FVector& ViewLocation, const FRotator& ViewRotation, const FVector& SourceLocation)
{
	// Level, as the overlay only tells left, right and behind apart.
	const FVector Direction = (SourceLocation - ViewLocation).GetSafeNormal2D();
	if (Direction.IsNearlyZero())
	{
		return FVector2D::ZeroVector;
	}

	const FVector Forward = FRotator(0.0, ViewRotation.Yaw, 0.0).Vector();
	const FVector Right(-Forward.Y, Forward.X, 0.0);
	return FVector2D(FVector::DotProduct(Direction, Right), FMath::Min(FVector::DotProduct(Direction, Forward), 0.0));
}

int32 HadesCondition::ChooseHealingItem(TConstArrayView<float> Amounts, float MissingHealth)
{
	int32 SmallestEnough = INDEX_NONE;
	int32 Largest = INDEX_NONE;
	for (int32 Index = 0; Index < Amounts.Num(); ++Index)
	{
		const float Amount = Amounts[Index];
		if (Amount >= MissingHealth && (SmallestEnough == INDEX_NONE || Amount < Amounts[SmallestEnough]))
		{
			SmallestEnough = Index;
		}
		if (Largest == INDEX_NONE || Amount > Amounts[Largest])
		{
			Largest = Index;
		}
	}
	return SmallestEnough != INDEX_NONE ? SmallestEnough : Largest;
}
