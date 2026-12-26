#pragma once

#include "CoreMinimal.h"

#include "UObject/WeakObjectPtrTemplates.h"

#include "ModularWeaponRules.h"

class USceneComponent;
struct FModularWeaponMotion;
struct FModularWeaponPose;


/**
 * Moves a weapon as a whole, for one that no arms hold: through the poses of a Motion, and to a raised place while its user aims. It hangs a component
 * of its own between the weapon and what it's attached to, so whatever else moves either of those still does. Times are by the Weapon Component's
 * Get Time.
 */
class FModularWeaponMover
{
public:
	/**
	 * Goes through the poses of a Motion, and stays at the last one until it's released.
	 * @param bFromHere Leaves out a pose at 0, for a weapon that comes back from the middle of something.
	 */
	void Play(const FModularWeaponMotion& Played, double Speed, double Time, bool bFromHere = false);

	/** What it's for is over, so it goes back to its own place after its last pose. */
	void Release(double Time);

	/** What it's for was cut short, so it goes back to its own place from where it is. */
	void CutShort(double Time);

	/** Goes to another place besides all that, in this many seconds, and stays there. */
	void Raise(const FModularWeaponPose& Pose, double Seconds, double Time);

	/** Whether there's anything to do at a time. A weapon that never moves is left as it is. */
	bool HasToMove(double Time) const;

	/**
	 * Puts the weapon where it is at a time.
	 * @param Parts What of it hangs on its user. All of it turns around the first one, and only what hangs in the same place as that one moves.
	 */
	void Move(const TArray<USceneComponent*>& Parts, double Time);

	/** Leaves the weapon as if it had never moved it. */
	void Reset();

private:
	/** How something moves, and how it turns meanwhile, in degrees of roll, pitch and yaw. */
	struct FWay
	{
		FWay() = default;

		/** Goes on from where another one is at a time. */
		FWay(const FWay& Old, double Time);

		void Add(double Time, const FModularWeaponPose& Pose);
		FQuat GetTurn(double Time) const;

		ModularWeaponRules::FPlaceWay Moves;
		ModularWeaponRules::FPlaceWay Turns;
	};

	FWay Motion;
	FWay Raised;

	/** How long the Motion takes back to the weapon's own place. */
	double ReturnSeconds = 0.0;

	/** What hangs between the weapon and what it's attached to, once it has moved. */
	TWeakObjectPtr<USceneComponent> Mount;
};
