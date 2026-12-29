#pragma once

#include "CoreMinimal.h"

#include "Components/ActorComponent.h"
#include "Containers/Ticker.h"
#include "Curves/CurveFloat.h"
#include "Engine/Scene.h"
#include "Math/RandomStream.h"

#include "Hades/Condition/HadesConditionMath.h"

#include "ModularVitalTypes.h"

#include "HadesConditionComponent.generated.h"

class APostProcessVolume;
class UHadesPlayerSettings;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UModularVitalsComponent;
class USoundBase;


/**
 * The hero's condition as the player sees and hears it, read from the health of the owner's Vitals Component: the one heart that the
 * condition panel and the low-health look share, and what shows on the game picture:
 * - Wounded: a few dried stains at the screen's edges, and a picture that's a little gray, until the player heals.
 * - Critical: fresh blood, red light and more of the gray. They're the strongest in the first seconds, in which the heart can be heard, too.
 * - A hit, whatever the health: fresh blood and red light at the edge it came from, and a sound. At critical health the first seconds begin
 *   again, and the player's heal hint shows again.
 * Where Wounded and Critical begin is what the health vital's Statuses say, so the look always changes with the word the player reads.
 * It runs in real time, so the condition panel keeps moving in the paused inventory. The look and the sounds are only for a locally
 * controlled pawn: the gray is Low Health Look, and Low Health Material draws the rest. The look is made for one player on a machine: with a
 * split screen, every part of it would show it.
 */
UCLASS(ClassGroup = (Condition), meta = (BlueprintSpawnableComponent))
class HADES_API UHadesConditionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UHadesConditionComponent();

	UFUNCTION(BlueprintPure, Category = "Condition", meta = (DefaultToSelf = "Actor"))
	static UHadesConditionComponent* FindConditionComponent(const AActor* Actor);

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

protected:
	//~ Begin UActorComponent Interface
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	//~ End UActorComponent Interface

	/** Plays a sound to whoever sits at this machine, just as loud wherever the hero is. */
	virtual void PlayLocalSound(USoundBase& Sound, float Volume);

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

	/** How far in the blood comes, at low health and at a hit. 1 is as it was designed, and 0 is none. */
	UPROPERTY(EditAnywhere, Category = "Low Health", meta = (ClampMin = "0", ClampMax = "2"))
	float BloodAmount = 1.0f;

	/** How strong the red light is, at critical health and at a hit. 1 is as it was designed, and 0 is none. */
	UPROPERTY(EditAnywhere, Category = "Low Health", meta = (ClampMin = "0", ClampMax = "2"))
	float RedLightAmount = 1.0f;

	/** The picture smeared at the edges. */
	UPROPERTY(EditAnywhere, Category = "Low Health", meta = (ClampMin = "0", ClampMax = "1"))
	float EdgeBlur = 0.37f;

	/** How far in from the edges Edge Blur comes. */
	UPROPERTY(EditAnywhere, Category = "Low Health", meta = (ClampMin = "0", ClampMax = "1"))
	float Reach = 0.2f;

	/** A faint second picture beside the first. */
	UPROPERTY(EditAnywhere, Category = "Low Health", meta = (ClampMin = "0", ClampMax = "1"))
	float DoubleVision = 0.1f;

	/** How much the red light and the blur swell with each beat. */
	UPROPERTY(EditAnywhere, Category = "Low Health", meta = (ClampMin = "0", ClampMax = "1"))
	float HeartbeatThrob = 0.2f;

	/**
	 * Engine post-process settings blended in as health drops, such as a vignette, drained color, color fringe and film grain. They're at their
	 * strongest in the first seconds of critical health.
	 */
	UPROPERTY(EditAnywhere, Category = "Low Health", meta = (ShowPostProcessCategories))
	FPostProcessSettings LowHealthLook;

	/**
	 * The post-process material built from Shaders/LowHealth.ush, such as M_PP_LowHealth. It draws the blood, the red light, the edge blur and
	 * the double vision. Without it there are none of them, and a hit shows nothing.
	 */
	UPROPERTY(EditAnywhere, Category = "Low Health")
	TObjectPtr<UMaterialInterface> LowHealthMaterial;

	/** One beat of the heart, such as WAV_Condition_Heartbeat. It's only heard as often as the two settings below say, never all the time. */
	UPROPERTY(EditAnywhere, Category = "Sounds")
	TObjectPtr<USoundBase> HeartbeatSound;

	/** How many beats can be heard as health falls to critical. Each one is softer than the one before. 0 is none. */
	UPROPERTY(EditAnywhere, Category = "Sounds", meta = (ClampMin = "0", UIMax = "20"))
	int32 BeatsAtCritical = 6;

	/** How many beats can be heard after a hit at critical health. 0 is none. */
	UPROPERTY(EditAnywhere, Category = "Sounds", meta = (ClampMin = "0", UIMax = "20"))
	int32 BeatsAfterHit = 3;

	/** What a hit sounds like to the player it hits, such as SC_Condition_Hit. Hits less than a third of a second apart sound as one. */
	UPROPERTY(EditAnywhere, Category = "Sounds")
	TObjectPtr<USoundBase> HitSound;

private:
	UFUNCTION()
	void HandleVitalLost(UModularVitalsComponent* Component, const FModularVitalChange& Change);

	/** Moves the heart, the flares and the look on, in real time. */
	bool TickCondition(float DeltaTime);

	/** Starts the first moments at critical health, or starts them again, with this many beats to hear. */
	void StartRush(int32 Beats);

	/** Blends in the low-health look for a locally controlled pawn, and turns it off for any other. */
	void UpdateLook(bool bPaused, float DeltaTime);

	/** Plays a sound to the player controlling the owner, if that's a player here. It waits with the game while that is paused. */
	void PlayToPlayer(USoundBase* Sound, float Volume);

	/** Whether the game is paused, such as by a menu. */
	bool IsGamePaused() const;

	/** Whether Low Health Look changes anything: at least one of its settings is ticked, or it has a blendable. */
	bool HasLowHealthLook() const;

	/** The settings of the local player controlling the owner. Null for any other owner. */
	const UHadesPlayerSettings* FindPlayerSettings() const;

	/** A transient post process volume covering the whole world, off until it's needed. Every view of the world shows it. */
	APostProcessVolume* SpawnVolume(float Priority) const;
	APostProcessVolume* FindOrSpawnLookVolume();
	APostProcessVolume* FindOrSpawnMaterialVolume();

	TWeakObjectPtr<UModularVitalsComponent> VitalsComponent;

	FHadesHeart Heart;
	FRandomStream Random = FRandomStream(0x5EED);

	float Agitation = 0.0f;
	float BeatsPerMinute = 0.0f;
	float Flare = 0.0f;

	/** What the look shows now, on its way to what the health asks for. */
	FHadesLowHealth LowHealth;

	/** Health was critical when it was last read. */
	bool bCritical = false;

	/** Real seconds since the first moments at critical health began, up to a limit. They hold still while the game is paused. */
	float SecondsSinceRush = 1000.0f;

	FHadesAudibleBeats AudibleBeats;

	/** The edge of the screen the last hit shows at, as Get Hit Side of the math gives it, and its flare there: 1 at the hit, down to 0. */
	FVector2D HitSide = FVector2D::ZeroVector;
	float HitFlare = 0.0f;

	/** Real seconds since a hit last started the flares, up to a limit. */
	float SecondsSinceFlare = 1000.0f;

	/** Agitation and the look have taken their targets at once, on the first frame with health to read. */
	bool bConditionStarted = false;

	/** How much of the blood and the red light shows: 1, or 0 while the game is paused. */
	float ShownInPlay = 1.0f;

	/** Real seconds that whatever drifts in the look has drifted for. It holds still while the game is paused. */
	double DriftClock = 0.0;

	TWeakObjectPtr<APostProcessVolume> LookVolume;
	TWeakObjectPtr<APostProcessVolume> MaterialVolume;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> MaterialInstance;

	FTSTicker::FDelegateHandle TickHandle;
};
