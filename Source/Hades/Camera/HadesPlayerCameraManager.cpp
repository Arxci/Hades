#include "HadesPlayerCameraManager.h"

#include "Camera/CameraModifier_CameraShake.h"
#include "Camera/CameraShakeBase.h"
#include "GameFramework/PlayerController.h"

#include "Hades/Player/HadesPlayerSettings.h"

UCameraShakeBase* AHadesPlayerCameraManager::StartCameraShake(TSubclassOf<UCameraShakeBase> ShakeClass, const FAddCameraShakeParams& Params)
{
	const UHadesPlayerSettings* Settings = PCOwner ? UHadesPlayerSettings::Get(PCOwner->GetLocalPlayer()) : nullptr;
	FAddCameraShakeParams PlayerParams = Params;
	PlayerParams.Scale *= Settings ? Settings->GetCameraShake() : 1.0f;
	return Super::StartCameraShake(ShakeClass, PlayerParams);
}
