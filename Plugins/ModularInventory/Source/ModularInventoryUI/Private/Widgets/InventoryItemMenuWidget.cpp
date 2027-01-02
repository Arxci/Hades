#include "Widgets/InventoryItemMenuWidget.h"

#include "Blueprint/WidgetTree.h"
#include "CommonButtonBase.h"
#include "CommonInputSubsystem.h"
#include "CommonInputTypeEnum.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

#if WITH_EDITOR
#include "Editor/WidgetCompilerLog.h"
#endif

#include "Actions/InventoryItemActions.h"
#include "Data/InventoryItemDefinition.h"
#include "InputAction.h"
#include "InventorySubsystem.h"
#include "InventoryUISubsystem.h"
#include "InventoryWidgetHelpers.h"
#include "ModularInventory.h"
#include "ModularUICompile.h"
#include "ModularUIFocus.h"
#include "ModularUIInput.h"
#include "Widgets/InventoryDragDropOperation.h"
#include "Widgets/InventoryItemActionButton.h"
#include "Widgets/InventoryItemWidget.h"
#include "Widgets/InventoryScreenWidget.h"
#include "Widgets/InventoryShortcutMenuWidget.h"
#include "Widgets/ModularButton.h"

void UInventoryItemMenuWidget::PostLoad()
{
	Super::PostLoad();

#if WITH_EDITORONLY_DATA
	// Menus saved before Right Click replaced Right Press Outside and Close On Right Press. Only what was changed from their defaults is
	// carried over, so a menu saved since keeps its Right Click.
	if (RightPressOutside_DEPRECATED != EModularMenuOutsideClick::PassThrough || !bCloseOnRightPress_DEPRECATED)
	{
		if (RightPressOutside_DEPRECATED == EModularMenuOutsideClick::PassThrough)
		{
			RightClick = EModularMenuRightClick::PassThrough;
		}
		else if (bCloseOnRightPress_DEPRECATED || RightPressOutside_DEPRECATED == EModularMenuOutsideClick::Close)
		{
			RightClick = EModularMenuRightClick::Back;
		}
		else
		{
			RightClick = EModularMenuRightClick::Ignore;
		}
		RightPressOutside_DEPRECATED = EModularMenuOutsideClick::PassThrough;
		bCloseOnRightPress_DEPRECATED = true;
	}

	// Game Keeps Input became an input mode of its own.
	if (bGameKeepsInput_DEPRECATED)
	{
		InputConfig = EModularUIInputMode::GameAndMenu;
		GameMouseCaptureMode = EMouseCaptureMode::NoCapture;
		bGameKeepsInput_DEPRECATED = false;
	}

	// Show Hint On Screen was renamed Show Description On Screen.
	if (!bShowHintOnScreen_DEPRECATED)
	{
		bShowDescriptionOnScreen = false;
		bShowHintOnScreen_DEPRECATED = true;
	}
#endif
}

#if WITH_EDITOR
#define LOCTEXT_NAMESPACE "InventoryItemMenuWidget"

void UInventoryItemMenuWidget::ValidateCompiledDefaults(IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledDefaults(CompileLog);

	TArray<UInventoryItemAction*> Gathered;
	GatherActions(Gathered);
	bool bAnyInputAction = false;
	for (const UInventoryItemAction* Action : Gathered)
	{
		// An Assign Shortcut action opens its Menu Class, so without one it's never offered, for any item, without a word.
		const UInventoryItemAction_AssignShortcut* AssignShortcut = Cast<UInventoryItemAction_AssignShortcut>(Action);
		if (AssignShortcut && !AssignShortcut->GetMenuClass())
		{
			const FText ShortcutActionName = Action->DisplayName.IsEmpty() ? FText::FromString(Action->GetName()) : Action->DisplayName;
			CompileLog.Warning(FText::Format(LOCTEXT("AssignShortcutWithoutMenu", "{0}, an Assign Shortcut action, has no Menu Class, the menu that lists the shortcut slots, so it's never offered. Set its Menu Class to a shortcut menu, or remove the action."),
				ShortcutActionName));
		}

		if (!Action || !Action->InputAction)
		{
			continue;
		}
		bAnyInputAction = true;

		// An item action's key presses its button, which ignores the input action's triggers: the key only holds while the action confirms by
		// holding its button, for the button's hold time.
		if (ModularUI::GetHoldTime(Action->InputAction) > 0.0f)
		{
			const FText ActionName = Action->DisplayName.IsEmpty() ? FText::FromString(Action->GetName()) : Action->DisplayName;
			CompileLog.Warning(FText::Format(LOCTEXT("ItemActionHold", "{0}'s input action, {1}, has a Hold trigger, but an item action's key presses its button, which ignores the trigger. Remove the trigger, or give the action another input action. To make the action a hold, set its Prompt to Confirm and its Confirm By to Hold."),
				ActionName, FText::FromString(Action->InputAction->GetName())));
		}
	}
	if (bAnyInputAction && !ModularUI::IsEnhancedInputSupportEnabled())
	{
		CompileLog.Warning(LOCTEXT("ItemActionKeysIgnored", "The item actions' input actions do nothing while Common UI's Enable Enhanced Input Support is off, in Project Settings > Game > Common Input Settings."));
	}

	// Two button classes show in an item menu's defaults, for two jobs.
	if (EntryButtonClass && !Gathered.IsEmpty())
	{
		CompileLog.Note(LOCTEXT("EntryButtonClassForActions", "Entry Button Class is set, but it's only for entries Add Entry makes. The actions are listed on the buttons placed under their Button Name, or else on buttons made from Action Button Class in Action Panel."));
	}
}

void UInventoryItemMenuWidget::ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledWidgetTree(BlueprintWidgetTree, CompileLog);

	// Each action goes on the button its Button Name names, else on one made from Action Button Class in Action Panel. Without either, it's never
	// listed, which would otherwise only be logged as the menu opens.
	TArray<UInventoryItemAction*> Gathered;
	GatherActions(Gathered);
	const bool bCanMakeButtons = ActionButtonClass && BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(UInventoryItemMenuWidget, ActionPanel)) != nullptr;
	for (const UInventoryItemAction* Action : Gathered)
	{
		if (!Action)
		{
			continue;
		}
		const FText ActionName = Action->DisplayName.IsEmpty() ? FText::FromString(Action->GetName()) : Action->DisplayName;
		const UWidget* Named = Action->ButtonName.IsNone() ? nullptr : BlueprintWidgetTree.FindWidget(Action->ButtonName);
		const bool bPlaced = Named && Named->IsA<UCommonButtonBase>();
		if (!bPlaced && !bCanMakeButtons)
		{
			CompileLog.Warning(FText::Format(LOCTEXT("ActionListedNowhere", "{0} has no button placed for it, and the menu has no Action Button Class, or no panel named ActionPanel, to make one in, so it's never listed. Place a button named as its Button Name, or set Action Button Class and name a panel ActionPanel."),
				ActionName));
		}
		else if (!bPlaced && !Action->ButtonName.IsNone())
		{
			CompileLog.Warning(FText::Format(LOCTEXT("ActionButtonNotFound", "{0}'s Button Name is {1}, but no button in the designer has that name, so the action goes on a button made in Action Panel instead. Rename the button, or clear Button Name."),
				ActionName, FText::FromName(Action->ButtonName)));
		}
	}

	// A menu made from another class of the plugin's lists something else, such as shortcut slots or recipes, whatever C++ class of a game's own
	// comes between. And one without actions can have entries that Add Entry makes, or buttons that a graph of its own hears, apart from those of
	// its question.
	const UClass* PluginClass = GetParentNativeClass(GetClass());
	while (PluginClass->GetPackage() != StaticClass()->GetPackage())
	{
		PluginClass = PluginClass->GetSuperClass();
	}
	if (BlueprintWidgetTree.RootWidget && Gathered.IsEmpty() && !EntryButtonClass && PluginClass == StaticClass())
	{
		TArray<UWidget*> Placed;
		BlueprintWidgetTree.GetAllWidgets(Placed);
		const FName PromptPanelName = GET_MEMBER_NAME_CHECKED(UInventoryItemMenuWidget, PromptPanel);
		const bool bHasButton = Placed.ContainsByPredicate([this, &BlueprintWidgetTree, PromptPanelName](const UWidget* Widget)
		{
			return ModularUI::IsPressHeard(*Widget, GetClass()) && !InventoryWidgets::IsPlacedInside(BlueprintWidgetTree, Widget->GetFName(), PromptPanelName);
		});
		if (!bHasButton)
		{
			ModularUI::ReportMissing(*this, StaticClass(), LOCTEXT("NoActions", "The menu has no actions, so nothing in it can be picked. Add what the player can do with an item, such as Use and Discard, to Actions, or set an Action Set, in Class Defaults, Item Menu > Actions. A button that's for something else needs an On Clicked event in the graph."), CompileLog);
		}
	}
}

#undef LOCTEXT_NAMESPACE
#endif

void UInventoryItemMenuWidget::SetItem(FInventoryItemHandle InItem, UInventoryItemWidget* ItemWidget)
{
	Item = InItem;
	if (UInventoryScreenWidget* FoundScreen = ItemWidget ? ModularUI::FindEnclosing<UInventoryScreenWidget>(*ItemWidget) : nullptr)
	{
		BindScreen(FoundScreen);
	}

	if (UInventoryUISubsystem* Interaction = GetInteraction())
	{
		Interaction->CancelHold();
		Interaction->SetSelectedItem(Item);
	}

	if (ItemNameText)
	{
		const UInventorySubsystem* Inventory = UInventorySubsystem::Get(this);
		const UInventoryItemDefinition* Definition = Inventory ? Inventory->GetItemDefinition(Item) : nullptr;
		ItemNameText->SetText(Definition ? Definition->DisplayName : FText::GetEmpty());
	}

	// A question asked about the last item goes unanswered.
	if (IsPrompting())
	{
		CancelPrompt();
	}
	RefreshActions();
	NativeOnItemChanged();
	OnItemChanged();

	// Last, so the menu is measured with the actions this item shows.
	SetAnchorWidget(ItemWidget);
}

void UInventoryItemMenuWidget::SetScreen(UInventoryScreenWidget* InScreen)
{
	BindScreen(InScreen);
}

UInventoryScreenWidget* UInventoryItemMenuWidget::GetScreen() const
{
	return Screen.Get();
}

void UInventoryItemMenuWidget::StopFollowingScreen()
{
	// It stays the menu's screen, but no longer closes it.
	if (UInventoryScreenWidget* Followed = Screen.Get())
	{
		Followed->OnDeactivated().RemoveAll(this);
	}
}

void UInventoryItemMenuWidget::BindScreen(UInventoryScreenWidget* NewScreen)
{
	StopFollowingScreen();
	Screen = NewScreen;
	if (NewScreen && IsActivated())
	{
		NewScreen->OnDeactivated().AddUObject(this, &ThisClass::HandleScreenDeactivated);
	}
}

void UInventoryItemMenuWidget::HandleScreenDeactivated()
{
	// The game closed the screen under the menu, such as for a cutscene, or the player closed it while the menu's own close still showed: nothing
	// of the menu outlives its screen.
	CloseMenuNow();
}

void UInventoryItemMenuWidget::NativePreConstruct()
{
	Super::NativePreConstruct();

	// In the designer, a button placed for an action looks as it does in the game.
	if (IsDesignTime())
	{
		TArray<UInventoryItemAction*> Gathered;
		GatherActions(Gathered);
		for (const UInventoryItemAction* Action : Gathered)
		{
			if (UCommonButtonBase* Button = FindPlacedButton(*Action))
			{
				ShowOnPlacedButton(*Action, *Button);
			}
		}
	}
}

void UInventoryItemMenuWidget::NativeOnActivated()
{
	Super::NativeOnActivated();

	RegistryListener.Bind(this, FOnInventoryRegistryChanged::FDelegate::CreateUObject(this, &ThisClass::HandleRegistryChanged));
	BindScreen(Screen.Get());
	if (UCommonInputSubsystem* Input = UCommonInputSubsystem::Get(GetOwningLocalPlayer()))
	{
		Input->OnInputMethodChangedNative.AddUObject(this, &ThisClass::HandleInputMethodChanged);
	}
}

void UInventoryItemMenuWidget::NativeOnDeactivated()
{
	PressedItemWidget.Reset();
	PressedItem = FInventoryItemHandle();
	RegistryListener.Unbind();
	if (UCommonInputSubsystem* Input = UCommonInputSubsystem::Get(GetOwningLocalPlayer()))
	{
		Input->OnInputMethodChangedNative.RemoveAll(this);
	}
	FTSTicker::GetCoreTicker().RemoveTicker(HoldCheckHandle);
	HoldCheckHandle = FTSTicker::FDelegateHandle();

	// Put aside under another menu, it follows its screen again should it show again. Closing, it does until its close is over.
	if (!IsClosing())
	{
		StopFollowingScreen();
	}

	// Choosing keeps the item selected while another one is picked for it. While the screen hears of this menu closing, it lets the item go
	// itself, once the highlight is back, so the item doesn't go dark for a moment before focus comes back to it.
	UInventoryUISubsystem* Interaction = GetInteraction();
	const UInventoryScreenWidget* ClosingScreen = Screen.Get();
	const bool bScreenLetsGo = ClosingScreen && OnDeactivated().IsBoundToObject(ClosingScreen);
	if (!bScreenLetsGo && Interaction && !Interaction->IsChoosingItem() && Interaction->GetSelectedItem() == Item)
	{
		Interaction->SetSelectedItem(FInventoryItemHandle());
	}

	Super::NativeOnDeactivated();
}

void UInventoryItemMenuWidget::NativeOnClosed()
{
	StopFollowingScreen();

	Super::NativeOnClosed();
}

UInventoryUISubsystem* UInventoryItemMenuWidget::GetInteraction() const
{
	return UInventoryUISubsystem::Get(GetOwningLocalPlayer());
}

void UInventoryItemMenuWidget::HandleRegistryChanged(const FInventoryChangeSet& Changes)
{
	// The item is gone, such as used up by the game behind the menu, so the menu goes as Back would close it. One already closing, such as
	// for the action that used the item up, carries on.
	const UInventorySubsystem* Inventory = UInventorySubsystem::Get(this);
	if (Item.IsSet() && Inventory && !Inventory->IsValidItem(Item))
	{
		CloseMenu();
	}
}

// Actions
FInventoryItemActionContext UInventoryItemMenuWidget::GetActionContext() const
{
	FInventoryItemActionContext Context;
	Context.Item = Item;
	Context.Player = GetOwningPlayer();
	Context.Screen = Screen.Get();
	Context.Menu = const_cast<UInventoryItemMenuWidget*>(this);
	return Context;
}

void UInventoryItemMenuWidget::GatherActions(TArray<UInventoryItemAction*>& OutActions) const
{
	if (ActionSet)
	{
		for (UInventoryItemAction* Action : ActionSet->Actions)
		{
			if (Action)
			{
				OutActions.Add(Action);
			}
		}
	}
	for (UInventoryItemAction* Action : Actions)
	{
		if (Action)
		{
			OutActions.Add(Action);
		}
	}
}

UCommonButtonBase* UInventoryItemMenuWidget::FindPlacedButton(const UInventoryItemAction& Action) const
{
	return WidgetTree && !Action.ButtonName.IsNone() ? Cast<UCommonButtonBase>(WidgetTree->FindWidget(Action.ButtonName)) : nullptr;
}

void UInventoryItemMenuWidget::ShowOnPlacedButton(const UInventoryItemAction& Action, UCommonButtonBase& Button)
{
	UModularButton* ModularButton = Cast<UModularButton>(&Button);
	if (ModularButton && !Action.DisplayName.IsEmpty())
	{
		ModularButton->SetLabelText(Action.DisplayName);
	}
	if (ModularButton && Action.Icon)
	{
		ModularButton->SetIconTexture(Action.Icon);
	}
}

void UInventoryItemMenuWidget::RefreshActions()
{
	ClearHighlight();
	ClearActionButtons();

	TArray<UInventoryItemAction*> Gathered;
	GatherActions(Gathered);
	const FInventoryItemActionContext Context = GetActionContext();
	for (UInventoryItemAction* Action : Gathered)
	{
		// An action whose Item Filter leaves the item out isn't for it at all, so it isn't shown even disabled.
		const bool bApplies = Action->AppliesTo(Context);
		const bool bAvailable = bApplies && Action->CanRunFor(Context);
		const bool bShown = bAvailable || (bApplies && Action->WhenUnavailable == EInventoryActionUnavailable::ShowDisabled);

		UCommonButtonBase* Button = FindPlacedButton(*Action);
		if (Button)
		{
			Button->SetVisibility(bShown ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		}
		else if (bShown && !Action->ButtonName.IsNone())
		{
			UE_LOG(LogInventory, Warning, TEXT("[Inventory UI] %s: no button named %s for the action %s."),
				*GetPathNameSafe(this), *Action->ButtonName.ToString(), *GetNameSafe(Action));
		}
		if (!Button && bShown)
		{
			if (UInventoryItemActionButton* Made = ActionButtonClass && ActionPanel ? CreateWidget<UInventoryItemActionButton>(this, ActionButtonClass) : nullptr)
			{
				// Only what the action has shows on it. A name and a picture of its class's own are there to lay it out in the designer.
				Made->SetLabelText(FText::GetEmpty());
				Made->SetIconTexture(nullptr);
				ActionPanel->AddChild(Made);
				MadeActionButtons.Add(Made);
				Button = Made;
			}
			else
			{
				UE_LOG(LogInventory, Warning, TEXT("[Inventory UI] %s: nowhere to list the action %s. Give the menu an Action Panel and an Action Button Class."),
					*GetPathNameSafe(this), *GetNameSafe(Action));
			}
		}
		if (!Button || !bShown)
		{
			continue;
		}

		const FText Reason = bAvailable ? FText::GetEmpty() : Action->GetUnavailableReasonFor(Context);
		if (UInventoryItemActionButton* ActionButton = Cast<UInventoryItemActionButton>(Button))
		{
			ActionButton->SetAction(Action, Action->DisplayName, bAvailable, Reason);
		}
		else
		{
			ShowOnPlacedButton(*Action, *Button);
			Button->SetIsLocked(!bAvailable);
		}
		if (Action->InputAction)
		{
			Button->SetTriggeringEnhancedInputAction(Action->InputAction);
		}

		// A yes or no can be asked by holding the action's button instead, as Confirm By, or else the menu's Confirm Style, says. Not while it
		// can't run, so a press says why at once.
		const bool bWantsHold = bAvailable && Action->Prompt == EInventoryActionPrompt::Confirm
			&& ModularUI::ResolveConfirmStyle(Action->ConfirmBy, ConfirmStyle) == EModularConfirmStyle::Hold;
		const bool bConfirmsByHold = SetEntryConfirmsByHold(*Button, bWantsHold);

		// The mouse and focus highlight it as they reach it, as they do any entry.
		const int32 Index = ShownActions.Num();
		Button->OnClicked().AddUObject(this, &ThisClass::HandleActionClicked, Index);
		Button->OnLockClicked().AddUObject(this, &ThisClass::HandleActionClicked, Index);

		FShownAction& Shown = ShownActions.AddDefaulted_GetRef();
		Shown.Action = Action;
		Shown.Button = Button;
		Shown.bAvailable = bAvailable;
		Shown.UnavailableReason = Reason;
		Shown.bWantsHold = bWantsHold;
		Shown.bConfirmsByHold = bConfirmsByHold;
	}

	// Listed again while open: the first entry on screen, not the first listed, is highlighted again. Opening does this itself.
	if (IsActivated() && !IsClosing())
	{
		HighlightEntry(Cast<UCommonButtonBase>(FindFocusTarget()), /*bFocus*/ false);
		FocusDesiredTarget();
	}
}

bool UInventoryItemMenuWidget::CanOpenFor(const FInventoryItemActionContext& Context) const
{
	TArray<UInventoryItemAction*> Gathered;
	GatherActions(Gathered);
	return Gathered.IsEmpty() || Gathered.ContainsByPredicate([&Context](const UInventoryItemAction* Action)
	{
		return Action->AppliesTo(Context) && (Action->WhenUnavailable == EInventoryActionUnavailable::ShowDisabled || Action->CanRunFor(Context));
	});
}

void UInventoryItemMenuWidget::ClearActionButtons()
{
	// The stack reuses menus: buttons made for the last item go, and placed ones forget it.
	for (const FShownAction& Shown : ShownActions)
	{
		if (UCommonButtonBase* Button = Shown.Button.Get())
		{
			Button->OnClicked().RemoveAll(this);
			Button->OnLockClicked().RemoveAll(this);
		}
	}
	ShownActions.Reset();

	for (UInventoryItemActionButton* Made : MadeActionButtons)
	{
		if (Made)
		{
			Made->RemoveFromParent();
		}
	}
	MadeActionButtons.Reset();
}

const UInventoryItemMenuWidget::FShownAction* UInventoryItemMenuWidget::FindShownAction(const UCommonButtonBase* Button) const
{
	return Button ? ShownActions.FindByPredicate([Button](const FShownAction& Shown) { return Shown.Button.Get() == Button; }) : nullptr;
}

FText UInventoryItemMenuWidget::GetEntryDescription(UCommonButtonBase* Entry) const
{
	// What the action does, or why it can't run now.
	if (const FShownAction* Shown = FindShownAction(Entry))
	{
		const UInventoryItemAction* Action = Shown->Action.Get();
		const bool bShowReason = !Shown->bAvailable && !Shown->UnavailableReason.IsEmpty();
		return bShowReason ? Shown->UnavailableReason : Action ? Action->Description : FText::GetEmpty();
	}
	return Super::GetEntryDescription(Entry);
}

UWidget* UInventoryItemMenuWidget::GetEntriesWidget() const
{
	return ActionPanel ? ActionPanel.Get() : Super::GetEntriesWidget();
}

UModularActivatableWidget* UInventoryItemMenuWidget::FindDescriptionScreen() const
{
	// The inventory screen the menu is for, wherever the menu was anchored.
	UInventoryScreenWidget* MenuScreen = Screen.Get();
	return MenuScreen && MenuScreen->HasDescriptionLine() ? MenuScreen : Super::FindDescriptionScreen();
}

void UInventoryItemMenuWidget::HandleActionClicked(int32 Index)
{
	if (IsClosing() || IsPrompting() || !ShownActions.IsValidIndex(Index))
	{
		return;
	}

	// What can run may have changed since the menu opened.
	const FShownAction Shown = ShownActions[Index];
	UInventoryItemAction* Action = Shown.Action.Get();
	const FInventoryItemActionContext Context = GetActionContext();
	if (!Action || !Shown.bAvailable || !Action->CanRunFor(Context))
	{
		const FText Reason = Action ? Action->GetUnavailableReasonFor(Context) : FText::GetEmpty();
		if (!Reason.IsEmpty())
		{
			DescribeHighlightedEntry(Reason);
		}
		return;
	}

	// One that confirms by being held was held to be clicked at all, so it runs without its question.
	if (Action->Prompt == EInventoryActionPrompt::None || Shown.bConfirmsByHold)
	{
		RunAction(Action, 0);
		return;
	}

	// Asked as Prompt Presentation says, or, without anywhere to ask, answered yes at once with the count the prompt would start at.
	const TWeakObjectPtr<ThisClass> WeakThis = this;
	const TWeakObjectPtr<UInventoryItemAction> WeakAction = Action;
	ShowPrompt(MakePromptRequest(*Action, Context), [WeakThis, WeakAction](bool bConfirmed, int32 Count, FName Answer)
	{
		ThisClass* Menu = WeakThis.Get();
		UInventoryItemAction* Asked = WeakAction.Get();
		if (Menu && Asked && bConfirmed && Menu->IsActivated() && !Menu->IsClosing())
		{
			Menu->RunAction(Asked, Count);
		}
	});
}

FModularPromptRequest UInventoryItemMenuWidget::MakePromptRequest(const UInventoryItemAction& Action, const FInventoryItemActionContext& Context) const
{
	const UInventorySubsystem* Inventory = UInventorySubsystem::Get(this);
	const UInventoryItemDefinition* Definition = Inventory ? Inventory->GetItemDefinition(Context.Item) : nullptr;
	const FText ItemName = Definition ? Definition->DisplayName : FText::GetEmpty();

	FModularPromptRequest Request;
	Request.Kind = Action.Prompt == EInventoryActionPrompt::Quantity ? EModularPromptKind::Quantity : EModularPromptKind::Confirm;
	Request.Title = ItemName;
	Request.ConfirmLabel = Action.PromptConfirmLabel;

	// {Count} and {Max} stay as they are, for the prompt to fill in as the count changes.
	Request.Message = FText::FormatNamed(Action.PromptText, TEXT("Item"), ItemName);

	if (Request.Kind == EModularPromptKind::Quantity)
	{
		Action.GetQuantityRangeFor(Context, Request.MinCount, Request.MaxCount, Request.DefaultCount);
	}
	return Request;
}

void UInventoryItemMenuWidget::RunAction(UInventoryItemAction* Action, int32 Count)
{
	FInventoryItemActionContext Context = GetActionContext();
	Context.Count = Count;
	const TWeakObjectPtr<UInventoryItemAction> WeakAction = Action;
	TFunction<void()> Run = [WeakAction, Context]()
	{
		// Asked again as it runs, as the close may have taken a while.
		UInventoryItemAction* ToRun = WeakAction.Get();
		if (ToRun && ToRun->CanRunFor(Context))
		{
			ToRun->RunFor(Context);
		}
	};

	if (Action->bKeepsMenuOpen)
	{
		// Listed again for the item as the action left it, with the action still highlighted, unless running it closed the menu, such as by
		// using the item up. A prompt it was asked in goes once this returns.
		Run();
		if (IsActivated() && !IsClosing())
		{
			RefreshActions();
			PlaceMenu();
			if (const FShownAction* Ran = ShownActions.FindByPredicate([&WeakAction](const FShownAction& Shown) { return Shown.Action == WeakAction; }))
			{
				HighlightEntry(Ran->Button.Get(), /*bFocus*/ false);
			}
		}
		return;
	}

	if (ActionTiming == EInventoryMenuActionTiming::AfterMenuCloses)
	{
		// The menu closes first, so the screen has focus again for whatever the action starts, such as choosing another item.
		CloseWidgetThen(MoveTemp(Run));
		return;
	}

	// The menu starts to close first, so it takes no more input and the screen's description is back, and a menu the action opens, such as
	// Assign Shortcut's, replaces it at once. Only that menu's Open Sound plays then, so this one's Close Sound waits until the action has run,
	// and plays only if the menu's own close still shows.
	CloseWidgetThen(TFunction<void()>(), /*bPlayCloseSound*/ false);
	Run();
	if (IsClosing() && CloseSound)
	{
		UGameplayStatics::PlaySound2D(this, CloseSound);
	}
}

void UInventoryItemMenuWidget::HandleInputMethodChanged(ECommonInputType InputType)
{
	// Checked on the next frame, once the buttons have taken the new input method's hold time.
	FTSTicker::GetCoreTicker().RemoveTicker(HoldCheckHandle);
	HoldCheckHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float)
	{
		HoldCheckHandle = FTSTicker::FDelegateHandle();
		RefreshHoldConfirms();
		return false;
	}));
}

void UInventoryItemMenuWidget::RefreshHoldConfirms()
{
	if (!IsActivated() || IsClosing() || IsPrompting())
	{
		return;
	}

	// Each action to be held to confirm is held where the input method in use has a hold time, and asks with its prompt where it hasn't.
	UCommonButtonBase* Highlighted = GetHighlightedEntry();
	bool bHighlightedChanged = false;
	for (FShownAction& Shown : ShownActions)
	{
		UCommonButtonBase* Button = Shown.Button.Get();
		if (!Button || !Shown.bWantsHold)
		{
			continue;
		}
		const bool bConfirmsByHold = SetEntryConfirmsByHold(*Button, true);
		bHighlightedChanged |= bConfirmsByHold != Shown.bConfirmsByHold && Button == Highlighted;
		Shown.bConfirmsByHold = bConfirmsByHold;
	}

	// The highlighted action says whether it's to be held where it says what it does, so it's described again.
	if (bHighlightedChanged)
	{
		ClearHighlight();
		HighlightEntry(Highlighted, /*bFocus*/ false);
	}
}

// Mouse: Outside Click and Right Click decide what a press off the menu does, as for any context menu. A press passed through goes on to
// the item under it, as if the menu weren't open: a left press then waits, as the item would, to see whether it ends in a click or a drag,
// and a right press reaches the item at once.
// The screen may open another menu as the press reaches an item, perhaps this same one again, so nothing here is touched after that.
FReply UInventoryItemMenuWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	// A new press forgets the last one's item, whatever it became.
	PressedItemWidget.Reset();
	PressedItem = FInventoryItemHandle();
	return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

bool UInventoryItemMenuWidget::PassPressThrough(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent, FReply& OutReply)
{
	// Only the left and right buttons reach items. The others, such as the middle one, only close the menu.
	const FKey Button = InMouseEvent.GetEffectingButton();
	const bool bLeft = Button == EKeys::LeftMouseButton;
	const bool bRight = Button == EKeys::RightMouseButton;
	UInventoryItemWidget* ItemWidget = bLeft || bRight ? FindItemWidgetUnder(InMouseEvent.GetScreenSpacePosition()) : nullptr;
	if (!ItemWidget)
	{
		return false;
	}

	if (bLeft)
	{
		PressedItemWidget = ItemWidget;
		PressedItem = ItemWidget->GetItem();
		OutReply = FReply::Handled().DetectDrag(TakeWidget(), EKeys::LeftMouseButton);
		return true;
	}

	// A right-click that would only open a menu for this menu's item again only closes this one. The menu covered the item, so the item
	// takes the hover first.
	UInventoryUISubsystem* Interaction = GetInteraction();
	if (!Interaction || WouldReopen(ItemWidget, Interaction->GetStyle().RightClick))
	{
		return false;
	}
	CloseMenuNow();
	Interaction->SetHoveredItem(ItemWidget->GetItem());
	ItemWidget->RightClick(InMouseEvent);
	OutReply = FReply::Handled();
	return true;
}

FReply UInventoryItemMenuWidget::NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	UInventoryItemWidget* ItemWidget = InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton ? TakePressedItemWidget() : nullptr;
	if (!ItemWidget || IsClosing())
	{
		return Super::NativeOnMouseButtonUp(InGeometry, InMouseEvent);
	}

	// The press closes the menu, and is a click on the item if it's let go over it, as a click must start and end on the item. A click that
	// would only open a menu for this menu's item again leaves it closed. The menu covered the item, so the item takes the hover first.
	UInventoryUISubsystem* Interaction = GetInteraction();
	const bool bClicked = Interaction && ItemWidget->GetCachedGeometry().IsUnderLocation(InMouseEvent.GetScreenSpacePosition())
		&& !WouldReopen(ItemWidget, Interaction->GetStyle().LeftClick);
	CloseMenuNow();
	if (bClicked)
	{
		Interaction->SetHoveredItem(ItemWidget->GetItem());
		ItemWidget->Click(InMouseEvent);
	}
	return FReply::Handled();
}

void UInventoryItemMenuWidget::NativeOnOpeningDoubleClick(const FPointerEvent& MouseEvent)
{
	Super::NativeOnOpeningDoubleClick(MouseEvent);

	// The second click of the click that opened the menu, on the menu's own item: a double-click, one gesture to the player. With the style's
	// Double Click set, it's what the player meant, so it goes to the item; with Double Click None, the menu stays open.
	const UInventoryUISubsystem* Interaction = GetInteraction();
	const bool bDoubleClicks = Interaction && Interaction->GetStyle().DoubleClick != EInventoryItemPress::None;
	const FVector2D Position = MouseEvent.GetScreenSpacePosition();
	UInventoryItemWidget* ItemWidget = bDoubleClicks && !IsClosing() && !IsPrompting() && !IsOnMenu(Position) ? FindItemWidgetUnder(Position) : nullptr;
	if (ItemWidget && ItemWidget == GetAnchorWidget())
	{
		CloseMenuNow();
		ItemWidget->DoubleClick(MouseEvent);
	}
}

FReply UInventoryItemMenuWidget::NativeOnMouseButtonDoubleClick(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (IsClosing())
	{
		return FReply::Handled();
	}

	// The second click of a double-click on the menu's own item, whose first click opened the menu: the double-click is the item's.
	const FVector2D Position = InMouseEvent.GetScreenSpacePosition();
	const UInventoryUISubsystem* Interaction = GetInteraction();
	const bool bDoubleClicks = Interaction && Interaction->GetStyle().DoubleClick != EInventoryItemPress::None;
	const bool bLeft = InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton;
	UInventoryItemWidget* ItemWidget = bLeft && bDoubleClicks && !IsPrompting() && !IsOnMenu(Position) ? FindItemWidgetUnder(Position) : nullptr;
	if (ItemWidget && ItemWidget == GetAnchorWidget())
	{
		CloseMenuNow();
		ItemWidget->DoubleClick(InMouseEvent);
		return FReply::Handled();
	}

	// Otherwise it's a press like any other.
	return NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

void UInventoryItemMenuWidget::NativeOnDragDetected(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent, UDragDropOperation*& OutOperation)
{
	// The press became a drag of the item it was on: the drag picks the item up, as it does without a menu, and the menu closes. Should it turn
	// out to be a click, it does what a click on the item does here: with this menu's own item, which it would only open again, nothing more.
	UInventoryUISubsystem* Interaction = GetInteraction();
	UInventoryItemWidget* ItemWidget = TakePressedItemWidget();
	if (!Interaction || !ItemWidget || IsClosing())
	{
		return;
	}

	Interaction->SetHoveredItem(ItemWidget->GetItem());
	OutOperation = ItemWidget->BeginMouseDrag(InMouseEvent, /*bMayBeClick*/ !WouldReopen(ItemWidget, Interaction->GetStyle().LeftClick));
	if (OutOperation)
	{
		CloseMenuNow();
		return;
	}

	// An item that can't be picked up starts no drag, so the press goes on, and closes the menu as it's let go.
	PressedItemWidget = ItemWidget;
	PressedItem = ItemWidget->GetItem();
}

UInventoryItemWidget* UInventoryItemMenuWidget::FindItemWidgetUnder(const FVector2D& ScreenPosition) const
{
	// A pooled item widget may show another item by now.
	UInventoryItemWidget* AnchorItemWidget = Cast<UInventoryItemWidget>(GetAnchorWidget());
	if (AnchorItemWidget && AnchorItemWidget->GetItem() == Item && GetAnchorBox().IsInside(ScreenPosition))
	{
		return AnchorItemWidget;
	}

	const UInventoryScreenWidget* ShownOn = Screen.Get();
	return ShownOn ? ShownOn->FindItemWidgetAt(ScreenPosition) : nullptr;
}

bool UInventoryItemMenuWidget::WouldReopen(const UInventoryItemWidget* ItemWidget, EInventoryItemPress Press) const
{
	return Press == EInventoryItemPress::OpenItemMenu && ItemWidget && Item.IsSet() && ItemWidget->GetItem() == Item;
}

UInventoryItemWidget* UInventoryItemMenuWidget::TakePressedItemWidget()
{
	UInventoryItemWidget* ItemWidget = PressedItemWidget.Get();
	const bool bSameItem = ItemWidget && PressedItem.IsSet() && ItemWidget->GetItem() == PressedItem;
	PressedItemWidget.Reset();
	PressedItem = FInventoryItemHandle();
	return bSameItem ? ItemWidget : nullptr;
}
