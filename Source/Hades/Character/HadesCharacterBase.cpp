#include "HadesCharacterBase.h"

#include "Abilities/GameplayAbility.h"
#include "GameplayEffect.h"

#include "HadesCharacterMovementComponent.h"
#include "Hades/AbilitySystem/HadesAbilitySystemComponent.h"
#include "Hades/AbilitySystem/Attributes/HadesMovementSet.h"
#include "Hades/HadesGameplayTags.h"

#include "ModularDamageSet.h"
#include "ModularVitalSets.h"
#include "ModularVitalsComponent.h"
#include "ModularVitalsTags.h"


AHadesCharacterBase::AHadesCharacterBase(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer.SetDefaultSubobjectClass<UHadesCharacterMovementComponent>(CharacterMovementComponentName))
{
	PrimaryActorTick.bCanEverTick = true;

	HadesCharacterMovement = Cast<UHadesCharacterMovementComponent>(GetCharacterMovement());
	HadesAbilitySystemComponent = CreateDefaultSubobject<UHadesAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	MovementSet = CreateDefaultSubobject<UHadesMovementSet>(TEXT("MovementSet"));
	HealthSet = CreateDefaultSubobject<UModularHealthSet>(TEXT("HealthSet"));
	DamageSet = CreateDefaultSubobject<UModularDamageSet>(TEXT("DamageSet"));
	VitalsComponent = CreateDefaultSubobject<UModularVitalsComponent>(TEXT("VitalsComponent"));

	GetCharacterMovement()->GetNavAgentPropertiesRef().bCanCrouch = true;
}

UAbilitySystemComponent* AHadesCharacterBase::GetAbilitySystemComponent() const
{
	return HadesAbilitySystemComponent;
}

void AHadesCharacterBase::UnPossessed()
{
	// Without a controller, Unreal doesn't move it anymore, not even to a stop, so it would count as moving for good.
	if (HadesCharacterMovement && !HadesCharacterMovement->bRunPhysicsWithNoController)
	{
		HadesCharacterMovement->StopMovementImmediately();
	}

	Super::UnPossessed();
}

void AHadesCharacterBase::NotifyControllerChanged()
{
	Super::NotifyControllerChanged();
	
	if (HadesAbilitySystemComponent)
	{
		HadesAbilitySystemComponent->RefreshAbilityActorInfo();
	}
}

void AHadesCharacterBase::BeginPlay()
{
	// Bound before the vitals start, which they do in Super's Begin Play.
	if (VitalsComponent)
	{
		VitalsComponent->OnVitalEmptied.AddUniqueDynamic(this, &ThisClass::HandleVitalEmptied);
	}

	Super::BeginPlay();

	if (HasAuthority() && HadesAbilitySystemComponent)
	{
		FGameplayEffectContextHandle EffectContext = HadesAbilitySystemComponent->MakeEffectContext();
		EffectContext.AddSourceObject(this);
		for (const TSubclassOf<UGameplayEffect>& EffectClass : DefaultEffects)
		{
			const FGameplayEffectSpecHandle EffectSpec = HadesAbilitySystemComponent->MakeOutgoingSpec(EffectClass, 1.0f, EffectContext);
			if (EffectSpec.IsValid())
			{
				HadesAbilitySystemComponent->ApplyGameplayEffectSpecToSelf(*EffectSpec.Data);
			}
		}

		for (const TSubclassOf<UGameplayAbility>& AbilityClass : DefaultAbilities)
		{
			if (AbilityClass)
			{
				HadesAbilitySystemComponent->GiveAbility(FGameplayAbilitySpec(AbilityClass));
			}
		}
	}
}

void AHadesCharacterBase::HandleVitalEmptied(UModularVitalsComponent* Component, const FModularVitalChange& Change)
{
	if (Change.Vital == ModularVitalsTags::Vital_Health)
	{
		K2_OnDeath(Change.Instigator);
	}
}

void AHadesCharacterBase::Run()
{
	if (HadesCharacterMovement)
	{
		HadesCharacterMovement->SetWantsToRun(true);
	}
}

void AHadesCharacterBase::StopRun()
{
	if (HadesCharacterMovement)
	{
		HadesCharacterMovement->SetWantsToRun(false);
	}
}

void AHadesCharacterBase::OnStartRun()
{
	if (HadesAbilitySystemComponent)
	{
		HadesAbilitySystemComponent->SetLooseGameplayTagCount(HadesGameplayTags::Character_State_Running, 1);
	}

	K2_OnStartRun();
}

void AHadesCharacterBase::OnEndRun()
{
	if (HadesAbilitySystemComponent)
	{
		HadesAbilitySystemComponent->SetLooseGameplayTagCount(HadesGameplayTags::Character_State_Running, 0);
	}

	K2_OnEndRun();
}

void AHadesCharacterBase::OnMovingChanged(bool bNowMoving)
{
	if (HadesAbilitySystemComponent)
	{
		HadesAbilitySystemComponent->SetLooseGameplayTagCount(HadesGameplayTags::Character_State_Moving, bNowMoving ? 1 : 0);
	}
}

void AHadesCharacterBase::OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	if (HadesAbilitySystemComponent)
	{
		HadesAbilitySystemComponent->SetLooseGameplayTagCount(HadesGameplayTags::Character_State_Crouching, 1);
	}
	
	Super::OnStartCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
}

void AHadesCharacterBase::OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	if (HadesAbilitySystemComponent)
	{
		HadesAbilitySystemComponent->SetLooseGameplayTagCount(HadesGameplayTags::Character_State_Crouching, 0);
	}
	
	Super::OnEndCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
}

//Utility
bool AHadesCharacterBase::IsRunning() const
{
	return HadesCharacterMovement && HadesCharacterMovement->IsRunning();
}
