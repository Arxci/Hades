#pragma once

#include "CoreMinimal.h"

#include "Hades/Character/HadesCharacterBase.h"

#include "GameplayTagContainer.h"
#include "InputActionValue.h"

#include "HadesHeroCharacter.generated.h"

class USceneComponent;
class UCameraComponent;
class USkeletalMeshComponent;
class UInputComponent;

class UHadesCameraLagComponent;
class UHadesConditionComponent;
class UHadesInteractorComponent;
class UHadesInputConfig;
class UHadesInventoryComponent;
class UHadesQuickSlotComponent;
class UHadesWeaponComponent;
class UInventoryEquipmentComponent;

UCLASS()
class HADES_API AHadesHeroCharacter : public AHadesCharacterBase
{
	GENERATED_BODY()

public:
	AHadesHeroCharacter(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	//~ Begin AActor Interface
	virtual void PostInitializeComponents() override;
	virtual void Tick(float DeltaSeconds) override;
	//~ End AActor Interface

	//~ Begin APawn Interface
	virtual UInputComponent* CreatePlayerInputComponent() override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void UnPossessed() override;
	//~ End APawn Interface

	//~ Begin ACharacter Interface
	virtual void OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
	virtual void OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
	//~ End ACharacter Interface

	UHadesInteractorComponent* GetInteractorComponent() const { return InteractorComponent; }
	UHadesInventoryComponent* GetInventoryComponent() const { return InventoryComponent; }
	UInventoryEquipmentComponent* GetEquipmentComponent() const { return EquipmentComponent; }
	UHadesWeaponComponent* GetWeaponComponent() const { return WeaponComponent; }
	UHadesQuickSlotComponent* GetQuickSlotComponent() const { return QuickSlotComponent; }
	UHadesConditionComponent* GetConditionComponent() const { return ConditionComponent; }
	UHadesCameraLagComponent* GetCameraLag() const { return CameraLag; }
	UCameraComponent* GetFirstPersonCamera() const { return FirstPersonCamera; }
	USkeletalMeshComponent* GetArmsMesh() const { return ArmsMesh; }

	/** Which input action each input tag is, such as for widgets that show the key bound to one. */
	const UHadesInputConfig* GetInputConfig() const { return InputConfig; }

	/** The live value of the action mapped to InputTag. Zero for unmapped tags and on pawns that aren't locally controlled. */
	UFUNCTION(BlueprintPure, Category = "Character|Input")
	FInputActionValue GetInputValue(UPARAM(meta = (Categories = "Input")) FGameplayTag InputTag) const;
	
protected:
	/** Follows the eye, turning only with the pawn. The light source item's light attaches here: give its Actor piece Attach Component ViewRoot. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Character|Camera")
	TObjectPtr<USceneComponent> ViewRoot;
	/** Eases the view after the eye and the aim. The camera hangs off it, so the arms and anything else on the camera lag with the view. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Character|Camera")
	TObjectPtr<UHadesCameraLagComponent> CameraLag;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Character|Camera")
	TObjectPtr<UCameraComponent> FirstPersonCamera;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Character|Viewmodel")
	TObjectPtr<USkeletalMeshComponent> ArmsMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Character|Interaction")
	TObjectPtr<UHadesInteractorComponent> InteractorComponent;

	/** Set its containers in the Blueprint: Container.Inventory (grid) and Container.KeyItems (list). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Character|Inventory")
	TObjectPtr<UHadesInventoryComponent> InventoryComponent;

	/** Applies whatever the inventory's equipment slots hold. Pieces meant for the first-person view should attach to ArmsMesh. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Character|Inventory")
	TObjectPtr<UInventoryEquipmentComponent> EquipmentComponent;

	/** Runs the weapon in hand: an item with an Inventory Weapon fragment. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Character|Inventory")
	TObjectPtr<UHadesWeaponComponent> WeaponComponent;

	/** The input tags in its Slot Inputs activate its slots, through Input Config. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Character|Inventory")
	TObjectPtr<UHadesQuickSlotComponent> QuickSlotComponent;

	/** The heart the condition panel and the low-health look share, the low-health look's post-processing, and the heal prompt. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Character|Condition")
	TObjectPtr<UHadesConditionComponent> ConditionComponent;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Character|Camera", meta = (ClampMin = "0.0", Units = "s"))
	float EyeHeightSmoothingTime = 0.1f;
	
protected:
	virtual void BeginPlay() override;

protected:
	//~~Start Input
	UPROPERTY(EditDefaultsOnly, Category = "Character|Input")
	TObjectPtr<UHadesInputConfig> InputConfig;

	void Input_Move(const FInputActionValue& Value);
	void Input_Look(const FInputActionValue& Value);
	//~~Stop Input

private:
	void SetEyeHeight(float NewEyeHeight);
	
	float EyeHeight = 0.0f;
	float EyeHeightRate = 0.0f;
};
