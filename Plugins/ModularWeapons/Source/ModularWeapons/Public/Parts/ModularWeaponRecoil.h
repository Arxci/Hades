#pragma once

#include "CoreMinimal.h"

#include "ModularAttackTypes.h"
#include "Parts/ModularWeaponPart.h"

#include "ModularWeaponRecoil.generated.h"

class APlayerController;


/** How an attack moves the user's aim. Shaking the camera is the Use cue's job, so a player can turn that down without changing the aim. */
UCLASS(Abstract, Blueprintable)
class MODULARWEAPONS_API UModularWeaponRecoil : public UModularWeaponPart
{
	GENERATED_BODY()

public:
	/** An attack went off. */
	UFUNCTION(BlueprintNativeEvent, Category = "Recoil")
	void Kick(const FModularAttack& Attack);

	/** Each frame while the weapon is out. */
	UFUNCTION(BlueprintNativeEvent, Category = "Recoil")
	void OnTick(float DeltaSeconds);
};


/** Turns the player's view up and to a side, and brings part of it back. An AI's aim doesn't move. */
UCLASS(meta = (DisplayName = "View Kick"))
class MODULARWEAPONS_API UModularWeaponRecoil_ViewKick : public UModularWeaponRecoil
{
	GENERATED_BODY()

public:
	virtual void Kick_Implementation(const FModularAttack& Attack) override;
	virtual void OnTick_Implementation(float DeltaSeconds) override;
#if WITH_EDITOR
	virtual void Validate(FDataValidationContext& Context) const override;
#endif

	/** How far each attack turns the view up, in degrees, such as 0.6 times Item.Stat.Recoil. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recoil")
	FModularNumber Up = 0.5f;

	/** The most each attack turns it to the left or right, in degrees, by chance. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recoil")
	FModularNumber Sideways = 0.1f;

	/** Seconds the kick takes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recoil", meta = (ClampMin = "0", Units = "s"))
	float KickTime = 0.05f;

	/** How much of the kick comes back by itself, from 0 to 1. What the player corrected already doesn't come back twice. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recoil", meta = (ClampMin = "0", ClampMax = "1"))
	float Recovery = 0.5f;

	/** Seconds the view stays where the kick took it before that. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recoil", meta = (ClampMin = "0", Units = "s"))
	float RecoveryDelay = 0.0f;

	/** Seconds it takes to come back. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recoil", meta = (ClampMin = "0", Units = "s"))
	float RecoveryTime = 0.3f;

	/** Changes the kick while the user has a tag, such as 0.7 while crouching. Several multiply each other. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Recoil", meta = (TitleProperty = "Tag"))
	TArray<FModularTagMultiplier> Multipliers;

private:
	/** Whose view it turns. Null for an AI. */
	APlayerController* FindPlayer() const;

	/** Notes what the player turned themselves since the last frame, and forgets a kick from before the weapon was put away. */
	void CatchUp(const APlayerController& Player);

	/** Tells the user's other recoils, such as that of a gun in the other hand, so none of them takes this for a turn of the player. */
	void TellOthers(const FVector2D& Turned) const;

	/** Up and to the right, in degrees: what's left of the kicks, of what comes back after them, and of a turn too tiny for Unreal. */
	FVector2D KickLeft = FVector2D::ZeroVector;
	FVector2D RecoveryLeft = FVector2D::ZeroVector;
	FVector2D Owed = FVector2D::ZeroVector;
	float KickSecondsLeft = 0.0f;
	float DelaySecondsLeft = 0.0f;
	float RecoverySecondsLeft = 0.0f;

	/** The view as it was left in the last frame, and when that was. */
	FRotator LastView = FRotator::ZeroRotator;
	double LastTime = 0.0;
};
