#include "Widgets/ModularTabListWidget.h"

#include "CommonActivatableWidget.h"
#include "CommonAnimatedSwitcher.h"
#include "CommonButtonBase.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/PanelWidget.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/Texture2D.h"
#include "Input/CommonUIInputTypes.h"

#if WITH_EDITOR
#include "Editor/WidgetCompilerLog.h"
#endif

#include "InputAction.h"
#include "ModularActivatableWidget.h"
#include "ModularUI.h"
#include "ModularUICompile.h"
#include "ModularUIFocus.h"
#include "ModularUIInput.h"
#include "Widgets/ModularPageSwitcher.h"
#include "Widgets/ModularTabButton.h"
#include "Widgets/SWidget.h"

namespace
{
	/** Whether a widget has been on the screen since it was built, though something else shows in its place by now. */
	bool HasBeenDrawn(const UWidget& Widget)
	{
		const TSharedPtr<SWidget> SlateWidget = Widget.GetCachedWidget();
		return SlateWidget && !SlateWidget->GetTickSpaceGeometry().GetLocalSize().IsZero();
	}
}

UModularTabListWidget::UModularTabListWidget(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bAutoListenForInput = true;
}

#if WITH_EDITOR
#define LOCTEXT_NAMESPACE "ModularTabListWidget"

void UModularTabListWidget::ValidateCompiledDefaults(IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledDefaults(CompileLog);

	// Tabs are often set where the tab list is placed, so one without any is no mistake.
	if (!TabButtonClass && !Tabs.IsEmpty())
	{
		CompileLog.Warning(FText::Format(LOCTEXT("NoTabButtonClass", "{0} has Tabs but no Tab Button Class, so none of its tabs show. Set it to a widget whose parent class is Modular Tab Button."),
			ModularUI::GetNameInMessage(*this)));
	}

	TSet<FName> TabIds;
	for (int32 Index = 0; Index < Tabs.Num(); ++Index)
	{
		const FName TabId = MakeTabId(Index);
		if (TabIds.Contains(TabId))
		{
			CompileLog.Warning(FText::Format(LOCTEXT("SameTabId", "{0} has more than one tab with the Tab Id {1}. Only the first of them shows, so the other's page can't be opened. Give each tab a Tab Id of its own, or leave it None."),
				ModularUI::GetNameInMessage(*this), FText::FromName(TabId)));
		}
		TabIds.Add(TabId);
	}
}

#undef LOCTEXT_NAMESPACE
#endif

int32 UModularTabListWidget::GetOpenTabIndex() const
{
	return GetTabIndexOf(GetActiveTab());
}

bool UModularTabListWidget::OpenTabAtIndex(int32 Index, bool bSuppressClickFeedback)
{
	return Tabs.IsValidIndex(Index) && SelectTabByID(MakeTabId(Index), bSuppressClickFeedback);
}

FName UModularTabListWidget::MakeTabId(int32 Index) const
{
	return Tabs[Index].TabId.IsNone() ? FName(*FString::Printf(TEXT("Tab%d"), Index)) : Tabs[Index].TabId;
}

int32 UModularTabListWidget::GetTabIndexOf(FName TabId) const
{
	for (int32 Index = 0; !TabId.IsNone() && Index < Tabs.Num(); ++Index)
	{
		if (MakeTabId(Index) == TabId)
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

const UInputAction* UModularTabListWidget::GetNextTabEnhancedInputAction() const
{
	return NextTabEnhancedInputAction.Get();
}

const UInputAction* UModularTabListWidget::GetPreviousTabEnhancedInputAction() const
{
	return PreviousTabEnhancedInputAction.Get();
}

UWidget* UModularTabListWidget::GetTabPage(FName TabId) const
{
	const UCommonAnimatedSwitcher* Switcher = const_cast<UModularTabListWidget*>(this)->GetLinkedSwitcher();
	const int32 Index = GetTabIndexOf(TabId);
	return Switcher && Index != INDEX_NONE ? Switcher->GetWidgetAtIndex(Index) : nullptr;
}

void UModularTabListWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	OnTabSelected.AddUniqueDynamic(this, &ThisClass::HandleTabSelected);

	// Each tab's own key, bound while the screen the tab list is on is active, as Next Tab and Previous Tab are.
	for (int32 Index = 0; Index < Tabs.Num(); ++Index)
	{
		ModularUI::RegisterInputAction([this](const FBindUIActionArgs& Args) { return RegisterUIActionBinding(Args); }, *this, Tabs[Index].ShortcutInputAction,
			/*bDisplayInActionBar*/ false, FSimpleDelegate::CreateUObject(this, &ThisClass::HandleTabShortcut, Index));
	}
}

void UModularTabListWidget::NativePreConstruct()
{
	Super::NativePreConstruct();

#if WITH_EDITOR
	if (IsDesignTime())
	{
		RefreshDesignerPreview();
	}
#endif
}

void UModularTabListWidget::NativeConstruct()
{
	Super::NativeConstruct();

	RegisterTabs();
}

void UModularTabListWidget::NativeDestruct()
{
	ModularUI::CancelCallWhenDrawn(PageShownHandle);
	bHasShownPage = false;

	Super::NativeDestruct();
}

void UModularTabListWidget::UpdateBindings()
{
	// Common UI logs an error for each of the two keys that isn't set. A tab list with neither, such as one whose tabs only a click or a
	// shortcut opens, has nothing to listen for.
	if (NextTabEnhancedInputAction || PreviousTabEnhancedInputAction || !NextTabInputActionData.IsNull() || !PreviousTabInputActionData.IsNull())
	{
		Super::UpdateBindings();
	}
}

void UModularTabListWidget::HandlePreLinkedSwitcherChanged()
{
	if (UModularPageSwitcher* PageSwitcher = Cast<UModularPageSwitcher>(GetLinkedSwitcher()))
	{
		PageSwitcher->OnPageChanging.RemoveAll(this);
	}

	Super::HandlePreLinkedSwitcherChanged();
}

void UModularTabListWidget::HandlePostLinkedSwitcherChanged()
{
	// A Modular Page Switcher changes page at once, so it says where focus was on a page just before it goes.
	if (UModularPageSwitcher* PageSwitcher = Cast<UModularPageSwitcher>(GetLinkedSwitcher()))
	{
		PageSwitcher->OnPageChanging.RemoveAll(this);
		PageSwitcher->OnPageChanging.AddUObject(this, &ThisClass::HandlePageChanging);
	}

	// Linked before it's built, it registers its tabs as it's constructed.
	if (!IsDesignTime() && GetCachedWidget().IsValid())
	{
		RegisterTabs();
	}

	Super::HandlePostLinkedSwitcherChanged();
}

void UModularTabListWidget::RegisterTabs()
{
	UCommonAnimatedSwitcher* Switcher = GetLinkedSwitcher();
	if (!Switcher || Tabs.IsEmpty())
	{
		return;
	}
	if (!TabButtonClass)
	{
		UE_LOG(LogModularUI, Warning, TEXT("[Modular UI] %s has no Tab Button Class, so it shows no tabs."), *GetPathNameSafe(this));
		return;
	}

	for (int32 Index = 0; Index < Tabs.Num(); ++Index)
	{
		const FName TabId = MakeTabId(Index);
		UWidget* Page = Switcher->GetWidgetAtIndex(Index);
		if (!Page)
		{
			UE_LOG(LogModularUI, Warning, TEXT("[Modular UI] %s: the linked switcher has no page %d for the tab %s."), *GetPathNameSafe(this), Index, *TabId.ToString());
		}
		else if (!GetTabButtonBaseByID(TabId))
		{
			RegisterTab(TabId, TabButtonClass, Page);
		}
	}
}

void UModularTabListWidget::HandleTabCreation_Implementation(FName TabId, UCommonButtonBase* TabButton)
{
	Super::HandleTabCreation_Implementation(TabId, TabButton);

	const int32 Index = GetTabIndexOf(TabId);
	UModularTabButton* ModularTab = Cast<UModularTabButton>(TabButton);
	if (ModularTab && Tabs.IsValidIndex(Index))
	{
		ModularTab->SetLabelText(Tabs[Index].Label);
		ModularTab->SetIconTexture(Tabs[Index].Icon);
		ModularTab->SetDescription(Tabs[Index].Description);
	}
	if (TabButton)
	{
		AddToPanel(*TabButton);
	}
}

void UModularTabListWidget::AddToPanel(UCommonButtonBase& TabButton)
{
	UPanelSlot* ButtonSlot = TabButtonPanel ? TabButtonPanel->AddChild(&TabButton) : nullptr;
	if (UHorizontalBoxSlot* InRow = Cast<UHorizontalBoxSlot>(ButtonSlot))
	{
		InRow->SetPadding(TabPadding);
	}
	else if (UVerticalBoxSlot* InColumn = Cast<UVerticalBoxSlot>(ButtonSlot))
	{
		InColumn->SetPadding(TabPadding);
	}
}

void UModularTabListWidget::HandleTabShortcut(int32 Index)
{
	// Nothing while the screen goes. Pressed again on its own open tab, it closes the screen, as the key that opened it there would.
	UModularActivatableWidget* Screen = ModularUI::FindEnclosing<UModularActivatableWidget>(*this);
	if (!Tabs.IsValidIndex(Index) || (Screen && Screen->IsClosing()))
	{
		return;
	}
	if (GetOpenTabIndex() != Index)
	{
		OpenTabAtIndex(Index);
	}
	else if (bShortcutTogglesScreen && Screen)
	{
		Screen->CloseWidget();
	}
}

void UModularTabListWidget::HandlePageChanging(UWidget* LeavingPage, UWidget* NewPage)
{
	RememberFocusOnShownTab();
}

void UModularTabListWidget::RememberFocusOnShownTab()
{
	UWidget* ShownPage = !ShownTabId.IsNone() ? GetTabPage(ShownTabId) : nullptr;
	if (UWidget* Focused = ShownPage ? ModularUI::FindFocusedWidgetIn(*ShownPage, GetOwningLocalPlayer()) : nullptr)
	{
		LastFocused.Add(ShownTabId, Focused);
	}
}

void UModularTabListWidget::HandleTabSelected(FName TabId)
{
	// Where focus is on the page being left, if it's still up, as an animated switcher keeps it until its transition is half done. A Modular
	// Page Switcher said so already, just before it changed pages, and nothing found now replaces that.
	if (const UWidget* LeftPage = !ShownTabId.IsNone() && ShownTabId != TabId ? GetTabPage(ShownTabId) : nullptr)
	{
		RememberFocusOnShownTab();
		bHasShownPage = bHasShownPage || HasBeenDrawn(*LeftPage);
	}
	ShownTabId = TabId;

	// Once the new page is drawn, focus goes into it, and whoever listens hears it's shown. However long the switcher takes to bring it in.
	UWidget* Page = GetTabPage(TabId);
	ModularUI::CallWhenDrawn(PageShownHandle, *this, Page, [this, TabId, bOpensOnPage = !bHasShownPage](UWidget& Shown)
	{
		if (ShownTabId != TabId)
		{
			return;
		}

		// On a screen that has closed meanwhile, the page is only drawn for as long as the close shows. Focus stays with what's under the screen.
		if (bFocusPages && !ModularUI::FindClosingMenu(*this))
		{
			// On the page a screen opens on, the screen starts where it says itself, or on its first control.
			UModularActivatableWidget* Screen = bOpensOnPage ? nullptr : ModularUI::FindEnclosing<UModularActivatableWidget>(*this);
			if (UWidget* Target = FindFocusTarget(TabId, Shown))
			{
				Target->SetFocus();
			}
			else if (Screen)
			{
				Screen->StartOnPage(Shown);
			}
			if (Screen)
			{
				Screen->ForgetHiddenHighlight();
			}
		}
		OnTabPageShown.Broadcast(TabId, &Shown);
	}, ModularUI::PageDrawnTimeout);
}

UWidget* UModularTabListWidget::FindFocusTarget(FName TabId, UWidget& Page) const
{
	// The screen the tab list is on may keep where it was on a page itself, such as an inventory's highlight: then it says, so focus comes back
	// to the one place both would give it.
	if (const UModularActivatableWidget* Screen = ModularUI::FindEnclosing<UModularActivatableWidget>(*this))
	{
		if (UWidget* ScreenTarget = Screen->GetPageFocusTarget(Page))
		{
			return ScreenTarget;
		}
	}

	// Back to the user widget that focus was on, or in, such as a row around a slider, which takes it. For a slider straight on the page, that's
	// the page itself, which starts afresh.
	const TWeakObjectPtr<UWidget>* Remembered = LastFocused.Find(TabId);
	UWidget* Last = Remembered ? Remembered->Get() : nullptr;
	if (Last && Last != &Page && Last->IsVisible() && Last->GetIsEnabled() && ModularUI::IsWidgetDrawn(*Last))
	{
		if (UWidget* Back = Last->GetCachedWidget()->SupportsKeyboardFocus() ? Last : ModularUI::FindFirstFocusableWidget(*Last))
		{
			return Back;
		}
	}

	const int32 Index = GetTabIndexOf(TabId);
	if (UWidget* Named = Tabs.IsValidIndex(Index) ? ModularUI::FindWidgetByName(Page, Tabs[Index].FocusWidget) : nullptr)
	{
		return Named;
	}

	// A Modular Activatable Widget says itself where it starts: Get Desired Focus Target can be what's lit beside it, as Common UI asks.
	if (const UModularActivatableWidget* ModularPage = Cast<UModularActivatableWidget>(&Page))
	{
		return ModularPage->FindFocusTarget();
	}
	const UCommonActivatableWidget* ActivatablePage = Cast<UCommonActivatableWidget>(&Page);
	return ActivatablePage ? ActivatablePage->GetDesiredFocusTarget() : nullptr;
}

#if WITH_EDITOR
void UModularTabListWidget::RefreshDesignerPreview()
{
	if (!TabButtonPanel)
	{
		return;
	}

	// Built afresh each time, as the designer runs this again whenever the widget changes.
	TabButtonPanel->ClearChildren();
	for (int32 Index = 0; TabButtonClass && Index < Tabs.Num(); ++Index)
	{
		UModularTabButton* Preview = CreateWidget<UModularTabButton>(this, TabButtonClass);
		if (!Preview)
		{
			continue;
		}
		Preview->SetDesignerFlags(GetDesignerFlags());
		Preview->SetLabelText(Tabs[Index].Label);
		Preview->SetIconTexture(Tabs[Index].Icon);
		Preview->SetIsSelectable(true);
		Preview->SetIsSelected(Index == 0, false);
		AddToPanel(*Preview);
	}
}
#endif
