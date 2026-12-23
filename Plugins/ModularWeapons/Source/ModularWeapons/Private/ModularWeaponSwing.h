#pragma once

#include "CoreMinimal.h"

#include "Engine/HitResult.h"
#include "UObject/ObjectKey.h"

#include "ModularWeaponRules.h"
#include "ModularWeaponTypes.h"

class UActorComponent;
class UMeshComponent;
class UModularWeapon;
class USkinnedMeshComponent;
struct FModularWeaponSwingPart;


/**
 * Follows the blade of a weapon from frame to frame, and finds what it hits: whatever blocks the project's Weapon Channel. For as long as it's there,
 * the meshes the blade is on move their bones also while nobody sees them, such as an enemy's behind the player.
 */
class FModularWeaponSwing : public FNoncopyable
{
public:
	/**
	 * It starts from where the blade is now. A socket that nothing has gets a warning, once for each weapon asset.
	 * @param InCaller The component that calls it each frame. From now on it ticks after those meshes, or it would see the blade a frame late.
	 */
	FModularWeaponSwing(const UModularWeapon& InWeapon, FName InStartSocket, FName InEndSocket, UActorComponent* InCaller);
	~FModularWeaponSwing();

	/** Goes on from where the blade is now. What it went through until here doesn't count. */
	void Skip();

	/**
	 * What the blade hit since the last call, in order, for each part of that time in which it could: every target once in a swing, and every wall
	 * once too. A wall between the user's eyes and a target protects the target. The Distance of each result is the one from their eyes. A user
	 * without eyes, such as a trap, sees from where the blade starts as it comes to the target.
	 * @param HitEffects It goes through whoever none of these is for. Without any, it hits everyone.
	 * @param MaxTargets The most targets in one swing. 0 is everyone.
	 */
	TArray<TArray<FHitResult>> Follow(float Radius, TConstArrayView<FModularWeaponSwingPart> Parts, TConstArrayView<FModularWeaponHitEffect> HitEffects, int32 MaxTargets);

private:
	/** Where the blade is, and the meshes that say so. */
	struct FPlace
	{
		ModularWeaponRules::FBlade Blade;
		TWeakObjectPtr<UMeshComponent> StartMesh;
		TWeakObjectPtr<UMeshComponent> EndMesh;
	};

	TOptional<FPlace> FindPlace();

	/** Lets the bones of a mesh move, and those of every mesh it's attached to. */
	void MoveBones(UMeshComponent& Mesh);

	TArray<FHitResult> FindHits(const ModularWeaponRules::FBladeWay& Way, float Radius, const FModularWeaponSwingPart& Part, TConstArrayView<FModularWeaponHitEffect> HitEffects, int32 MaxTargets);

	TWeakObjectPtr<const UModularWeapon> Weapon;
	TWeakObjectPtr<UActorComponent> Caller;
	FName StartSocket;
	FName EndSocket;

	/** Where the blade was at the last call. Unset while one of its sockets isn't there. */
	TOptional<FPlace> LastPlace;
	TArray<TObjectKey<USkinnedMeshComponent>> MovingMeshes;

	/** The targets and walls this swing has hit: actors, or components that have none. */
	TArray<TWeakObjectPtr<const UObject>> Met;
	int32 TargetsHit = 0;
};
