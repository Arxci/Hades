#include "HadesConditionMath.h"

#include "Widgets/ModularDrivenImage.h"

namespace
{
	/** How wide a pulse of the beat is, in beats. */
	constexpr float BeatPulseWidth = 0.07f;

	/** How quickly a part of the low-health look comes and goes, per second. */
	constexpr float LowHealthRiseRate = 9.0f;
	constexpr float LowHealthFallRate = 1.8f;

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

void FHadesAudibleBeats::Start(int32 Num)
{
	NumStarted = FMath::Max(Num, 0);
	NumLeft = NumStarted;
}

float FHadesAudibleBeats::Next()
{
	if (NumLeft <= 0)
	{
		return 0.0f;
	}
	const float Volume = FMath::Pow(static_cast<float>(NumLeft) / NumStarted, 0.7f);
	--NumLeft;
	return Volume;
}

void FHadesLowHealth::EaseToward(const FHadesLowHealth& Wanted, float DeltaTime)
{
	const auto Ease = [DeltaTime](float& Value, float Target)
	{
		Value = ModularUI::EaseToward(Value, Target, Target > Value ? LowHealthRiseRate : LowHealthFallRate, DeltaTime);
	};
	Ease(Blood, Wanted.Blood);
	Ease(RedLight, Wanted.RedLight);
	Ease(Strength, Wanted.Strength);
}

float HadesCondition::GetPanelBeat(double Phase)
{
	const float FromSpike = static_cast<float>(Phase - FMath::FloorToDouble(Phase + 0.5));
	return BeatPulse(FromSpike, 0.0f);
}

float HadesCondition::GetLookBeat(double Phase, float BeatsPerMinute)
{
	// The second strong pulse is the next beat's, rising before this beat ends, so the beat is smooth where the part of a beat starts again.
	const float InBeat = static_cast<float>(Phase - FMath::FloorToDouble(Phase));
	const float Strong = BeatPulse(InBeat, 0.08f) + BeatPulse(InBeat - 1.0f, 0.08f);
	const float Weak = 0.55f * BeatPulse(InBeat, 0.36f) * (1.0f - FMath::SmoothStep(80.0f, 90.0f, BeatsPerMinute));
	return (Strong + Weak) * (1.0f - FMath::SmoothStep(170.0f, 180.0f, BeatsPerMinute));
}

float HadesCondition::GetStatusLimit(TConstArrayView<FModularVitalStatus> Statuses, const FGameplayTag& Tag)
{
	const FModularVitalStatus* Status = Statuses.FindByPredicate([&Tag](const FModularVitalStatus& Each) { return Each.Tag == Tag; });
	if (!Status)
	{
		return 0.0f;
	}

	float Limit = 1.0f;
	for (const FModularVitalStatus& Other : Statuses)
	{
		if (Other.MinFraction > Status->MinFraction)
		{
			Limit = FMath::Min(Limit, Other.MinFraction);
		}
	}
	return Limit;
}

FHadesLowHealth HadesCondition::GetLowHealth(float Fraction, float WoundedBelow, float CriticalBelow, float Rush)
{
	FHadesLowHealth LowHealth;
	if (Fraction < CriticalBelow)
	{
		const float Along = (CriticalBelow - Fraction) / CriticalBelow;
		LowHealth.Blood = FMath::Lerp(0.735f, 0.80f, Along) + 0.105f * Rush;
		LowHealth.RedLight = FMath::Lerp(0.30f, 0.90f, Rush);
		LowHealth.Strength = FMath::Lerp(0.62f, 1.0f, Rush);
	}
	else if (Fraction < WoundedBelow)
	{
		const float Along = (WoundedBelow - Fraction) / (WoundedBelow - CriticalBelow);
		LowHealth.Blood = FMath::Lerp(0.57f, 0.67f, Along);
		LowHealth.Strength = FMath::Lerp(0.20f, 0.35f, Along);
	}
	return LowHealth;
}

float HadesCondition::GetRush(float Seconds)
{
	return 1.0f - FMath::SmoothStep(1.4f, 3.4f, Seconds);
}

FVector2D HadesCondition::GetHitSide(const FVector& ViewLocation, const FRotator& ViewRotation, const FVector& SourceLocation)
{
	// Level, as the edges of the screen only tell left, right, ahead and behind apart.
	const FVector Direction = (SourceLocation - ViewLocation).GetSafeNormal2D();
	if (Direction.IsNearlyZero())
	{
		return FVector2D::ZeroVector;
	}

	const FVector Forward = FRotator(0.0, ViewRotation.Yaw, 0.0).Vector();
	const FVector Right(-Forward.Y, Forward.X, 0.0);
	return FVector2D(FVector::DotProduct(Direction, Right), FVector::DotProduct(Direction, Forward));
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
