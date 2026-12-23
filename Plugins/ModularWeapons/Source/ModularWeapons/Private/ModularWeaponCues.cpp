#include "ModularWeaponCues.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Components/MeshComponent.h"
#include "GameFramework/Actor.h"
#include "GameplayCueManager.h"

#include "ModularHitTypes.h"
#include "ModularWeapon.h"
#include "ModularWeaponComponent.h"

namespace
{
	/** What every cue of a weapon gets, wherever it plays. */
	FGameplayCueParameters MakeCommonParameters(const UModularWeapon& Weapon)
	{
		FGameplayCueParameters Parameters;
		Parameters.Instigator = Weapon.GetUser();
		Parameters.EffectCauser = Weapon.GetUser();
		Parameters.SourceObject = &Weapon;
		Parameters.AggregatedSourceTags = Weapon.GetWeaponTags();
		Parameters.GameplayEffectLevel = Weapon.GetLevel();
		Parameters.AbilityLevel = Weapon.GetLevel();
		return Parameters;
	}

	/** Who plays a cue of a weapon. Nobody for an empty tag, or once the user is gone. */
	UAbilitySystemComponent* FindCuePlayer(const UModularWeapon& Weapon, FGameplayTag Cue)
	{
		const UModularWeaponComponent* Component = Weapon.GetWeaponComponent();
		return Component && Cue.IsValid() ? Component->GetAbilitySystem() : nullptr;
	}
}


FGameplayCueParameters ModularWeaponCues::MakeParameters(const UModularWeapon& Weapon, FName Socket)
{
	UMeshComponent* Mesh = nullptr;
	const FTransform Place = Weapon.FindCuePlace(Socket, Mesh);

	FGameplayCueParameters Parameters = MakeCommonParameters(Weapon);
	Parameters.Location = Place.GetLocation();
	Parameters.Normal = Place.GetUnitAxis(EAxis::X);
	Parameters.TargetAttachComponent = Mesh;
	return Parameters;
}

void ModularWeaponCues::Play(const UModularWeapon& Weapon, FGameplayTag Cue, const FGameplayCueParameters& Parameters, const FHitResult* HitResult)
{
	UAbilitySystemComponent* AbilitySystem = FindCuePlayer(Weapon, Cue);
	if (!AbilitySystem)
	{
		return;
	}

	// Each has a context of its own, as Unreal can keep several cues for a moment before it plays them.
	FGameplayCueParameters Played = Parameters;
	Played.EffectContext = AbilitySystem->MakeEffectContext();
	Played.EffectContext.AddSourceObject(&Weapon);
	if (HitResult)
	{
		Played.EffectContext.AddHitResult(*HitResult, true);
	}
	AbilitySystem->ExecuteGameplayCue(Cue, Played);
}

void ModularWeaponCues::Start(const UModularWeapon& Weapon, FGameplayTag Cue, const FGameplayCueParameters& Parameters)
{
	if (UAbilitySystemComponent* AbilitySystem = FindCuePlayer(Weapon, Cue))
	{
		AbilitySystem->InvokeGameplayCueEvent(Cue, EGameplayCueEvent::OnActive, Parameters);
		AbilitySystem->InvokeGameplayCueEvent(Cue, EGameplayCueEvent::WhileActive, Parameters);
	}
}

void ModularWeaponCues::End(const UModularWeapon& Weapon, FGameplayTag Cue, const FGameplayCueParameters& Parameters)
{
	// The ability system's own Remove Gameplay Cue ends it for every weapon at once.
	if (UAbilitySystemComponent* AbilitySystem = FindCuePlayer(Weapon, Cue))
	{
		AbilitySystem->InvokeGameplayCueEvent(Cue, EGameplayCueEvent::Removed, Parameters);
	}
}

void ModularWeaponCues::PlayHit(const UModularWeapon& Weapon, FGameplayTag Cue, const FHitResult& HitResult)
{
	FGameplayCueParameters Parameters = MakeCommonParameters(Weapon);
	Parameters.PhysicalMaterial = HitResult.PhysMaterial;
	Parameters.TargetAttachComponent = HitResult.Component;
	if (HitResult.bBlockingHit || !HitResult.ImpactPoint.IsZero())
	{
		Parameters.Location = HitResult.ImpactPoint;
		Parameters.Normal = HitResult.ImpactNormal;
		Play(Weapon, Cue, Parameters, &HitResult);
	}
	else if (const AActor* Target = HitResult.GetActor())
	{
		// Without the hit result, as the place in it is the middle of the world.
		Parameters.Location = Target->GetActorLocation();
		if (!Parameters.TargetAttachComponent.IsValid())
		{
			Parameters.TargetAttachComponent = Target->GetRootComponent();
		}
		Play(Weapon, Cue, Parameters);
	}
}

void ModularWeaponCues::PlayTrail(const UModularWeapon& Weapon, FGameplayTag Cue, const FGameplayCueParameters& Muzzle, const FHitResult& Ended)
{
	FHitResult HitResult = Ended;
	HitResult.TraceStart = Muzzle.Location;

	FGameplayCueParameters Parameters = Muzzle;
	Parameters.Location = Ended.ImpactPoint;
	Parameters.Normal = Ended.ImpactNormal;
	Parameters.PhysicalMaterial = Ended.PhysMaterial;
	Play(Weapon, Cue, Parameters, &HitResult);
}

void ModularWeaponCues::PlayAt(AActor& Player, const FModularHitSource& Source, FGameplayTag Cue, const FHitResult& HitResult, float Magnitude)
{
	if (!Cue.IsValid())
	{
		return;
	}

	UAbilitySystemComponent* AbilitySystem = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(&Player);
	FGameplayCueParameters Parameters;
	Parameters.Instigator = Source.User;
	Parameters.EffectCauser = Source.Causer;
	Parameters.SourceObject = Source.SourceObject;
	Parameters.AggregatedSourceTags = Source.Tags;
	Parameters.GameplayEffectLevel = FMath::RoundToInt32(Source.Level);
	Parameters.AbilityLevel = Parameters.GameplayEffectLevel;
	Parameters.Location = HitResult.ImpactPoint;
	Parameters.Normal = HitResult.ImpactNormal;
	Parameters.PhysicalMaterial = HitResult.PhysMaterial;
	Parameters.TargetAttachComponent = HitResult.Component;
	Parameters.RawMagnitude = Magnitude;
	Parameters.EffectContext = FGameplayEffectContextHandle(UAbilitySystemGlobals::Get().AllocGameplayEffectContext());
	Parameters.EffectContext.AddInstigator(Source.User, Source.Causer);
	Parameters.EffectContext.AddSourceObject(Source.SourceObject);
	Parameters.EffectContext.AddHitResult(HitResult, true);
	if (AbilitySystem)
	{
		AbilitySystem->ExecuteGameplayCue(Cue, Parameters);
	}
	else
	{
		UGameplayCueManager::ExecuteGameplayCue_NonReplicated(&Player, Cue, Parameters);
	}
}
