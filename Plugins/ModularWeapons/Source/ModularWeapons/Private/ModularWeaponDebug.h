#pragma once

#include "CoreMinimal.h"

class UWorld;
struct FHitResult;


/** Draws what weapons reach into the world, for whoever makes them: red where it's someone, and white where it's nobody. */
namespace ModularWeaponDebug
{
#if UE_BUILD_SHIPPING
	constexpr float DrawnSeconds = 0.0f;
#else
	/** For how many seconds, or 0 to draw nothing. The console variable ModularWeapons.Debug sets it. */
	extern float DrawnSeconds;
#endif

	/**
	 * Draws a ray to where it ended, and a point at each thing it met.
	 * @param Direction Of length 1.
	 * @param Ray What it met, in order. The last one is where it ended, also when it met nothing there.
	 */
	void DrawRay(const UWorld& World, const FVector& Start, const FVector& Direction, float Radius, const TArray<FHitResult>& Ray);

	/**
	 * Draws an area, and a line to each target in it.
	 * @param Angle How far it reaches to each side of the direction, in degrees. 180 is all around.
	 */
	void DrawArea(const UWorld& World, const FVector& Center, float Radius, const FVector& Direction, float Angle, const TArray<FHitResult>& Targets);

	/** Draws a blade at one place of its swing, and a point at each thing it hit there. */
	void DrawBlade(const UWorld& World, const FVector& Start, const FVector& End, float Radius, TConstArrayView<FHitResult> HitResults);

	/**
	 * Draws a part of a projectile's flight, to where it is now.
	 * @param Met What it met there, for a point at it. Null when it met nothing.
	 */
	void DrawFlight(const UWorld& World, const FVector& Start, const FVector& End, const FHitResult* Met = nullptr);
}
