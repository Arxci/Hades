#pragma once

#include "CoreMinimal.h"

#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"

#include "HadesItemBox.generated.h"

class UCommonActivatableWidget;
class UHadesInteractableComponent;
class UStaticMeshComponent;
struct FStreamableHandle;


/** Opens the item box screen. Every box shows the same storage, kept by the player controller, so what's stored in one is in all of them. */
UCLASS(Blueprintable)
class HADES_API AHadesItemBox : public AActor
{
	GENERATED_BODY()

public:
	AHadesItemBox();

protected:
	//~ Begin AActor Interface
	virtual void BeginPlay() override;
	//~ End AActor Interface

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Item Box")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Item Box")
	TObjectPtr<UHadesInteractableComponent> Interactable;

	/** An inventory screen with an Item Box List. It's loaded as the player first comes near, before they can open it, and stays loaded. */
	UPROPERTY(EditAnywhere, Category = "Item Box")
	TSoftClassPtr<UCommonActivatableWidget> ScreenClass;

private:
	UFUNCTION()
	void HandleStateTagChanged(FGameplayTag Tag, bool bAdded);

	UFUNCTION()
	void HandleInteractionCompleted(AActor* Interactor);

	/** Keeps Screen Class loaded, once it is. */
	TSharedPtr<FStreamableHandle> ScreenHandle;
};
