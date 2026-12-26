#pragma once

#include "CoreMinimal.h"

#include "GameFramework/Character.h"

#include "AbilitySystemInterface.h"

#include "ModularVitalTypes.h"

#include "HadesCharacterBase.generated.h"

class UAbilitySystemComponent;
class UGameplayAbility;
class UGameplayEffect;

class UHadesAbilitySystemComponent;
class UHadesMovementSet;
class UHadesCharacterMovementComponent;
class UModularDamageSet;
class UModularHealthSet;
class UModularVitalsComponent;

UCLASS(PrioritizeCategories = ("Character"))
class HADES_API AHadesCharacterBase : public ACharacter, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	AHadesCharacterBase(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	//~ Begin IAbilitySystemInterface
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	//~ End IAbilitySystemInterface

	//~ Begin ACharacter Interface
	virtual void UnPossessed() override;
	virtual void OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
	virtual void OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
	//~ End ACharacter Interface
public:
	//Movement
	virtual void OnStartRun();
	virtual void OnEndRun();

	/** The character starts to move, or comes to a stand. */
	virtual void OnMovingChanged(bool bNowMoving);

	UFUNCTION(BlueprintImplementableEvent, Category = "Character", meta = (DisplayName = "OnStartRun", ScriptName = "OnStartRun"))
	void K2_OnStartRun();
	UFUNCTION(BlueprintImplementableEvent, Category = "Character", meta = (DisplayName = "OnEndRun", ScriptName = "OnEndRun"))
	void K2_OnEndRun();

	/** Health reached 0. Death Instigator is who caused it, empty when no one was given. Nothing else happens on death yet. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Character", meta = (DisplayName = "OnDeath", ScriptName = "OnDeath"))
	void K2_OnDeath(AActor* DeathInstigator);

	UFUNCTION(BlueprintCallable, Category = "Character")
	void Run();
	UFUNCTION(BlueprintCallable, Category = "Character")
	void StopRun();

public:
	//Utility
	UFUNCTION(BlueprintPure, Category = "Character")
	bool IsRunning() const;
	UHadesAbilitySystemComponent* GetHadesAbilitySystemComponent() const { return HadesAbilitySystemComponent; }
	UFUNCTION(BlueprintPure, Category = "Character")
	UHadesCharacterMovementComponent* GetHadesCharacterMovement() const { return HadesCharacterMovement; }
	UFUNCTION(BlueprintPure, Category = "Character")
	UModularVitalsComponent* GetVitalsComponent() const { return VitalsComponent; }

protected:
	virtual void BeginPlay() override;
	virtual void NotifyControllerChanged() override;

protected:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Character")
	TObjectPtr<UHadesAbilitySystemComponent> HadesAbilitySystemComponent;

	/** The character's vitals, such as health. List their definitions in its Vitals, such as DA_Vital_Health. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Character")
	TObjectPtr<UModularVitalsComponent> VitalsComponent;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character")
	TArray<TSubclassOf<UGameplayAbility>> DefaultAbilities;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character")
	TArray<TSubclassOf<UGameplayEffect>> DefaultEffects;

private:
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Character", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UHadesCharacterMovementComponent> HadesCharacterMovement;
	
	/** Created as a subobject so the ability system component finds and registers it on its own. */
	UPROPERTY()
	TObjectPtr<UHadesMovementSet> MovementSet;

	/** Health and Max Health, which widgets such as the inventory's condition panel show. Registered as Movement Set is. */
	UPROPERTY()
	TObjectPtr<UModularHealthSet> HealthSet;

	/** Damage Dealt and Taken, Healing Dealt and Taken: multipliers effects change for bonuses and resistances. Registered as Movement Set is. */
	UPROPERTY()
	TObjectPtr<UModularDamageSet> DamageSet;

	/** Calls On Death when health empties. */
	UFUNCTION()
	void HandleVitalEmptied(UModularVitalsComponent* Component, const FModularVitalChange& Change);
};
