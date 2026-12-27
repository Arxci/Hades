#pragma once

#include "CoreMinimal.h"

#include "Components/ActorComponent.h"
#include "ComponentPicker.h"
#include "GameplayTagContainer.h"

#include "HadesInteractableComponent.generated.h"

class UPrimitiveComponent;
class USceneComponent;
class UModularWorldMarker;
class UModularWorldMarkerWidget;
class UTexture2D;


DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FHadesInteractableStateTagChangedSignature, FGameplayTag, Tag, bool, bAdded);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHadesInteractionProgressedSignature, float, ElapsedTime);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHadesInteractionSignature, AActor*, Interactor);


/**
 * Makes its actor interactable and shows a world marker while the player is nearby: an awareness icon, its Marker Picture or a ring, and while
 * the player looks at it, the key that interacts beside its Prompt Icon and Prompt Title, such as the icon and name of an item to pick up.
 */
UCLASS(Blueprintable, ClassGroup = (Interaction), meta = (BlueprintSpawnableComponent))
class HADES_API UHadesInteractableComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHadesInteractableComponent();

	//~ Begin UActorComponent Interface
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	//~ End UActorComponent Interface

	// Interaction
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "Interaction")
	void TryStartInteraction(AActor* Interactor);
	UFUNCTION(BlueprintCallable, BlueprintNativeEvent, Category = "Interaction")
	void TryStopInteraction(AActor* Interactor);

	/** A disabled interactable keeps its marker, with the Disabled state tag, but refuses to start interactions. */
	UFUNCTION(BlueprintCallable, Category = "Interaction")
	void SetInteractionEnabled(bool bEnabled);

	UFUNCTION(BlueprintPure, Category = "Interaction")
	bool IsInteractionEnabled() const { return bInteractionEnabled; }

	UFUNCTION(BlueprintPure, Category = "Interaction")
	bool IsInteracting() const { return CurrentInteractor != nullptr; }

	UFUNCTION(BlueprintPure, Category = "Interaction")
	float GetElapsedTime() const;

	UFUNCTION(BlueprintPure, Category = "Interaction")
	bool RequiresHold() const { return InteractionDuration > 0.0f; }

	// Prompt
	/** Shown in place of the Prompt Title while interaction is off, such as why it is. */
	UFUNCTION(BlueprintCallable, Category = "Interaction", meta = (AutoCreateRefTerm = "NewText"))
	void SetDisabledText(const FText& NewText);

	UFUNCTION(BlueprintPure, Category = "Interaction")
	FText GetDisabledText() const { return DisabledText; }

	/** What the prompt names, such as the item a pickup holds. It names the thing, not what interacting does. */
	UFUNCTION(BlueprintCallable, Category = "Interaction", meta = (AutoCreateRefTerm = "NewTitle"))
	void SetPromptTitle(const FText& NewTitle);

	UFUNCTION(BlueprintPure, Category = "Interaction")
	FText GetPromptTitle() const { return PromptTitle; }

	/** What the prompt shows beside its title, such as the icon of the item a pickup holds. */
	UFUNCTION(BlueprintCallable, Category = "Interaction")
	void SetPromptIcon(TSoftObjectPtr<UTexture2D> NewIcon);

	UFUNCTION(BlueprintPure, Category = "Interaction")
	TSoftObjectPtr<UTexture2D> GetPromptIcon() const { return PromptIcon; }

	/** The marker's awareness icon while the player is nearby, such as a picture of a door. Null shows the marker's ring. */
	UFUNCTION(BlueprintCallable, Category = "Interaction")
	void SetMarkerPicture(TSoftObjectPtr<UTexture2D> NewPicture);

	UFUNCTION(BlueprintPure, Category = "Interaction")
	TSoftObjectPtr<UTexture2D> GetMarkerPicture() const { return MarkerPicture; }

	// Nearby and focus
	UFUNCTION(BlueprintNativeEvent, Category = "Interaction")
	void OnNearbyBegin();
	UFUNCTION(BlueprintNativeEvent, Category = "Interaction")
	void OnNearbyEnd();

	UFUNCTION(BlueprintNativeEvent, Category = "Interaction")
	void OnFocusBegin();
	UFUNCTION(BlueprintNativeEvent, Category = "Interaction")
	void OnFocusEnd();

	/**
	 * Occluded while another actor or one of the occlusion components blocks the view from ViewLocation to the visibility point, ignoring
	 * Viewer and the actors attached to it, such as what it holds. Occluded interactables hide their marker and cannot be focused.
	 */
	void UpdateOcclusion(const FVector& ViewLocation, const AActor* Viewer);
	bool IsOccluded() const;

	FVector GetMarkerLocation() const;

	/**
	 * Where occlusion is checked to: the middle of the focus target's bounds, which the player sees, rather than the marker's anchor, which is
	 * often the actor's pivot, resting on or just inside the surface the actor lies on. The marker location without a focus target.
	 */
	FVector GetVisibilityPoint() const;

	UFUNCTION(BlueprintPure, Category = "Interaction")
	USceneComponent* GetMarkerAnchor() const { return MarkerAnchor; }

	/** Null when there is no marker widget class. */
	UFUNCTION(BlueprintPure, Category = "Interaction")
	UModularWorldMarker* GetWorldMarker() const { return WorldMarker; }

	UFUNCTION(BlueprintPure, Category = "Interaction")
	UPrimitiveComponent* GetFocusTarget() const { return FocusTarget; }

	UFUNCTION(BlueprintPure, Category = "Interaction")
	bool HasStateTag(UPARAM(meta = (Categories = "Interactable.State")) FGameplayTag Tag) const { return StateTags.HasTagExact(Tag); }

public:
	// Delegates
	UPROPERTY(BlueprintAssignable, Category = "Interaction")
	FHadesInteractableStateTagChangedSignature OnStateTagChanged;

	UPROPERTY(BlueprintAssignable, Category = "Interaction")
	FHadesInteractionProgressedSignature OnInteractionProgressed;

	UPROPERTY(BlueprintAssignable, Category = "Interaction")
	FHadesInteractionSignature OnInteractionStarted;

	/** The interaction was held for the full duration, or started with no duration. */
	UPROPERTY(BlueprintAssignable, Category = "Interaction")
	FHadesInteractionSignature OnInteractionCompleted;

	/** The interaction stopped before the duration elapsed. */
	UPROPERTY(BlueprintAssignable, Category = "Interaction")
	FHadesInteractionSignature OnInteractionCancelled;

	/** Fires after either Completed or Cancelled. */
	UPROPERTY(BlueprintAssignable, Category = "Interaction")
	FHadesInteractionSignature OnInteractionEnded;

protected:
	//~ Begin UActorComponent Interface
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	//~ End UActorComponent Interface

	/** Seconds the interaction must be held. 0 completes on start. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Interaction", meta = (ClampMin = "0", Units = "s"))
	float InteractionDuration = 0.0f;

	UPROPERTY(EditAnywhere, Category = "Interaction")
	bool bInteractionEnabled = true;

	/**
	 * What the prompt names beside the key while the player looks at it, such as "Green Herb": the thing, not what interacting does. A pickup
	 * sets it to the item it holds. Leave it and Prompt Icon empty to show only the key, as for a door.
	 */
	UPROPERTY(EditAnywhere, Category = "Interaction|Prompt")
	FText PromptTitle;

	/** Shown beside the key, before Prompt Title, such as the item's icon. A pickup sets it to the item it holds. */
	UPROPERTY(EditAnywhere, Category = "Interaction|Prompt")
	TSoftObjectPtr<UTexture2D> PromptIcon;

	/** Shown in place of Prompt Title while interaction is off, such as "Not enough space". Leave empty to keep Prompt Title. */
	UPROPERTY(EditAnywhere, Category = "Interaction|Prompt")
	FText DisabledText;

	/** The collision the player looks at to focus this. Defaults to the actor's root. */
	UPROPERTY(EditAnywhere, Category = "Interaction")
	FComponentPicker FocusComponent;

	/** The component the marker attaches to. Defaults to the actor's root. Keep it out of other actors' collision, or the marker counts as occluded. */
	UPROPERTY(EditAnywhere, Category = "Interaction|Marker")
	FComponentPicker MarkerComponent;

	UPROPERTY(EditAnywhere, Category = "Interaction|Marker")
	TSoftClassPtr<UModularWorldMarkerWidget> MarkerWidgetClass;

	/**
	 * The marker's awareness icon while the player is nearby, such as a line picture of a door, drawn in its own colours with the chevron
	 * under it. Leave empty for the marker's ring, as for items to pick up.
	 */
	UPROPERTY(EditAnywhere, Category = "Interaction|Marker")
	TSoftObjectPtr<UTexture2D> MarkerPicture;

	/** When false, the marker only shows while this is focused. */
	UPROPERTY(EditAnywhere, Category = "Interaction|Marker")
	bool bShowMarkerWhenNearby = true;

	/** Components on this actor that hide it when they are between the player and the marker. Other actors always do. */
	UPROPERTY(EditAnywhere, Category = "Interaction|Occlusion")
	TArray<FComponentPicker> OcclusionComponents;

	/**
	 * Something blocking the view this close to the visibility point doesn't occlude it, such as the table an item lies on, whose surface the
	 * view grazes on its way there. 0 counts every blocking hit.
	 */
	UPROPERTY(EditAnywhere, Category = "Interaction|Occlusion", meta = (ClampMin = "0", Units = "cm"))
	float OcclusionTolerance = 5.0f;

private:
	void CompleteInteraction();
	void CancelInteraction();
	/** Clears the in-progress state and returns the interactor it belonged to. The marker receives MarkerEvent before its state is cleared. */
	AActor* ResetInteraction(const FGameplayTag& MarkerEvent);

	void SetStateTag(const FGameplayTag& Tag, bool bEnabled);
	void UpdateMarkerVisibility();
	/** The marker's widget shows the prompt and the picture again. */
	void RefreshMarker();

	/** Set while an interaction is in progress. */
	UPROPERTY(Transient)
	TObjectPtr<AActor> CurrentInteractor;

	float InteractionStartTime = 0.0f;

	FGameplayTagContainer StateTags;

	UPROPERTY(Transient)
	TObjectPtr<UPrimitiveComponent> FocusTarget;
	void ResolveFocusComponent();

	UPROPERTY(Transient)
	TArray<TObjectPtr<UPrimitiveComponent>> OcclusionTargets;
	void ResolveOcclusionComponents();

	UPROPERTY(Transient)
	TObjectPtr<USceneComponent> MarkerAnchor;
	void ResolveMarkerComponent();

	UPROPERTY(Transient)
	TObjectPtr<UModularWorldMarker> WorldMarker;
	void InitializeWorldMarker();
};
