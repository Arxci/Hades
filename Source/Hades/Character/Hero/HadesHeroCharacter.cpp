#include "HadesHeroCharacter.h"

#include "Components/CapsuleComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Camera/CameraComponent.h"

#include "InputActionValue.h"

#include "GameFramework/CharacterMovementComponent.h"

#include "Hades/Hades.h"
#include "Hades/HadesCollisionChannels.h"
#include "Hades/HadesGameplayTags.h"
#include "Hades/AbilitySystem/HadesAbilitySystemComponent.h"
#include "Hades/Camera/HadesCameraLagComponent.h"
#include "Hades/Condition/HadesConditionComponent.h"
#include "Hades/Input/HadesInputComponent.h"
#include "Hades/Interaction/HadesInteractorComponent.h"
#include "Hades/Inventory/HadesInventoryComponent.h"
#include "Hades/Inventory/HadesQuickSlotComponent.h"
#include "Hades/Weapons/HadesWeaponComponent.h"

#include "Equipment/InventoryEquipmentComponent.h"

AHadesHeroCharacter::AHadesHeroCharacter(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	GetCapsuleComponent()->InitCapsuleSize(40.0f, 90.0f);

	// The hero's meshes have no collision, so the capsule is what enemies hit.
	GetCapsuleComponent()->SetCollisionResponseToChannel(HadesCollisionChannels::Weapon, ECR_Block);
	
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	GetMesh()->SetCollisionProfileName(FName("NoCollision"));
	GetMesh()->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::WorldSpaceRepresentation);

	ViewRoot = CreateDefaultSubobject<USceneComponent>(TEXT("ViewRoot"));
	ViewRoot->SetupAttachment(GetCapsuleComponent());
	ViewRoot->SetRelativeLocation(FVector(0.0f, 0.0f, BaseEyeHeight));

	// Turns the view to the control rotation itself, with lag, so the camera doesn't use pawn control rotation.
	CameraLag = CreateDefaultSubobject<UHadesCameraLagComponent>(TEXT("CameraLag"));
	CameraLag->SetupAttachment(ViewRoot);

	FirstPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
	FirstPersonCamera->SetupAttachment(CameraLag);
	FirstPersonCamera->bEnableFirstPersonFieldOfView = true;
	FirstPersonCamera->bEnableFirstPersonScale = true;
	FirstPersonCamera->FirstPersonFieldOfView = 70.0f;
	FirstPersonCamera->FirstPersonScale = 0.6f;

	ArmsMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("ArmsMesh"));
	ArmsMesh->SetupAttachment(FirstPersonCamera);
	ArmsMesh->SetOnlyOwnerSee(true);
	ArmsMesh->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
	ArmsMesh->SetCollisionProfileName(FName("NoCollision"));
	ArmsMesh->SetCastShadow(false);
	ArmsMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;

	// The light the hero carries is an item now, in the light source slot: its light source actor attaches to ViewRoot while it's equipped.

	InteractorComponent = CreateDefaultSubobject<UHadesInteractorComponent>(TEXT("InteractorComponent"));
	InventoryComponent = CreateDefaultSubobject<UHadesInventoryComponent>(TEXT("InventoryComponent"));
	EquipmentComponent = CreateDefaultSubobject<UInventoryEquipmentComponent>(TEXT("EquipmentComponent"));
	WeaponComponent = CreateDefaultSubobject<UHadesWeaponComponent>(TEXT("WeaponComponent"));
	QuickSlotComponent = CreateDefaultSubobject<UHadesQuickSlotComponent>(TEXT("QuickSlotComponent"));
	ConditionComponent = CreateDefaultSubobject<UHadesConditionComponent>(TEXT("ConditionComponent"));
}

void AHadesHeroCharacter::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	
	if (ArmsMesh->PrimaryComponentTick.bCanEverTick && GetCharacterMovement())
	{
		ArmsMesh->PrimaryComponentTick.AddPrerequisite(GetCharacterMovement(), GetCharacterMovement()->PrimaryComponentTick);
	}
}

void AHadesHeroCharacter::BeginPlay()
{
	// Components begin play in here. The weapons the hero starts with take quick slots by themselves, as the Quick Slot Component's Auto Assign
	// New Items says.
	Super::BeginPlay();

	SetEyeHeight(BaseEyeHeight);
}

void AHadesHeroCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	
	FMath::CriticallyDampedSmoothing(EyeHeight, EyeHeightRate, BaseEyeHeight, 0.0f, DeltaSeconds, EyeHeightSmoothingTime);
	SetEyeHeight(EyeHeight);
}

void AHadesHeroCharacter::OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	Super::OnStartCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
	
	if (GetCharacterMovement()->bCrouchMaintainsBaseLocation)
	{
		SetEyeHeight(EyeHeight + ScaledHalfHeightAdjust);
	}
}

void AHadesHeroCharacter::OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	Super::OnEndCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);
	
	if (GetCharacterMovement()->bCrouchMaintainsBaseLocation)
	{
		SetEyeHeight(EyeHeight - ScaledHalfHeightAdjust);
	}
}

void AHadesHeroCharacter::SetEyeHeight(float NewEyeHeight)
{
	EyeHeight = NewEyeHeight;
	ViewRoot->SetRelativeLocation(FVector(0.0f, 0.0f, EyeHeight));
}

UInputComponent* AHadesHeroCharacter::CreatePlayerInputComponent()
{
	static const FName InputComponentName(TEXT("PawnInputComponent0"));
	return NewObject<UHadesInputComponent>(this, InputComponentName);
}

void AHadesHeroCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	if (!InputConfig)
	{
		UE_LOG(LogHadesInput, Error, TEXT("[Input] %s has no InputConfig; player input is unbound."), *GetNameSafe(this));
		return;
	}

	UHadesInputComponent* HadesInput = CastChecked<UHadesInputComponent>(PlayerInputComponent);

	HadesInput->BindActionByTag(InputConfig, HadesGameplayTags::Input_Move, ETriggerEvent::Triggered, this, &ThisClass::Input_Move);
	HadesInput->BindActionByTag(InputConfig, HadesGameplayTags::Input_Look, ETriggerEvent::Triggered, this, &ThisClass::Input_Look);
	HadesInput->BindActionByTag(InputConfig, HadesGameplayTags::Input_Jump, ETriggerEvent::Started, this, &ACharacter::Jump);
	HadesInput->BindActionByTag(InputConfig, HadesGameplayTags::Input_Jump, ETriggerEvent::Completed, this, &ACharacter::StopJumping);
	HadesInput->BindActionByTag(InputConfig, HadesGameplayTags::Input_Interact, ETriggerEvent::Started, InteractorComponent.Get(), &UHadesInteractorComponent::StartInteraction);
	HadesInput->BindActionByTag(InputConfig, HadesGameplayTags::Input_Interact, ETriggerEvent::Completed, InteractorComponent.Get(), &UHadesInteractorComponent::StopInteraction);

	// Each slot's input, as the quick slot component finds them in the input config by the slots' tags, so the slots and their bindings
	// can't disagree.
	if (QuickSlotComponent)
	{
		QuickSlotComponent->BindSlotInputs(HadesInput, ETriggerEvent::Started);
	}

	if (HadesAbilitySystemComponent)
	{
		HadesInput->BindPressedAndReleased(InputConfig, HadesAbilitySystemComponent.Get(),
			&UHadesAbilitySystemComponent::AbilityInputTagPressed, &UHadesAbilitySystemComponent::AbilityInputTagReleased);
	}
	HadesInput->BindInputValues(InputConfig);
}

FInputActionValue AHadesHeroCharacter::GetInputValue(FGameplayTag InputTag) const
{
	const UHadesInputComponent* HadesInput = Cast<UHadesInputComponent>(InputComponent);
	return HadesInput ? HadesInput->GetInputValue(InputTag) : FInputActionValue();
}

void AHadesHeroCharacter::UnPossessed()
{
	// First, so toggled abilities stop too and the releases below can't restart anything.
	if (HadesAbilitySystemComponent)
	{
		HadesAbilitySystemComponent->ClearAbilityInput();
	}
	if (UHadesInputComponent* HadesInput = Cast<UHadesInputComponent>(InputComponent))
	{
		HadesInput->ReleaseHeldInputs();
	}

	Super::UnPossessed();
}

void AHadesHeroCharacter::Input_Move(const FInputActionValue& Value)
{
	const FVector2D Input = Value.Get<FVector2D>();
	AddMovementInput(GetActorForwardVector(), Input.Y);
	AddMovementInput(GetActorRightVector(), Input.X);
}

void AHadesHeroCharacter::Input_Look(const FInputActionValue& Value)
{
	const FVector2D Input = Value.Get<FVector2D>();
	AddControllerYawInput(Input.X);
	AddControllerPitchInput(Input.Y);
}
