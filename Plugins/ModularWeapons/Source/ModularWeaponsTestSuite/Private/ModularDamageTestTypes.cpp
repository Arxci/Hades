#include "ModularDamageTestTypes.h"

#include "Components/BoxComponent.h"
#include "GameFramework/PlayerState.h"
#include "GameplayTagsManager.h"

#include "ModularDamageLibrary.h"
#include "ModularDamageTags.h"

namespace ModularDamageTestTags
{
	FGameplayTag Kind_Fire;
	FGameplayTag Kind_Fire_Magic;
	FGameplayTag Kind_Cut;
	FGameplayTag Kind_Stun;
	FGameplayTag Zone_Head;
	FGameplayTag Zone_Body;
	FGameplayTag Weapon_Handgun;
	FGameplayTag Weapon_Rifle;
	FGameplayTag Character_Undead;

	void AddTags()
	{
		UGameplayTagsManager& Manager = UGameplayTagsManager::Get();
		Kind_Fire = Manager.AddNativeGameplayTag(TEXT("Hit.Test.Kind.Fire"));
		Kind_Fire_Magic = Manager.AddNativeGameplayTag(TEXT("Hit.Test.Kind.Fire.Magic"));
		Kind_Cut = Manager.AddNativeGameplayTag(TEXT("Hit.Test.Kind.Cut"));
		Kind_Stun = Manager.AddNativeGameplayTag(TEXT("Hit.Test.Kind.Stun"));
		Zone_Head = Manager.AddNativeGameplayTag(TEXT("Hit.Test.Zone.Head"));
		Zone_Body = Manager.AddNativeGameplayTag(TEXT("Hit.Test.Zone.Body"));
		Weapon_Handgun = Manager.AddNativeGameplayTag(TEXT("Hit.Test.Weapon.Handgun"));
		Weapon_Rifle = Manager.AddNativeGameplayTag(TEXT("Hit.Test.Weapon.Rifle"));
		Character_Undead = Manager.AddNativeGameplayTag(TEXT("Hit.Test.Character.Undead"));
	}
}

UModularTestEffect_Amount::UModularTestEffect_Amount()
{
	FSetByCallerFloat HitAmount;
	HitAmount.DataTag = ModularDamageTags::Hit_Amount;

	FGameplayModifierInfo& Modifier = Modifiers.AddDefaulted_GetRef();
	Modifier.Attribute = UModularTestSet::GetSumAttribute();
	Modifier.ModifierOp = EGameplayModOp::AddBase;
	Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(HitAmount);
}

UModularTestEffect_Burn::UModularTestEffect_Burn()
{
	DurationPolicy = EGameplayEffectDurationType::HasDuration;
	DurationMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(10.0f));
}

UModularTestEffect_Stun::UModularTestEffect_Stun()
{
	DurationPolicy = EGameplayEffectDurationType::HasDuration;
	DurationMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(10.0f));
}

UModularTestEffect_Fixed::UModularTestEffect_Fixed()
{
	FGameplayModifierInfo& Modifier = Modifiers.AddDefaulted_GetRef();
	Modifier.Attribute = UModularTestSet::GetSumAttribute();
	Modifier.ModifierOp = EGameplayModOp::AddBase;
	Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(30.0f));
}

UModularTestEffect_Execution::UModularTestEffect_Execution()
{
	Executions.AddDefaulted_GetRef().CalculationClass = UModularTestExecution::StaticClass();
}

FGameplayEffectSpecHandle UModularTestAbilitySystem::MakeOutgoingSpec(TSubclassOf<UGameplayEffect> EffectClass, float Level, FGameplayEffectContextHandle Context) const
{
	return bRefusesAll ? FGameplayEffectSpecHandle() : Super::MakeOutgoingSpec(EffectClass, Level * 2.0f, Context);
}

UAbilitySystemComponent* AModularTestPlayer::GetAbilitySystemComponent() const
{
	return GetPlayerState() ? GetPlayerState()->FindComponentByClass<UAbilitySystemComponent>() : nullptr;
}

AModularTestTrap::AModularTestTrap()
{
	Trigger = CreateDefaultSubobject<UBoxComponent>(TEXT("Trigger"));
	Trigger->InitBoxExtent(FVector(50.0));
	Trigger->SetCollisionProfileName(TEXT("Trigger"));
	Trigger->OnComponentBeginOverlap.AddDynamic(this, &ThisClass::HandleBeginOverlap);
	SetRootComponent(Trigger);
}

void AModularTestTrap::HandleBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComponent, int32 OtherBodyIndex, bool bFromSweep,
	const FHitResult& SweepResult)
{
	UModularDamageLibrary::ApplyHitToTarget(OtherActor, HitEffects, this, nullptr, SweepResult, FGameplayTagContainer());
}

bool UModularTestHitReceiver::ModifyHit_Implementation(FModularHit& Hit)
{
	return !Modify || Modify(Hit);
}

void UModularTestHitReceiver::ListenTo(UModularHitReceiverComponent& Other)
{
	Other.OnHitReceived.AddUniqueDynamic(this, &ThisClass::HandleHitReceived);
}

void UModularTestHitReceiver::OnRegister()
{
	Super::OnRegister();
	ListenTo(*this);
}

void UModularTestHitReceiver::HandleHitReceived(UModularHitReceiverComponent* Receiver, const FModularHit& Hit)
{
	Received.Add(Hit);
	ReceivedInWords.Add(FString::Printf(TEXT("%s %g by %s"), *GetNameSafe(Hit.Target), Hit.GetTotal(EModularHitType::Damage), *GetNameSafe(Hit.Source.User)));
	if (React)
	{
		React(Hit);
	}
}
