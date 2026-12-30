#include "HadesQuickSlotMenu.h"

#include "Blueprint/WidgetTree.h"

#if WITH_EDITOR
#include "Editor/WidgetCompilerLog.h"
#endif

#include "Hades/Inventory/HadesQuickSlotComponent.h"

#define LOCTEXT_NAMESPACE "HadesQuickSlotMenu"

UHadesQuickSlotMenu::UHadesQuickSlotMenu(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	// It stays where it's laid out in the designer, rather than opening beside the item, and the whole of it fades in, the cover behind it
	// included, and back out as it closes. Nothing slides.
	Placement = EModularMenuPlacement::AsDesigned;
	OpenTransition.Duration = 0.12f;
	OpenTransition.Easing = EEasingFunc::EaseOut;
	OpenTransition.bFade = true;
	OpenTransition.FadeFrom = 0.0f;
	OpenTransition.bSlide = false;
	OpenTransition.bScale = false;
	bSlideFromBehindAnchor = false;
	bCloseReversesOpen = true;

	// Dismissed as the item menu is: a right-click goes back, and a click off Menu Panel closes it.
	RightClick = EModularMenuRightClick::Back;
	OutsideClick = EModularMenuOutsideClick::Close;

	// Action bars show Select, on Accept's key, and Back while it's open, as they do for the item menu.
	ConfirmDisplayName = LOCTEXT("ConfirmDisplayName", "Select");
	bIsBackActionDisplayedInActionBar = true;

	// A weapon picked onto another's slot trades slots with it when it has one of its own.
	TakenSlot = EInventoryShortcutTakenSlot::Swap;

	// Said in the menu's own Description Text, under the slots, and nowhere else.
	bShowDescriptionOnScreen = false;
	AssignHint = LOCTEXT("AssignHint", "Put it on this slot.");
	ClearHint = LOCTEXT("ClearHint", "Take it off this slot.");
	SwapHint = LOCTEXT("SwapHint", "Swap places with the {Item}.");
	ReplaceHint = LOCTEXT("ReplaceHint", "Replace the {Item}.");
	RefusedHint = UHadesQuickSlotComponent::GetRefusedText();
}

#if WITH_EDITOR
void UHadesQuickSlotMenu::ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledWidgetTree(BlueprintWidgetTree, CompileLog);

	// Only where the Blueprint has a designer of its own.
	if (!BlueprintWidgetTree.RootWidget)
	{
		return;
	}

	// The hints are only said in the menu's own Description Text, unless the screen's line is asked for.
	if (!bShowDescriptionOnScreen && !BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(UHadesQuickSlotMenu, DescriptionText)))
	{
		CompileLog.Warning(LOCTEXT("NoDescriptionText", "The designer has no Text named DescriptionText, and Show Description On Screen is off, so nothing says what picking a slot does. Add a Text named DescriptionText under the slots, or tick Show Description On Screen to say it in the inventory screen's Description Text instead."));
	}
}
#endif

#undef LOCTEXT_NAMESPACE
