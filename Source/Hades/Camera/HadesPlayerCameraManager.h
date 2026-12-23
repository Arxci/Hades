#pragma once

#include "CoreMinimal.h"

#include "Camera/PlayerCameraManager.h"

#include "HadesPlayerCameraManager.generated.h"

UCLASS()
class HADES_API AHadesPlayerCameraManager : public APlayerCameraManager
{
	GENERATED_BODY()

public:
	//~ Begin APlayerCameraManager Interface
	using Super::StartCameraShake;
	/**
	 * Camera shakes that gameplay starts come through here, so here the player's Camera Shake setting weakens them. A Level Sequence's own shake
	 * tracks don't.
	 */
	virtual UCameraShakeBase* StartCameraShake(TSubclassOf<UCameraShakeBase> ShakeClass, const FAddCameraShakeParams& Params) override;
	//~ End APlayerCameraManager Interface
};
