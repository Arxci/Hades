#include "ModularWeaponAttackTestTypes.h"

#include "ModularWeapon.h"
#include "ModularWeaponComponent.h"


void UModularTestTrigger_SecondPress::OnPressed_Implementation()
{
	++Presses;
	if (Presses % 2 == 0)
	{
		AttackOnce(2.0f);
	}
	Finish();
}


FString UModularTestDelivery_Lasting::TakeCalls()
{
	const FString Taken = FString::Join(Calls, TEXT(", "));
	Calls.Reset();
	return Taken;
}

void UModularTestDelivery_Lasting::Deliver_Implementation(const FModularAttack& Attack)
{
	AddCall(TEXT("deliver"));
}

void UModularTestDelivery_Lasting::OnTick_Implementation(float DeltaSeconds)
{
	++Ticks;
}

void UModularTestDelivery_Lasting::Stop_Implementation()
{
	AddCall(TEXT("stop"));
}

void UModularTestDelivery_Lasting::AddCall(const FString& Call)
{
	Calls.Add(Call);
	if (React)
	{
		React(Call);
	}
}


void UModularTestRecoil_Shake::Kick_Implementation(const FModularAttack& Attack)
{
	++Kicks;
}

void UModularTestRecoil_Shake::OnTick_Implementation(float DeltaSeconds)
{
	++Ticks;
}


void UModularTestReload_Forgetful::OnWeaponMoment_Implementation()
{
	++Moments;
}


void UModularTestAmmoListener::Listen(UModularWeaponComponent& Component)
{
	Component.OnAmmoChanged.AddUniqueDynamic(this, &ThisClass::HandleAmmoChanged);
}

void UModularTestAmmoListener::HandleAmmoChanged(UModularWeaponComponent* Component, UModularWeapon* Weapon)
{
	if (React)
	{
		React(*Weapon);
	}
}
