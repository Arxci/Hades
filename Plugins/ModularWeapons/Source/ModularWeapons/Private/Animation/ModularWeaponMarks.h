#pragma once

#include "CoreMinimal.h"

#include "Math/Interval.h"

class UAnimMontage;


/** What the notifies for weapons mark in a montage, in the montage's own time. They can be in the montage itself, or in an animation inside it. */
struct FModularWeaponMarks
{
	FModularWeaponMarks() = default;
	explicit FModularWeaponMarks(const UAnimMontage& Montage);

	/** The first Weapon Moment. Unset without one. */
	TOptional<float> Moment;

	/**
	 * Where a swing can hit, in order: each Weapon Swing, which is a swing of its own, or the whole montage without one. Those that overlap are one.
	 * The attack goes off at its Weapon Moment, so nothing before that counts. When that leaves nothing, it's empty.
	 */
	TArray<FFloatInterval> Swings;
};
