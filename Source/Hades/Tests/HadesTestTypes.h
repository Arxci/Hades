#pragma once

#include "CoreMinimal.h"

#include "Sound/SoundBase.h"

#include "Hades/Condition/HadesConditionComponent.h"

#include "HadesTestTypes.generated.h"

// Classes that tests need. A build without tests has none of them, and the editor never offers them.
#if WITH_TESTS

/** The hero's condition, which writes down what it plays to the player, as a test has no speakers. */
UCLASS(NotBlueprintable, HideDropdown)
class UHadesTestConditionComponent : public UHadesConditionComponent
{
	GENERATED_BODY()

public:
	struct FPlayed
	{
		const USoundBase* Sound = nullptr;
		float Volume = 0.0f;
	};

	/** Every sound so far, in order. */
	TArray<FPlayed> Played;

protected:
	virtual void PlayLocalSound(USoundBase& Sound, float Volume) override
	{
		Played.Add({ &Sound, Volume });
	}
};

#endif // WITH_TESTS
