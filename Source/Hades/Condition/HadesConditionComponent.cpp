#include "HadesConditionComponent.h"

#include "Engine/LocalPlayer.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/PropertyPortFlags.h"

#include "Hades/Hades.h"
#include "Hades/HadesGameplayTags.h"
#include "Hades/Camera/HadesCameraLibrary.h"
#include "Hades/Player/HadesHintComponent.h"
#include "Hades/Player/HadesPlayerSettings.h"

#include "ModularUIPauseSubsystem.h"
#include "ModularVitalDefinition.h"
#include "ModularVitalsComponent.h"
#include "ModularVitalsTags.h"
#include "Widgets/ModularDrivenImage.h"

namespace
{
	/** A frame never moves the condition on by more than this, such as after a hitch. */
	constexpr float MaxConditionDeltaTime = 0.1f;

	/** How quickly agitation follows a change of health, per second. */
	constexpr float AgitationEaseRate = 1.6f;

	/** How long the flare of a hit takes to fade, in a straight line: on the condition panel, and at the edge of the screen. */
	constexpr float FlareFadeTime = 0.45f;
	constexpr float HitFlareFadeTime = 0.95f;

	/** A hit starts the flares again only this long after they last started, so they never flash more than three times a second. */
	constexpr float MinSecondsBetweenFlares = 0.34f;

	/** How long the blood and the red light take to go as the game is paused, and to come back as it carries on. */
	constexpr float PausedFadeTime = 0.25f;

	/** Under the paused look's 1000, so a pausing menu's look draws over the low-health look. The material goes on top of the look. */
	constexpr float LookVolumePriority = 900.0f;
	constexpr float MaterialVolumePriority = 901.0f;

	/** Low Health Material's parameters, as Shaders/LowHealth.ush documents them. */
	const FName LowHealthPulseParameter(TEXT("Pulse"));
	const FName LowHealthBlurParameter(TEXT("Blur"));
	const FName LowHealthWoundParameter(TEXT("Wound"));
	const FName LowHealthHitParameter(TEXT("Hit"));

	/** Fills a curve with straight lines between points, each health from 0 to 1 and its value. */
	void SetLinearKeys(FRuntimeFloatCurve& Curve, const TArray<FVector2f>& Points)
	{
		FRichCurve* Rich = Curve.GetRichCurve();
		Rich->Reset();
		for (const FVector2f& Point : Points)
		{
			Rich->SetKeyInterpMode(Rich->AddKey(Point.X, Point.Y), RCIM_Linear);
		}
	}
}

UHadesConditionComponent::UHadesConditionComponent()
{
	// Nearly calm while healthy, rising steeply as health drops, and erratic below 8%: ((1 - health) / 0.92) ^ 1.1, in straight lines.
	SetLinearKeys(AgitationByHealth, { FVector2f(0.0f, 1.0f), FVector2f(0.08f, 1.0f), FVector2f(0.2f, 0.86f), FVector2f(0.4f, 0.62f),
		FVector2f(0.6f, 0.4f), FVector2f(0.8f, 0.19f), FVector2f(0.9f, 0.09f), FVector2f(1.0f, 0.0f) });

	// Darkened edges, drained color, a color fringe and grain.
	LowHealthLook.bOverride_VignetteIntensity = true;
	LowHealthLook.VignetteIntensity = 0.66f;
	LowHealthLook.bOverride_ColorSaturation = true;
	LowHealthLook.ColorSaturation = FVector4(0.67, 0.67, 0.67, 1.0);
	LowHealthLook.bOverride_SceneFringeIntensity = true;
	LowHealthLook.SceneFringeIntensity = 1.5f;
	LowHealthLook.bOverride_FilmGrainIntensity = true;
	LowHealthLook.FilmGrainIntensity = 0.1f;
}

UHadesConditionComponent* UHadesConditionComponent::FindConditionComponent(const AActor* Actor)
{
	return Actor ? Actor->FindComponentByClass<UHadesConditionComponent>() : nullptr;
}

float UHadesConditionComponent::GetPanelBeat() const
{
	return HadesCondition::GetPanelBeat(Heart.Phase);
}

void UHadesConditionComponent::BeginPlay()
{
	Super::BeginPlay();

	// The Vitals Component may begin before or after this one, so health is read each frame rather than from a first event.
	if (UModularVitalsComponent* Vitals = UModularVitalsComponent::FindVitalsComponent(GetOwner()))
	{
		Vitals->OnVitalLost.AddUniqueDynamic(this, &ThisClass::HandleVitalLost);
		VitalsComponent = Vitals;
	}
	else
	{
		UE_LOG(LogHadesUI, Warning, TEXT("[Condition] %s has no Vitals Component, so the condition stays calm and the low-health look never shows."), *GetNameSafe(GetOwner()));
	}

	if (LowHealthMaterial)
	{
		// The editor only makes a material's shaders ready once something draws it, and draws a stone frame of its own until they are. So
		// this waits for them here, before the first hit. In a packaged game they're always ready.
		LowHealthMaterial->EnsureIsComplete();
	}
	else
	{
		UE_LOG(LogHadesUI, Warning, TEXT("[Condition] Low health has no blood, red light or blur, and hits show nothing, until Low Health Material is set on the Condition Component of %s."), *GetNameSafe(GetOwner()));
	}
	if (!HeartbeatSound && (BeatsAtCritical > 0 || BeatsAfterHit > 0))
	{
		UE_LOG(LogHadesUI, Warning, TEXT("[Condition] The heart can't be heard until Heartbeat Sound is set on the Condition Component of %s. If it shouldn't be, set Beats At Critical and Beats After Hit to 0."), *GetNameSafe(GetOwner()));
	}
	if (!HitSound)
	{
		UE_LOG(LogHadesUI, Log, TEXT("[Condition] Hits can't be heard until Hit Sound is set on the Condition Component of %s."), *GetNameSafe(GetOwner()));
	}

	BeatsPerMinute = CalmBeatsPerMinute;

	// In real time, from the core ticker, which runs while the game is paused too, so the condition panel keeps moving in the inventory.
	TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float DeltaTime)
	{
		return TickCondition(DeltaTime);
	}));
}

void UHadesConditionComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
	TickHandle = FTSTicker::FDelegateHandle();

	if (UModularVitalsComponent* Vitals = VitalsComponent.Get())
	{
		Vitals->OnVitalLost.RemoveDynamic(this, &ThisClass::HandleVitalLost);
	}
	VitalsComponent.Reset();

	if (APostProcessVolume* Look = LookVolume.Get())
	{
		Look->Destroy();
	}
	LookVolume.Reset();
	if (APostProcessVolume* Material = MaterialVolume.Get())
	{
		Material->Destroy();
	}
	MaterialVolume.Reset();
	MaterialInstance = nullptr;

	Super::EndPlay(EndPlayReason);
}

bool UHadesConditionComponent::TickCondition(float DeltaTime)
{
	DeltaTime = FMath::Clamp(DeltaTime, 0.0f, MaxConditionDeltaTime);
	const bool bPaused = IsGamePaused();

	// Calm, and no look, while there's no health to read.
	const UModularVitalsComponent* Vitals = VitalsComponent.Get();
	const bool bHasHealth = Vitals && Vitals->HasVital(ModularVitalsTags::Vital_Health);
	const float Fraction = bHasHealth ? Vitals->GetFraction(ModularVitalsTags::Vital_Health) : 1.0f;
	const float TargetAgitation = bHasHealth ? FMath::Clamp(AgitationByHealth.GetRichCurveConst()->Eval(Fraction), 0.0f, 1.0f) : 0.0f;

	// The first frame with health shows it as it is, rather than easing there from calm.
	const bool bSnap = bHasHealth && !bConditionStarted;
	bConditionStarted |= bHasHealth;

	// Where Wounded and Critical begin.
	const UModularVitalDefinition* Health = bHasHealth ? Vitals->GetDefinition(ModularVitalsTags::Vital_Health) : nullptr;
	const float WoundedBelow = Health ? HadesCondition::GetStatusLimit(Health->Statuses, HadesGameplayTags::Status_Health_Wounded) : 0.0f;
	const float CriticalBelow = Health ? HadesCondition::GetStatusLimit(Health->Statuses, HadesGameplayTags::Status_Health_Critical) : 0.0f;
	if (bSnap && (WoundedBelow <= 0.0f || CriticalBelow <= 0.0f))
	{
		UE_LOG(LogHadesUI, Warning, TEXT("[Condition] The health of %s needs a status with the tag %s and one with the tag %s. Without them, the low-health look doesn't know where they begin, and never shows them. Add them to Statuses of its health definition."),
			*GetNameSafe(GetOwner()), *HadesGameplayTags::Status_Health_Wounded.GetTag().ToString(), *HadesGameplayTags::Status_Health_Critical.GetTag().ToString());
	}

	const bool bWasCritical = bCritical;
	bCritical = Fraction < CriticalBelow;
	if (bCritical && !bWasCritical && !bSnap)
	{
		StartRush(BeatsAtCritical);
	}
	else if (!bPaused)
	{
		SecondsSinceRush = FMath::Min(SecondsSinceRush + DeltaTime, 1000.0f);
	}

	// Healed, or dead: either way there's nothing left to hear.
	if (!bCritical || Fraction <= 0.0f)
	{
		AudibleBeats.Start(0);
	}

	Agitation = bSnap ? TargetAgitation : ModularUI::EaseToward(Agitation, TargetAgitation, AgitationEaseRate, DeltaTime);
	BeatsPerMinute = FMath::Lerp(CalmBeatsPerMinute, AgitatedBeatsPerMinute, Agitation);

	const int32 Spikes = Heart.Advance(DeltaTime, BeatsPerMinute, Agitation * MessAtCritical, Random);
	for (int32 Index = 0; Index < Spikes && !bPaused; ++Index)
	{
		PlayToPlayer(HeartbeatSound, AudibleBeats.Next());
	}

	const FHadesLowHealth Wanted = HadesCondition::GetLowHealth(Fraction, WoundedBelow, CriticalBelow, HadesCondition::GetRush(SecondsSinceRush));
	if (bSnap)
	{
		LowHealth = Wanted;
	}
	else
	{
		LowHealth.EaseToward(Wanted, DeltaTime);
	}

	Flare = FMath::Max(0.0f, Flare - DeltaTime / FlareFadeTime);
	SecondsSinceFlare = FMath::Min(SecondsSinceFlare + DeltaTime, 1000.0f);
	if (!bPaused)
	{
		// For any pawn, so a hit that no player here saw doesn't show later, once one plays the hero.
		HitFlare = FMath::Max(0.0f, HitFlare - DeltaTime / HitFlareFadeTime);
	}

	UpdateLook(bPaused, DeltaTime);
	return true;
}

void UHadesConditionComponent::StartRush(int32 Beats)
{
	SecondsSinceRush = 0.0f;
	AudibleBeats.Start(Beats);
}

void UHadesConditionComponent::HandleVitalLost(UModularVitalsComponent* Component, const FModularVitalChange& Change)
{
	if (Change.Vital != ModularVitalsTags::Vital_Health)
	{
		return;
	}

	// From whatever dealt the hit, such as a thrown bottle, else from whoever did. A hit from no one, or from the hero, shows at every edge.
	const APawn* Pawn = Cast<APawn>(GetOwner());
	const AActor* Source = Change.Causer ? Change.Causer.Get() : Change.Instigator.Get();
	FVector2D Side = FVector2D::ZeroVector;
	if (Pawn && Source && Source != Pawn)
	{
		FVector ViewLocation;
		FRotator ViewRotation;
		UHadesCameraLibrary::GetCameraViewPoint(Pawn, ViewLocation, ViewRotation);
		Side = HadesCondition::GetHitSide(ViewLocation, ViewRotation, Source->GetActorLocation());
	}

	Heart.Hit();
	if (SecondsSinceFlare >= MinSecondsBetweenFlares)
	{
		Flare = 1.0f;
		HitFlare = 1.0f;
		HitSide = Side;
		SecondsSinceFlare = 0.0f;
		PlayToPlayer(HitSound, 1.0f);
	}

	// Still what health was before this hit. One that only now makes it critical starts the first moments as the next frame reads it.
	if (bCritical)
	{
		StartRush(BeatsAfterHit);
	}

	if (UHadesHintComponent* Hints = UHadesHintComponent::FindHintComponent(Pawn))
	{
		Hints->ShowHealHint();
	}
}

bool UHadesConditionComponent::IsGamePaused() const
{
	const UModularUIPauseSubsystem* Pause = UModularUIPauseSubsystem::Get(this);
	const UWorld* World = GetWorld();
	return (Pause && Pause->IsPauseRequested()) || (World && World->IsPaused());
}

void UHadesConditionComponent::PlayToPlayer(USoundBase* Sound, float Volume)
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (Sound && Volume > 0.0f && Pawn && Pawn->IsLocallyControlled())
	{
		PlayLocalSound(*Sound, Volume);
	}
}

void UHadesConditionComponent::PlayLocalSound(USoundBase& Sound, float Volume)
{
	UGameplayStatics::PlaySound2D(this, &Sound, Volume, /*PitchMultiplier*/ 1.0f, /*StartTime*/ 0.0f, /*ConcurrencySettings*/ nullptr, /*OwningActor*/ nullptr, /*bIsUISound*/ false);
}

void UHadesConditionComponent::UpdateLook(bool bPaused, float DeltaTime)
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (!Pawn || !Pawn->IsLocallyControlled())
	{
		for (const TWeakObjectPtr<APostProcessVolume>& Volume : { LookVolume, MaterialVolume })
		{
			if (APostProcessVolume* Existing = Volume.Get())
			{
				Existing->bEnabled = false;
			}
		}
		return;
	}

	const UHadesPlayerSettings* Settings = FindPlayerSettings();
	const float ScreenEffects = Settings ? Settings->GetScreenEffects() : 1.0f;
	const float LookWeight = LowHealth.Strength * ScreenEffects;
	APostProcessVolume* Look = LookWeight > 0.0f ? FindOrSpawnLookVolume() : LookVolume.Get();
	if (Look)
	{
		Look->BlendWeight = LookWeight;
		Look->bEnabled = LookWeight > 0.0f;
	}

	// While the game is paused, the blood and the red light hide with the HUD. The blur stays, but nothing moves behind the menu.
	ShownInPlay = FMath::FInterpConstantTo(ShownInPlay, bPaused ? 0.0f : 1.0f, DeltaTime, 1.0f / PausedFadeTime);
	if (!bPaused)
	{
		DriftClock += DeltaTime;
	}
	const float Beat = bPaused ? 0.0f : HadesCondition::GetLookBeat(Heart.Phase, BeatsPerMinute);

	// Off while there's nothing to draw, so a healthy player pays nothing for it.
	const bool bShows = LowHealthMaterial && (LowHealth.Blood > 0.0f || LowHealth.RedLight > 0.0f || LowHealth.Strength > 0.0f || HitFlare > 0.0f);
	APostProcessVolume* Material = bShows ? FindOrSpawnMaterialVolume() : MaterialVolume.Get();
	if (Material)
	{
		Material->bEnabled = bShows;
	}
	if (bShows && MaterialInstance)
	{
		// A hit's light goes much sooner than its blood, which stays at first and then dries.
		const float Blood = FMath::Min(1.0f, LowHealth.Blood * BloodAmount);
		const float HitBlood = FMath::Min(1.0f, FMath::SmoothStep(0.0f, 0.85f, HitFlare) * BloodAmount);
		const float HitLight = FMath::Square(HitFlare) * RedLightAmount;
		const bool bShowBlood = !Settings || Settings->GetShowBlood();
		MaterialInstance->SetVectorParameterValue(LowHealthPulseParameter, FLinearColor(LowHealth.Strength, Beat, HeartbeatThrob, ScreenEffects));
		MaterialInstance->SetVectorParameterValue(LowHealthBlurParameter, FLinearColor(EdgeBlur, DoubleVision, Reach, static_cast<float>(DriftClock)));
		MaterialInstance->SetVectorParameterValue(LowHealthWoundParameter, FLinearColor(Blood, LowHealth.RedLight * RedLightAmount, bShowBlood ? 1.0f : 0.0f, ShownInPlay));
		MaterialInstance->SetVectorParameterValue(LowHealthHitParameter, FLinearColor(static_cast<float>(HitSide.X), static_cast<float>(HitSide.Y), HitBlood, HitLight));
	}
}

bool UHadesConditionComponent::HasLowHealthLook() const
{
	// Settings left as they are by default change nothing, whatever their weight.
	static const FPostProcessSettings DefaultSettings;
	return !FPostProcessSettings::StaticStruct()->CompareScriptStruct(&LowHealthLook, &DefaultSettings, PPF_None);
}

APostProcessVolume* UHadesConditionComponent::SpawnVolume(float Priority) const
{
	UWorld* OwningWorld = GetWorld();
	if (!OwningWorld)
	{
		return nullptr;
	}

	// A volume rather than a component, as Unreal applies volumes whether or not their actor is hidden. Transient, so it's never saved.
	FActorSpawnParameters SpawnParameters;
	SpawnParameters.ObjectFlags |= RF_Transient;
	SpawnParameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	APostProcessVolume* Volume = OwningWorld->SpawnActor<APostProcessVolume>(SpawnParameters);
	if (!Volume)
	{
		return nullptr;
	}

	Volume->bUnbound = true;
	Volume->bEnabled = false;
	Volume->BlendWeight = 0.0f;
	Volume->Priority = Priority;
	return Volume;
}

APostProcessVolume* UHadesConditionComponent::FindOrSpawnLookVolume()
{
	if (APostProcessVolume* Existing = LookVolume.Get())
	{
		return Existing;
	}
	if (!HasLowHealthLook())
	{
		return nullptr;
	}

	APostProcessVolume* Volume = SpawnVolume(LookVolumePriority);
	if (!Volume)
	{
		return nullptr;
	}
	Volume->Settings = LowHealthLook;

	// The world orders volumes by Priority as each registers, which this did before it had its own, so it registers again with it.
	Volume->ReregisterAllComponents();

	LookVolume = Volume;
	return Volume;
}

APostProcessVolume* UHadesConditionComponent::FindOrSpawnMaterialVolume()
{
	if (APostProcessVolume* Existing = MaterialVolume.Get())
	{
		return Existing;
	}
	if (!LowHealthMaterial)
	{
		return nullptr;
	}

	APostProcessVolume* Volume = SpawnVolume(MaterialVolumePriority);
	if (!Volume)
	{
		return nullptr;
	}

	// The material does the blending, by its parameters, so the volume applies it fully.
	MaterialInstance = UMaterialInstanceDynamic::Create(LowHealthMaterial, this);
	auto& Blendable = Volume->Settings.WeightedBlendables.Array.AddDefaulted_GetRef();
	Blendable.Weight = 1.0f;
	Blendable.Object = MaterialInstance.Get();
	Volume->BlendWeight = 1.0f;

	// The world orders volumes by Priority as each registers, which this did before it had its own, so it registers again with it.
	Volume->ReregisterAllComponents();

	MaterialVolume = Volume;
	return Volume;
}

const UHadesPlayerSettings* UHadesConditionComponent::FindPlayerSettings() const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	const APlayerController* Player = Pawn ? Pawn->GetController<APlayerController>() : nullptr;
	return Player ? UHadesPlayerSettings::Get(Player->GetLocalPlayer()) : nullptr;
}
