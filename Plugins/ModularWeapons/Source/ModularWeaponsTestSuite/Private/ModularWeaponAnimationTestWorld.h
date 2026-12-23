#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Animation/AnimTypes.h"

#include "ModularWeaponTestWorld.h"

class UAnimComposite;
class UAnimMontage;
class UAnimSequenceBase;
class USkeletalMeshComponent;


/** A test world for weapons that are seen: with someone whose mesh plays montages, montages to play on it, and what's attached to them. */
class FModularWeaponAnimationTestWorld : public FModularWeaponTestWorld
{
public:
	using FModularWeaponTestWorld::FModularWeaponTestWorld;
	~FModularWeaponAnimationTestWorld();

	/** Adds someone as Add User does, with a skeletal mesh that plays montages. */
	UModularTestWeaponComponent& AddAnimatedUser(const TArray<FModularStartingWeapon>& StartingWeapons = {}, const FVector& Place = FVector::ZeroVector);

	/** Gives an actor a skeletal mesh. Without an Anim Class, it plays no montages. */
	USkeletalMeshComponent& AddMesh(AActor& Actor, FName Name = NAME_None, TSubclassOf<UAnimInstance> AnimClass = UModularTestAnimInstance::StaticClass());

	/** Makes a montage for the test meshes, this long, with a Weapon Moment at each of these times. */
	UAnimMontage& MakeMontage(float Length, const TArray<float>& Moments = {});

	/** Makes a montage that plays an animation. */
	UAnimMontage& MakeMontageOf(UAnimSequenceBase& Animation);

	/** Makes a plain animation for the test meshes, this long, with a Weapon Moment at each of these times. */
	UAnimComposite& MakeAnimation(float Length, const TArray<float>& Moments = {});

	/** Puts a Weapon Moment into a montage or an animation. */
	static void AddMoment(UAnimSequenceBase& Animation, float Time, EMontageNotifyTickType::Type TickType = EMontageNotifyTickType::Queued, float Chance = 1.0f);

	/** Whether a montage plays on someone's first skeletal mesh, and nothing has stopped it. */
	static bool IsPlaying(const UModularWeaponComponent& Component, const UAnimMontage& Montage);

	/** Every weapon someone has, by its asset's name and its state, in order, such as "Rifle Ready, Knife PutAway". */
	static FString DescribeWeapons(const UModularWeaponComponent& Component);

	/** What's attached to someone, such as the Looks of the weapons that are out. */
	static TArray<AActor*> GetLooks(const UModularWeaponComponent& Component);

	/** An asset of the engine that isn't in memory. The end of the test unloads it again. */
	FSoftObjectPath GetUnloadedAsset();

	/** Pauses the game, as an inventory screen does, or goes on with it. */
	void SetPaused(bool bPaused);

	/** How long it takes until something is so, to a frame. After 600 frames it gives up. */
	double GetTimeUntil(TFunctionRef<bool()> IsSo);

private:
	/** The montages and animations the test made, which nothing else may refer to yet. */
	TArray<TStrongObjectPtr<UObject>> Animations;
};

#endif // WITH_DEV_AUTOMATION_TESTS
