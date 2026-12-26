#pragma once

#include "CoreMinimal.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemInterface.h"
#include "AttributeSet.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "GameplayEffect.h"
#include "GameplayEffectExecutionCalculation.h"
#include "GameplayTagAssetInterface.h"
#include "GameplayTagContainer.h"
#include "GenericTeamAgentInterface.h"

#include "ModularHitReceiverComponent.h"
#include "ModularHitTypes.h"

#include "ModularDamageTestTypes.generated.h"

class UBoxComponent;
class UPrimitiveComponent;

/** Tags only the tests use. */
namespace ModularDamageTestTags
{
	extern FGameplayTag Kind_Fire;
	extern FGameplayTag Kind_Fire_Magic;
	extern FGameplayTag Kind_Cut;
	extern FGameplayTag Kind_Stun;
	extern FGameplayTag Zone_Head;
	extern FGameplayTag Zone_Body;
	extern FGameplayTag Weapon_Handgun;
	extern FGameplayTag Weapon_Rifle;
	extern FGameplayTag Character_Undead;

	/** The module calls it as it starts. UE_DEFINE_GAMEPLAY_TAG would do without, but Unreal only wants it in modules that a finished game has too. */
	void AddTags();
}


/** Stands in for the health a project would have: every amount someone's effects gave them, added up. */
UCLASS(HideDropdown, NotBlueprintable, meta = (HideInDetailsView))
class UModularTestSet : public UAttributeSet
{
	GENERATED_BODY()

public:
	ATTRIBUTE_ACCESSORS_BASIC(UModularTestSet, Sum)

	UPROPERTY()
	FGameplayAttributeData Sum;
};


/** What a project's GE_Damage is: one effect for every amount, which it takes with a Set By Caller. */
UCLASS(HideDropdown, NotBlueprintable)
class UModularTestEffect_Amount : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UModularTestEffect_Amount();
};


/** An effect that is of a kind on its own. The test gives it the asset tag, as Unreal makes the class before the tests' tags are there. */
UCLASS(HideDropdown, NotBlueprintable)
class UModularTestEffect_OwnKind : public UModularTestEffect_Amount
{
	GENERATED_BODY()
};


/** A burn that lasts, with the hit's amount. */
UCLASS(HideDropdown, NotBlueprintable)
class UModularTestEffect_Burn : public UModularTestEffect_Amount
{
	GENERATED_BODY()

public:
	UModularTestEffect_Burn();
};


/** A stun that lasts, and needs no amount. */
UCLASS(HideDropdown, NotBlueprintable)
class UModularTestEffect_Stun : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UModularTestEffect_Stun();
};


/** A setup mistake: 30, whatever the hit's amount is. */
UCLASS(HideDropdown, NotBlueprintable)
class UModularTestEffect_Fixed : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UModularTestEffect_Fixed();
};


/** Does nothing, as only that it's there counts. */
UCLASS(HideDropdown, NotBlueprintable)
class UModularTestExecution : public UGameplayEffectExecutionCalculation
{
	GENERATED_BODY()
};


/** 30, and an execution, which might take the hit's amount. */
UCLASS(HideDropdown, NotBlueprintable)
class UModularTestEffect_Execution : public UModularTestEffect_Fixed
{
	GENERATED_BODY()

public:
	UModularTestEffect_Execution();
};


/** An ability system that doubles the level of every effect it gives out, as a project's own class can change them. */
UCLASS(HideDropdown, NotBlueprintable)
class UModularTestAbilitySystem : public UAbilitySystemComponent
{
	GENERATED_BODY()

public:
	//~ Begin UAbilitySystemComponent Interface
	virtual FGameplayEffectSpecHandle MakeOutgoingSpec(TSubclassOf<UGameplayEffect> EffectClass, float Level, FGameplayEffectContextHandle Context) const override;
	//~ End UAbilitySystemComponent Interface

	/** Gives out no effect at all, as a project's own class can for one its user may not give. */
	bool bRefusesAll = false;
};


/** A player whose ability system is on their player state, as in many games. */
UCLASS(HideDropdown, NotBlueprintable)
class AModularTestPlayer : public APawn, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	//~ Begin IAbilitySystemInterface Interface
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	//~ End IAbilitySystemInterface Interface
};


/** Someone who knows their own team, as a character written in C++ can. */
UCLASS(HideDropdown, NotBlueprintable)
class AModularTestTeamActor : public AActor, public IGenericTeamAgentInterface
{
	GENERATED_BODY()

public:
	//~ Begin IGenericTeamAgentInterface Interface
	virtual void SetGenericTeamId(const FGenericTeamId& NewTeam) override { Team = NewTeam; }
	virtual FGenericTeamId GetGenericTeamId() const override { return Team; }
	//~ End IGenericTeamAgentInterface Interface

private:
	FGenericTeamId Team;
};


/** Something that keeps its own tags, without an ability system. */
UCLASS(HideDropdown, NotBlueprintable)
class AModularTestTaggedActor : public AActor, public IGameplayTagAssetInterface
{
	GENERATED_BODY()

public:
	//~ Begin IGameplayTagAssetInterface Interface
	virtual void GetOwnedGameplayTags(FGameplayTagContainer& TagContainer) const override { TagContainer = OwnTags; }
	//~ End IGameplayTagAssetInterface Interface

	FGameplayTagContainer OwnTags;
};


/** A spike trap as a designer makes one: a trigger, and the node Apply Hit To Target on its overlap. */
UCLASS(HideDropdown, NotBlueprintable)
class AModularTestTrap : public AActor
{
	GENERATED_BODY()

public:
	AModularTestTrap();

	UPROPERTY()
	TArray<FModularHitEffect> HitEffects;

private:
	UFUNCTION()
	void HandleBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex, bool bFromSweep,
		const FHitResult& SweepResult);

	UPROPERTY()
	TObjectPtr<UBoxComponent> Trigger;
};


/** A Hit Receiver that does what a test says, and remembers every hit it heard of. */
UCLASS(HideDropdown, NotBlueprintable)
class UModularTestHitReceiver : public UModularHitReceiverComponent
{
	GENERATED_BODY()

public:
	virtual bool ModifyHit_Implementation(FModularHit& Hit) override;

	void SetHitZones(const TArray<FModularHitZone>& Zones) { HitZones = Zones; }

	/** Hears of the hits of someone else's receiver too, as damage numbers on the screen would. */
	void ListenTo(UModularHitReceiverComponent& Other);

	/** What Modify Hit does. Empty takes every hit as it is. */
	TFunction<bool(FModularHit&)> Modify;

	/** What happens on On Hit Received, such as hitting back. */
	TFunction<void(const FModularHit&)> React;

	TArray<FModularHit> Received;

	/** The same in words, such as "Goblin 10 by Arrow". They're put down as each hit comes, as who did it may be gone once a test asks. */
	TArray<FString> ReceivedInWords;

protected:
	//~ Begin UActorComponent Interface
	virtual void OnRegister() override;
	//~ End UActorComponent Interface

private:
	UFUNCTION()
	void HandleHitReceived(UModularHitReceiverComponent* Receiver, const FModularHit& Hit);
};
