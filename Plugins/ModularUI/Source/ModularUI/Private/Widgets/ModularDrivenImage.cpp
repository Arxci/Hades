#include "Widgets/ModularDrivenImage.h"

#include "Materials/MaterialInstanceDynamic.h"

#include "ModularUI.h"

namespace
{
	/** A number from 0 to 1 for each whole number, the same each time. */
	double HashToUnit(int64 Index)
	{
		uint32 Bits = static_cast<uint32>(Index) ^ static_cast<uint32>(static_cast<uint64>(Index) >> 32);
		Bits ^= Bits >> 16;
		Bits *= 0x85EBCA6Bu;
		Bits ^= Bits >> 13;
		Bits *= 0xC2B2AE35u;
		Bits ^= Bits >> 16;
		return static_cast<double>(Bits) / 4294967296.0;
	}

	/** Smooth noise from -1 to 1 along X, the same for the same X. */
	float SmoothNoise(double X)
	{
		const double Cell = FMath::FloorToDouble(X);
		const double Fraction = X - Cell;
		const double Eased = Fraction * Fraction * (3.0 - 2.0 * Fraction);
		const int64 Index = static_cast<int64>(Cell);
		return static_cast<float>(FMath::Lerp(HashToUnit(Index), HashToUnit(Index + 1), Eased) * 2.0 - 1.0);
	}
}

void FModularDrivenTime::Advance(float DeltaTime, float Speed, float Irregularity, float IrregularityRate)
{
	DeltaTime = FMath::Max(DeltaTime, 0.0f);
	Speed = FMath::Max(Speed, 0.0f);
	Irregularity = FMath::Clamp(Irregularity, 0.0f, 1.0f);
	IrregularityRate = FMath::Max(IrregularityRate, 0.0f);
	Clock += DeltaTime;

	float Pace = 1.0f;
	if (Irregularity > 0.0f)
	{
		// The pace wanders between nearly stalling and nearly twice as fast...
		Pace += 0.95f * Irregularity * SmoothNoise(Clock * IrregularityRate + 11.0);

		// ...and surges now and then, at full irregularity about once every four of the rate's changes, each fading over about a fifth of a second.
		if (Random.FRand() < DeltaTime * 0.25f * IrregularityRate * Irregularity)
		{
			Surge = 1.0f;
		}
		Pace += 2.8f * Surge * Irregularity;

		// However it stalls, it keeps moving on, and never backwards.
		Pace = FMath::Max(Pace, 0.1f);
	}
	Surge *= FMath::Exp(-DeltaTime / 0.22f);

	// Only the pace changes, never the time reached, so a change of speed never makes the material jump.
	LastPace = Pace;
	Time += static_cast<double>(DeltaTime) * Speed * Pace;
}

float ModularUI::EaseToward(float Value, float Target, float Rate, float DeltaTime)
{
	if (Rate <= 0.0f)
	{
		return Target;
	}

	// The same part of the way each second, whatever the frame rate, so it never goes past.
	const float Alpha = 1.0f - FMath::Exp(-Rate * FMath::Max(DeltaTime, 0.0f));
	const float Eased = Value + (Target - Value) * Alpha;
	const float Tolerance = UE_KINDA_SMALL_NUMBER * FMath::Max(1.0f, FMath::Abs(Target));
	return FMath::Abs(Target - Eased) <= Tolerance ? Target : Eased;
}

void UModularDrivenImage::SetSpeed(float InSpeed)
{
	Speed = FMath::Max(InSpeed, 0.0f);
}

void UModularDrivenImage::SetIrregularity(float InIrregularity)
{
	Irregularity = FMath::Clamp(InIrregularity, 0.0f, 1.0f);
}

void UModularDrivenImage::SetIrregularityRate(float InIrregularityRate)
{
	IrregularityRate = FMath::Max(InIrregularityRate, 0.0f);
}

void UModularDrivenImage::SetScalar(FName Parameter, float Value, float EaseRate)
{
	if (Parameter.IsNone())
	{
		return;
	}

	FEasedScalar* Found = Scalars.Find(Parameter);
	if (!Found)
	{
		// Nothing to ease from yet.
		FEasedScalar& Added = Scalars.Add(Parameter);
		Added.Value = Value;
		Added.Target = Value;
		Added.Rate = EaseRate;
		return;
	}

	Found->Target = Value;
	Found->Rate = EaseRate;
	if (EaseRate <= 0.0f && Found->Value != Value)
	{
		Found->Value = Value;
		Found->bSent = false;
	}
}

void UModularDrivenImage::SetColor(FName Parameter, FLinearColor Color, float EaseRate)
{
	if (Parameter.IsNone())
	{
		return;
	}

	FEasedColor* Found = Colors.Find(Parameter);
	if (!Found)
	{
		FEasedColor& Added = Colors.Add(Parameter);
		Added.Value = Color;
		Added.Target = Color;
		Added.Rate = EaseRate;
		return;
	}

	Found->Target = Color;
	Found->Rate = EaseRate;
	if (EaseRate <= 0.0f && Found->Value != Color)
	{
		Found->Value = Color;
		Found->bSent = false;
	}
}

float UModularDrivenImage::GetScalar(FName Parameter) const
{
	const FEasedScalar* Found = Scalars.Find(Parameter);
	return Found ? Found->Value : 0.0f;
}

TSharedRef<SWidget> UModularDrivenImage::RebuildWidget()
{
	TSharedRef<SWidget> Built = Super::RebuildWidget();

	// In real time, from the core ticker, which runs while the game is paused too. Kept still in the designer.
	if (!IsDesignTime() && !TickerHandle.IsValid())
	{
		TickerHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float DeltaTime)
		{
			return TickDriven(DeltaTime);
		}));
	}
	return Built;
}

void UModularDrivenImage::ReleaseSlateResources(bool bReleaseChildren)
{
	StopTicking();

	Super::ReleaseSlateResources(bReleaseChildren);
}

void UModularDrivenImage::StopTicking()
{
	if (TickerHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(TickerHandle);
		TickerHandle = FTSTicker::FDelegateHandle();
	}
}

bool UModularDrivenImage::TickDriven(float DeltaTime)
{
	// Still while it doesn't show, carrying on from where it was once it shows again.
	if (!IsVisible())
	{
		return true;
	}

	DrivenTime.Advance(DeltaTime, Speed, Irregularity, IrregularityRate);

	UMaterialInstanceDynamic* Material = GetDynamicMaterial();
	if (!Material && !bWarnedNoMaterial)
	{
		bWarnedNoMaterial = true;
		UE_LOG(LogModularUI, Warning, TEXT("[Modular UI] %s has no material as its Brush, so it has nothing to drive. Give it a material."), *GetPathNameSafe(this));
	}

	// A new material instance, such as after the brush changed, gets every parameter again.
	if (Material != LastMaterial.Get())
	{
		LastMaterial = Material;
		for (TPair<FName, FEasedScalar>& Pair : Scalars)
		{
			Pair.Value.bSent = false;
		}
		for (TPair<FName, FEasedColor>& Pair : Colors)
		{
			Pair.Value.bSent = false;
		}
	}

	if (Material && !TimeParameter.IsNone())
	{
		Material->SetScalarParameterValue(TimeParameter, static_cast<float>(DrivenTime.Time));
	}

	for (TPair<FName, FEasedScalar>& Pair : Scalars)
	{
		FEasedScalar& Eased = Pair.Value;
		const float Next = ModularUI::EaseToward(Eased.Value, Eased.Target, Eased.Rate, DeltaTime);
		const bool bChanged = Next != Eased.Value;
		Eased.Value = Next;
		if (Material && (bChanged || !Eased.bSent))
		{
			Material->SetScalarParameterValue(Pair.Key, Eased.Value);
			Eased.bSent = true;
		}
	}

	for (TPair<FName, FEasedColor>& Pair : Colors)
	{
		FEasedColor& Eased = Pair.Value;
		const FLinearColor Next(
			ModularUI::EaseToward(Eased.Value.R, Eased.Target.R, Eased.Rate, DeltaTime),
			ModularUI::EaseToward(Eased.Value.G, Eased.Target.G, Eased.Rate, DeltaTime),
			ModularUI::EaseToward(Eased.Value.B, Eased.Target.B, Eased.Rate, DeltaTime),
			ModularUI::EaseToward(Eased.Value.A, Eased.Target.A, Eased.Rate, DeltaTime));
		const bool bChanged = Next != Eased.Value;
		Eased.Value = Next;
		if (Material && (bChanged || !Eased.bSent))
		{
			Material->SetVectorParameterValue(Pair.Key, Eased.Value);
			Eased.bSent = true;
		}
	}
	return true;
}
