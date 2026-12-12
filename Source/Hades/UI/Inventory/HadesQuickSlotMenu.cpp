#include "HadesQuickSlotMenu.h"

#include "Blueprint/WidgetTree.h"

#if WITH_EDITOR
#include "Editor/WidgetCompilerLog.h"
#endif

#include "ModularUIFocus.h"

#define LOCTEXT_NAMESPACE "HadesQuickSlotMenu"

namespace
{
	/** The quick slot a direction points at, as the slots are laid out: slot 1 up, 2 right, 3 down and 4 left. None for anything else, such as Tab. */
	int32 GetSlotToward(EUINavigation Direction)
	{
		switch (Direction)
		{
		case EUINavigation::Up:    return 0;
		case EUINavigation::Right: return 1;
		case EUINavigation::Down:  return 2;
		case EUINavigation::Left:  return 3;
		default:                   break;
		}
		return INDEX_NONE;
	}
}

UHadesQuickSlotMenu::UHadesQuickSlotMenu(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	// A modal overlay: it stays where it's laid out in the designer, rather than opening beside the item, and the whole of it fades in, its
	// backdrop included, and back out as it closes. Nothing slides.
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

	// Said in the overlay's own Description Text, under the slots, and nowhere else.
	bShowDescriptionOnScreen = false;
	AssignHint = LOCTEXT("AssignHint", "Register the weapon to this slot.");
	ClearHint = LOCTEXT("ClearHint", "Unregister the weapon from this slot.");
	SwapHint = LOCTEXT("SwapHint", "Swap places with the weapon on this slot.");
	RefusedHint = LOCTEXT("RefusedHint", "Only weapons go in quick slots.");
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

	// The hints are only said in the overlay's own Description Text, unless the screen's line is asked for.
	if (!bShowDescriptionOnScreen && !BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(UHadesQuickSlotMenu, DescriptionText)))
	{
		CompileLog.Warning(LOCTEXT("NoDescriptionText", "The designer has no Text named DescriptionText, and Show Description On Screen is off, so nothing says what picking a slot does. Add a Text named DescriptionText under the slots, or tick Show Description On Screen to say it in the inventory screen's Description Text instead."));
	}
}
#endif

FNavigationReply UHadesQuickSlotMenu::NativeOnNavigation(const FGeometry& MyGeometry, const FNavigationEvent& InNavigationEvent, const FNavigationReply& InDefaultReply)
{
	// Explicit already: a first press that only shows the highlight where it is, or something the designer set on the menu. Both stand, as
	// does a probe, which only asks how navigation is bounded, and a prompt's own buttons.
	const FNavigationReply Reply = Super::NativeOnNavigation(MyGeometry, InNavigationEvent, InDefaultReply);
	if (ModularUI::IsProbingNavigation() || IsPrompting() || Reply.GetBoundaryRule() == EUINavigationRule::Explicit)
	{
		return Reply;
	}

	// The slots are laid out as a cross, where the nearest slot in a direction isn't always that direction's slot, and from the slot across
	// there is none at all. So a direction goes straight to its own slot, from any slot, and stays there when pressed again.
	const int32 SlotIndex = GetSlotToward(InNavigationEvent.GetNavigationType());
	const UInventoryShortcutMenuEntry* Entry = SlotIndex != INDEX_NONE ? GetSlotEntry(SlotIndex) : nullptr;
	const TSharedPtr<SWidget> Target = Entry ? Entry->GetCachedWidget() : TSharedPtr<SWidget>();
	return Target.IsValid() ? FNavigationReply::Explicit(Target) : Reply;
}

#undef LOCTEXT_NAMESPACE
