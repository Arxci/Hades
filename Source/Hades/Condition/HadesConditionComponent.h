#pragma once

#include "CoreMinimal.h"

#include "Components/ActorComponent.h"
#include "Containers/Ticker.h"
#include "Curves/CurveFloat.h"
#include "Engine/Scene.h"
#include "GameplayTagContainer.h"
#include "Math/RandomStream.h"
#include "Templates/SubclassOf.h"

#include "Hades/Condition/HadesConditionMath.h"

#include "ModularVitalTypes.h"

#include "HadesConditionComponent.generated.h"

class APawn;
class APostProcessVolume;
class UHadesConditionOverlayWidget;
class UHadesPlayerSettings;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UModularMessageSubsystem;
class UModularVitalsComponent;


DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHadesHeartbeatSignature, float, BeatsPerMinute);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FHadesConditionHitSignature, FVector2D, Side, float, Amount);


/**
 * The hero's condition as the player sees and hears it, read from the health of the owner's Vitals Component: the one heart that the
 * condition panel, the low-health look on the HUD and a heartbeat sound all share, how far the low-health look has come in, the flare of a hit
 * and the side it came from, and the heal prompt that names the quick heal key and the item it would use.
 * It runs in real time, so the condition panel keeps moving in the paused inventory. For a locally controlled pawn it also blends in the
 * low-health look's post-processing, Low Health Look and with a Blur Material the edge blur and double vision, and puts the look's HUD part,
 * Overlay Widget Class, on the player's whole screen.
 */
UCLASS(ClassGroup = (Condition), meta = (BlueprintSpawnableComponent))
class HADES_API UHadesConditionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHadesConditionComponent();

	UFUNCTION(BlueprintPure, Category = "Condition", meta = (DefaultToSelf = "Actor"))
	static UHadesConditionComponent* FindConditionComponent(const AActor* Actor);

	// The heart.
	/** The heart's beats so far. A whole number is the top of a beat's spike. It wraps back to 0 at 4095. */
	UFUNCTION(BlueprintPure, Category = "Condition|Heart")
	float GetPhase() const { return static_cast<float>(Heart.Phase); }

	/** Beats since the last hit. 1000 when there has been none. */
	UFUNCTION(BlueprintPure, Category = "Condition|Heart")
	float GetHitAge() const { return Heart.HitAge; }

	/** How agitated the condition is now, from 0, calm, to 1, erratic: Agitation By Health, eased toward as health changes. */
	UFUNCTION(BlueprintPure, Category = "Condition|Heart")
	float GetAgitation() const { return Agitation; }

	/** The heart rate now: Calm Beats Per Minute at agitation 0, Agitated Beats Per Minute at agitation 1. */
	UFUNCTION(BlueprintPure, Category = "Condition|Heart")
	float GetBeatsPerMinute() const { return BeatsPerMinute; }

	/** The condition panel's beat: 1 at a spike, falling to 0 between spikes. */
	UFUNCTION(BlueprintPure, Category = "Condition|Heart")
	float GetPanelBeat() const;

	/** The flare after a hit, 1 at the hit, fading to 0 in 0.45 seconds. It brightens the condition panel's trace. */
	UFUNCTION(BlueprintPure, Category = "Condition|Heart")
	float GetFlare() const { return Flare; }

	/** How uneven the heart and how ragged the trace get at full agitation, from 0 to 1. */
	UFUNCTION(BlueprintPure, Category = "Condition|Heart")
	float GetMessAtCritical() const { return MessAtCritical; }

	// The low-health look.
	/** How far the low-health look has come in, from 0 to 1, eased toward as health changes. */
	UFUNCTION(BlueprintPure, Category = "Condition|Overlay")
	float GetOverlayStrength() const { return OverlayStrength; }

	/** The low-health look's beat: about 1 just after a spike, 0 between. It fades out at fast heart rates, so it never pulses more than three times a second. */
	UFUNCTION(BlueprintPure, Category = "Condition|Overlay")
	float GetOverlayBeat() const;

	/**
	 * The side the last hit that flared came from, as the player looks: X from -1, left, to 1, right, and Y from 0, ahead, to -1, behind.
	 * (0, 0) for a hit from straight ahead or from no one, which the overlay draws as a flare on every side.
	 */
	UFUNCTION(BlueprintPure, Category = "Condition|Overlay")
	FVector2D GetHitSide() const { return HitSide; }

	/** The hit's flare on the overlay, 1 at the hit, fading to 0 in 0.75 seconds. */
	UFUNCTION(BlueprintPure, Category = "Condition|Overlay")
	float GetHitFlare() const { return HitFlare; }

	/** The Edge Glow setting: how strong the red light at the screen's edges is at full strength. */
	UFUNCTION(BlueprintPure, Category = "Condition|Overlay")
	float GetEdgeGlow() const { return EdgeGlow; }

	/** The Blood Stains setting: how strong the blotches along the screen's border are at full strength. */
	UFUNCTION(BlueprintPure, Category = "Condition|Overlay")
	float GetBloodStains() const { return BloodStains; }

	/** The Reach setting: how far in from the screen's edges the low-health look grows. */
	UFUNCTION(BlueprintPure, Category = "Condition|Overlay")
	float GetReach() const { return Reach; }

	/** The Heartbeat Throb setting: how much the low-health look swells with each beat. */
	UFUNCTION(BlueprintPure, Category = "Condition|Overlay")
	float GetHeartbeatThrob() const { return HeartbeatThrob; }

	/** Whether the game is paused, such as by a menu. The low-health look then holds still, and its HUD part hides with the rest of the HUD. */
	bool IsGamePaused() const;

	/** The heart beat: once for each spike, during play and in the paused inventory, such as for a heartbeat sound. */
	UPROPERTY(BlueprintAssignable, Category = "Condition")
	FHadesHeartbeatSignature OnHeartbeat;

	/**
	 * Health was lost, such as to a hit, every time, even when it comes too soon after the last to flare again. Side is where it came from, as
	 * Get Hit Side says, and Amount is the health actually lost. Such as for a hit sound.
	 */
	UPROPERTY(BlueprintAssignable, Category = "Condition")
	FHadesConditionHitSignature OnHit;

protected:
	//~ Begin UActorComponent Interface
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	//~ End UActorComponent Interface

	/**
	 * How agitated the condition is at each health fraction: health from 0 to 1 along, agitation from 0, calm, to 1, erratic, up. Agitation
	 * speeds the heart and, with Mess At Critical, makes it uneven and the trace ragged. By default nearly calm at full health, rising steeply
	 * as health drops, and erratic below 8%.
	 */
	UPROPERTY(EditAnywhere, Category = "Heart")
	FRuntimeFloatCurve AgitationByHealth;

	/** The heart rate at agitation 0. */
	UPROPERTY(EditAnywhere, Category = "Heart", meta = (ClampMin = "20", ClampMax = "180"))
	float CalmBeatsPerMinute = 62.0f;

	/** The heart rate at agitation 1. The rate glides between the two. */
	UPROPERTY(EditAnywhere, Category = "Heart", meta = (ClampMin = "20", ClampMax = "180"))
	float AgitatedBeatsPerMinute = 128.0f;

	/** How uneven the heart and how ragged the trace get at full agitation, from 0, even, to 1. */
	UPROPERTY(EditAnywhere, Category = "Heart", meta = (ClampMin = "0", ClampMax = "1"))
	float MessAtCritical = 0.35f;

	/** The health fraction under which the low-health look begins. */
	UPROPERTY(EditAnywhere, Category = "Overlay", meta = (ClampMin = "0", ClampMax = "1"))
	float OverlayStartsBelow = 0.6f;

	/** The health fraction at which the low-health look is full. It comes in smoothly between the two. */
	UPROPERTY(EditAnywhere, Category = "Overlay", meta = (ClampMin = "0", ClampMax = "1"))
	float OverlayFullStrengthAt = 0.2f;

	/** Red light at the screen's edges, swelling a little with each beat. */
	UPROPERTY(EditAnywhere, Category = "Overlay", meta = (ClampMin = "0", ClampMax = "1"))
	float EdgeGlow = 0.43f;

	/** Blotches along the screen's border. */
	UPROPERTY(EditAnywhere, Category = "Overlay", meta = (ClampMin = "0", ClampMax = "1"))
	float BloodStains = 0.81f;

	/** How far in from the edges the layers grow. */
	UPROPERTY(EditAnywhere, Category = "Overlay", meta = (ClampMin = "0", ClampMax = "1"))
	float Reach = 0.38f;

	/** How much the look swells with each beat. The player's Screen Effects setting scales it, and at 0 it doesn't throb. */
	UPROPERTY(EditAnywhere, Category = "Overlay", meta = (ClampMin = "0", ClampMax = "1"))
	float HeartbeatThrob = 0.25f;

	/** The picture smeared at the edges. Needs Blur Material. */
	UPROPERTY(EditAnywhere, Category = "Overlay", meta = (ClampMin = "0", ClampMax = "1"))
	float EdgeBlur = 0.37f;

	/** A faint second picture beside the first. Needs Blur Material. */
	UPROPERTY(EditAnywhere, Category = "Overlay", meta = (ClampMin = "0", ClampMax = "1"))
	float DoubleVision = 0.10f;

	/**
	 * Engine post-process settings blended in as the low-health look comes in, such as a vignette, drained color, color fringe and film grain.
	 * Its weight follows the look's strength and throbs with the heart. Clear every setting and the look only shows its HUD part.
	 */
	UPROPERTY(EditAnywhere, Category = "Overlay", meta = (ShowPostProcessCategories))
	FPostProcessSettings LowHealthLook;

	/** The post-process material built from Shaders/ConditionBlur.ush, such as M_PP_ConditionBlur, for Edge Blur and Double Vision. None gives neither. */
	UPROPERTY(EditAnywhere, Category = "Overlay")
	TObjectPtr<UMaterialInterface> BlurMaterial;

	/**
	 * The HUD part of the low-health look, such as W_ConditionOverlay: the red light and the stains at the screen's edges, and the flare of a
	 * hit. The component puts one on the whole screen of the local player controlling the owner, under the HUD, so it reaches the screen's
	 * edges whatever the screen's shape. None gives no HUD part.
	 */
	UPROPERTY(EditAnywhere, Category = "Overlay")
	TSubclassOf<UHadesConditionOverlayWidget> OverlayWidgetClass;

	/** The health status in which the heal prompt shows, such as Critical. Empty turns the prompt off. */
	UPROPERTY(EditAnywhere, Category = "Heal Prompt")
	FGameplayTag HealPromptStatus;

	/** What the heal prompt says, beside the quick heal key. {Item} is the name of the item quick heal would use. */
	UPROPERTY(EditAnywhere, Category = "Heal Prompt")
	FText HealPromptFormat;

	/** How long the heal prompt stays each time it shows. 0 keeps it until health leaves Heal Prompt Status. */
	UPROPERTY(EditAnywhere, Category = "Heal Prompt", meta = (ClampMin = "0", Units = "s"))
	float HealPromptDuration = 6.0f;

	/** The message channel the heal prompt is sent on. A Modular Message Feed showing that channel shows it. */
	UPROPERTY(EditAnywhere, Category = "Heal Prompt", meta = (Categories = "UI.Message"))
	FGameplayTag HealPromptChannel;

private:
	UFUNCTION()
	void HandleVitalLost(UModularVitalsComponent* Component, const FModularVitalChange& Change);

	UFUNCTION()
	void HandleVitalStatusChanged(UModularVitalsComponent* Component, FGameplayTag Vital, FGameplayTag OldStatus, FGameplayTag NewStatus);

	/** Moves the heart, the flares and the look on, in real time. */
	bool TickCondition(float DeltaTime);

	/** Keeps Overlay Widget Class on the screen of the local player controlling the owner, and takes it off any other's. */
	void UpdateOverlayWidget();

	/** Blends in the low-health look's post-processing for a locally controlled pawn, and turns it off for any other. */
	void UpdateLook(float DeltaTime);

	/** Shows the heal prompt when it was asked for, and hides it once it no longer applies. */
	void UpdateHealPrompt();

	void ShowHealPrompt();
	void HideHealPrompt();

	/** Whether Low Health Look changes anything: at least one of its settings is ticked, or it has a blendable. */
	bool HasLowHealthLook() const;

	/** Whether health's status is Heal Prompt Status and health isn't empty. */
	bool IsInHealPromptStatus() const;

	/** The settings of the local player controlling the owner. Null for any other owner. */
	const UHadesPlayerSettings* FindPlayerSettings() const;

	/** A transient post process volume covering the whole world, off until it's needed. */
	APostProcessVolume* SpawnVolume(float Priority) const;
	APostProcessVolume* FindOrSpawnLookVolume();
	APostProcessVolume* FindOrSpawnBlurVolume();

	TWeakObjectPtr<UModularVitalsComponent> VitalsComponent;

	FHadesHeart Heart;
	FRandomStream Random = FRandomStream(0x5EED);

	float Agitation = 0.0f;
	float BeatsPerMinute = 0.0f;
	float Flare = 0.0f;
	float OverlayStrength = 0.0f;
	FVector2D HitSide = FVector2D::ZeroVector;
	float HitFlare = 0.0f;

	/** Real seconds since a hit last started the flares, up to a limit. */
	float SecondsSinceFlare = 1000.0f;

	/** Agitation and strength have taken their targets at once, on the first frame with health to read. */
	bool bConditionStarted = false;

	/** Real seconds the blur's double vision has drifted for. It holds still while the game is paused. */
	double BlurClock = 0.0;

	TWeakObjectPtr<APostProcessVolume> LookVolume;
	TWeakObjectPtr<APostProcessVolume> BlurVolume;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> BlurInstance;

	/** The HUD part of the look, while it's on a player's screen. */
	UPROPERTY(Transient)
	TObjectPtr<UHadesConditionOverlayWidget> OverlayWidget;

	bool bHealPromptWanted = false;
	bool bWarnedNoQuickHealAction = false;

	/** Where the heal prompt that shows was sent, so it's hidden there even once the pawn has lost its controller. Unset while none shows. */
	TWeakObjectPtr<UModularMessageSubsystem> HealPromptMessages;

	FTSTicker::FDelegateHandle TickHandle;
};
