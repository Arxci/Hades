#include "Hades/Player/HadesPlayerSettings.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Containers/Ticker.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UnrealType.h"

#include "Hades/HadesGameplayTags.h"
#include "Hades/Player/HadesPlayerSettingsSubsystem.h"

namespace
{
	/** A save of these tests alone, so they never touch the settings of whoever runs them. */
	const FString PlayerSettingsTestSlot = TEXT("HadesPlayerSettingsTest");
}

BEGIN_DEFINE_SPEC(FHadesPlayerSettingsSpec, "Hades.PlayerSettings", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	/** Sets one setting to something the game doesn't start with. */
	struct FSettingChange
	{
		FString Name;
		TFunction<void(UHadesPlayerSettings&)> Make;
	};

	TArray<FSettingChange> SettingChanges;
	TStrongObjectPtr<UHadesPlayerSettings> Settings;
	TStrongObjectPtr<ULocalPlayer> Player;

	/** How often On Changed fired. */
	int32 TimesTold = 0;

	void ChangeEverything(UHadesPlayerSettings& Changed) const
	{
		for (const FSettingChange& Change : SettingChanges)
		{
			Change.Make(Changed);
		}
	}

	/** Every setting in words, in one line. */
	static FString ToWords(const UHadesPlayerSettings& Written)
	{
		FString Words;
		for (TFieldIterator<FProperty> Setting(UHadesPlayerSettings::StaticClass(), EFieldIterationFlags::None); Setting; ++Setting)
		{
			FString Value;
			Setting->ExportTextItem_InContainer(Value, &Written, nullptr, nullptr, PPF_None);
			Words += FString::Printf(TEXT("%s: %s. "), *Setting->GetName(), *Value);
		}
		return Words;
	}

	/** Loads the settings as the game does when it starts. */
	UHadesPlayerSettings& StartGame() const
	{
		return *CastChecked<UHadesPlayerSettings>(ULocalPlayerSaveGame::LoadOrCreateSaveGameForLocalPlayer(UHadesPlayerSettings::StaticClass(), Player.Get(), PlayerSettingsTestSlot));
	}

	bool HasSave() const
	{
		return UGameplayStatics::DoesSaveGameExist(PlayerSettingsTestSlot, Player->GetPlatformUserIndex());
	}
END_DEFINE_SPEC(FHadesPlayerSettingsSpec)

void FHadesPlayerSettingsSpec::Define()
{
	SettingChanges = {
		{ TEXT("Crouch"), [](UHadesPlayerSettings& Changed) { Changed.SetInputToggleEnabled(HadesGameplayTags::Input_Crouch, false); } },
		{ TEXT("Aim"), [](UHadesPlayerSettings& Changed) { Changed.SetInputToggleEnabled(HadesGameplayTags::Input_Aim, true); } },
		{ TEXT("Text Size"), [](UHadesPlayerSettings& Changed) { Changed.SetTextSize(1.25f); } },
		{ TEXT("Ammo Counter"), [](UHadesPlayerSettings& Changed) { Changed.SetAmmoCounter(EHadesHUDVisibility::Always); } },
		{ TEXT("Quick Slots"), [](UHadesPlayerSettings& Changed) { Changed.SetQuickSlots(EHadesHUDVisibility::Off); } },
		{ TEXT("Hints"), [](UHadesPlayerSettings& Changed) { Changed.SetShowHints(false); } },
		{ TEXT("Message Time"), [](UHadesPlayerSettings& Changed) { Changed.SetMessageTime(3.0f); } },
		{ TEXT("Blood"), [](UHadesPlayerSettings& Changed) { Changed.SetShowBlood(false); } },
		{ TEXT("Screen Effects"), [](UHadesPlayerSettings& Changed) { Changed.SetScreenEffects(0.25f); } },
		{ TEXT("Camera Shake"), [](UHadesPlayerSettings& Changed) { Changed.SetCameraShake(0.5f); } },
		{ TEXT("Crosshair"), [](UHadesPlayerSettings& Changed) { Changed.SetCrosshair(EHadesCrosshair::Off); } },
		{ TEXT("Center Dot"), [](UHadesPlayerSettings& Changed) { Changed.SetCenterDot(EHadesCenterDot::Always); } },
		{ TEXT("Crosshair Color"), [](UHadesPlayerSettings& Changed) { Changed.SetCrosshairColor(EHadesCrosshairColor::Cyan); } },
		{ TEXT("Crosshair Size"), [](UHadesPlayerSettings& Changed) { Changed.SetCrosshairSize(1.75f); } }
	};

	BeforeEach([this]()
	{
		Settings.Reset(NewObject<UHadesPlayerSettings>());
		TimesTold = 0;
		Settings->OnChanged.AddLambda([this]() { ++TimesTold; });
	});

	AfterEach([this]()
	{
		Settings.Reset();
	});

	It("starts with a crosshair and its dot while aiming, a HUD that comes when used, blood, and a crouch that toggles", [this]()
	{
		TestTrue(TEXT("Crosshair"), Settings->GetCrosshair() == EHadesCrosshair::WhileAiming);
		TestTrue(TEXT("Center Dot"), Settings->GetCenterDot() == EHadesCenterDot::WhileAiming);
		TestTrue(TEXT("Crosshair Color"), Settings->GetCrosshairColor() == EHadesCrosshairColor::White);
		TestEqual(TEXT("Crosshair Size"), Settings->GetCrosshairSize(), 1.0f);
		TestEqual(TEXT("Text Size"), Settings->GetTextSize(), 1.0f);
		TestTrue(TEXT("Ammo Counter"), Settings->GetAmmoCounter() == EHadesHUDVisibility::WhenUsed);
		TestTrue(TEXT("Quick Slots"), Settings->GetQuickSlots() == EHadesHUDVisibility::WhenUsed);
		TestTrue(TEXT("Hints"), Settings->GetShowHints());
		TestEqual(TEXT("Message Time"), Settings->GetMessageTime(), 1.0f);
		TestTrue(TEXT("Blood"), Settings->GetShowBlood());
		TestEqual(TEXT("Screen Effects"), Settings->GetScreenEffects(), 1.0f);
		TestEqual(TEXT("Camera Shake"), Settings->GetCameraShake(), 1.0f);
		TestTrue(TEXT("Crouch toggles"), Settings->IsInputToggleEnabled(HadesGameplayTags::Input_Crouch));
		TestFalse(TEXT("Aim toggles"), Settings->IsInputToggleEnabled(HadesGameplayTags::Input_Aim));
		TestFalse(TEXT("Run toggles"), Settings->IsInputToggleEnabled(HadesGameplayTags::Input_Run));
	});

	It("tells of each change once, and not when a setting is set to what it is already", [this]()
	{
		for (const FSettingChange& Change : SettingChanges)
		{
			TimesTold = 0;
			Change.Make(*Settings);
			TestEqual(FString::Printf(TEXT("Times told of a change of %s"), *Change.Name), TimesTold, 1);

			Change.Make(*Settings);
			TestEqual(FString::Printf(TEXT("Times told after %s is set to the same again"), *Change.Name), TimesTold, 1);
		}
	});

	It("has the change by the time it tells of it", [this]()
	{
		float SizeWhenTold = 0.0f;
		Settings->OnChanged.AddLambda([this, &SizeWhenTold]() { SizeWhenTold = Settings->GetCrosshairSize(); });
		Settings->SetCrosshairSize(1.5f);
		TestEqual(TEXT("The size when told"), SizeWhenTold, 1.5f);
	});

	It("keeps numbers where they make sense", [this]()
	{
		Settings->SetCrosshairSize(0.5f);
		TestEqual(TEXT("The smallest crosshair"), Settings->GetCrosshairSize(), 1.0f);
		Settings->SetCrosshairSize(3.0f);
		TestEqual(TEXT("The largest crosshair"), Settings->GetCrosshairSize(), 2.0f);
		Settings->SetTextSize(0.5f);
		TestEqual(TEXT("The smallest text"), Settings->GetTextSize(), 1.0f);
		Settings->SetTextSize(3.0f);
		TestEqual(TEXT("The largest text"), Settings->GetTextSize(), 2.0f);
		Settings->SetMessageTime(0.5f);
		TestEqual(TEXT("The shortest message time"), Settings->GetMessageTime(), 1.0f);
		Settings->SetMessageTime(20.0f);
		TestEqual(TEXT("The longest message time"), Settings->GetMessageTime(), 10.0f);
		Settings->SetScreenEffects(-1.0f);
		TestEqual(TEXT("The weakest effects"), Settings->GetScreenEffects(), 0.0f);
		Settings->SetCameraShake(2.0f);
		TestEqual(TEXT("The strongest shake"), Settings->GetCameraShake(), 1.0f);
	});

	It("has a color of its own for each choice", [this]()
	{
		const auto GetHex = [](EHadesCrosshairColor Color) { return UHadesPlayerSettings::FindCrosshairColor(Color).ToFColorSRGB().ToHex(); };
		TestEqual(TEXT("White"), GetHex(EHadesCrosshairColor::White), TEXT("E4E4E4FF"));
		TestEqual(TEXT("Yellow"), GetHex(EHadesCrosshairColor::Yellow), TEXT("FFE04AFF"));
		TestEqual(TEXT("Green"), GetHex(EHadesCrosshairColor::Green), TEXT("5CFF70FF"));
		TestEqual(TEXT("Cyan"), GetHex(EHadesCrosshairColor::Cyan), TEXT("6EE4FFFF"));
		TestEqual(TEXT("Pink"), GetHex(EHadesCrosshairColor::Pink), TEXT("FFADE6FF"));
	});

	It("goes back to how the game starts, and tells of it once", [this]()
	{
		ChangeEverything(*Settings);

		// If one of these fails, the settings have one that the list at the top of these tests doesn't change yet.
		const UObject* Defaults = GetDefault<UHadesPlayerSettings>();
		for (TFieldIterator<FProperty> Setting(UHadesPlayerSettings::StaticClass(), EFieldIterationFlags::None); Setting; ++Setting)
		{
			TestFalse(FString::Printf(TEXT("%s is still as the game starts after everything was changed"), *Setting->GetName()), Setting->Identical_InContainer(Settings.Get(), Defaults));
		}

		TimesTold = 0;
		Settings->ResetToDefault();
		TestEqual(TEXT("The settings"), ToWords(*Settings), ToWords(*GetDefault<UHadesPlayerSettings>()));
		TestEqual(TEXT("Times told"), TimesTold, 1);

		Settings->ResetToDefault();
		TestEqual(TEXT("Times told when there's nothing to set back"), TimesTold, 1);
	});

	Describe("The save", [this]()
	{
		BeforeEach([this]()
		{
			Player.Reset(NewObject<ULocalPlayer>(GEngine));
			UGameplayStatics::DeleteGameInSlot(PlayerSettingsTestSlot, Player->GetPlatformUserIndex());
		});

		AfterEach([this]()
		{
			// What a test left to be saved must not come after this.
			Settings->SaveChanges();
			UGameplayStatics::DeleteGameInSlot(PlayerSettingsTestSlot, Player->GetPlatformUserIndex());
			Player.Reset();
		});

		It("brings back everything the player changed", [this]()
		{
			Settings.Reset(&StartGame());
			ChangeEverything(*Settings);
			Settings->SaveChanges();

			const UHadesPlayerSettings& Next = StartGame();
			TestTrue(TEXT("The next game loads the save"), Next.WasLoaded());
			TestEqual(TEXT("The settings of the next game"), ToWords(Next), ToWords(*Settings));
		});

		It("brings back a crouch that is held, although the game starts with one that toggles", [this]()
		{
			Settings.Reset(&StartGame());
			Settings->SetInputToggleEnabled(HadesGameplayTags::Input_Crouch, false);
			Settings->SaveChanges();
			TestFalse(TEXT("Crouch toggles in the next game"), StartGame().IsInputToggleEnabled(HadesGameplayTags::Input_Crouch));
		});

		It("isn't made as long as the player changes nothing", [this]()
		{
			Settings.Reset(&StartGame());
			Settings->ResetToDefault();
			Settings->SaveChanges();
			TestFalse(TEXT("There is a save"), HasSave());
		});

		It("brings back a number that isn't allowed anymore as the closest one that is", [this]()
		{
			// As a save of a version that allowed a crosshair of half the size.
			Settings.Reset(&StartGame());
			FindFProperty<FFloatProperty>(UHadesPlayerSettings::StaticClass(), TEXT("CrosshairSize"))->SetPropertyValue_InContainer(Settings.Get(), 0.5f);
			Settings->SaveGameToSlotForLocalPlayer();

			Settings.Reset(&StartGame());
			TestTrue(TEXT("The next game loads the save"), Settings->WasLoaded());
			TestEqual(TEXT("The size in the next game"), Settings->GetCrosshairSize(), 1.0f);
		});

		It("is made at once when the player leaves", [this]()
		{
			// As the game has it, but with the save of these tests.
			UHadesPlayerSettingsSubsystem* Subsystem = NewObject<UHadesPlayerSettingsSubsystem>(Player.Get());
			Settings.Reset(&StartGame());
			FindFProperty<FObjectProperty>(UHadesPlayerSettingsSubsystem::StaticClass(), TEXT("Settings"))->SetObjectPropertyValue_InContainer(Subsystem, Settings.Get());
			Settings->SetCrosshairSize(1.5f);
			TestFalse(TEXT("There is a save before that"), HasSave());

			Subsystem->Deinitialize();
			TestTrue(TEXT("There is a save after it"), HasSave());
		});

		LatentIt("is made a moment after the last change, without anyone asking for it", [this](const FDoneDelegate& Done)
		{
			Settings.Reset(&StartGame());
			Settings->SetCrosshairSize(1.25f);
			Settings->SetCrosshairSize(1.5f);
			TestFalse(TEXT("There is a save at once"), HasSave());

			FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([this, Done](float DeltaTime)
			{
				TestTrue(TEXT("There is a save a moment later"), HasSave());
				TestEqual(TEXT("The size in the next game"), StartGame().GetCrosshairSize(), 1.5f);
				Done.Execute();
				return false;
			}), 1.5f);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
