#pragma once

#include "CoreMinimal.h"

#include "CommonPlayerController.h"

#include "HadesPlayerController.generated.h"

class UCommonActivatableWidget;
class UHadesHintComponent;
class UHadesObjectiveComponent;
class UInputMappingContext;
class UInventoryComponent;
class UModularWorldMarkerManagerComponent;


UCLASS()
class HADES_API AHadesPlayerController : public ACommonPlayerController
{
	GENERATED_BODY()
	
public:
	AHadesPlayerController();
	
	virtual void ReceivedPlayer() override;

	/**
	 * Tells the player in a sentence what came of something they did, such as "It's locked.", or why they can't play on, such as "The controller
	 * is disconnected.": a message on UI.Message.Notice, for the message feeds showing that channel. The same one again while it shows only keeps
	 * it there for longer.
	 */
	UFUNCTION(BlueprintCallable, Category = "UI", meta = (AutoCreateRefTerm = "Notice"))
	void ShowNotice(const FText& Notice);

	/** Show Notice on the controller of a player's pawn. Does nothing for other actors. */
	static void ShowNoticeTo(const AActor* PlayerPawn, const FText& Notice);

	UInventoryComponent* GetItemBoxInventory() const { return ItemBoxInventory; }

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void SetupInputComponent() override;
	
	/** The gameplay Input Mapping Contexts, added at priority 0. */
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TArray<TObjectPtr<UInputMappingContext>> DefaultMappingContexts;

	/**
	 * Input Mapping Contexts for menus, such as IMC_UI, mapping every key that opens, closes and works the menus: the input actions the HUD,
	 * the screens and their tab lists bind. Added at Menu Mapping Priority, above Default Mapping Contexts, and kept added during play:
	 * Common UI only routes a menu action to the widget that bound it. Untick Consume Lower Priority Enhanced Input Mappings on their input
	 * actions, so a key shared with gameplay, such as R for Rotate and Reload, stays mapped to both.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TArray<TObjectPtr<UInputMappingContext>> MenuMappingContexts;

	/** The priority Menu Mapping Contexts are added at: above Default Mapping Contexts, which are added at 0. */
	UPROPERTY(EditDefaultsOnly, Category = "Input", meta = (ClampMin = "1"))
	int32 MenuMappingPriority = 1;

	/**
	 * Registers Default Mapping Contexts and Menu Mapping Contexts with Enhanced Input's user settings, so the player can rebind their keys
	 * and the keys they chose are used. Needs Enable User Settings in Project Settings > Enhanced Input, and Player Mappable Key Settings on
	 * each input action that can be rebound.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	bool bRegisterMappingsWithSettings = true;
	
	UPROPERTY(VisibleAnywhere, Category = "UI")
	TObjectPtr<UModularWorldMarkerManagerComponent> WorldMarkerManager;

	/** Shows the hints, such as which key reloads: those in its Hints, each when its moment comes. */
	UPROPERTY(VisibleAnywhere, Category = "UI")
	TObjectPtr<UHadesHintComponent> HintComponent;

	/** Knows what the player has to do now, and shows it as it changes. */
	UPROPERTY(VisibleAnywhere, Category = "UI")
	TObjectPtr<UHadesObjectiveComponent> ObjectiveComponent;

	/** Pushed onto the Game layer for the local player. Place a World Marker Layer in it to draw world markers. */
	UPROPERTY(EditDefaultsOnly, Category = "UI")
	TSoftClassPtr<UCommonActivatableWidget> HUDLayoutClass;

	/** What every item box in the game opens, so it is one storage. Give it a container tagged Container.ItemBox. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Inventory")
	TObjectPtr<UInventoryComponent> ItemBoxInventory;

private:
	/** Menus that pause the world cover the screen, so the HUD would only show through them. */
	UFUNCTION()
	void HandlePauseChanged(bool bPaused);

	/** Goes by the player's Text Size, Hints and Message Time settings. */
	void FollowSettings();

	/**
	 * Registers Default Mapping Contexts and Menu Mapping Contexts with Enhanced Input's user settings, once each. False while there are no
	 * user settings: Enable User Settings is off, or Enhanced Input hasn't made them yet.
	 */
	bool RegisterMappingContextsWithSettings();

	TWeakObjectPtr<UCommonActivatableWidget> HUDLayout;
};