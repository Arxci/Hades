#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameplayEffect.h"
#include "GameplayTagContainer.h"
#include "Templates/SubclassOf.h"
#include "Tests/AutomationCommon.h"

#include "ModularDamageTestTypes.h"
#include "ModularHitTypes.h"

class APawn;
class FAutomationTestBase;
class UAbilitySystemComponent;
class UPrimitiveComponent;


/**
 * A small world for one test, which plays as soon as it's made, with short ways to put someone in it and to see what a hit did to them.
 * A warning of this plugin that the test doesn't expect makes it fail.
 */
class FModularDamageTestWorld
{
public:
	explicit FModularDamageTestWorld(FAutomationTestBase& InTest);
	~FModularDamageTestWorld();

	/** Adds an actor with nothing to it yet: no place, no collision, and nothing that can be hit. */
	template <typename T = AActor>
	T& AddActor()
	{
		return *Wrapper.GetTestWorld()->SpawnActor<T>();
	}

	/** Adds someone the size of a person who can be hit, with a Damage Set, and with their middle at a place. */
	template <typename T = AActor>
	T& AddCharacter(const FVector& Place = FVector::ZeroVector)
	{
		T& Character = AddActor<T>();
		AddCapsule(Character, Place);
		AddAbilitySystem(Character);
		return Character;
	}

	/** Adds a player the size of a person, whose ability system is on their player state, with a Damage Set. */
	AModularTestPlayer& AddPlayer(const FVector& Place = FVector::ZeroVector);

	/** Puts an AI in charge of a pawn, and on a team. */
	void AddController(APawn& Pawn, uint8 Team);

	/** Gives an actor a part with collision, at a place in the world. The first one is its root. */
	UPrimitiveComponent& AddBox(AActor& Actor, const FVector& Place, const FVector& HalfSize, FName Profile = TEXT("BlockAllDynamic"), FName Name = NAME_None);
	UPrimitiveComponent& AddSphere(AActor& Actor, const FVector& Place, float Radius, FName Profile);

	/** Gives an actor the body of a person: 40 to each side, and 90 up and down. */
	UPrimitiveComponent& AddCapsule(AActor& Actor, const FVector& Place);

	void AddAbilitySystem(AActor& Actor, bool bWithDamageSet = true);

	/** Gives an actor a Hit Receiver, which remembers every hit it hears of. */
	UModularTestHitReceiver& AddReceiver(AActor& Actor, const TArray<FModularHitZone>& Zones = {});

	/** Gives someone a bonus or a resistance as a project does: an effect that multiplies an attribute of the Damage Set, for hits with these tags. */
	void AddMultiplier(AActor& Actor, const FGameplayAttribute& Attribute, float Multiplier, FGameplayTag SourceTag = FGameplayTag(), FGameplayTag TargetTag = FGameplayTag());

	/** Remembers every effect someone gets from now on. */
	TSharedRef<TArray<FGameplayEffectSpec>> RecordEffects(AActor& Actor);

	/** Tests what a hit with one hit effect gives someone, that its C++ caller hears the same, and that Preview Hit Amount says so before. */
	void TestAmount(const FString& What, float Expected, AActor& Target, const FModularHitEffect& HitEffect, const FModularHitSource& Source, const TArray<FHitResult>& Rays = {});

	static UAbilitySystemComponent& GetAbilitySystem(const AActor& Actor);

	/** Every amount someone's effects gave them, added up. */
	static float GetSum(const AActor& Actor);

	/** How many effects of a class someone has, such as burns that still last. */
	static int32 CountEffects(const AActor& Actor, TSubclassOf<UGameplayEffect> Effect);

	/** A hit effect with the test's own damage effect, for anyone but the user. */
	static FModularHitEffect MakeHitEffect(float Amount, FGameplayTag Kind = FGameplayTag(), TSubclassOf<UGameplayEffect> Effect = UModularTestEffect_Amount::StaticClass());

	/** Full where the hit started, half at 500, and nothing from 1000 on. */
	static FRuntimeFloatCurve MakeFading();

	static FModularHitZone MakeZone(FGameplayTag Tag, float Multiplier, const TArray<FName>& Bones, const TArray<FName>& Components);

	/** Where a hit comes from that someone does themselves, such as a shot. */
	static FModularHitSource MakeSource(AActor& User, FGameplayTag Tag = FGameplayTag());

	/** A ray that landed on a part of someone, this far from where it started. */
	static FHitResult MakeRay(UPrimitiveComponent& Part, float Distance = 0.0f, FName Bone = NAME_None);

protected:
	FAutomationTestBase& Test;
	FTestWorldWrapper Wrapper;
};

#endif // WITH_DEV_AUTOMATION_TESTS
