#pragma once

#include "CoreMinimal.h"

#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "UObject/ObjectKey.h"

#include "Hints/ModularHintSchedule.h"

#include "ModularHintComponent.generated.h"

class AController;
class UModularHint;
class UModularMessageSubsystem;
enum class ECommonInputType : uint8;


/**
 * Shows a player's hints: each Modular Hint in Hints when its moment comes, one at a time, on UI.Message.Hint. Add it to the player
 * controller. A hint goes once the player has used all its keys, its time is up, or its moment is over, and one that went unused comes back
 * later. Time stands still for hints while the game is paused. Which hints with Once are done is saved by a save system that saves the
 * component's Save Game properties, and forgotten with the component otherwise.
 */
UCLASS(ClassGroup = (UI), meta = (BlueprintSpawnableComponent))
class MODULARUI_API UModularHintComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UModularHintComponent(const FObjectInitializer& ObjectInitializer);

	static UModularHintComponent* Get(const AController* Controller);

	// What the Show Hint, Hide Hint and Set Hint Text nodes call.
	void ShowHint(const UModularHint& Hint);
	void HideHint(const UModularHint& Hint);
	void SetHintText(const UModularHint& Hint, FName Gap, const FText& Text);

	/** Whether hints show at all, such as for a player setting. Off, the one showing goes at once, and keys the player uses still count. */
	UFUNCTION(BlueprintCallable, Category = "Hints")
	void SetHintsShown(bool bShown);

	UFUNCTION(BlueprintPure, Category = "Hints")
	bool AreHintsShown() const { return bHintsShown; }

	//~ Begin UActorComponent Interface
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	//~ End UActorComponent Interface

protected:
	/**
	 * Adds the gameplay tags each hint's Show While is checked against, every frame: by default those of the player's pawn, player state and
	 * player controller, and of their components, such as an Ability System Component. Override it to add more, such as one for a light the
	 * player has and hasn't turned on, and call the parent's too, as the editor does in a new override.
	 */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, BlueprintPure = false, Category = "Hints")
	void AddPlayerTags(UPARAM(ref) FGameplayTagContainer& Tags) const;

	/** Whether the player's gameplay tags make now the hint's moment, by its Show While and No Hints While. */
	bool IsItsMoment(const UModularHint& Hint) const;

	/** The hints that show when their moment comes, the most urgent first: while several want to show, the first of them does. */
	UPROPERTY(EditAnywhere, Category = "Hints")
	TArray<TObjectPtr<const UModularHint>> Hints;

	/**
	 * No hint shows while the player has any of these gameplay tags, such as one for being dead or for a cutscene, as if every hint had them
	 * in its Must Not Have Tags.
	 */
	UPROPERTY(EditAnywhere, Category = "Hints")
	FGameplayTagContainer NoHintsWhile;

	/** How long a hint stays away after it went without the player using its keys. */
	UPROPERTY(EditAnywhere, Category = "Hints", meta = (ClampMin = "0", Units = "s"))
	float ShowAgainAfter = 60.0f;

	/** How often a hint comes back at most, after it went without the player using its keys. 0 shows each only once. */
	UPROPERTY(EditAnywhere, Category = "Hints", meta = (ClampMin = "0"))
	int32 TimesShownAgain = 3;

	/** How long a hint stays once the player has used its keys, so they see them light up. */
	UPROPERTY(EditAnywhere, Category = "Hints", meta = (ClampMin = "0", Units = "s"))
	float StayAfterUse = 0.3f;

private:
	const ULocalPlayer* GetLocalPlayer() const;

	/** Tells the feeds what shows now, once it isn't Before any more. */
	void ShowChange(const UModularHint* Before);
	void Send(const UModularHint& Hint);

	FModularHintSchedule::ECanShow CanShow(const UModularHint& Hint);

	/** Whether the device in use has a key for everything the hint shows. The log says once when it doesn't. */
	bool HasKeysToShow(const UModularHint& Hint);

	UPROPERTY(SaveGame)
	FModularHintSchedule Schedule;

	/** The hints the log has said have no key, and on which device. */
	TSet<TPair<FObjectKey, ECommonInputType>> HintsWithoutKey;

	/** The key of the message last sent. */
	FName LastMessage;

	bool bHintsShown = true;
};
