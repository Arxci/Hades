#pragma once

#include "CoreMinimal.h"

#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"

#include "HadesObjectiveComponent.generated.h"


/**
 * What the player has to do now, such as "Find the basement key". Set Objective, Finish Objective and Get Objective work from any Blueprint.
 * A new objective, and one that's done, shows for a few seconds as a message on UI.Message.Objective, the done one with the Style
 * UI.MessageStyle.Done. A save system that saves the component's Save Game properties brings it back; otherwise it's forgotten with the
 * component.
 */
UCLASS(ClassGroup = (UI))
class HADES_API UHadesObjectiveComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHadesObjectiveComponent();

	/** Gives the player a new objective, such as "Find the basement key", in place of the one they have, and shows it. */
	UFUNCTION(BlueprintCallable, Category = "Objective", meta = (WorldContext = "WorldContextObject", AutoCreateRefTerm = "Objective"))
	static void SetObjective(const UObject* WorldContextObject, const FText& Objective);

	/** The player has done what they had to: shows their objective once more, as done, and forgets it. Does nothing without one. */
	UFUNCTION(BlueprintCallable, Category = "Objective", meta = (WorldContext = "WorldContextObject"))
	static void FinishObjective(const UObject* WorldContextObject);

	/** What the player has to do now, such as for the pause menu to show. Empty without an objective. */
	UFUNCTION(BlueprintPure, Category = "Objective", meta = (WorldContext = "WorldContextObject"))
	static FText GetObjective(const UObject* WorldContextObject);

protected:
	/** How long an objective shows as done. How long a new one shows is up to the message feed, its Default Duration. */
	UPROPERTY(EditAnywhere, Category = "Objective", meta = (ClampMin = "0.5", Units = "s"))
	float DoneDuration = 3.0f;

private:
	static UHadesObjectiveComponent* Find(const UObject* WorldContextObject);

	void Set(const FText& Objective);
	void Finish();

	/** Sends the message that shows the objective. */
	void Show(const FText& Objective, float Duration, const FGameplayTag& Style) const;

	/** The key of the current objective's message. Each has one of its own, so a new one comes in anew, and a done one changes where it shows. */
	FName GetMessageKey() const { return FName(TEXT("Objective"), MessageNumber); }

	UPROPERTY(SaveGame)
	FText CurrentObjective;

	int32 MessageNumber = 0;
};
