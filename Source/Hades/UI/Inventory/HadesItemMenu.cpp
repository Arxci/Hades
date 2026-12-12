#include "HadesItemMenu.h"

#if WITH_EDITOR
#include "Editor/WidgetCompilerLog.h"
#endif

#include "Hades/UI/Inventory/HadesItemActions.h"

#include "Actions/InventoryItemActions.h"
#include "Widgets/InventoryRecipeMenuWidget.h"
#include "Widgets/InventoryShortcutMenuWidget.h"

#define LOCTEXT_NAMESPACE "HadesItemMenu"

UHadesItemMenu::UHadesItemMenu(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	auto AddAction = [this](UInventoryItemAction* Action, const TCHAR* ButtonName)
	{
		Action->ButtonName = ButtonName;
		Actions.Add(Action);
	};

	// The subobject names stay as they were when these were Hades actions, so menus that changed them keep their changes.
	// Register Shortcut opens its Menu Class, the quick slots, to put a weapon on one. Only listed for what a quick slot takes: weapons.
	UInventoryItemAction_AssignShortcut* RegisterShortcut = CreateDefaultSubobject<UInventoryItemAction_AssignShortcut>(TEXT("AssignQuickSlot"));
	RegisterShortcut->DisplayName = LOCTEXT("RegisterShortcutName", "Register Shortcut");
	RegisterShortcut->Description = LOCTEXT("RegisterShortcutDescription", "Put the weapon on a quick slot.");
	AddAction(RegisterShortcut, TEXT("QuickSlotButton"));
	AddAction(CreateDefaultSubobject<UInventoryItemAction_Use>(TEXT("Use")), TEXT("UseButton"));
	AddAction(CreateDefaultSubobject<UHadesItemAction_Equip>(TEXT("Equip")), TEXT("EquipButton"));
	AddAction(CreateDefaultSubobject<UHadesItemAction_Unequip>(TEXT("Unequip")), TEXT("UnequipButton"));
	AddAction(CreateDefaultSubobject<UHadesItemAction_Combine>(TEXT("Combine")), TEXT("CombineButton"));
	// Discard is held to confirm, rather than asked about: the button fills as it's held, and letting go early does nothing.
	UInventoryItemAction_Drop* Discard = CreateDefaultSubobject<UInventoryItemAction_Drop>(TEXT("Discard"));
	Discard->DisplayName = LOCTEXT("DiscardName", "Discard");
	Discard->Description = LOCTEXT("DiscardDescription", "Throw the item away.");
	Discard->PromptText = LOCTEXT("DiscardPrompt", "Discard {Item}?");
	Discard->ConfirmBy = EModularEntryConfirmStyle::Hold;
	AddAction(Discard, TEXT("DiscardButton"));
	AddAction(CreateDefaultSubobject<UHadesItemAction_Store>(TEXT("Store")), TEXT("StoreButton"));
	AddAction(CreateDefaultSubobject<UHadesItemAction_Take>(TEXT("Take")), TEXT("TakeButton"));

	// Right-click goes back, as the gamepad's Back button does, and a click off the menu closes it. A question takes the actions' place.
	RightClick = EModularMenuRightClick::Back;
	OutsideClick = EModularMenuOutsideClick::Close;
	PromptPresentation = EModularPromptPresentation::Inline;

	// Action bars show Select, on Accept's key, and Back while the menu is open, so the player sees how to choose and how to leave.
	ConfirmDisplayName = LOCTEXT("ConfirmDisplayName", "Select");
	bIsBackActionDisplayedInActionBar = true;

	// Slides out from behind the item, as a drawer pulled out from under it, and back in as it closes. Needs Menu Content inside Menu Panel.
	OpenTransition = MakeTransition();
	bSlideFromBehindAnchor = true;
	bCloseReversesOpen = true;
	ActionTiming = EInventoryMenuActionTiming::AsMenuCloses;

	// A question starts on Cancel, the plugin's default, so the quick answer is the safe one. An action held to confirm says so where it says
	// what it does, so the player knows to hold it before pressing it.
	HoldDescriptionFormat = LOCTEXT("HoldDescriptionFormat", "{Description} Hold to confirm.");
}

FModularUITransition UHadesItemMenu::MakeTransition()
{
	// Quick, and settling as it arrives, as a drawer does. With Slide From Behind Anchor the slide covers the menu's whole width; without it,
	// as for a menu laid out without Menu Content, it slides the 20 pixels out of the item it opened beside. The fade only softens the start.
	FModularUITransition Transition;
	Transition.Duration = 0.12f;
	Transition.Easing = EEasingFunc::EaseOut;
	Transition.EasingStrength = 3.0f;
	Transition.bFade = true;
	Transition.FadeFrom = 0.2f;
	Transition.bSlide = true;
	Transition.SlideDistance = 20.0f;
	Transition.SlideFrom = EModularUISlide::FromOrigin;
	Transition.bScale = false;
	return Transition;
}

#if WITH_EDITOR
void UHadesItemMenu::ValidateCompiledDefaults(IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledDefaults(CompileLog);

	TArray<UInventoryItemAction*> Gathered;
	GatherActions(Gathered);
	for (const UInventoryItemAction* Action : Gathered)
	{
		const UHadesItemAction_Combine* Combine = Cast<UHadesItemAction_Combine>(Action);
		if (Combine && Combine->GetStyle() == EHadesCombineStyle::RecipeList && !Combine->GetMenuClass())
		{
			CompileLog.Note(LOCTEXT("NoRecipeMenu", "The Combine action's Style is Recipe List, but it has no Menu Class, so it has the player choose the other item instead. Set Style to Choose Item if that's what you want."));
		}
	}
}
#endif

#undef LOCTEXT_NAMESPACE
