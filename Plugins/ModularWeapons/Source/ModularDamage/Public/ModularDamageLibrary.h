#pragma once

#include "CoreMinimal.h"

#include "Engine/EngineTypes.h"
#include "GameplayTagContainer.h"
#include "Kismet/BlueprintFunctionLibrary.h"

#include "ModularHitTypes.h"

#include "ModularDamageLibrary.generated.h"

class AActor;


/**
 * Hits, for any Blueprint or C++, with or without a weapon: a trap, a fall, an explosion, an enemy's touch.
 * Only an actor with an ability system or a Hit Receiver can be hit.
 */
UCLASS()
class MODULARDAMAGE_API UModularDamageLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Hits one actor, such as from a trap's overlap. Returns whether it landed: false when none of the hit effects works on the target, or its
	 * Hit Receiver refused it.
	 * @param HitEffects What the hit does. Make it a variable, to set it in the details panel.
	 * @param Causer What did it, such as the trap.
	 * @param User Who gets the credit and whose bonuses count. Empty uses the Causer's Instigator, or else the Causer.
	 * @param HitResult Where it landed, such as from a trace, for hit zones, cues and By Distance. May be left empty, such as for a trap: cues
	 *        then play at the target itself, and By Distance counts 0 cm.
	 * @param Tags What it came from, such as Trap.Spikes, for bonuses and resistances that only count for some hits.
	 * @param Level The level the effects are applied at.
	 * @param Strength Multiplies every amount, such as 0.5 for a weak one.
	 */
	UFUNCTION(BlueprintCallable, Category = "Hits", meta = (DefaultToSelf = "Causer", AutoCreateRefTerm = "HitResult, Tags", AdvancedDisplay = "User, HitResult, Tags, Level, Strength"))
	static bool ApplyHitToTarget(AActor* Target, const TArray<FModularHitEffect>& HitEffects, AActor* Causer, AActor* User, const FHitResult& HitResult,
		const FGameplayTagContainer& Tags, float Level = 1.0f, float Strength = 1.0f);

	/**
	 * Hits every actor within a radius once, such as an explosion or a shout. The Causer is left out, such as the barrel that explodes, unless
	 * it's also who is behind it: set as User, or its own Instigator, as characters are. Then Who decides, as for everyone. By Distance counts
	 * from Center. Hit zones don't count, as a blast lands on the whole body. Returns the actors it landed on.
	 * @param bBlockedByWalls Leaves out whoever is behind something that blocks Wall Channel.
	 * @param WallChannel What something has to block to be a wall.
	 * @param Level The level the effects are applied at.
	 * @param Strength Multiplies every amount, such as 0.5 for a weak one.
	 */
	UFUNCTION(BlueprintCallable, Category = "Hits", meta = (DefaultToSelf = "Causer", AutoCreateRefTerm = "Tags", AdvancedDisplay = "User, Tags, WallChannel, Level, Strength"))
	static TArray<AActor*> ApplyHitInRadius(FVector Center, float Radius, const TArray<FModularHitEffect>& HitEffects, AActor* Causer, AActor* User,
		const FGameplayTagContainer& Tags, bool bBlockedByWalls = true, ECollisionChannel WallChannel = ECC_Visibility, float Level = 1.0f, float Strength = 1.0f);

	/**
	 * What a hit effect would do to a target, without doing it, such as for an AI's choice or a number in a menu. 0 when it doesn't work on
	 * them. Leaves out Chance and what the target's Modify Hit would change.
	 */
	UFUNCTION(BlueprintPure, Category = "Hits", meta = (DefaultToSelf = "Causer", AutoCreateRefTerm = "HitResult, Tags", AdvancedDisplay = "User, HitResult, Tags, Strength"))
	static float PreviewHitAmount(AActor* Target, const FModularHitEffect& HitEffect, AActor* Causer, AActor* User, const FHitResult& HitResult,
		const FGameplayTagContainer& Tags, float Strength = 1.0f);

	// Reading and changing a hit, such as in Modify Hit and On Hit Received.
	/** The damage of a hit: all its amounts that count as damage. */
	UFUNCTION(BlueprintPure, Category = "Hits")
	static float GetHitDamage(const FModularHit& Hit);

	/** The healing of a hit: all its amounts that count as healing. */
	UFUNCTION(BlueprintPure, Category = "Hits")
	static float GetHitHealing(const FModularHit& Hit);

	/** Whether a hit is of a kind, or of a kind under it, such as Damage.Type.Fire. */
	UFUNCTION(BlueprintPure, Category = "Hits")
	static bool HitHasKind(const FModularHit& Hit, FGameplayTag Kind);

	/** Multiplies the damage of a hit in Modify Hit, such as by 0.2 for a block, or 0 to take none and still react. */
	UFUNCTION(BlueprintCallable, Category = "Hits")
	static void ScaleHitDamage(UPARAM(ref) FModularHit& Hit, float Multiplier);

	// For C++.
	/**
	 * Hits one target, from every place one attack touched it: a shotgun's eight rays make one hit, and each still counts its own distance and
	 * hit zone. Returns whether it landed, and the hit as the target got it.
	 */
	static bool ApplyHit(const FModularHitSource& Source, const TArray<FModularHitEffect>& HitEffects, AActor* Target, const TArray<FHitResult>& Rays, FModularHit& OutHit);

	/**
	 * Apply Hit In Radius, for a source that isn't a plain actor, such as a weapon's projectile. The Causer is left out unless it's also the User.
	 * Returns each hit as its target got it.
	 */
	static TArray<FModularHit> ApplyHitsInRadius(const FModularHitSource& Source, const TArray<FModularHitEffect>& HitEffects, const FVector& Center, float Radius,
		bool bBlockedByWalls, ECollisionChannel WallChannel);

	/**
	 * Finds everyone Apply Hits In Radius reaches who is also within an angle of a direction, such as for a flame, and hits no one. Someone counts
	 * as soon as a part of them is within it, so a giant right in front does, wherever their middle is. Returns a hit result for each, nearest
	 * first: their part that is nearest to Center, the nearest point of that part, and how far that is.
	 * @param Angle How far it reaches to each side of Direction, in degrees. 180 is all around.
	 */
	static TArray<FHitResult> FindTargetsInArea(const FModularHitSource& Source, const FVector& Center, float Radius, const FVector& Direction, float Angle,
		bool bBlockedByWalls, ECollisionChannel WallChannel);

	/** Whether the actor can be hit: it has an ability system or a Hit Receiver. */
	static bool CanBeHit(const AActor* Actor);

	/** Whether Who takes in the target, seen from the user, or from the user and the team of a hit's source. */
	static bool MatchesWho(EModularHitWho Who, const AActor* User, const AActor* Target);
	static bool MatchesWho(EModularHitWho Who, const FModularHitSource& Source, const AActor* Target);

	/** Whether a hit effect works on the target: its Who takes them in, and they meet its Target Requirements. Its Chance doesn't count. */
	static bool WorksOn(const FModularHitEffect& HitEffect, const FModularHitSource& Source, const AActor* Target);

	/**
	 * The pawn of a controller or a player state, as that's who fights, and anyone else as they are. A Blueprint can connect either: an ability
	 * names the player state as its owner when the ability system is on it.
	 */
	static AActor* FindPawnOf(AActor* Actor);

	/** The team Who goes by: the actor's, or else its controller's, as an AI's pawn has none of its own. */
	static FGenericTeamId FindTeam(const AActor* Actor);
};
