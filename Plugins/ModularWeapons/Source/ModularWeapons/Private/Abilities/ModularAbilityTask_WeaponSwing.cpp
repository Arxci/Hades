#include "Abilities/ModularAbilityTask_WeaponSwing.h"

#include "AbilitySystemComponent.h"

#include "Animation/ModularWeaponPlayback.h"
#include "ModularWeapon.h"
#include "ModularWeaponsLog.h"
#include "ModularWeaponSwing.h"


UModularAbilityTask_WeaponSwing::UModularAbilityTask_WeaponSwing()
{
	bTickingTask = true;
}

UModularAbilityTask_WeaponSwing* UModularAbilityTask_WeaponSwing::WeaponSwing(UGameplayAbility* OwningAbility, UModularWeapon* Weapon, FName StartSocket, FName EndSocket, float Radius)
{
	ThisClass* Task = NewAbilityTask<ThisClass>(OwningAbility);
	Task->SwungWeapon = Weapon;
	Task->BladeStart = StartSocket;
	Task->BladeEnd = EndSocket;
	Task->BladeRadius = Radius;
	return Task;
}

void UModularAbilityTask_WeaponSwing::Activate()
{
	Super::Activate();

	if (!SwungWeapon)
	{
		ModularWeaponsLog::WarnAboutNoWeapon(TEXT("Weapon Swing"));
		EndTask();
		return;
	}
	Swing = MakeShared<FModularWeaponSwing>(*SwungWeapon, BladeStart, BladeEnd, AbilitySystemComponent.Get());
}

void UModularAbilityTask_WeaponSwing::TickTask(float DeltaTime)
{
	Super::TickTask(DeltaTime);

	TellHits();
}

void UModularAbilityTask_WeaponSwing::OnDestroy(bool bInOwnerFinished)
{
	// When only the task ends, what the blade got to since the last frame still counts. Whoever hears of that can end the task here already.
	if (!bInOwnerFinished && !bTellsHits)
	{
		TellHits();
		if (IsFinished())
		{
			return;
		}
	}
	Swing.Reset();

	Super::OnDestroy(bInOwnerFinished);
}

void UModularAbilityTask_WeaponSwing::TellHits()
{
	if (!Swing)
	{
		return;
	}

	// The whole time since then counts. Whoever hears of a hit can end the task or its ability, and then nothing more does.
	const TGuardValue<bool> Telling(bTellsHits, true);
	const FModularWeaponSwingPart WholeFrame;
	for (const TArray<FHitResult>& HitResults : Swing->Follow(BladeRadius, MakeArrayView(&WholeFrame, 1), {}, 0))
	{
		for (const FHitResult& HitResult : HitResults)
		{
			if (Swing && ShouldBroadcastAbilityTaskDelegates())
			{
				OnHit.Broadcast(HitResult);
			}
		}
	}
}
