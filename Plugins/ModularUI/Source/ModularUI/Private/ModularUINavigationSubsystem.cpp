#include "ModularUINavigationSubsystem.h"

#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/UserInterfaceSettings.h"
#include "Framework/Application/NavigationConfig.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"
#include "InputCoreTypes.h"
#include "Widgets/SViewport.h"

#include "ModularUI.h"
#include "ModularUISettings.h"

namespace
{
	/**
	 * The navigation setup in place, the project's own, less what Project Settings > Plugins > Modular UI > Navigation turned off, for keys
	 * pressed in a game. Keys pressed anywhere else, such as in the editor's panels while the game plays in it, which shares its keyboard,
	 * move focus as the setup in place says, with nothing turned off.
	 */
	class FModularUINavigationConfig : public FNavigationConfig
	{
	public:
		FModularUINavigationConfig(const UModularUISettings& Settings, const TSharedRef<FNavigationConfig>& InProjectConfig)
			: ProjectConfig(InProjectConfig)
			, bTabNavigationOn(Settings.bTabNavigation)
			, bArrowKeyNavigationOn(Settings.bArrowKeyNavigation)
			, bSpaceBarAcceptsOn(Settings.bSpaceBarAccepts)
		{
			// The project's keys, sticks and thresholds, for whatever reads them, such as Slate's stick navigation and Modular UI's cursor.
			bTabNavigation = InProjectConfig->bTabNavigation && bTabNavigationOn;
			bKeyNavigation = InProjectConfig->bKeyNavigation;
			bAnalogNavigation = InProjectConfig->bAnalogNavigation;
			AnalogNavigationHorizontalThreshold = InProjectConfig->AnalogNavigationHorizontalThreshold;
			AnalogNavigationVerticalThreshold = InProjectConfig->AnalogNavigationVerticalThreshold;
			AnalogHorizontalKey = InProjectConfig->AnalogHorizontalKey;
			AnalogVerticalKey = InProjectConfig->AnalogVerticalKey;
			KeyEventRules = InProjectConfig->KeyEventRules;
			if (!bArrowKeyNavigationOn)
			{
				for (const FKey& ArrowKey : { EKeys::Left, EKeys::Right, EKeys::Up, EKeys::Down })
				{
					KeyEventRules.Remove(ArrowKey);
				}
			}
		}

		virtual EUINavigation GetNavigationDirectionFromKey(const FKeyEvent& InKeyEvent) const override
		{
			const EUINavigation Direction = ProjectConfig->GetNavigationDirectionFromKey(InKeyEvent);
			if (Direction == EUINavigation::Invalid || !IsInGame(InKeyEvent))
			{
				return Direction;
			}

			// In a game, Tab and the arrow keys move focus only as Project Settings allow, so they're free for the game otherwise.
			const FKey Key = InKeyEvent.GetKey();
			const bool bTabOff = !bTabNavigationOn && Key == EKeys::Tab;
			const bool bArrowOff = !bArrowKeyNavigationOn && (Key == EKeys::Left || Key == EKeys::Right || Key == EKeys::Up || Key == EKeys::Down);
			return bTabOff || bArrowOff ? EUINavigation::Invalid : Direction;
		}

		virtual EUINavigationAction GetNavigationActionFromKey(const FKeyEvent& InKeyEvent) const override
		{
			// In a game, the space bar presses the focused button like Enter, which beats any UI action bound to it, only as Project Settings
			// allow.
			if (!bSpaceBarAcceptsOn && InKeyEvent.GetKey() == EKeys::SpaceBar && IsInGame(InKeyEvent))
			{
				return EUINavigationAction::Invalid;
			}
			return ProjectConfig->GetNavigationActionFromKey(InKeyEvent);
		}

		/** The setup that was in place before this one, put back once no game uses this one. */
		const TSharedRef<FNavigationConfig>& GetProjectConfig() const { return ProjectConfig; }

		void AddGameInstance(UGameInstance& GameInstance)
		{
			GameInstances.AddUnique(&GameInstance);
		}

		void RemoveGameInstance(UGameInstance& GameInstance)
		{
			GameInstances.RemoveAll([&GameInstance](const TWeakObjectPtr<UGameInstance>& Running)
			{
				return !Running.IsValid() || Running.Get() == &GameInstance;
			});
		}

		bool HasGameInstances() const
		{
			return GameInstances.ContainsByPredicate([](const TWeakObjectPtr<UGameInstance>& Running) { return Running.IsValid(); });
		}

	private:
		/** Whether the key's player has focus in a game: in the game viewport of one of the games running, rather than in another window. */
		bool IsInGame(const FKeyEvent& InKeyEvent) const
		{
			for (const TWeakObjectPtr<UGameInstance>& Running : GameInstances)
			{
				const UGameInstance* GameInstance = Running.Get();
				if (!GameInstance)
				{
					continue;
				}
				for (ULocalPlayer* LocalPlayer : GameInstance->GetLocalPlayers())
				{
					const TSharedPtr<FSlateUser> SlateUser = LocalPlayer ? LocalPlayer->GetSlateUser() : TSharedPtr<FSlateUser>();
					const TSharedPtr<SViewport> Viewport = LocalPlayer && LocalPlayer->ViewportClient ? LocalPlayer->ViewportClient->GetGameViewportWidget() : TSharedPtr<SViewport>();
					if (SlateUser && Viewport && SlateUser->GetUserIndex() == static_cast<int32>(InKeyEvent.GetUserIndex()) && SlateUser->IsWidgetInFocusPath(Viewport))
					{
						return true;
					}
				}
			}
			return false;
		}

		TSharedRef<FNavigationConfig> ProjectConfig;
		TArray<TWeakObjectPtr<UGameInstance>> GameInstances;
		bool bTabNavigationOn = true;
		bool bArrowKeyNavigationOn = true;
		bool bSpaceBarAcceptsOn = true;
	};

	/** The setup Modular UI put in place, shared by every game running, such as each player's window while the game plays in the editor. */
	TSharedPtr<FModularUINavigationConfig> InstalledConfig;

	/**
	 * Says once, as the first game starts, when Project Settings > Engine > User Interface > Render Focus Rule draws Slate's focus rectangle:
	 * Modular Buttons show the highlight with their Highlight Style, so the rectangle would be a second indicator on the widget the keys or a
	 * gamepad focus.
	 */
	void LogRenderFocusRuleOnce()
	{
		static bool bLogged = false;
		const UUserInterfaceSettings* InterfaceSettings = GetDefault<UUserInterfaceSettings>();
		if (bLogged || !InterfaceSettings || InterfaceSettings->RenderFocusRule == ERenderFocusRule::Never)
		{
			return;
		}
		bLogged = true;
		UE_LOG(LogModularUI, Display, TEXT("[Modular UI] Render Focus Rule, in Project Settings > Engine > User Interface, isn't Never, so Slate draws its focus rectangle on the widget the keys or a gamepad focus, beside the highlight Modular Buttons show with their Highlight Style: two indicators. Set it to Never, unless the rectangle is meant to be the highlight."));
	}
}

void UModularUINavigationSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	LogRenderFocusRuleOnce();

	// One setup for every game running: the first puts it in place over the project's, and the others share it.
	const UModularUISettings* Settings = GetDefault<UModularUISettings>();
	UGameInstance* GameInstance = GetGameInstance();
	if (!Settings->ChangesNavigation() || !GameInstance || !FSlateApplication::IsInitialized())
	{
		return;
	}
	if (!InstalledConfig)
	{
		const TSharedPtr<FNavigationConfig> ProjectConfig = FSlateApplication::Get().GetNavigationConfig();
		if (!ProjectConfig)
		{
			return;
		}
		InstalledConfig = MakeShared<FModularUINavigationConfig>(*Settings, ProjectConfig.ToSharedRef());
		FSlateApplication::Get().SetNavigationConfig(InstalledConfig.ToSharedRef());
	}
	InstalledConfig->AddGameInstance(*GameInstance);
	bUsesNavigationConfig = true;
}

void UModularUINavigationSubsystem::Deinitialize()
{
	// The project's setup comes back once the last game using Modular UI's is over, as the editor shares it, unless something else replaced
	// Modular UI's meanwhile.
	UGameInstance* GameInstance = GetGameInstance();
	if (bUsesNavigationConfig && InstalledConfig && GameInstance)
	{
		InstalledConfig->RemoveGameInstance(*GameInstance);
		if (!InstalledConfig->HasGameInstances())
		{
			const TSharedPtr<FNavigationConfig> InPlace = FSlateApplication::IsInitialized() ? FSlateApplication::Get().GetNavigationConfig() : TSharedPtr<FNavigationConfig>();
			if (InPlace && InPlace.Get() == InstalledConfig.Get())
			{
				FSlateApplication::Get().SetNavigationConfig(InstalledConfig->GetProjectConfig());
			}
			InstalledConfig.Reset();
		}
	}
	bUsesNavigationConfig = false;

	Super::Deinitialize();
}
