#include "ModularWeaponDebug.h"

#include "DrawDebugHelpers.h"
#include "Engine/HitResult.h"

#include "ModularDamageLibrary.h"

namespace
{
	/** How large a point is drawn. */
	constexpr float PointSize = 10.0f;

	FColor GetColor(bool bReachesSomeone)
	{
		return bReachesSomeone ? FColor::Red : FColor::White;
	}
}


void ModularWeaponDebug::DrawRay(const UWorld& World, const FVector& Start, const FVector& Direction, float Radius, const TArray<FHitResult>& Ray)
{
	if (DrawnSeconds <= 0.0f || Ray.IsEmpty())
	{
		return;
	}

	// A wall only ever comes last, so the first one tells whether it reached someone.
	const FColor Color = GetColor(UModularDamageLibrary::CanBeHit(Ray[0].GetActor()));

	// What the edge of a thick ray touched isn't on its middle line.
	const FVector End = Start + Direction * ((Ray.Last().ImpactPoint - Start) | Direction);
	DrawDebugLine(&World, Start, End, Color, false, DrawnSeconds);
	if (Radius > 0.0f)
	{
		DrawDebugCylinder(&World, Start, End, Radius, 12, Color, false, DrawnSeconds);
	}

	for (const FHitResult& Met : Ray)
	{
		if (Met.bBlockingHit)
		{
			DrawDebugPoint(&World, Met.ImpactPoint, PointSize, Color, false, DrawnSeconds);
		}
	}
}

void ModularWeaponDebug::DrawArea(const UWorld& World, const FVector& Center, float Radius, const FVector& Direction, float Angle, const TArray<FHitResult>& Targets)
{
	if (DrawnSeconds <= 0.0f)
	{
		return;
	}

	const FColor Color = GetColor(!Targets.IsEmpty());
	if (Angle < 180.0f)
	{
		const float ToEachSide = FMath::DegreesToRadians(Angle);
		DrawDebugCone(&World, Center, Direction, Radius, ToEachSide, ToEachSide, 16, Color, false, DrawnSeconds);
	}
	else
	{
		DrawDebugSphere(&World, Center, Radius, 16, Color, false, DrawnSeconds);
	}

	for (const FHitResult& Target : Targets)
	{
		DrawDebugLine(&World, Center, Target.ImpactPoint, Color, false, DrawnSeconds);
		DrawDebugPoint(&World, Target.ImpactPoint, PointSize, Color, false, DrawnSeconds);
	}
}

void ModularWeaponDebug::DrawBlade(const UWorld& World, const FVector& Start, const FVector& End, float Radius, TConstArrayView<FHitResult> HitResults)
{
	if (DrawnSeconds <= 0.0f)
	{
		return;
	}

	const FColor Color = GetColor(HitResults.ContainsByPredicate([](const FHitResult& HitResult) { return UModularDamageLibrary::CanBeHit(HitResult.GetActor()); }));
	const float HalfHeight = static_cast<float>(FVector::Dist(Start, End) * 0.5) + Radius;
	DrawDebugCapsule(&World, (Start + End) * 0.5, HalfHeight, Radius, FRotationMatrix::MakeFromZ(End - Start).ToQuat(), Color, false, DrawnSeconds);
	for (const FHitResult& HitResult : HitResults)
	{
		DrawDebugPoint(&World, HitResult.ImpactPoint, PointSize, Color, false, DrawnSeconds);
	}
}

void ModularWeaponDebug::DrawFlight(const UWorld& World, const FVector& Start, const FVector& End, const FHitResult* Met)
{
	if (DrawnSeconds <= 0.0f)
	{
		return;
	}

	const FColor Color = GetColor(Met && UModularDamageLibrary::CanBeHit(Met->GetActor()));
	DrawDebugLine(&World, Start, End, Color, false, DrawnSeconds);
	if (Met)
	{
		DrawDebugPoint(&World, Met->ImpactPoint, PointSize, Color, false, DrawnSeconds);
	}
}
