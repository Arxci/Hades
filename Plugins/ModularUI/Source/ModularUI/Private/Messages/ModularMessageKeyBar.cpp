#include "Messages/ModularMessageKeyBar.h"

#include "Blueprint/UserWidget.h"
#include "CommonInputSubsystem.h"
#include "CommonInputTypeEnum.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "Widgets/SBoxPanel.h"

#if WITH_EDITOR
#include "Editor/WidgetCompilerLog.h"
#endif

#include "Messages/ModularMessageKeyWidget.h"
#include "ModularUIInput.h"

#define LOCTEXT_NAMESPACE "ModularMessageKeyBar"

UModularMessageKeyBar::UModularMessageKeyBar(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	SetVisibilityInternal(ESlateVisibility::HitTestInvisible);
}

void UModularMessageKeyBar::SetKeys(const TArray<FModularMessageKey>& InKeys)
{
	Keys = InKeys;
	Refresh();
}

void UModularMessageKeyBar::PlayShow(float Delay)
{
	// An animation leaves things as it ended, such as a key lit up for the last message, so what has played one is made anew.
	if (KeyWidgets.ContainsByPredicate([](const UModularMessageKeyWidget* KeyWidget) { return KeyWidget->HasPlayed(); }))
	{
		MakeKeyWidgets();
	}

	for (int32 Index = 0; Index < KeyWidgets.Num(); ++Index)
	{
		KeyWidgets[Index]->PlayShow(Delay + Index * TimeBetweenKeys);
	}
}

void UModularMessageKeyBar::Refresh()
{
	// In the designer there's no player to ask, so it shows a preview instead.
	if (IsDesignTime())
	{
		return;
	}

	const ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
	TArray<TArray<FKey>> KeysToShow;
	for (const FModularMessageKey& Key : Keys)
	{
		KeysToShow.Add(ModularUI::FindKeysToShow(LocalPlayer, Key.InputAction));
	}
	const TArray<ModularUI::FMessageKeyIcon> NewIcons = ModularUI::ArrangeMessageKeys(Keys, KeysToShow);

	bool bLooksTheSame = NewIcons.Num() == Icons.Num() && KeyWidgets.Num() == Icons.Num();
	for (int32 Index = 0; Index < NewIcons.Num() && bLooksTheSame; ++Index)
	{
		bLooksTheSame = NewIcons[Index].LooksLike(Icons[Index]);
	}
	Icons = NewIcons;
	if (bLooksTheSame)
	{
		for (int32 Index = 0; Index < Icons.Num(); ++Index)
		{
			KeyWidgets[Index]->SetIcon(Icons[Index], ModularUI::GetKeysPressedTogether(Keys, Icons[Index].Index));
		}
	}
	else
	{
		MakeKeyWidgets();
	}
	SetVisibility(KeyWidgets.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
}

void UModularMessageKeyBar::MakeKeyWidgets()
{
	ClearKeyWidgets();
	for (const ModularUI::FMessageKeyIcon& Icon : Icons)
	{
		if (UModularMessageKeyWidget* KeyWidget = AddKeyWidget())
		{
			KeyWidget->SetIcon(Icon, ModularUI::GetKeysPressedTogether(Keys, Icon.Index));
		}
	}
}

UModularMessageKeyWidget* UModularMessageKeyBar::AddKeyWidget()
{
	UModularMessageKeyWidget* KeyWidget = KeyClass ? CreateWidget<UModularMessageKeyWidget>(this, KeyClass) : nullptr;
	if (KeyWidget)
	{
		KeyWidgets.Add(KeyWidget);
		if (MyBox)
		{
			AddToBox(*KeyWidget);
		}
	}
	return KeyWidget;
}

void UModularMessageKeyBar::AddToBox(UModularMessageKeyWidget& KeyWidget)
{
	MyBox->AddSlot()
	.AutoWidth()
	.VAlign(VAlign_Center)
	[
		KeyWidget.TakeWidget()
	];
}

void UModularMessageKeyBar::ClearKeyWidgets()
{
	if (MyBox)
	{
		MyBox->ClearChildren();
	}
	KeyWidgets.Reset();
}

TSharedRef<SWidget> UModularMessageKeyBar::RebuildWidget()
{
	MyBox = SNew(SHorizontalBox);
	for (UModularMessageKeyWidget* KeyWidget : KeyWidgets)
	{
		AddToBox(*KeyWidget);
	}
	return MyBox.ToSharedRef();
}

void UModularMessageKeyBar::OnWidgetRebuilt()
{
	Super::OnWidgetRebuilt();

	if (IsDesignTime())
	{
		return;
	}

	// The keys change with the device in use, and with the player's rebinding, which rebuilds the control mappings.
	StopListening();
	if (UCommonInputSubsystem* CommonInput = UCommonInputSubsystem::Get(GetOwningLocalPlayer()))
	{
		CommonInput->OnInputMethodChangedNative.AddUObject(this, &ThisClass::HandleInputMethodChanged);
	}
	if (UEnhancedInputLocalPlayerSubsystem* EnhancedInput = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetOwningLocalPlayer()))
	{
		EnhancedInput->ControlMappingsRebuiltDelegate.AddUniqueDynamic(this, &ThisClass::HandleControlMappingsRebuilt);
	}
	Refresh();
}

void UModularMessageKeyBar::ReleaseSlateResources(bool bReleaseChildren)
{
	StopListening();
	MyBox.Reset();

	Super::ReleaseSlateResources(bReleaseChildren);
}

void UModularMessageKeyBar::StopListening()
{
	if (UCommonInputSubsystem* CommonInput = UCommonInputSubsystem::Get(GetOwningLocalPlayer()))
	{
		CommonInput->OnInputMethodChangedNative.RemoveAll(this);
	}
	if (UEnhancedInputLocalPlayerSubsystem* EnhancedInput = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetOwningLocalPlayer()))
	{
		EnhancedInput->ControlMappingsRebuiltDelegate.RemoveAll(this);
	}
}

void UModularMessageKeyBar::HandleControlMappingsRebuilt()
{
	Refresh();
}

void UModularMessageKeyBar::HandleInputMethodChanged(ECommonInputType InputType)
{
	Refresh();
}

void UModularMessageKeyBar::SynchronizeProperties()
{
	Super::SynchronizeProperties();

#if WITH_EDITOR
	if (IsDesignTime())
	{
		RefreshDesignerPreview();
	}
#endif
}

#if WITH_EDITOR
void UModularMessageKeyBar::RefreshDesignerPreview()
{
	// One key, as it's laid out in its own designer. None inside a preview: a key holding a bar of keys like itself would never end.
	static bool bMakingPreview = false;
	if (bMakingPreview || (KeyWidgets.Num() == 1 && KeyWidgets[0]->GetClass() == KeyClass.Get()))
	{
		return;
	}
	const TGuardValue<bool> Guard(bMakingPreview, true);
	ClearKeyWidgets();
	if (UModularMessageKeyWidget* KeyWidget = AddKeyWidget())
	{
		KeyWidget->ShowInDesigner();
	}
}

const FText UModularMessageKeyBar::GetPaletteCategory()
{
	return LOCTEXT("PaletteCategory", "Modular UI");
}

void UModularMessageKeyBar::ValidateCompiledDefaults(IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledDefaults(CompileLog);

	if (!KeyClass)
	{
		CompileLog.Warning(FText::Format(LOCTEXT("NoKeyClass", "{0} has no Key Class, so its keys don't show. Give it a Widget Blueprint with the parent class Modular Message Key."), FText::FromString(GetName())));
	}
	if (CompileLog.GetContextClass() && CompileLog.GetContextClass()->IsChildOf<UModularMessageKeyWidget>())
	{
		CompileLog.Warning(FText::Format(LOCTEXT("InsideKey", "{0} is inside a Modular Message Key, which shows one key and never fills it. Put it in the message feed, or in its entry."), FText::FromString(GetName())));
	}
}
#endif

#undef LOCTEXT_NAMESPACE
