#pragma once

#include "CoreMinimal.h"

#include "Subsystems/LocalPlayerSubsystem.h"

#include "HadesPlayerSettingsSubsystem.generated.h"

class UHadesPlayerSettings;


/** Loads a local player's settings when the player is added, keeps them across level loads, and saves what changed when the player leaves. */
UCLASS()
class HADES_API UHadesPlayerSettingsSubsystem : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

public:
	//~ Begin USubsystem Interface
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	//~ End USubsystem Interface

	UFUNCTION(BlueprintPure, Category = "Settings")
	UHadesPlayerSettings* GetSettings() const { return Settings; }

private:
	UPROPERTY(Transient)
	TObjectPtr<UHadesPlayerSettings> Settings;
};
