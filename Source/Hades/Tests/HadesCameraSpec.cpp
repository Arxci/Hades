#include "Hades/Camera/HadesCameraModifier_AutoFocus.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "UObject/UnrealType.h"

#include "Hades/AbilitySystem/HadesAbilitySystemComponent.h"
#include "Hades/Character/HadesCharacterBase.h"

#include "ModularWeaponsTags.h"

BEGIN_DEFINE_SPEC(FHadesCameraSpec, "Hades.Camera", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FTestWorldWrapper> World;
	AHadesCharacterBase* Character = nullptr;
	UCameraModifier* AutoFocus = nullptr;

	/** What auto focus says about the view after this many seconds. As in the engine, nobody asks it once it's turned off. */
	FPostProcessSettings LookFor(float Seconds) const
	{
		constexpr float FrameTime = 1.0f / 60.0f;
		FMinimalViewInfo View;
		for (int32 Frame = 0; Frame < FMath::RoundToInt32(Seconds / FrameTime); ++Frame)
		{
			View = FMinimalViewInfo();
			if (!AutoFocus->IsDisabled())
			{
				AutoFocus->ModifyCamera(FrameTime, View);
			}
		}
		return View.PostProcessSettings;
	}
END_DEFINE_SPEC(FHadesCameraSpec)

void FHadesCameraSpec::Define()
{
	BeforeEach([this]()
	{
		World = MakeUnique<FTestWorldWrapper>();
		if (!TestTrue(TEXT("The test has a world"), World->CreateTestWorld(EWorldType::Game) && World->BeginPlayInTestWorld()))
		{
			return;
		}

		Character = World->GetTestWorld()->SpawnActor<AHadesCharacterBase>();
		APlayerController* Player = World->GetTestWorld()->SpawnActor<APlayerController>();
		Player->Possess(Character);
		Player->SetViewTarget(Character);

		AutoFocus = Player->PlayerCameraManager->AddNewCameraModifier(UHadesCameraModifier_AutoFocus::StaticClass());
		const FStructProperty* BlockedTags = FindFProperty<FStructProperty>(UHadesCameraModifier_AutoFocus::StaticClass(), TEXT("BlockedTags"));
		BlockedTags->ContainerPtrToValuePtr<FGameplayTagContainer>(AutoFocus)->AddTag(ModularWeaponsTags::Weapon_Action_Aim);
	});

	AfterEach([this]()
	{
		AutoFocus = nullptr;
		Character = nullptr;
		World->DestroyTestWorld(true);
		World->ForwardErrorMessages(this);
		World.Reset();
	});

	It("fades its blur out while a blocked tag is there, and keeps out the blur of a volume, too", [this]()
	{
		const FPostProcessSettings Before = LookFor(0.5f);
		TestTrue(TEXT("It sets a distance"), Before.bOverride_DepthOfFieldFocalDistance && Before.DepthOfFieldFocalDistance > 0.0f);
		TestEqual(TEXT("The aperture"), Before.DepthOfFieldFstop, 2.8f, 0.01f);

		Character->GetHadesAbilitySystemComponent()->AddLooseGameplayTag(ModularWeaponsTags::Weapon_Action_Aim);
		const FPostProcessSettings Fading = LookFor(0.15f);
		TestTrue(TEXT("It still sets a distance while it fades"), Fading.bOverride_DepthOfFieldFocalDistance && Fading.DepthOfFieldFocalDistance > 0.0f);
		TestTrue(TEXT("The aperture closes while it fades"), Fading.DepthOfFieldFstop > 5.0f && Fading.DepthOfFieldFstop < 20.0f);

		// 0 is how a view says that nothing is blurred. Without a word about it, a volume's distance would count.
		const FPostProcessSettings During = LookFor(0.5f);
		TestTrue(TEXT("It has a word about the distance"), During.bOverride_DepthOfFieldFocalDistance);
		TestEqual(TEXT("The distance"), During.DepthOfFieldFocalDistance, 0.0f);

		Character->GetHadesAbilitySystemComponent()->RemoveLooseGameplayTag(ModularWeaponsTags::Weapon_Action_Aim);
		const FPostProcessSettings After = LookFor(0.5f);
		TestTrue(TEXT("It sets a distance again"), After.bOverride_DepthOfFieldFocalDistance && After.DepthOfFieldFocalDistance > 0.0f);
		TestEqual(TEXT("The aperture again"), After.DepthOfFieldFstop, 2.8f, 0.01f);
	});

	It("leaves the view to the volumes once it's turned off", [this]()
	{
		LookFor(0.5f);
		AutoFocus->DisableModifier(false);
		TestFalse(TEXT("It has a word about the distance"), LookFor(0.5f).bOverride_DepthOfFieldFocalDistance);
	});
}

#endif
