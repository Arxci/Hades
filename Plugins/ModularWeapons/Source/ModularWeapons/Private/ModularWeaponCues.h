#pragma once

#include "CoreMinimal.h"

#include "Engine/HitResult.h"
#include "GameplayEffectTypes.h"
#include "GameplayTagContainer.h"

class AActor;
class UModularWeapon;
struct FModularHitSource;


/** Plays the cues of a weapon, through its user's ability system. Nothing plays for an empty tag, or once the user is gone. */
namespace ModularWeaponCues
{
	/** What a cue at the weapon gets: its user, the weapon, its tags and level, where a socket is seen, and the mesh to attach to. */
	FGameplayCueParameters MakeParameters(const UModularWeapon& Weapon, FName Socket);

	/** Plays a cue once. The hit result reaches it in its Effect Context. */
	void Play(const UModularWeapon& Weapon, FGameplayTag Cue, const FGameplayCueParameters& Parameters, const FHitResult* HitResult = nullptr);

	/** Starts a cue that plays until End, such as the hum of a drawn bow. Another weapon with the same cue keeps its own. */
	void Start(const UModularWeapon& Weapon, FGameplayTag Cue, const FGameplayCueParameters& Parameters);
	void End(const UModularWeapon& Weapon, FGameplayTag Cue, const FGameplayCueParameters& Parameters);

	/** Plays the Hit cue where something was hit, and at whoever was hit when nothing tells where. It can attach to what was hit. */
	void PlayHit(const UModularWeapon& Weapon, FGameplayTag Cue, const FHitResult& HitResult);

	/** Plays the Trail cue of a ray, from the muzzle to where it ended. */
	void PlayTrail(const UModularWeapon& Weapon, FGameplayTag Cue, const FGameplayCueParameters& Muzzle, const FHitResult& Ended);

	/**
	 * Plays a cue for something that flew off, such as an arrow, where it hit. It works without a weapon, and once the user is gone.
	 * @param Player Who plays it, with or without an ability system. Unreal ends a cue along with them, so never what is gone right after.
	 * @param HitResult Where. It has to be a blocking hit, or Unreal plays the cue at the Player.
	 * @param Magnitude The cue's Raw Magnitude, such as how far an explosion reaches.
	 */
	void PlayAt(AActor& Player, const FModularHitSource& Source, FGameplayTag Cue, const FHitResult& HitResult, float Magnitude = 0.0f);
}
