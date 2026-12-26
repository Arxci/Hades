#pragma once

#include "CoreMinimal.h"

#include "AbilitySystemInterface.h"
#include "Components/Overlay.h"
#include "Components/SphereComponent.h"
#include "Components/Widget.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "GameplayTagContainer.h"

#include "ModularHitReceiverComponent.h"
#include "ModularWeaponComponent.h"
#include "Widgets/ModularCrosshairWidget.h"
#include "Widgets/ModularHitMarkerWidget.h"
#include "Widgets/ModularWeaponAmmoWidget.h"
#include "Widgets/ModularWeaponWidgetBase.h"

#include "HudTestTypes.generated.h"

class SHudTestPart;
class UAbilitySystemComponent;
class UMaterialInterface;
class UModularWeapon;
class UWidgetAnimation;
struct FGeometry;


/** The names these tests use: rounds, hit zones, and what a pawn or a weapon can have. */
namespace HudTestTags
{
	extern FGameplayTag Rounds;
	extern FGameplayTag Ammo_Handgun;
	extern FGameplayTag Ammo_Rifle;
	extern FGameplayTag Ammo_Arrow;
	extern FGameplayTag Type_Handgun;
	extern FGameplayTag Aiming;
	extern FGameplayTag Stunned;
	extern FGameplayTag Zone_Head;
	extern FGameplayTag Zone_Chest;
	extern FGameplayTag Zone_Arm;

	void AddTags();
}


/** A Weapon Component whose settings a test can change. */
UCLASS(HideDropdown, NotBlueprintable)
class UHudTestWeaponComponent : public UModularWeaponComponent
{
	GENERATED_BODY()

public:
	/** Whether anyone listens to one of its events. */
	bool HasListeners() const;

	using UModularWeaponComponent::StartingWeapons;
	using UModularWeaponComponent::bEndlessSpareAmmo;
	using UModularWeaponComponent::SpareAmmo;
};


/** A Hit Receiver whose hit zones are set in code, for someone who can be made immune to damage. */
UCLASS(HideDropdown, NotBlueprintable)
class UHudTestHitReceiver : public UModularHitReceiverComponent
{
	GENERATED_BODY()

public:
	/** Makes a component of the actor a hit zone. */
	void AddZone(FGameplayTag Zone, FName ComponentName, float Multiplier);

	bool bImmune = false;

protected:
	//~ Begin UModularHitReceiverComponent Interface
	virtual bool ModifyHit_Implementation(FModularHit& Hit) override;
	//~ End UModularHitReceiverComponent Interface
};


/** Someone to play, with everything a weapon takes. The ability system is the pawn's own, or its player state's. */
UCLASS(HideDropdown, NotBlueprintable)
class AHudTestPawn : public APawn, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	AHudTestPawn();

	/** Gives it a Weapon Component, before play begins or in the middle of it. */
	void AddWeaponComponent();

	//~ Begin IAbilitySystemInterface
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	//~ End IAbilitySystemInterface

	UPROPERTY()
	TObjectPtr<UAbilitySystemComponent> AbilitySystem;

	UPROPERTY()
	TObjectPtr<UHudTestWeaponComponent> Weapons;

	/** How many hits landed on it. */
	int32 HitsTaken = 0;

protected:
	//~ Begin AActor Interface
	virtual void BeginPlay() override;
	//~ End AActor Interface

private:
	/** Also there because a hit without an Effect logs a warning when no one hears of it. */
	UFUNCTION()
	void HandleHitReceived(UModularHitReceiverComponent* HitReceiver, const FModularHit& Hit);

	UPROPERTY()
	TObjectPtr<UModularHitReceiverComponent> Receiver;
};


/** A player who keeps one ability system from pawn to pawn. */
UCLASS(HideDropdown, NotBlueprintable)
class AHudTestPlayerState : public APlayerState, public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	AHudTestPlayerState();

	//~ Begin IAbilitySystemInterface
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	//~ End IAbilitySystemInterface

	UPROPERTY()
	TObjectPtr<UAbilitySystemComponent> AbilitySystem;
};


/** Someone to hit: a head that counts twice, a chest that counts as it is, an arm that counts half, and legs outside every hit zone. */
UCLASS(HideDropdown, NotBlueprintable)
class AHudTestTarget : public AActor
{
	GENERATED_BODY()

public:
	AHudTestTarget();

	UPROPERTY()
	TObjectPtr<USphereComponent> Head;

	UPROPERTY()
	TObjectPtr<USphereComponent> Chest;

	UPROPERTY()
	TObjectPtr<USphereComponent> Arm;

	UPROPERTY()
	TObjectPtr<USphereComponent> Legs;

	UPROPERTY()
	TObjectPtr<UHudTestHitReceiver> Receiver;

	/** Whether a hit destroys it at once, before the weapon tells of the hit. */
	bool bDiesOfHits = false;

protected:
	//~ Begin AActor Interface
	virtual void BeginPlay() override;
	//~ End AActor Interface

private:
	/** Also there because a hit without an Effect logs a warning when no one hears of it. */
	UFUNCTION()
	void HandleHitReceived(UModularHitReceiverComponent* HitReceiver, const FModularHit& Hit);
};


/** A part of a widget, such as a line of a crosshair, that writes down where it was painted and how well it could be seen. */
UCLASS(HideDropdown, NotBlueprintable)
class UHudTestPart : public UWidget
{
	GENERATED_BODY()

public:
	/** How large it is in the designer. */
	FVector2D Size = FVector2D(4.0, 4.0);

	/** Whether it could be seen as the screen was painted last. */
	bool IsSeen() const { return GetSeenOpacity() > 0.0f; }

	/** Its opacity as the screen was painted last, with everything it's in counted. 0 when it wasn't painted. */
	float GetSeenOpacity() const;

	/** The color it was tinted with as it was painted last. */
	FLinearColor GetSeenTint() const { return Tint; }

	/** The rectangle around it on the screen as it was painted last, in pixels. */
	FBox2D GetBox() const { return Box; }

	/** For what paints it. */
	void NotePainted(const FGeometry& Geometry, const FLinearColor& InTint);

	//~ Begin UWidget Interface
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
	//~ End UWidget Interface

	/** Counts how often the screen was painted, so that a part knows whether it was painted the last time. */
	static int32 ScreenPaints;

protected:
	//~ Begin UWidget Interface
	virtual TSharedRef<SWidget> RebuildWidget() override;
	//~ End UWidget Interface

private:
	TSharedPtr<SHudTestPart> MyPart;

	FBox2D Box = FBox2D(ForceInit);
	FLinearColor Tint = FLinearColor::Transparent;
	int32 PaintedAt = INDEX_NONE;
};


/** A weapon widget that only writes down which Weapon Component it goes by. */
UCLASS(HideDropdown, NotBlueprintable)
class UHudTestFinder : public UModularWeaponWidgetBase
{
	GENERATED_BODY()

public:
	/** One change: from which Weapon Component to which. */
	struct FChange
	{
		TWeakObjectPtr<UModularWeaponComponent> From;
		TWeakObjectPtr<UModularWeaponComponent> To;
	};

	using UModularWeaponWidgetBase::GetWeaponComponent;

	/** Every change it was told, in order. */
	TArray<FChange> Told;

protected:
	//~ Begin UModularWeaponWidgetBase Interface
	virtual void NativeOnWeaponComponentChanged(UModularWeaponComponent* OldComponent, UModularWeaponComponent* NewComponent) override;
	//~ End UModularWeaponWidgetBase Interface
};


/** A crosshair as a designer would make it, whose settings a test can change. */
UCLASS(HideDropdown, NotBlueprintable)
class UHudTestCrosshair : public UModularCrosshairWidget
{
	GENERATED_BODY()

public:
	/** Fills the designer: a dot of 4 by 4, two lines of 4 by 12 above and below, and two of 12 by 4 to the sides. All sit in the middle of a panel. */
	void MakeParts(TSubclassOf<UPanelWidget> PanelClass = UOverlay::StaticClass());

	/** Fills the designer with nothing but a Reticle of 512 by 512, in the middle of a panel. */
	void MakeReticle(UMaterialInterface& Material);

	/** What a Scalar Parameter of the Reticle's material is now. */
	double GetReticleNumber(const TCHAR* ParameterName) const;

	//~ Begin UObject Interface
	virtual void ProcessEvent(UFunction* Function, void* Parameters) override;
	//~ End UObject Interface

	using UModularCrosshairWidget::GetSpreadRadius;
	using UModularCrosshairWidget::ShowWhile;
	using UModularCrosshairWidget::Gap;
	using UModularCrosshairWidget::ReticleMaterial;
	using UModularCrosshairWidget::FocusTime;
	using UModularCrosshairWidget::ViewAngle;
	using UModularCrosshairWidget::FadeTime;
	using UModularCrosshairWidget::FadeEasing;
	using UModularCrosshairWidget::Dot;
	using UModularCrosshairWidget::TopLine;
	using UModularCrosshairWidget::BottomLine;
	using UModularCrosshairWidget::LeftLine;
	using UModularCrosshairWidget::RightLine;
	using UModularCrosshairWidget::Reticle;
#if WITH_EDITORONLY_DATA
	using UModularCrosshairWidget::PreviewSpread;
#endif

	/** What On Crosshair Shown Changed told, in order. */
	TArray<bool> Told;
};


/** A hit marker that writes down what it's told and what it starts to play. */
UCLASS(HideDropdown, NotBlueprintable)
class UHudTestHitMarker : public UModularHitMarkerWidget
{
	GENERATED_BODY()

public:
	/** Fills the designer with two marks, such as white lines for any hit and red ones for a head. Both are invisible there. */
	void MakeMarks();

	/** An animation of the widget that takes so long. It lets a mark flash, and fades it to half of that. */
	UWidgetAnimation* MakeAnimation(const TCHAR* AnimationName, float Seconds, const UHudTestPart& Mark);

	/** Moves on what plays. */
	void PassTime(float Seconds);

	/** How often an animation started, or started again. */
	int32 CountStarts(const UWidgetAnimation* Animation) const;

	//~ Begin UObject Interface
	virtual void ProcessEvent(UFunction* Function, void* Parameters) override;
	//~ End UObject Interface

	using UModularHitMarkerWidget::HitAnimation;
	using UModularHitMarkerWidget::ZoneAnimation;

	UPROPERTY()
	TObjectPtr<UHudTestPart> BodyMark;

	UPROPERTY()
	TObjectPtr<UHudTestPart> ZoneMark;

	/** Who On Hit Landed told about, in order. */
	TArray<TWeakObjectPtr<AActor>> Told;

protected:
	//~ Begin UUserWidget Interface
	virtual void OnAnimationStarted_Implementation(const UWidgetAnimation* Animation) override;
	//~ End UUserWidget Interface

private:
	TArray<TWeakObjectPtr<const UWidgetAnimation>> Started;
};


/** An ammo counter with a text, whose settings a test can change. */
UCLASS(HideDropdown, NotBlueprintable)
class UHudTestAmmo : public UModularWeaponAmmoWidget
{
	GENERATED_BODY()

public:
	/** What On Ammo Shown tells once. */
	struct FRounds
	{
		TWeakObjectPtr<UModularWeapon> Weapon;
		int32 Loaded = 0;
		int32 Size = 0;
		int32 Spare = 0;
	};

	/** Fills the designer with an Ammo Text. */
	void MakeText();

	/** What the player reads. Empty while it can't be seen. */
	FString Read() const;

	//~ Begin UObject Interface
	virtual void ProcessEvent(UFunction* Function, void* Parameters) override;
	//~ End UObject Interface

	using UModularWeaponAmmoWidget::AmmoFormat;
	using UModularWeaponAmmoWidget::EndlessText;
	using UModularWeaponAmmoWidget::AmmoText;

	/** What On Ammo Shown told, in order. */
	TArray<FRounds> Told;
};


/** A game's own crosshair in C++, to make a Widget Blueprint of. */
UCLASS(Abstract, HideDropdown, Blueprintable)
class UHudTestOwnCrosshair : public UModularCrosshairWidget
{
	GENERATED_BODY()
};


/** A game's own hit marker in C++, to make a Widget Blueprint of. */
UCLASS(Abstract, HideDropdown, Blueprintable)
class UHudTestOwnHitMarker : public UModularHitMarkerWidget
{
	GENERATED_BODY()
};


/** A game's own ammo counter in C++, to make a Widget Blueprint of. */
UCLASS(Abstract, HideDropdown, Blueprintable)
class UHudTestOwnAmmo : public UModularWeaponAmmoWidget
{
	GENERATED_BODY()
};
