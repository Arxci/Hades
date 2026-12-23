#pragma once

#include "CoreMinimal.h"

#include "Curves/CurveFloat.h"
#include "Engine/HitResult.h"
#include "GameplayEffectTypes.h"
#include "GameplayTagContainer.h"
#include "GenericTeamAgentInterface.h"
#include "Templates/SubclassOf.h"

#include "ModularHitTypes.generated.h"

class AActor;
class UGameplayEffect;


/** What a hit effect counts as, which decides the bonuses and resistances that change its amount. */
UENUM(BlueprintType)
enum class EModularHitType : uint8
{
	/** The user's Damage Dealt and the target's Damage Taken multiply it. */
	Damage,

	/** The user's Healing Dealt and the target's Healing Taken multiply it. */
	Healing,

	/** No bonus or resistance changes it, such as a push, or water on soil. */
	Neither
};


/**
 * Who a hit effect works on, seen from the user: whoever is behind the hit, such as the character who holds the weapon.
 * Teams are Unreal's Generic Team Agent interface, which takes C++. Without teams, use Target Requirements instead, such as must have
 * Character.Type.Monster.
 */
UENUM(BlueprintType)
enum class EModularHitWho : uint8
{
	/** Everyone, the user included, such as a blast that can hurt whoever set it off. */
	Anyone,

	/** Everyone but the user. */
	AnyoneButUser UMETA(DisplayName = "Anyone but the user"),

	/** Anyone whose team isn't friendly to the user's, but never the user. Someone without a team is everyone's enemy. */
	Enemies,

	/** Anyone on the user's team or on one friendly to it, and the user. */
	Friends,

	/** Only the user, when the hit reaches them, such as a blast that hurts whoever set it off less than others. */
	User UMETA(DisplayName = "The user")
};


/**
 * One thing a hit does to whoever it lands on, such as 25 damage, or a chance to set them on fire. A hit can do several.
 * The amount reaches the effect under the tag Hit.Amount, so one effect, such as GE_Damage, serves every weapon and trap: give its modifier
 * a Set By Caller magnitude with that Data Tag.
 */
USTRUCT(BlueprintType)
struct MODULARDAMAGE_API FModularHitEffect
{
	GENERATED_BODY()

	/** The effect the target gets, such as GE_Damage. Empty only tells the target's Hit Receiver about the hit, such as water on soil. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit Effect")
	TSubclassOf<UGameplayEffect> Effect;

	/**
	 * How much, such as 25, before distance, hit zones, bonuses and resistances change it. The effect isn't applied when they bring it down to
	 * 0, such as fire on someone immune to it. An effect that starts at 0 always is, such as a stun.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit Effect", meta = (ClampMin = "0"))
	float Amount = 0.0f;

	/** Which bonuses and resistances change the amount. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit Effect")
	EModularHitType CountsAs = EModularHitType::Damage;

	/**
	 * What kind it is, such as Damage.Type.Fire, for resistances, perks and the target's own reactions. The effect gets them as asset tags, and the
	 * asset tags it has on its own count as kinds too.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit Effect")
	FGameplayTagContainer Kinds;

	/** Who it works on. For others, it's as if this wasn't on the list. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit Effect")
	EModularHitWho Who = EModularHitWho::AnyoneButUser;

	/** Tags the target must have or must not have for it to work on them, such as only the undead. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit Effect")
	FGameplayTagRequirements TargetRequirements;

	/** How often it works, from 0 to 1, such as 0.2 to set one target in five on fire. Rolled once for each target of a hit. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit Effect", meta = (ClampMin = "0", ClampMax = "1"))
	float Chance = 1.0f;

	/**
	 * Multiplies the amount by how far away the target is, such as 1 up to 2000 and 0.5 from 4000 on. Along the bottom is the distance in
	 * centimeters, from where a shot started or from the middle of a blast. An empty curve keeps the full amount at any distance.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit Effect")
	FRuntimeFloatCurve ByDistance;

	/**
	 * The target's hit zones multiply the amount, such as twice for the head. Off, where it lands makes no difference, not for bonuses and
	 * resistances either, such as for healing.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hit Effect")
	bool bUseHitZones = true;
};


/** Where a hit comes from: who is behind it, what did it, and what counts for bonuses. */
USTRUCT(BlueprintType)
struct MODULARDAMAGE_API FModularHitSource
{
	GENERATED_BODY()

	/**
	 * Who is behind the hit and gets the credit, such as the character who holds the weapon. Their bonuses count. When no one is, such as for a
	 * trap that was placed in a level, the hit nodes set the Causer. Empty for no one.
	 */
	UPROPERTY(BlueprintReadWrite, Category = "Hit")
	TObjectPtr<AActor> User;

	/** What did it, such as the projectile or the trap. The user, for a hit with nothing in between. */
	UPROPERTY(BlueprintReadWrite, Category = "Hit")
	TObjectPtr<AActor> Causer;

	/** The object effects and cues get as their source object, such as the weapon. */
	UPROPERTY(BlueprintReadWrite, Category = "Hit")
	TObjectPtr<UObject> SourceObject;

	/** What it came from, such as Weapon.Type.Handgun, for bonuses and resistances that only count for some hits. */
	UPROPERTY(BlueprintReadWrite, Category = "Hit")
	FGameplayTagContainer Tags;

	/** The level effects are applied at, such as the weapon's. */
	UPROPERTY(BlueprintReadWrite, Category = "Hit")
	float Level = 1.0f;

	/** Multiplies every amount, such as by how far a shot was charged. */
	UPROPERTY(BlueprintReadWrite, Category = "Hit")
	float Strength = 1.0f;

	/**
	 * The user's team from when they launched what hits, such as a grenade that lands when they're dead already: an AI's pawn only has the team of
	 * its controller, which is gone by then. No team asks the user.
	 */
	UPROPERTY()
	FGenericTeamId Team;
};


/** What one hit effect does in a hit, with everything counted: strength, distance, hit zone, bonuses and resistances. */
USTRUCT(BlueprintType)
struct MODULARDAMAGE_API FModularHitAmount
{
	GENERATED_BODY()

	/** The effect the target gets. Empty when the hit effect has none. */
	UPROPERTY(BlueprintReadWrite, Category = "Hit")
	TSubclassOf<UGameplayEffect> Effect;

	/** How much. 0 in On Hit Received when the target's ability system refused the effect, such as for an immunity. */
	UPROPERTY(BlueprintReadWrite, Category = "Hit")
	float Amount = 0.0f;

	UPROPERTY(BlueprintReadWrite, Category = "Hit")
	EModularHitType CountsAs = EModularHitType::Damage;

	UPROPERTY(BlueprintReadWrite, Category = "Hit")
	FGameplayTagContainer Kinds;
};


/**
 * One hit on one target. All the rays of one shot that land on the same target make one hit, so a shotgun gives one reaction and not eight.
 * In Blueprint, Get Hit Damage, Get Hit Healing, Hit Has Kind and Scale Hit Damage read and change it without looping over Amounts.
 */
USTRUCT(BlueprintType)
struct MODULARDAMAGE_API FModularHit
{
	GENERATED_BODY()

	/** The amounts that count as Type, added up. */
	float GetTotal(EModularHitType Type) const;

	/** Whether any of its amounts is of the kind, or of a kind under it. */
	bool HasKind(FGameplayTag Kind) const;

	/** Multiplies the amounts that count as Type. */
	void Scale(EModularHitType Type, float Multiplier);

	UPROPERTY(BlueprintReadOnly, Category = "Hit")
	TObjectPtr<AActor> Target;

	UPROPERTY(BlueprintReadOnly, Category = "Hit")
	FModularHitSource Source;

	/** Where it landed. For several rays, the one that did the most. Without a place, such as for a blast, only the actor is set. */
	UPROPERTY(BlueprintReadOnly, Category = "Hit")
	FHitResult HitResult;

	/** The hit zone it landed in, such as Hit.Zone.Head. Empty outside every zone. */
	UPROPERTY(BlueprintReadOnly, Category = "Hit")
	FGameplayTag Zone;

	/** How many times its amounts counted there, such as 2 in a head. 1 outside every zone, and for a hit whose effects don't use hit zones. */
	UPROPERTY(BlueprintReadOnly, Category = "Hit")
	float ZoneMultiplier = 1.0f;

	/** What each hit effect that works on the target does. */
	UPROPERTY(BlueprintReadWrite, Category = "Hit")
	TArray<FModularHitAmount> Amounts;
};
