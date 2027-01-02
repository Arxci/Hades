#include "Tests/ModularUITestBlueprint.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Hades/Tests/HadesTestHero.h"
#include "Hades/Tests/HadesTestPlayer.h"
#include "Hades/Tests/HadesTestTypes.h"
#include "Hades/UI/Inventory/HadesInventoryScreen.h"
#include "Hades/UI/Inventory/HadesItemMenu.h"

#include "InputAction.h"
#include "ModularVitalDefinition.h"
#include "ModularVitalsComponent.h"
#include "ModularVitalsTags.h"
#include "Widgets/InventoryListWidget.h"
#include "Widgets/ModularButton.h"
#include "Widgets/ModularVitalWidget.h"

BEGIN_DEFINE_SPEC(FHadesEditorSpec, "Hades.Editor", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	using FBlueprint = FModularUITestBlueprint;
	using ESays = FModularUITestBlueprint::ESays;
END_DEFINE_SPEC(FHadesEditorSpec)

void FHadesEditorSpec::Define()
{
	Describe("Class Defaults", [this]()
	{
		It("only name groups that have a setting in them", [this]()
		{
			TestEqual(TEXT("The ones that don't"), FString::Join(FindModularUITestGroupsWithoutSettings(TEXT("/Script/Hades")), TEXT(", ")), FString());
		});

		It("start with what a widget adds itself", [this]()
		{
			TestEqual(TEXT("The ones that don't"), FString::Join(FindModularUITestClassesUnderOthers(TEXT("/Script/Hades"), {}), TEXT(", ")), FString());
		});
	});

	Describe("Compile", [this]()
	{
		It("warns of a HUD with a key that opens nothing", [this]()
		{
			UClass* HUD = UHadesTestHUDLayout::StaticClass();
			const TCHAR* NoScreen = TEXT("Inventory Screen Class, in Class Defaults, is empty");
			FBlueprint(HUD, { { TEXT("InventoryScreenClass"), TEXT("None") } }).TestSays(*this, TEXT("Without the screen"), NoScreen, ESays::Warning);
			FBlueprint(HUD).TestSays(*this, TEXT("With it"), NoScreen, ESays::Nothing);

			struct FCase { const TCHAR* Setting; const TCHAR* Words; };
			for (const FCase& Case : { FCase{ TEXT("PauseInputAction"), TEXT("Pause Input Action, in Class Defaults, is empty") },
				FCase{ TEXT("InventoryInputAction"), TEXT("Inventory Input Action, in Class Defaults, is empty") },
				FCase{ TEXT("CraftingInputAction"), TEXT("Crafting Input Action, in Class Defaults, is empty") } })
			{
				FBlueprint(HUD, { { Case.Setting, TEXT("None") } }).TestSays(*this, TEXT("Without the action"), Case.Words, ESays::Warning);
				FBlueprint(HUD, { { Case.Setting, GetDefault<UInputAction>()->GetPathName() } }).TestSays(*this, TEXT("With it"), Case.Words, ESays::Nothing);
			}
		});

		It("notes an item menu whose buttons do nothing, as its actions are gone", [this]()
		{
			FBlueprint(UHadesItemMenu::StaticClass(), { { TEXT("Actions"), TEXT("()") } }).Place(UModularButton::StaticClass(), TEXT("UseButton"))
				.TestSays(*this, TEXT("Without actions"), TEXT("The menu has no actions"), ESays::Note);
		});

		It("says nothing of the item box's list, which has no Container Tag as the screen gives it the box", [this]()
		{
			FBlueprint(UHadesInventoryScreen::StaticClass()).Place(UInventoryListWidget::StaticClass(), TEXT("ItemBoxList"))
				.TestSays(*this, TEXT("Without one"), TEXT("has no Container Tag"), ESays::Nothing);
		});
	});

	Describe("The project's own rules", [this]()
	{
		It("name a text that isn't a Modular Text, as Text Size doesn't reach it", [this]()
		{
			// Read as text, as it's the editor's setting. Unreal leaves out a rule it doesn't find, and says nothing.
			const TCHAR* Rule = TEXT("/Script/ModularUIEditor.ModularTextRule");
			FString Options;
			GConfig->GetString(TEXT("/Script/UMGEditor.UMGEditorProjectSettings"), TEXT("DefaultCompilerOptions"), Options, GEditorIni);
			TestTrue(TEXT("In Project Settings > Widget Designer (Team) > Rules"), Options.Contains(Rule));
			TestNotNull(TEXT("The rule of that name"), FindObject<UClass>(nullptr, Rule));
		});
	});

	Describe("The log", [this]()
	{
		It("says once that the hero doesn't have what a counter shows, such as stamina, and only once that's known, and not said already", [this]()
		{
			THadesTestPlayer<APlayerController> Player(*this);
			const FHadesTestHero Hero(*this, *Player.Controller);
			const auto MakeVital = [&Hero](const FGameplayTag& Tag)
			{
				UModularVitalDefinition* Vital = NewObject<UModularVitalDefinition>(Hero.Character);
				Vital->Vital = Tag;
				return Vital;
			};
			const auto ShowCounter = [&Player](UModularVitalDefinition* Vital)
			{
				TStrongObjectPtr<UModularVitalWidget> Counter;
				{
					// The class is only there for a Blueprint to be made of it, so it's abstract.
					FScopedAllowAbstractClassAllocation AllowAbstract;
					Counter.Reset(NewObject<UModularVitalWidget>(&Player.GetWorld()));
				}
				FindFProperty<FObjectProperty>(UModularVitalWidget::StaticClass(), TEXT("Vital"))->SetObjectPropertyValue_InContainer(Counter.Get(), Vital);
				Counter->SetPlayerContext(FLocalPlayerContext(Player.Controller));
				Counter->Initialize();
				const TSharedRef<SWidget> Screen = Counter->TakeWidget();
				Screen->Tick(FGeometry(), 0.0, 0.1f);
				Screen->Tick(FGeometry(), 0.1, 0.1f);
			};
			UModularVitalDefinition* Stamina = MakeVital(ModularVitalsTags::Vital_Stamina);
			AddExpectedMessagePlain(TEXT("has no vital named"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);

			// The vitals can start after the counter shows, such as with an ability system that comes later.
			UModularVitalsComponent* Vitals = UModularVitalsComponent::FindVitalsComponent(Hero.Character);
			Vitals->UninitializeFromAbilitySystem();
			ShowCounter(Stamina);

			// No attribute set has this one, which the vitals say themselves as they start.
			UModularVitalDefinition* Unknown = MakeVital(HadesGameplayTags::Container_Inventory);
			FindFProperty<FArrayProperty>(UModularVitalsComponent::StaticClass(), TEXT("Vitals"))->ContainerPtrToValuePtr<TArray<TObjectPtr<UModularVitalDefinition>>>(Vitals)->Add(Unknown);
			AddExpectedMessagePlain(TEXT("No attribute set declares"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			Vitals->InitializeWithAbilitySystem(Hero.Character->GetAbilitySystemComponent());
			ShowCounter(Unknown);

			ShowCounter(Stamina);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
