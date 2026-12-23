#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Templates/Function.h"
#include "Templates/SubclassOf.h"
#include "UObject/StrongObjectPtr.h"

#include "ModularTargetTestWorld.h"

class UAnimComposite;
class UAnimMontage;
class UAnimNotify;
class UAnimNotifyState;
class UAnimSequenceBase;
class USkeletalMeshComponent;


/** A small world with people who swing blades, which a test turns at any frame rate. */
class FModularSwingTestWorld : public FModularTargetTestWorld
{
public:
	using FModularTargetTestWorld::FModularTargetTestWorld;

	/** The frame rates at which a swing has to hit the same. */
	static constexpr double FrameRates[] = { 20.0, 30.0, 60.0, 144.0 };

	/** How long a swing of Make Knife can hit, and how long until the next one, in seconds. */
	static constexpr float SwingTime = 0.4f;
	static constexpr float TimeBetweenSwings = 0.5f;

	/** A place around the middle: an angle from straight ahead to the right, and how far away it is. */
	static FVector At(double Angle, double Distance, double Height = 0.0);

	/** Makes a weapon asset that swings a blade, and does 10 damage to whoever it hits. */
	UModularWeaponDefinition& MakeKnife(FName Name = TEXT("Knife"));

	/** Adds someone who looks along X, with such a weapon in their hand. Its blade is from 50 to 150 away from their middle, and points ahead. */
	UModularTestWeaponComponent& AddSwinger();
	UModularTestWeaponComponent& AddSwinger(const UModularWeaponDefinition& Weapon, FName Name = TEXT("Hero"), const FVector& Place = FVector::ZeroVector);

	/** Adds a mesh with the two sockets of a blade to someone, this far from their middle. */
	static UModularTestMesh& AddBlade(AActor& User, double Handle = 50.0, double Tip = 150.0);

	/** The blade of Add Swinger. */
	static UModularTestMesh& GetBlade(const UModularWeaponComponent& Weapons);

	/** Points a blade at an angle, as At counts them. Its sockets turn with it, as they do in a hand. */
	static void Point(UModularTestMesh& Blade, double Angle);

	/** Lets time pass at a frame rate. Before each frame it says how much has passed at its end, so a test can put things where they are by then. */
	void Play(double Seconds, double FrameRate, TFunctionRef<void(double Time)> Move);

	/** Lets time pass while a blade turns evenly from one angle to another. It can be gone meanwhile. */
	void Turn(UModularTestMesh& Blade, double From, double To, double Seconds, double FrameRate = 60.0);

	/** Lets someone attack while their blade turns, and waits until they can attack again. Returns the hits On Hit told, such as "Goblin 10". */
	FString Swing(UModularTestWeaponComponent& Weapons, double From = -90.0, double To = 90.0, double Seconds = 0.2, double FrameRate = 60.0);

	/** Gives someone a body that plays montages. */
	static USkeletalMeshComponent& AddBody(UModularTestWeaponComponent& Weapons, const TCHAR* Mesh = TEXT("/Engine/EngineMeshes/SkeletalCube.SkeletalCube"));

	/** Makes an empty montage for the body of Add Body, this long. */
	UAnimMontage& MakeSwingMontage(float Length);

	/** Lets another section of a montage begin at a time. What's before that doesn't go on to it. */
	static void AddSection(UAnimMontage& Montage, FName Name, float Start);

	/** Makes an empty animation for it. */
	UAnimComposite& MakeSwingAnimation(float Length);

	/** Makes a montage that plays an animation, such as twice as fast. */
	UAnimMontage& MakeSwingMontageOf(UAnimSequenceBase& Animation, float PlayRate = 1.0f);

	/** Puts a notify into a montage or an animation. */
	static void AddNotify(UAnimSequenceBase& Animation, TSubclassOf<UAnimNotify> Notify, float Time);

	/** Puts a notify state into it, from one time to another. */
	static void AddNotifyState(UAnimSequenceBase& Animation, TSubclassOf<UAnimNotifyState> State, float Start, float End);

private:
	/** What the test made, as nothing else may refer to it yet. */
	TArray<TStrongObjectPtr<UObject>> SwingAnimations;
};

#endif // WITH_DEV_AUTOMATION_TESTS
