#include "Hades/Condition/HadesConditionComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Containers/Ticker.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/TargetPoint.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/WorldSettings.h"
#include "MaterialDomain.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"
#include "Sound/SoundWave.h"
#include "UObject/UnrealType.h"

#include "Hades/Character/HadesCharacterBase.h"
#include "Hades/HadesGameplayTags.h"
#include "Hades/Player/HadesHintComponent.h"
#include "Hades/Tests/HadesTestPlayer.h"
#include "Hades/Tests/HadesTestTypes.h"

#include "AbilitySystemComponent.h"
#include "Hints/ModularHint.h"
#include "InputAction.h"
#include "ModularUISettings.h"
#include "ModularVitalDefinition.h"
#include "ModularVitalsComponent.h"
#include "ModularVitalsTags.h"

BEGIN_DEFINE_SPEC(FHadesConditionComponentSpec, "Hades.Condition.Look", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TUniquePtr<THadesTestPlayer<APlayerController>> Player;
	AHadesCharacterBase* Hero = nullptr;
	UHadesTestConditionComponent* Condition = nullptr;

	/** Gives the player a hero with this much health of 100, who looks along X. It's Wounded below 60 and Critical below 30. */
	void AddHero(float Health);
	void SetHealth(float Health) { Hero->GetVitalsComponent()->SetValue(ModularVitalsTags::Vital_Health, Health); }

	/** Something at a place near the hero hits them, this hard. */
	void Hit(const FVector& Place = FVector(300.0, 0.0, 0.0), float Loss = 1.0f);

	/** Lets real time pass, as it does while the game is paused, too. */
	static void Pass(float Seconds);
	void SetPaused(bool bPaused);

	/** One of the two volumes that draw the look: the one with Low Health Material, or the one with Low Health Look. Null while it's off. */
	const APostProcessVolume* FindVolume(bool bWithMaterial) const;

	/** What the material was given last. */
	FLinearColor GetParameter(FName Name) const;

	/** How loud the player heard the sound with this name, HeartbeatSound or HitSound, each time so far. */
	TArray<float> GetHeard(const TCHAR* SoundName) const;
END_DEFINE_SPEC(FHadesConditionComponentSpec)

void FHadesConditionComponentSpec::AddHero(float Health)
{
	Hero = Player->GetWorld().SpawnActorDeferred<AHadesCharacterBase>(AHadesCharacterBase::StaticClass(), FTransform::Identity);
	UModularVitalDefinition* Definition = NewObject<UModularVitalDefinition>(Hero);
	Definition->Vital = ModularVitalsTags::Vital_Health;
	Definition->StartFraction = Health / 100.0f;
	const auto AddStatus = [Definition](const FGameplayTag& Tag, float MinFraction)
	{
		FModularVitalStatus& Status = Definition->Statuses.AddDefaulted_GetRef();
		Status.Tag = Tag;
		Status.MinFraction = MinFraction;
	};
	AddStatus(HadesGameplayTags::Status_Health_Stable, 0.6f);
	AddStatus(HadesGameplayTags::Status_Health_Wounded, 0.3f);
	AddStatus(HadesGameplayTags::Status_Health_Critical, 0.0f);
	FindFProperty<FArrayProperty>(UModularVitalsComponent::StaticClass(), TEXT("Vitals"))
		->ContainerPtrToValuePtr<TArray<TObjectPtr<UModularVitalDefinition>>>(Hero->GetVitalsComponent())->Add(Definition);

	Condition = NewObject<UHadesTestConditionComponent>(Hero);
	const auto Set = [this](const TCHAR* Name, UObject* Value)
	{
		FindFProperty<FObjectProperty>(UHadesConditionComponent::StaticClass(), Name)->SetObjectPropertyValue_InContainer(Condition, Value);
	};
	Set(TEXT("LowHealthMaterial"), UMaterial::GetDefaultMaterial(MD_Surface));
	Set(TEXT("HeartbeatSound"), NewObject<USoundWave>(Condition));
	Set(TEXT("HitSound"), NewObject<USoundWave>(Condition));
	Hero->FinishSpawning(FTransform::Identity);
	Condition->RegisterComponent();
	Player->Controller->Possess(Hero);
	Pass(0.02f);
}

void FHadesConditionComponentSpec::Hit(const FVector& Place, float Loss)
{
	Hero->GetVitalsComponent()->ApplyLoss(ModularVitalsTags::Vital_Health, Loss, /*Instigator*/ nullptr, Player->GetWorld().SpawnActor<ATargetPoint>(Place, FRotator::ZeroRotator));
}

void FHadesConditionComponentSpec::Pass(float Seconds)
{
	for (int32 Left = FMath::RoundToInt32(Seconds * 50.0f); Left > 0; --Left)
	{
		FTSTicker::GetCoreTicker().Tick(0.02f);
	}
}

void FHadesConditionComponentSpec::SetPaused(bool bPaused)
{
	Player->GetWorld().GetWorldSettings()->SetPauserPlayerState(bPaused ? Player->GetWorld().SpawnActor<APlayerState>() : nullptr);
}

const APostProcessVolume* FHadesConditionComponentSpec::FindVolume(bool bWithMaterial) const
{
	for (const APostProcessVolume* Volume : TActorRange<APostProcessVolume>(&Player->GetWorld()))
	{
		if (Volume->bEnabled && Volume->Settings.WeightedBlendables.Array.IsEmpty() != bWithMaterial)
		{
			return Volume;
		}
	}
	return nullptr;
}

FLinearColor FHadesConditionComponentSpec::GetParameter(FName Name) const
{
	const UMaterialInstanceDynamic* Material = Cast<UMaterialInstanceDynamic>(
		FindFProperty<FObjectProperty>(UHadesConditionComponent::StaticClass(), TEXT("MaterialInstance"))->GetObjectPropertyValue_InContainer(Condition));
	const FVectorParameterValue* Found = Material ? Material->VectorParameterValues.FindByPredicate([Name](const FVectorParameterValue& Value) { return Value.ParameterInfo.Name == Name; }) : nullptr;
	return Found ? Found->ParameterValue : FLinearColor(ForceInitToZero);
}

TArray<float> FHadesConditionComponentSpec::GetHeard(const TCHAR* SoundName) const
{
	const UObject* Sound = FindFProperty<FObjectProperty>(UHadesConditionComponent::StaticClass(), SoundName)->GetObjectPropertyValue_InContainer(Condition);
	TArray<float> Volumes;
	for (const UHadesTestConditionComponent::FPlayed& Played : Condition->Played)
	{
		if (Played.Sound == Sound)
		{
			Volumes.Add(Played.Volume);
		}
	}
	return Volumes;
}

void FHadesConditionComponentSpec::Define()
{
	BeforeEach([this]()
	{
		Player = MakeUnique<THadesTestPlayer<APlayerController>>(*this);
	});

	AfterEach([this]()
	{
		Player.Reset();
	});

	It("draws nothing for a player who's fine, and nothing again once they've healed", [this]()
	{
		AddHero(100.0f);
		Pass(1.0f);
		TestNull(TEXT("The volume with the material"), FindVolume(true));
		TestNull(TEXT("The volume with the look"), FindVolume(false));

		SetHealth(20.0f);
		Pass(1.0f);
		TestNotNull(TEXT("The volume with the material at critical health"), FindVolume(true));
		TestNotNull(TEXT("The volume with the look at critical health"), FindVolume(false));

		SetHealth(100.0f);
		Pass(8.0f);
		TestNull(TEXT("The volume with the material once healed"), FindVolume(true));
		TestNull(TEXT("The volume with the look once healed"), FindVolume(false));
	});

	It("keeps some blood and a little gray on the screen while the player is wounded", [this]()
	{
		AddHero(45.0f);
		Pass(10.0f);
		const FLinearColor Wound = GetParameter(TEXT("Wound"));
		TestEqual(TEXT("The blood"), Wound.R, 0.62f, 0.001f);
		TestEqual(TEXT("The red light"), Wound.G, 0.0f);
		TestEqual(TEXT("The gray"), GetParameter(TEXT("Pulse")).R, 0.275f, 0.001f);
	});

	It("rushes as health falls to critical, and settles", [this]()
	{
		AddHero(45.0f);
		SetHealth(25.0f);
		Pass(1.0f);
		TestTrue(TEXT("The red light is strong after a second"), GetParameter(TEXT("Wound")).G > 0.85f);
		TestTrue(TEXT("The gray is strong after a second"), GetParameter(TEXT("Pulse")).R > 0.95f);

		Pass(8.0f);
		TestEqual(TEXT("The red light after that"), GetParameter(TEXT("Wound")).G, 0.3f, 0.01f);
		TestEqual(TEXT("The gray after that"), GetParameter(TEXT("Pulse")).R, 0.62f, 0.01f);

		Hit(FVector(300.0, 0.0, 0.0));
		Pass(1.0f);
		TestTrue(TEXT("The red light is strong again after a hit"), GetParameter(TEXT("Wound")).G > 0.85f);
	});

	It("doesn't rush for a player who's critical from the start", [this]()
	{
		AddHero(25.0f);
		TestEqual(TEXT("The red light at once"), GetParameter(TEXT("Wound")).G, 0.3f, 0.001f);
		Pass(1.0f);
		TestEqual(TEXT("The red light after a second"), GetParameter(TEXT("Wound")).G, 0.3f, 0.001f);
		TestEqual(TEXT("Beats to hear"), GetHeard(TEXT("HeartbeatSound")).Num(), 0);
	});

	It("shows a hit at the edge it came from, whatever the health, and lets it go", [this]()
	{
		AddHero(100.0f);
		Hit(FVector(0.0, -300.0, 0.0));
		Pass(0.1f);
		FLinearColor Shown = GetParameter(TEXT("Hit"));
		TestEqual(TEXT("A hit from the left, across"), Shown.R, -1.0f, 0.01f);
		TestEqual(TEXT("A hit from the left, up and down"), Shown.G, 0.0f, 0.01f);
		TestTrue(TEXT("Its blood is fresh"), Shown.B > 0.9f);
		TestTrue(TEXT("Its light goes sooner"), Shown.A > 0.5f && Shown.A < Shown.B);

		Pass(1.0f);
		TestNull(TEXT("The volume with the material a second later"), FindVolume(true));

		Hit(FVector(300.0, 0.0, 0.0));
		Pass(0.1f);
		Shown = GetParameter(TEXT("Hit"));
		TestEqual(TEXT("A hit from ahead, across"), Shown.R, 0.0f, 0.01f);
		TestEqual(TEXT("A hit from ahead, up and down"), Shown.G, 1.0f, 0.01f);
	});

	It("follows the player's Screen Effects and Blood", [this]()
	{
		AddHero(25.0f);
		TestEqual(TEXT("The effects at first"), GetParameter(TEXT("Pulse")).A, 1.0f);
		TestEqual(TEXT("Blood at first"), GetParameter(TEXT("Wound")).B, 1.0f);

		Player->Settings->SetScreenEffects(0.5f);
		Player->Settings->SetShowBlood(false);
		Pass(0.02f);
		TestEqual(TEXT("Half the effects"), GetParameter(TEXT("Pulse")).A, 0.5f);
		TestEqual(TEXT("No blood"), GetParameter(TEXT("Wound")).B, 0.0f);
		const APostProcessVolume* Look = FindVolume(false);
		TestEqual(TEXT("The gray with half the effects"), Look ? Look->BlendWeight : 0.0f, 0.31f, 0.001f);

		Player->Settings->SetScreenEffects(0.0f);
		Pass(0.02f);
		TestNull(TEXT("The volume with the look without effects"), FindVolume(false));
		TestNotNull(TEXT("The volume with the material, which leaves a trace"), FindVolume(true));
	});

	It("hides the blood while the game is paused, and holds still", [this]()
	{
		AddHero(25.0f);
		Pass(1.0f);
		TestEqual(TEXT("It shows in play"), GetParameter(TEXT("Wound")).A, 1.0f);
		const float ClockBefore = GetParameter(TEXT("Blur")).A;

		SetPaused(true);
		Pass(1.0f);
		TestEqual(TEXT("It shows while paused"), GetParameter(TEXT("Wound")).A, 0.0f);
		TestEqual(TEXT("Its beat while paused"), GetParameter(TEXT("Pulse")).G, 0.0f);
		TestEqual(TEXT("Its clock while paused"), GetParameter(TEXT("Blur")).A, ClockBefore);
		TestEqual(TEXT("The gray stays"), GetParameter(TEXT("Pulse")).R, 0.62f, 0.05f);

		SetPaused(false);
		Pass(1.0f);
		TestEqual(TEXT("It shows once play goes on"), GetParameter(TEXT("Wound")).A, 1.0f);
	});

	It("draws and plays nothing for a hero nobody plays", [this]()
	{
		AddHero(45.0f);
		TestNotNull(TEXT("The volume with the material while the player plays them"), FindVolume(true));
		Player->Controller->UnPossess();
		SetHealth(25.0f);
		Hit();
		Pass(5.0f);
		TestNull(TEXT("The volume with the material after that"), FindVolume(true));
		TestNull(TEXT("The volume with the look after that"), FindVolume(false));
		TestEqual(TEXT("Sounds after that"), Condition->Played.Num(), 0);
	});

	It("forgets a hit that nobody saw", [this]()
	{
		AddHero(100.0f);
		Hit();
		Player->Controller->UnPossess();
		Pass(2.0f);
		Player->Controller->Possess(Hero);
		Pass(0.02f);
		TestNull(TEXT("The volume with the material once someone plays the hero again"), FindVolume(true));
	});

	It("draws the material over the look, and the look of a pausing menu over both", [this]()
	{
		AddHero(25.0f);
		const APostProcessVolume* Material = FindVolume(true);
		const APostProcessVolume* Look = FindVolume(false);
		if (TestNotNull(TEXT("The volume with the material"), Material) && TestNotNull(TEXT("The volume with the look"), Look))
		{
			TestTrue(TEXT("The material is over the look"), Material->Priority > Look->Priority);
			TestTrue(TEXT("Paused Look is over both"), GetDefault<UModularUISettings>()->PausedLookPriority > Material->Priority);
		}
	});

	It("never flashes more than three times a second, however often the hero is hit", [this]()
	{
		AddHero(100.0f);
		TArray<int32> Flashes;
		float LightBefore = 0.0f;
		for (int32 Frame = 0; Frame < 200; ++Frame)
		{
			Hit(FVector(300.0, 0.0, 0.0), 0.1f);
			Pass(0.02f);
			const float Light = GetParameter(TEXT("Hit")).A;
			if (Light > LightBefore)
			{
				Flashes.Add(Frame);
			}
			LightBefore = Light;
		}
		TestTrue(TEXT("It flashes all the time"), Flashes.Num() >= 10);
		for (int32 Index = 3; Index < Flashes.Num(); ++Index)
		{
			TestTrue(FString::Printf(TEXT("Flash %d comes over a second, 50 frames, after the third one before it"), Index + 1), Flashes[Index] - Flashes[Index - 3] > 50);
		}
	});

	It("lets the player hear the heart as health falls to critical and at a hit there: a few beats, each softer, and then none", [this]()
	{
		AddHero(45.0f);
		Pass(5.0f);
		TestEqual(TEXT("Beats while wounded"), GetHeard(TEXT("HeartbeatSound")).Num(), 0);

		SetHealth(25.0f);
		Pass(10.0f);
		const TArray<float> Beats = GetHeard(TEXT("HeartbeatSound"));
		TestEqual(TEXT("Beats as health falls to critical"), Beats.Num(), 6);
		for (int32 Index = 1; Index < Beats.Num(); ++Index)
		{
			TestTrue(FString::Printf(TEXT("Beat %d is softer than the one before it"), Index + 1), Beats[Index] < Beats[Index - 1]);
		}

		Hit();
		Pass(10.0f);
		TestEqual(TEXT("Beats once hit there, too"), GetHeard(TEXT("HeartbeatSound")).Num(), 9);
	});

	It("stops the heart's sound as the player heals, and keeps it while the game is paused", [this]()
	{
		AddHero(45.0f);
		SetPaused(true);
		SetHealth(25.0f);
		Pass(5.0f);
		TestEqual(TEXT("Beats while paused"), GetHeard(TEXT("HeartbeatSound")).Num(), 0);

		SetPaused(false);
		Pass(1.5f);
		const int32 Heard = GetHeard(TEXT("HeartbeatSound")).Num();
		TestTrue(TEXT("Some of the beats once play goes on"), Heard > 0 && Heard < 6);
		SetHealth(100.0f);
		Pass(5.0f);
		TestEqual(TEXT("Beats once healed"), GetHeard(TEXT("HeartbeatSound")).Num(), Heard);
	});

	It("lets the player hear a hit, and several at once as one", [this]()
	{
		AddHero(100.0f);
		Hit();
		Hit();
		Pass(0.1f);
		Hit();
		TestEqual(TEXT("Three hits in a tenth of a second"), GetHeard(TEXT("HitSound")).Num(), 1);
		Pass(0.5f);
		Hit();
		TestEqual(TEXT("One more after half a second"), GetHeard(TEXT("HitSound")).Num(), 2);
	});

	It("shows the heal hint again at a hit", [this]()
	{
		AddHero(45.0f);
		Hero->GetAbilitySystemComponent()->AddLooseGameplayTag(HadesGameplayTags::Hint_CanHeal);
		UHadesHintComponent* Hints = NewObject<UHadesHintComponent>(Player->Controller);
		UModularHint* Heal = NewObject<UModularHint>(Hints);
		Heal->Keys.AddDefaulted_GetRef().InputAction = NewObject<UInputAction>(Heal);
		Heal->ShowWhile.MustHaveTags.AddTag(HadesGameplayTags::Hint_CanHeal);
		const auto Find = [](const TCHAR* Name) { return FindFProperty<FProperty>(UModularHintComponent::StaticClass(), Name); };
		Find(TEXT("Hints"))->ContainerPtrToValuePtr<TArray<TObjectPtr<const UModularHint>>>(Hints)->Add(Heal);
		Hints->RegisterComponent();

		// A second passes at a time, in which whatever showed goes, without the player using its key.
		FModularHintSchedule& Schedule = *Find(TEXT("Schedule"))->ContainerPtrToValuePtr<FModularHintSchedule>(Hints);
		FModularHintSchedule::FNow Now;
		Now.Tags.AddTag(HadesGameplayTags::Hint_CanHeal);
		Now.DeltaTime = 1.0f;
		const auto ShowsNext = [&Schedule, &Now, Heal]()
		{
			Now.Time += Now.DeltaTime;
			Schedule.Update(Now, [](const UInputAction*) { return -1.0f; }, [](const UModularHint&) { return FModularHintSchedule::ECanShow::Yes; });
			return Schedule.GetShown() == Heal;
		};
		TestTrue(TEXT("It shows as its moment comes"), ShowsNext());
		TestFalse(TEXT("It goes"), ShowsNext());
		TestFalse(TEXT("It stays away"), ShowsNext());
		Hit();
		TestTrue(TEXT("It's back after a hit"), ShowsNext());
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
