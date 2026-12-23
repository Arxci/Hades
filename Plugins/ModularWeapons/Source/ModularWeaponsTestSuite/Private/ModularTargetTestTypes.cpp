#include "ModularTargetTestTypes.h"

#include "GameplayTagsManager.h"

#include "ModularWeapon.h"

namespace ModularTargetTestTags
{
	FGameplayTag Type_Rifle;
	FGameplayTag Zone_Head;
	FGameplayTag Cue_Use;
	FGameplayTag Cue_Charge;
	FGameplayTag Cue_Loop;
	FGameplayTag Cue_Trail;
	FGameplayTag Cue_Hit;
	FGameplayTag Cue_Empty;

	void AddTags()
	{
		UGameplayTagsManager& Manager = UGameplayTagsManager::Get();
		Type_Rifle = Manager.AddNativeGameplayTag(TEXT("Weapon.Test.Type.Rifle"));
		Zone_Head = Manager.AddNativeGameplayTag(TEXT("Weapon.Test.Zone.Head"));
		Cue_Use = Manager.AddNativeGameplayTag(TEXT("GameplayCue.Weapon.Test.Use"));
		Cue_Charge = Manager.AddNativeGameplayTag(TEXT("GameplayCue.Weapon.Test.Charge"));
		Cue_Loop = Manager.AddNativeGameplayTag(TEXT("GameplayCue.Weapon.Test.Loop"));
		Cue_Trail = Manager.AddNativeGameplayTag(TEXT("GameplayCue.Weapon.Test.Trail"));
		Cue_Hit = Manager.AddNativeGameplayTag(TEXT("GameplayCue.Weapon.Test.Hit"));
		Cue_Empty = Manager.AddNativeGameplayTag(TEXT("GameplayCue.Weapon.Test.Empty"));
	}
}


void AModularTestCamera::Look(const FVector& Place, const FRotator& Direction)
{
	FMinimalViewInfo View = GetCameraCacheView();
	View.Location = Place;
	View.Rotation = Direction;
	SetCameraCachePOV(View);

	// Unreal only goes by a view that has a time.
	SetCameraCacheTime(1.0f);
}

void AModularTestCamera::SetFirstPerson(float FieldOfView, float Scale)
{
	FMinimalViewInfo View = GetCameraCacheView();
	View.bUseFirstPersonParameters = FieldOfView > 0.0f;
	View.FirstPersonFOV = FieldOfView;
	View.FirstPersonScale = Scale;
	SetCameraCachePOV(View);
}


void AModularTestShooter::HandleGameplayCue(UObject* Self, FGameplayTag GameplayCueTag, EGameplayCueEvent::Type EventType, const FGameplayCueParameters& Parameters)
{
	// A copy, as what the game does can empty the list.
	const FModularTestCue Cue = { GameplayCueTag, EventType, Parameters };
	Cues.Add(Cue);
	if (React)
	{
		React(Cue);
	}
}


void UModularTestWeaponComponent_Turret::GetAim_Implementation(FVector& Start, FVector& Direction) const
{
	const UModularWeapon* Weapon = GetDrawnWeapon();
	if (Weapon && !Barrel.IsNone())
	{
		const FTransform Transform = Weapon->GetWeaponSocketTransform(Barrel);
		Start = Transform.GetLocation();
		Direction = Transform.GetUnitAxis(EAxis::X);
	}
}
