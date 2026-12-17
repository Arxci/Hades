#pragma once

#include "CoreMinimal.h"

#include "GameplayTagContainer.h"

#include "ModularVitalTypes.h"

/** The rules vitals follow, as plain functions that need no world, so tests can call them. */
namespace ModularVitalRules
{
	/** A maximum kept at 1 or more, so a vital always has room. */
	inline float ClampMaxValue(float MaxValue)
	{
		return FMath::Max(MaxValue, 1.0f);
	}

	/** A value kept within 0 and the maximum, and at 0 while the vital is locked empty. */
	inline float ClampValue(float Value, float MaxValue, bool bLockedEmpty)
	{
		return bLockedEmpty ? 0.0f : FMath::Clamp(Value, 0.0f, FMath::Max(MaxValue, 0.0f));
	}

	/** The value after a gain, a positive amount, or a loss, a negative one, kept within the limits. */
	inline float ApplyAmount(float Value, float Amount, float MaxValue, bool bLockedEmpty)
	{
		return ClampValue(Value + Amount, MaxValue, bLockedEmpty);
	}

	/** The value after the maximum changes from Old Max Value to New Max Value, as the vital's When Max Changes says. */
	inline float ValueAfterMaxChange(EModularVitalMaxChange Rule, float Value, float OldMaxValue, float NewMaxValue)
	{
		float NewValue = Value;
		if (Rule == EModularVitalMaxChange::KeepFraction && OldMaxValue > 0.0f)
		{
			NewValue = Value / OldMaxValue * NewMaxValue;
		}
		else if (Rule == EModularVitalMaxChange::AddDifference && NewMaxValue > OldMaxValue)
		{
			NewValue = Value + (NewMaxValue - OldMaxValue);
		}
		return FMath::Clamp(NewValue, 0.0f, FMath::Max(NewMaxValue, 0.0f));
	}

	/** Whether regeneration still waits after a loss: Delay seconds haven't passed since the last one. Never before the first loss. */
	inline bool IsWaitingAfterLoss(bool bHasLost, double SecondsSinceLoss, float Delay)
	{
		return bHasLost && SecondsSinceLoss < Delay;
	}

	/**
	 * Whether regeneration takes a step: the rate isn't 0, the vital isn't locked empty, paused by a tag or waiting after a loss, and it has
	 * somewhere to go, up to the maximum for a positive rate or down to 0 for a negative one.
	 */
	inline bool ShouldRegenerate(float Value, float MaxValue, float Rate, bool bLockedEmpty, bool bBlockedByTag, bool bWaitingAfterLoss)
	{
		if (Rate == 0.0f || bLockedEmpty || bBlockedByTag || bWaitingAfterLoss)
		{
			return false;
		}
		return Rate > 0.0f ? Value < MaxValue : Value > 0.0f;
	}

	/** The value after one step of regeneration at Rate a second, kept within 0 and the maximum. */
	inline float RegenerationStep(float Value, float MaxValue, float Rate, float DeltaSeconds)
	{
		return FMath::Clamp(Value + Rate * DeltaSeconds, 0.0f, FMath::Max(MaxValue, 0.0f));
	}

	/** The value as a part of the maximum, from 0 to 1. 0 when the maximum is 0. */
	inline float GetFraction(float Value, float MaxValue)
	{
		return MaxValue > 0.0f ? FMath::Clamp(Value / MaxValue, 0.0f, 1.0f) : 0.0f;
	}

	/** Which status shows at a fill from 0 to 1: the one with the highest Min Fraction it meets, the first of equals. INDEX_NONE when none is met. */
	inline int32 FindStatus(const TArray<FModularVitalStatus>& Statuses, float Fraction)
	{
		int32 Found = INDEX_NONE;
		for (int32 Index = 0; Index < Statuses.Num(); ++Index)
		{
			if (Fraction >= Statuses[Index].MinFraction && (Found == INDEX_NONE || Statuses[Index].MinFraction > Statuses[Found].MinFraction))
			{
				Found = Index;
			}
		}
		return Found;
	}

	/** Whether a console argument names a vital: its full tag name, or its last part, such as Health for Vital.Health, in any case. */
	inline bool MatchesVitalName(const FString& TagName, const FString& Argument)
	{
		if (Argument.IsEmpty())
		{
			return false;
		}
		int32 LastDot = INDEX_NONE;
		return TagName.Equals(Argument, ESearchCase::IgnoreCase)
			|| (TagName.FindLastChar(TEXT('.'), LastDot) && TagName.RightChop(LastDot + 1).Equals(Argument, ESearchCase::IgnoreCase));
	}

	/** The vital a console argument names, of Vitals, or an empty tag when it names none of them. */
	inline FGameplayTag FindVitalByName(const FGameplayTagContainer& Vitals, const FString& Argument)
	{
		for (const FGameplayTag& Vital : Vitals)
		{
			if (MatchesVitalName(Vital.ToString(), Argument))
			{
				return Vital;
			}
		}
		return FGameplayTag();
	}

	/** Whether a console argument is a number, such as 30, -12.5 or +5. */
	inline bool IsNumberArgument(const FString& Argument)
	{
		bool bHasDigit = false;
		bool bHasPoint = false;
		for (int32 Index = 0; Index < Argument.Len(); ++Index)
		{
			const TCHAR Char = Argument[Index];
			if (Char >= TEXT('0') && Char <= TEXT('9'))
			{
				bHasDigit = true;
			}
			else if (Char == TEXT('.') && !bHasPoint)
			{
				bHasPoint = true;
			}
			else if (Index > 0 || (Char != TEXT('-') && Char != TEXT('+')))
			{
				return false;
			}
		}
		return bHasDigit;
	}

	/** A number as a widget shows it: rounded up, so a sliver never reads as none. */
	inline int32 RoundUpForDisplay(float Value)
	{
		return FMath::CeilToInt32(Value);
	}

	/** A fill from 0 to 1 as a percent a widget shows: rounded up, so a sliver never reads as 0%, and a full vital reads 100%. */
	inline int32 PercentForDisplay(float Fraction)
	{
		return FMath::CeilToInt32(Fraction * 100.0f - UE_KINDA_SMALL_NUMBER);
	}
}
