#include "Widgets/ModularWeaponWidgetBase.h"

#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetTree.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"

#if WITH_EDITOR
#include "Editor/WidgetCompilerLog.h"
#endif

#include "ModularWeaponComponent.h"

#define LOCTEXT_NAMESPACE "ModularWeaponWidgetBase"

namespace
{
	/** Seconds until the widget looks again for a Weapon Component that a game gives the pawn late, or in place of another one. */
	constexpr float FindInterval = 0.2f;
}


UModularWeaponWidgetBase::UModularWeaponWidgetBase(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	// They only show something, often in the middle of the screen, so they never take a click from what's behind them.
	SetVisibilityInternal(ESlateVisibility::HitTestInvisible);
}

void UModularWeaponWidgetBase::NativeConstruct()
{
	Super::NativeConstruct();

	// A HUD is often made before the pawn exists.
	if (APlayerController* Player = GetOwningPlayer())
	{
		Player->OnPossessedPawnChanged.AddUniqueDynamic(this, &ThisClass::HandlePawnChanged);
	}
	if (const UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(FindTimer, this, &ThisClass::FindWeaponComponent, FindInterval, true);
	}
	WeaponComponent = UModularWeaponComponent::FindWeaponComponent(GetOwningPlayerPawn());
	NativeOnWeaponComponentChanged(nullptr, WeaponComponent.Get());
}

void UModularWeaponWidgetBase::NativeDestruct()
{
	if (APlayerController* Player = GetOwningPlayer())
	{
		Player->OnPossessedPawnChanged.RemoveDynamic(this, &ThisClass::HandlePawnChanged);
	}
	if (const UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(FindTimer);
	}
	UModularWeaponComponent* OldComponent = WeaponComponent.Get();
	WeaponComponent.Reset();
	NativeOnWeaponComponentChanged(OldComponent, nullptr);

	Super::NativeDestruct();
}

#if WITH_EDITOR
bool UModularWeaponWidgetBase::ShowsParentsDesigner(const UWidgetTree& BlueprintWidgetTree) const
{
	return !BlueprintWidgetTree.RootWidget && Cast<UWidgetBlueprintGeneratedClass>(GetClass()->GetSuperClass());
}

void UModularWeaponWidgetBase::ReportShowsNothing(const UClass* PluginClass, const FText& Message, IWidgetCompilerLog& CompileLog) const
{
	if (GetParentNativeClass(GetClass()) == PluginClass)
	{
		CompileLog.Warning(Message);
	}
	else
	{
		CompileLog.Note(FText::Format(LOCTEXT("ShownByClass", "{0} That's fine when the C++ class it's made from shows something by itself."), Message));
	}
}
#endif

void UModularWeaponWidgetBase::HandlePawnChanged(APawn* OldPawn, APawn* NewPawn)
{
	FindWeaponComponent();
}

void UModularWeaponWidgetBase::FindWeaponComponent()
{
	UModularWeaponComponent* OldComponent = WeaponComponent.Get();
	UModularWeaponComponent* NewComponent = UModularWeaponComponent::FindWeaponComponent(GetOwningPlayerPawn());

	// One that was destroyed reads as null, but the widget still has to hear that it's gone.
	if (NewComponent != OldComponent || WeaponComponent.IsStale())
	{
		WeaponComponent = NewComponent;
		NativeOnWeaponComponentChanged(OldComponent, NewComponent);
	}
}

#undef LOCTEXT_NAMESPACE
