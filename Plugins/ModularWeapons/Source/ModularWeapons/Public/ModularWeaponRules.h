#pragma once

#include "CoreMinimal.h"

/** The sums behind weapons. They need no world and no weapon, so tests can check them on their own. Times are in seconds, by any one clock. */
namespace ModularWeaponRules
{
	// Numbers.
	/** The number, or 0 when it isn't one, such as after a division by 0. */
	inline float MakeSafe(float Number)
	{
		return FMath::IsFinite(Number) ? Number : 0.0f;
	}

	/** What a weapon keeps, such as its durability, never goes below 0. */
	inline float ClampKeptValue(float Value)
	{
		return FMath::Max(MakeSafe(Value), 0.0f);
	}

	/** Whether there's enough of a value to take an amount. A thousandth too little still is, so 0.1 comes out of 1 ten times, not nine. */
	inline bool IsEnough(float Value, float Amount)
	{
		return Value >= Amount * 0.999f;
	}

	/** What's left of a value after an amount is taken. A thousandth of the amount is nothing. */
	inline float TakeAway(float Value, float Amount)
	{
		const float Left = Value - Amount;
		return Left > Amount * 0.001f ? Left : 0.0f;
	}

	/** A whole number of something, such as rounds or rays, the nearest: a magazine for 29.9999, after a multiplication, takes 30. */
	inline int32 ToCount(float Number)
	{
		// The largest number would come out of the conversion as a negative one.
		const float Count = ClampKeptValue(Number);
		return Count < static_cast<float>(MAX_int32) ? FMath::RoundToInt32(Count) : MAX_int32;
	}

	/** A speed that isn't 0, as what plays at 0 never ends. */
	inline float ClampSpeed(float Speed)
	{
		return FMath::Max(MakeSafe(Speed), 0.01f);
	}

	/** The rounds a reload puts in: those that are missing, as far as there are any to spare. Below 0 they never run out. */
	inline int32 GetRoundsToLoad(int32 Rounds, int32 Size, int32 SpareRounds)
	{
		const int32 Missing = FMath::Max(Size - Rounds, 0);
		return SpareRounds < 0 ? Missing : FMath::Min(Missing, SpareRounds);
	}

	// When the next attack goes off. It's kept as the time it's due and not as a countdown, so the fire rate doesn't depend on the frame rate.
	/** How early something counts as due, for rounding errors. */
	inline constexpr double DueTolerance = 0.0001;

	/** The time from one attack to the next. */
	inline double GetInterval(float Seconds, float AttackSpeed)
	{
		return FMath::Max(MakeSafe(Seconds), 0.0f) / static_cast<double>(ClampSpeed(AttackSpeed));
	}

	inline bool IsDue(double Now, double DueTime)
	{
		return Now >= DueTime - DueTolerance;
	}

	/** When an attack counts from: the time it was due, or now when nobody waited for it then. */
	inline double GetAttackTime(double Now, double LastFrameTime, double DueTime)
	{
		return DueTime > LastFrameTime ? DueTime : Now;
	}

	/** When the attack after one is due. Without an interval it's the next frame. */
	inline double GetNextAttackTime(double Now, double AttackTime, double Interval)
	{
		return Interval < DueTolerance ? Now + 2.0 * DueTolerance : AttackTime + Interval;
	}

	/**
	 * Whether a press that came too early still counts, as the attack is due soon enough after it. When it was due by the last frame and still
	 * isn't possible, such as during a reload, the press counts for as long after itself.
	 */
	inline bool IsPressInTime(double PressTime, double DueTime, double LastFrameTime, float EarlyPressTime)
	{
		return FMath::Max(DueTime, LastFrameTime) - PressTime <= EarlyPressTime + DueTolerance;
	}

	// What goes up with each attack, and goes down by itself.
	/** What's left of an amount some seconds after the last attack, such as of the spread it added. */
	inline float GetLeftAfter(float Amount, double Seconds, float Delay, float PerSecond)
	{
		const double Lost = FMath::Max(Seconds - Delay, 0.0) * FMath::Max(PerSecond, 0.0f);
		return static_cast<float>(FMath::Max(Amount - Lost, 0.0));
	}

	/** Heat after an attack, up to 1. Almost 1 counts as 1, so 0.05 for each attack overheats after 20 and not after 21. */
	inline float AddHeat(float Heat, float Added)
	{
		const float Sum = Heat + FMath::Max(Added, 0.0f);
		return Sum > 1.0f - UE_KINDA_SMALL_NUMBER ? 1.0f : Sum;
	}

	// A charged attack.
	/** From 0 to 1. Without a time to charge, it's charged at once. */
	inline float GetCharge(double SecondsHeld, float ChargeTime)
	{
		return ChargeTime > 0.0f ? static_cast<float>(FMath::Clamp(SecondsHeld / ChargeTime, 0.0, 1.0)) : 1.0f;
	}

	inline float GetChargeStrength(float Charge, float StrengthAtNoCharge)
	{
		return FMath::Lerp(StrengthAtNoCharge, 1.0f, Charge);
	}

	// A swing.
	/** Where a blade is, from one end to the other. Both ends can be the same place, such as for a fist. */
	struct FBlade
	{
		FVector Start = FVector::ZeroVector;
		FVector End = FVector::ZeroVector;

		/** How its start is turned. A single point goes by this, as it has no direction. */
		FQuat Rotation = FQuat::Identity;

		FVector GetMiddle() const { return (Start + End) * 0.5; }
		double GetLength() const { return FVector::Dist(Start, End); }
	};

	/**
	 * How a blade gets from where it was to where it is now. Its ends go around in an arc, as they do in a real swing. In a straight line, a fast
	 * blade would miss whoever it only reaches halfway between two frames. It turns as far as its direction does, and a single point as far as its
	 * rotation.
	 */
	class FBladeWay
	{
	public:
		FBladeWay(const FBlade& InFrom, const FBlade& InTo)
			: From(InFrom)
			, To(InTo)
		{
			const FVector OldDirection = (From.End - From.Start).GetSafeNormal();
			const FVector NewDirection = (To.End - To.Start).GetSafeNormal();
			const bool bIsPoint = OldDirection.IsZero() || NewDirection.IsZero();
			const FQuat Turn = bIsPoint ? (To.Rotation * From.Rotation.Inverse()).GetShortestArcWith(FQuat::Identity) : FQuat::FindBetweenNormals(OldDirection, NewDirection);
			Turn.ToAxisAndAngle(Axis, Angle);
		}

		/** How far the blade turns on the whole way, in radians, up to half a turn. */
		double GetAngle() const { return Angle; }

		/** Where the blade is after a share of the way, from 0 to 1. */
		FBlade GetBladeAt(double Share) const
		{
			return { GetPointAt(From.Start, To.Start, Share), GetPointAt(From.End, To.End, Share) };
		}

	private:
		FVector GetPointAt(const FVector& Old, const FVector& New, double Share) const
		{
			// Under a degree, the arc is as good as straight.
			if (Angle < UE_DOUBLE_PI / 180.0)
			{
				return FMath::Lerp(Old, New, Share);
			}

			// The part of the way along the axis is even. The rest goes around a center of its own, which is where it turns by just that angle.
			const FVector Way = New - Old;
			const FVector Along = Axis * (Way | Axis);
			const FVector Across = Way - Along;
			const FVector Center = Old + Across * 0.5 + (Axis ^ Across) / (2.0 * FMath::Tan(Angle * 0.5));
			return Center + (Old - Center).RotateAngleAxisRad(Angle * Share, Axis) + Along * Share;
		}

		FBlade From;
		FBlade To;
		FVector Axis = FVector::UpVector;
		double Angle = 0.0;
	};

	/**
	 * In how many steps to check a blade that turns or grows, as each step holds it at one angle and one length. The ends of two steps are never
	 * further apart than the blade is thick, or 5 centimeters for a thin one. A step is 2 degrees at least, so a giant's blade stays affordable, and
	 * 10 at most. There are never more than for half a turn.
	 * @param Growth How much longer or shorter it gets.
	 */
	inline int32 CountSwingSteps(double Angle, double Growth, double Length, double Radius)
	{
		const double Apart = FMath::Max(2.0 * Radius, 5.0);
		const double StepAngle = FMath::Clamp(2.0 * Apart / FMath::Max(Length, 1.0), FMath::DegreesToRadians(2.0), FMath::DegreesToRadians(10.0));
		return FMath::CeilToInt32(FMath::Clamp(FMath::Max(Angle / StepAngle, Growth / Apart), 1.0, 90.0));
	}

	// A kick of the view, and what comes back of it.
	/** How much of what's left happens in this frame, from 0 to 1, for something that moves evenly until its time is over. */
	inline float GetShareOfRest(float DeltaSeconds, float SecondsLeft)
	{
		return SecondsLeft > DeltaSeconds ? DeltaSeconds / SecondsLeft : 1.0f;
	}

	/** What still comes back after the player turned the view themselves. What they turned back already doesn't come back again. */
	inline double GetRecoveryLeft(double RecoveryLeft, double PlayerTurned)
	{
		const bool bSameWay = RecoveryLeft * PlayerTurned > 0.0;
		return bSameWay ? FMath::Sign(RecoveryLeft) * FMath::Max(FMath::Abs(RecoveryLeft) - FMath::Abs(PlayerTurned), 0.0) : RecoveryLeft;
	}
}
