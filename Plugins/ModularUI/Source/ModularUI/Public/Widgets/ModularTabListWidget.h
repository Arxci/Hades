#pragma once

#include "CoreMinimal.h"

#include "CommonTabListWidgetBase.h"
#include "Containers/Ticker.h"

#include "ModularTabListWidget.generated.h"

class UCommonButtonBase;
class UInputAction;
class UModularTabButton;
class UPanelWidget;
class UTexture2D;


/** One tab of a Modular Tab List, and the page it opens. */
USTRUCT(BlueprintType)
struct MODULARUI_API FModularTabDescriptor
{
	GENERATED_BODY()

	/** What Select Tab By ID and On Tab Selected know the tab as. None names it by its index, such as Tab0. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tab")
	FName TabId;

	/** What the tab's button says. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tab")
	FText Label;

	/** None makes a text-only tab. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tab")
	TObjectPtr<UTexture2D> Icon;

	/**
	 * What the tab's page is for, such as "Combine items to make new ones.", shown in the Description Text of the screen the tab list is on
	 * while the pointer is on the tab and nothing on the screen shows the highlight, so the line describes the highlight whenever there is one.
	 * Needs a Tab Button Class that's a Modular Tab Button.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tab", meta = (MultiLine = true))
	FText Description;

	/**
	 * Where focus goes as the tab's page shows, the first time or when the widget focused last is gone: the widget with this name in the
	 * page, in the page's own designer when it's a widget of its own. None starts where an activatable page says itself, or else on the page's
	 * first control, such as a button or a slider. A page to type on has to name its field here, as none gets focus by itself.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tab")
	FName FocusWidget;

	/**
	 * An input action that opens this tab directly while the tab list takes input, such as M for a map tab or C for a crafting tab, as Next
	 * Tab and Previous Tab move between tabs. Pressed while the tab is open already, it closes the screen with Shortcut Toggles Screen.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Tab")
	TObjectPtr<const UInputAction> ShortcutInputAction;
};


DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FModularTabPageShownSignature, FName, TabId, UWidget*, Page);


/**
 * Common UI's tab list, set up in the designer: a Tab Button Class button in Tab Button Panel for each of Tabs, opening the page at the same
 * index in the linked switcher: a Modular Page Switcher, which brings each page in with a quick transition of its own, or any Common Animated
 * Switcher. A Modular Activatable Widget links the two by itself when they're named TabList and Pages. Anywhere else, link them with Set Linked
 * Switcher. The tab list's Next Tab Enhanced Input Action and Previous Tab Enhanced Input Action change tabs, and each tab's Shortcut Input
 * Action opens it directly. Auto Listen for Input starts on here, so the first two work without anything else.
 * As a page shows again, focus goes back to where it was when the player left it, so a gamepad player picks up where they were. A Modular
 * Page Switcher says where focus was as each page is left. With another switcher, its Transition Duration keeps the old page up long enough
 * to see where focus was; without one, focus goes to the tab's Focus Widget instead.
 */
UCLASS(Abstract, PrioritizeCategories = ("TabList"), meta = (DisableNativeTick))
class MODULARUI_API UModularTabListWidget : public UCommonTabListWidgetBase
{
	GENERATED_BODY()

public:
	UModularTabListWidget(const FObjectInitializer& ObjectInitializer);

#if WITH_EDITOR
	virtual void ValidateCompiledDefaults(class IWidgetCompilerLog& CompileLog) const override;
#endif

	/** The open tab's index in Tabs, or -1. */
	UFUNCTION(BlueprintPure, Category = "Tab List")
	int32 GetOpenTabIndex() const;

	/** The tab's index in Tabs, or -1. */
	UFUNCTION(BlueprintPure, Category = "Tab List")
	int32 GetTabIndexOf(FName TabId) const;

	UFUNCTION(BlueprintCallable, Category = "Tab List")
	bool OpenTabAtIndex(int32 Index, bool bSuppressClickFeedback = false);

	/** The page the tab opens in the linked switcher, or null. */
	UFUNCTION(BlueprintPure, Category = "Tab List")
	UWidget* GetTabPage(FName TabId) const;

	/** The Next Tab and Previous Tab keys: the tab list's Next Tab Enhanced Input Action and Previous Tab Enhanced Input Action. */
	const UInputAction* GetNextTabEnhancedInputAction() const;
	const UInputAction* GetPreviousTabEnhancedInputAction() const;

	/** A tab's page is drawn after it was opened, and focus has gone into it. For what else should happen as a page shows, such as aiming at an item. */
	UPROPERTY(BlueprintAssignable, Category = "Tab List")
	FModularTabPageShownSignature OnTabPageShown;

protected:
	//~ Begin UUserWidget Interface
	virtual void NativeOnInitialized() override;
	virtual void NativePreConstruct() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	//~ End UUserWidget Interface

	//~ Begin UCommonTabListWidgetBase Interface
	virtual void UpdateBindings() override;
	virtual void HandlePreLinkedSwitcherChanged() override;
	virtual void HandlePostLinkedSwitcherChanged() override;
	virtual void HandleTabCreation_Implementation(FName TabId, UCommonButtonBase* TabButton) override;
	//~ End UCommonTabListWidgetBase Interface

	/** In the order of the pages they open. */
	UPROPERTY(EditAnywhere, Category = "Tab List", meta = (TitleProperty = "Label"))
	TArray<FModularTabDescriptor> Tabs;

	/** The button made for each of Tabs, a widget whose parent class is Modular Tab Button. Without one, no tab shows. */
	UPROPERTY(EditAnywhere, Category = "Tab List")
	TSubclassOf<UModularTabButton> TabButtonClass;

	/** Space around each tab button, such as to keep tabs apart. For a Tab Button Panel that's a Horizontal Box or a Vertical Box. */
	UPROPERTY(EditAnywhere, Category = "Tab List")
	FMargin TabPadding;

	/**
	 * As a page shows, focus goes into it: where the screen the tab list is on says, for a screen that keeps where it was on a page itself,
	 * such as an inventory screen's highlight; else back where it was when the player left that tab, or else where the tab's Focus Widget says.
	 * So no press reaches the page that was left. Off, focus is left to the pages.
	 */
	UPROPERTY(EditAnywhere, Category = "Tab List")
	bool bFocusPages = true;

	/**
	 * A tab's Shortcut Input Action pressed while its tab is open already closes the screen the tab list is on, so the key that opened the
	 * screen on that tab closes it again, as an inventory or map key does. Off, it does nothing then.
	 */
	UPROPERTY(EditAnywhere, Category = "Tab List")
	bool bShortcutTogglesScreen = true;

	/** Holds the tab buttons, such as a Horizontal Box. Leave it empty: they're made for it, and drawn in the designer with the first open. */
	UPROPERTY(BlueprintReadOnly, Category = "Tab List", meta = (BindWidget))
	TObjectPtr<UPanelWidget> TabButtonPanel;

private:
	UFUNCTION()
	void HandleTabSelected(FName TabId);

	/** A Modular Page Switcher is about to change pages: where focus is on the page being left, while it's still drawn. */
	void HandlePageChanging(UWidget* LeavingPage, UWidget* NewPage);

	void HandleTabShortcut(int32 Index);

	FName MakeTabId(int32 Index) const;
	void RegisterTabs();
	void AddToPanel(UCommonButtonBase& TabButton);

	/** Remembers the widget focused on the page of the tab shown now, if focus is on it. */
	void RememberFocusOnShownTab();

	/** Where focus goes as the tab's page shows: where it was left, else the tab's Focus Widget, else the page's own target. Null for none. */
	UWidget* FindFocusTarget(FName TabId, UWidget& Page) const;

#if WITH_EDITOR
	void RefreshDesignerPreview();
#endif

	/** The tab whose page shows now, and the widget focused last on each tab's page. */
	FName ShownTabId;
	TMap<FName, TWeakObjectPtr<UWidget>> LastFocused;
	FTSTicker::FDelegateHandle PageShownHandle;

	/** A page has been on the screen since the tab list was constructed. Until then, whichever is opened is the page the screen opens on. */
	bool bHasShownPage = false;
};
