#include "HadesConditionComponent.h"

#include "Engine/LocalPlayer.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "UObject/PropertyPortFlags.h"

#include "Hades/Hades.h"
#include "Hades/HadesGameplayTags.h"
#include "Hades/Camera/HadesCameraLibrary.h"
#include "Hades/Character/Hero/HadesHeroCharacter.h"
#include "Hades/Input/HadesInputConfig.h"
#include "Hades/Inventory/HadesHealing.h"
#include "Hades/Player/HadesPlayerSettings.h"
#include "Hades/UI/HUD/HadesConditionOverlayWidget.h"

#include "Data/InventoryItemDefinition.h"
#include "InputAction.h"
#include "InventorySubsystem.h"
#include "Messages/ModularMessageSubsystem.h"
#include "Messages/ModularMessageTypes.h"
#include "ModularUIGameplayTags.h"
#include "ModularUIPauseSubsystem.h"
#include "ModularVitalsComponent.h"
#include "ModularVitalsTags.h"
#include "Widgets/ModularDrivenImage.h"

#define LOCTEXT_NAMESPACE "HadesCondition"

namespace
{
	/** A frame never moves the condition on by more than this, such as after a hitch. */
	constexpr float MaxConditionDeltaTime = 0.1f;

	/** How quickly agitation and the low-health look follow a change of health, per second. */
	constexpr float AgitationEaseRate = 1.6f;
	constexpr float OverlayStrengthEaseRate = 2.2f;

	/** How long the condition panel's flare and the overlay's hit flare take to fade, in a straight line. */
	constexpr float FlareFadeTime = 0.45f;
	constexpr float HitFlareFadeTime = 0.75f;

	/** A hit starts the flares again only this long after they last started, so they never flash more than three times a second. */
	constexpr float MinSecondsBetweenFlares = 0.34f;

	/** Under the paused look's 1000, so a pausing menu's look draws over the low-health look. The blur goes on top of the look. */
	constexpr float LookVolumePriority = 900.0f;
	constexpr float BlurVolumePriority = 901.0f;

	/** Under the root layout, which goes on the screen at 1000, and under whatever else is put there at the usual 0. */
	constexpr int32 OverlayWidgetZOrder = -1;

	/** The blur material's parameters, as Shaders/ConditionBlur.ush documents them. */
	const FName BlurPulseParameter(TEXT("Pulse"));
	const FName BlurAmountsParameter(TEXT("Blur"));

	/** The heal prompt's message key, so a repeat replaces the one showing. */
	const FName HealPromptKey(TEXT("HealPrompt"));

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

	// Darkened edges, drained color, a color fringe and grain: starting points, to tune by eye at low health.
	LowHealthLook.bOverride_VignetteIntensity = true;
	LowHealthLook.VignetteIntensity = 0.8f;
	LowHealthLook.bOverride_ColorSaturation = true;
	LowHealthLook.ColorSaturation = FVector4(0.67, 0.67, 0.67, 1.0);
	LowHealthLook.bOverride_SceneFringeIntensity = true;
	LowHealthLook.SceneFringeIntensity = 1.5f;
	LowHealthLook.bOverride_FilmGrainIntensity = true;
	LowHealthLook.FilmGrainIntensity = 0.25f;

	HealPromptStatus = HadesGameplayTags::Status_Health_Critical;
	HealPromptFormat = LOCTEXT("HealPromptFormat", "Use {Item}");
	HealPromptChannel = ModularUIGameplayTags::UI_Message_Banner;
}

UHadesConditionComponent* UHadesConditionComponent::FindConditionComponent(const AActor* Actor)
{
	return Actor ? Actor->FindComponentByClass<UHadesConditionComponent>() : nullptr;
}

float UHadesConditionComponent::GetPanelBeat() const
{
	return HadesCondition::GetPanelBeat(Heart.Phase);
}

float UHadesConditionComponent::GetOverlayBeat() const
{
	return HadesCondition::GetOverlayBeat(Heart.Phase, BeatsPerMinute);
}

void UHadesConditionComponent::BeginPlay()
{
	Super::BeginPlay();

	// The Vitals Component may begin before or after this one, so health is read each frame rather than from a first event.
	if (UModularVitalsComponent* Vitals = UModularVitalsComponent::FindVitalsComponent(GetOwner()))
	{
		Vitals->OnVitalLost.AddUniqueDynamic(this, &ThisClass::HandleVitalLost);
		Vitals->OnVitalStatusChanged.AddUniqueDynamic(this, &ThisClass::HandleVitalStatusChanged);
		VitalsComponent = Vitals;
	}
	else
	{
		UE_LOG(LogHadesUI, Warning, TEXT("[Condition] %s has no Vitals Component, so the condition stays calm and the low-health look never shows."), *GetNameSafe(GetOwner()));
	}

	if (!HasLowHealthLook())
	{
		UE_LOG(LogHadesUI, Log, TEXT("[Condition] The low-health look will only show its HUD part until Low Health Look is set on the Condition Component of %s."), *GetNameSafe(GetOwner()));
	}
	if (!OverlayWidgetClass)
	{
		UE_LOG(LogHadesUI, Log, TEXT("[Condition] The low-health look has no HUD part until Overlay Widget Class is set on the Condition Component of %s."), *GetNameSafe(GetOwner()));
	}
	if (!BlurMaterial)
	{
		UE_LOG(LogHadesUI, Log, TEXT("[Condition] The low-health look has no edge blur or double vision until Blur Material is set on the Condition Component of %s."), *GetNameSafe(GetOwner()));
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
		Vitals->OnVitalStatusChanged.RemoveDynamic(this, &ThisClass::HandleVitalStatusChanged);
	}
	VitalsComponent.Reset();

	HideHealPrompt();

	if (APostProcessVolume* Look = LookVolume.Get())
	{
		Look->Destroy();
	}
	LookVolume.Reset();
	if (APostProcessVolume* Blur = BlurVolume.Get())
	{
		Blur->Destroy();
	}
	BlurVolume.Reset();
	BlurInstance = nullptr;

	if (OverlayWidget)
	{
		OverlayWidget->RemoveFromParent();
	}
	OverlayWidget = nullptr;

	Super::EndPlay(EndPlayReason);
}

bool UHadesConditionComponent::TickCondition(float DeltaTime)
{
	DeltaTime = FMath::Clamp(DeltaTime, 0.0f, MaxConditionDeltaTime);

	// Calm, and no look, while there's no health to read.
	const UModularVitalsComponent* Vitals = VitalsComponent.Get();
	const bool bHasHealth = Vitals && Vitals->HasVital(ModularVitalsTags::Vital_Health);
	const float Fraction = bHasHealth ? Vitals->GetFraction(ModularVitalsTags::Vital_Health) : 0.0f;
	const float TargetAgitation = bHasHealth ? FMath::Clamp(AgitationByHealth.GetRichCurveConst()->Eval(Fraction), 0.0f, 1.0f) : 0.0f;
	const float TargetStrength = bHasHealth ? HadesCondition::GetOverlayStrength(Fraction, OverlayStartsBelow, OverlayFullStrengthAt) : 0.0f;

	// The first frame with health shows it as it is, rather than easing there from calm.
	const bool bSnap = bHasHealth && !bConditionStarted;
	bConditionStarted |= bHasHealth;

	Agitation = bSnap ? TargetAgitation : ModularUI::EaseToward(Agitation, TargetAgitation, AgitationEaseRate, DeltaTime);
	BeatsPerMinute = FMath::Lerp(CalmBeatsPerMinute, AgitatedBeatsPerMinute, Agitation);

	const int32 Spikes = Heart.Advance(DeltaTime, BeatsPerMinute, Agitation * MessAtCritical, Random);
	for (int32 Index = 0; Index < Spikes; ++Index)
	{
		OnHeartbeat.Broadcast(BeatsPerMinute);
	}

	Flare = FMath::Max(0.0f, Flare - DeltaTime / FlareFadeTime);
	HitFlare = FMath::Max(0.0f, HitFlare - DeltaTime / HitFlareFadeTime);
	SecondsSinceFlare = FMath::Min(SecondsSinceFlare + DeltaTime, 1000.0f);
	OverlayStrength = bSnap ? TargetStrength : ModularUI::EaseToward(OverlayStrength, TargetStrength, OverlayStrengthEaseRate, DeltaTime);

	UpdateOverlayWidget();
	UpdateLook(DeltaTime);
	UpdateHealPrompt();
	return true;
}

void UHadesConditionComponent::HandleVitalLost(UModularVitalsComponent* Component, const FModularVitalChange& Change)
{
	if (Change.Vital != ModularVitalsTags::Vital_Health)
	{
		return;
	}

	// From whatever dealt the hit, such as a thrown bottle, else from whoever did. A hit from no one, or from the hero, comes from every side.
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
	}

	OnHit.Broadcast(Side, Change.OldValue - Change.NewValue);

	// Every hit while in Heal Prompt Status shows the prompt again.
	if (IsInHealPromptStatus())
	{
		bHealPromptWanted = true;
	}
}

void UHadesConditionComponent::HandleVitalStatusChanged(UModularVitalsComponent* Component, FGameplayTag Vital, FGameplayTag OldStatus, FGameplayTag NewStatus)
{
	if (Vital == ModularVitalsTags::Vital_Health && HealPromptStatus.IsValid() && NewStatus == HealPromptStatus)
	{
		bHealPromptWanted = true;
	}
}

bool UHadesConditionComponent::IsGamePaused() const
{
	const UModularUIPauseSubsystem* Pause = UModularUIPauseSubsystem::Get(this);
	const UWorld* World = GetWorld();
	return (Pause && Pause->IsPauseRequested()) || (World && World->IsPaused());
}

void UHadesConditionComponent::UpdateOverlayWidget()
{
	// On the screen rather than in the HUD layout, which may be kept to one shape, so the look reaches the edges of a screen of any shape.
	const APawn* Pawn = Cast<APawn>(GetOwner());
	APlayerController* Player = Pawn && Pawn->IsLocallyControlled() ? Pawn->GetController<APlayerController>() : nullptr;
	if (OverlayWidget && OverlayWidget->GetOwningPlayer() != Player)
	{
		OverlayWidget->RemoveFromParent();
		OverlayWidget = nullptr;
	}
	if (!OverlayWidget && Player && OverlayWidgetClass)
	{
		OverlayWidget = CreateWidget<UHadesConditionOverlayWidget>(Player, OverlayWidgetClass);
		if (OverlayWidget)
		{
			OverlayWidget->AddToPlayerScreen(OverlayWidgetZOrder);
		}
	}
}

void UHadesConditionComponent::UpdateLook(float DeltaTime)
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (!Pawn || !Pawn->IsLocallyControlled())
	{
		for (const TWeakObjectPtr<APostProcessVolume>& Volume : { LookVolume, BlurVolume })
		{
			if (APostProcessVolume* Existing = Volume.Get())
			{
				Existing->bEnabled = false;
			}
		}
		return;
	}

	// Paused, the HUD is hidden and the beat holds still, so the picture behind a menu doesn't throb.
	const bool bPaused = IsGamePaused();
	const float Beat = bPaused ? 0.0f : GetOverlayBeat();
	const UHadesPlayerSettings* Settings = FindPlayerSettings();
	const float ScreenEffects = Settings ? Settings->GetScreenEffects() : 1.0f;

	const float LookWeight = HadesCondition::GetLookWeight(OverlayStrength, Beat, HeartbeatThrob, ScreenEffects);
	APostProcessVolume* Look = LookWeight > 0.0f ? FindOrSpawnLookVolume() : LookVolume.Get();
	if (Look)
	{
		Look->BlendWeight = LookWeight;
		Look->bEnabled = LookWeight > 0.0f;
	}

	if (!bPaused)
	{
		BlurClock += DeltaTime;
	}
	const bool bBlurShows = BlurMaterial && OverlayStrength > 0.0f && ScreenEffects > 0.0f && (EdgeBlur > 0.0f || DoubleVision > 0.0f);
	APostProcessVolume* Blur = bBlurShows ? FindOrSpawnBlurVolume() : BlurVolume.Get();
	if (Blur)
	{
		Blur->bEnabled = bBlurShows;
	}
	if (bBlurShows && BlurInstance)
	{
		BlurInstance->SetVectorParameterValue(BlurPulseParameter, FLinearColor(OverlayStrength, Beat, HeartbeatThrob, ScreenEffects));
		BlurInstance->SetVectorParameterValue(BlurAmountsParameter, FLinearColor(EdgeBlur, DoubleVision, Reach, static_cast<float>(BlurClock)));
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

APostProcessVolume* UHadesConditionComponent::FindOrSpawnBlurVolume()
{
	if (APostProcessVolume* Existing = BlurVolume.Get())
	{
		return Existing;
	}
	if (!BlurMaterial)
	{
		return nullptr;
	}

	APostProcessVolume* Volume = SpawnVolume(BlurVolumePriority);
	if (!Volume)
	{
		return nullptr;
	}

	// The material does the blending, by Strength, so the volume applies it fully.
	BlurInstance = UMaterialInstanceDynamic::Create(BlurMaterial, this);
	auto& Blendable = Volume->Settings.WeightedBlendables.Array.AddDefaulted_GetRef();
	Blendable.Weight = 1.0f;
	Blendable.Object = BlurInstance.Get();
	Volume->BlendWeight = 1.0f;

	// The world orders volumes by Priority as each registers, which this did before it had its own, so it registers again with it.
	Volume->ReregisterAllComponents();

	BlurVolume = Volume;
	return Volume;
}

const UHadesPlayerSettings* UHadesConditionComponent::FindPlayerSettings() const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	const APlayerController* Player = Pawn ? Pawn->GetController<APlayerController>() : nullptr;
	return Player ? UHadesPlayerSettings::Get(Player->GetLocalPlayer()) : nullptr;
}

bool UHadesConditionComponent::IsInHealPromptStatus() const
{
	const UModularVitalsComponent* Vitals = VitalsComponent.Get();
	return Vitals && HealPromptStatus.IsValid() && Vitals->GetStatus(ModularVitalsTags::Vital_Health) == HealPromptStatus
		&& !Vitals->IsEmpty(ModularVitalsTags::Vital_Health);
}

void UHadesConditionComponent::UpdateHealPrompt()
{
	// Hints are a teaching aid the player can turn off; without a local player there's no one to teach.
	const UHadesPlayerSettings* Settings = FindPlayerSettings();
	const bool bMayShow = Settings && Settings->GetShowHints() && IsInHealPromptStatus();

	if (HealPromptMessages.IsValid() && !bMayShow)
	{
		HideHealPrompt();
	}
	if (bHealPromptWanted)
	{
		bHealPromptWanted = false;
		if (bMayShow)
		{
			ShowHealPrompt();
		}
	}
}

void UHadesConditionComponent::ShowHealPrompt()
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	const APlayerController* Player = Pawn ? Pawn->GetController<APlayerController>() : nullptr;
	UModularMessageSubsystem* Messages = UModularMessageSubsystem::GetForPlayer(Player);
	if (!Messages)
	{
		return;
	}

	// Only when quick heal would use something now, so the prompt never offers what the key can't do.
	const FHadesHealingItems Healing = FHadesHealingItems::Find(Pawn);
	const UInventorySubsystem* InventorySubsystem = UInventorySubsystem::Get(this);
	const UInventoryItemDefinition* Definition = InventorySubsystem && Healing.Choice.IsSet() ? InventorySubsystem->GetItemDefinition(Healing.Choice) : nullptr;
	if (!Definition)
	{
		return;
	}

	// The key the player has bound to quick heal, as the hero's Input Config maps it.
	const AHadesHeroCharacter* Hero = Cast<AHadesHeroCharacter>(Pawn);
	const UHadesInputConfig* InputConfig = Hero ? Hero->GetInputConfig() : nullptr;
	const UInputAction* QuickHealAction = InputConfig ? InputConfig->FindInputActionForTag(HadesGameplayTags::Input_QuickHeal, false) : nullptr;
	if (!QuickHealAction)
	{
		if (!bWarnedNoQuickHealAction)
		{
			bWarnedNoQuickHealAction = true;
			UE_LOG(LogHadesUI, Warning, TEXT("[Condition] The heal prompt can't show: the Input Config of %s has no input action for Input.QuickHeal. Add a row with Input.QuickHeal and IA_QuickHeal to it."), *GetNameSafe(GetOwner()));
		}
		return;
	}

	FModularMessage Prompt;
	Prompt.Channel = HealPromptChannel;
	Prompt.Key = HealPromptKey;
	Prompt.InputAction = QuickHealAction;
	Prompt.Body = FText::FormatNamed(HealPromptFormat, TEXT("Item"), Definition->DisplayName);
	Prompt.Duration = HealPromptDuration;
	Messages->ShowMessage(Prompt);
	HealPromptMessages = Messages;
}

void UHadesConditionComponent::HideHealPrompt()
{
	UModularMessageSubsystem* Messages = HealPromptMessages.Get();
	HealPromptMessages.Reset();
	if (Messages)
	{
		Messages->HideMessage(HealPromptChannel, HealPromptKey);
	}
}

#undef LOCTEXT_NAMESPACE
