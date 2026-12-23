#pragma once

#include "CoreMinimal.h"

#include "Camera/PlayerCameraManager.h"
#include "GameFramework/Pawn.h"
#include "GameplayCueInterface.h"
#include "GameplayEffectTypes.h"

#include "ModularWeaponTestTypes.h"

#include "ModularTargetTestTypes.generated.h"

/** Tags only the tests of what a weapon reaches use. */
namespace ModularTargetTestTags
{
	extern FGameplayTag Type_Rifle;
	extern FGameplayTag Zone_Head;
	extern FGameplayTag Cue_Use;
	extern FGameplayTag Cue_Charge;
	extern FGameplayTag Cue_Loop;
	extern FGameplayTag Cue_Trail;
	extern FGameplayTag Cue_Hit;
	extern FGameplayTag Cue_Empty;

	void AddTags();
}


/** A player's camera that stays where a test puts it. */
UCLASS(HideDropdown, NotBlueprintable)
class AModularTestCamera : public APlayerCameraManager
{
	GENERATED_BODY()

public:
	/** Looks from a place in a direction, as the game's own camera does. */
	void Look(const FVector& Place, const FRotator& Direction);

	/** Draws first-person meshes with a field of view and a scale of their own, or as everything else with 0. */
	void SetFirstPerson(float FieldOfView, float Scale = 1.0f);

	//~ Begin APlayerCameraManager Interface
	virtual void UpdateCamera(float DeltaTime) override {}
	//~ End APlayerCameraManager Interface
};


/** A cue that played on someone. */
struct FModularTestCue
{
	FGameplayTag Tag;
	EGameplayCueEvent::Type Event = EGameplayCueEvent::Executed;
	FGameplayCueParameters Parameters;
};


/** A pawn that a player or an AI can have. It remembers the cues that play on it, in order. */
UCLASS(HideDropdown, NotBlueprintable)
class AModularTestShooter : public APawn, public IGameplayCueInterface
{
	GENERATED_BODY()

public:
	TArray<FModularTestCue> Cues;

	/** What the game does as a cue plays, such as removing the shooter. */
	TFunction<void(const FModularTestCue& Cue)> React;

	//~ Begin IGameplayCueInterface Interface
	using IGameplayCueInterface::HandleGameplayCue;
	virtual void HandleGameplayCue(UObject* Self, FGameplayTag GameplayCueTag, EGameplayCueEvent::Type EventType, const FGameplayCueParameters& Parameters) override;
	//~ End IGameplayCueInterface Interface
};


/** Aims where its barrel points, as a turret's Blueprint does: it asks its weapon for a socket. */
UCLASS(HideDropdown, NotBlueprintable)
class UModularTestWeaponComponent_Turret : public UModularTestWeaponComponent
{
	GENERATED_BODY()

public:
	/** The socket it aims along. Empty leaves both of what Get Aim returns empty, as a Blueprint that forgot to connect them does. */
	FName Barrel;

	//~ Begin UModularWeaponComponent Interface
	virtual void GetAim_Implementation(FVector& Start, FVector& Direction) const override;
	//~ End UModularWeaponComponent Interface
};
