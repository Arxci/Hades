#pragma once

#include "CoreMinimal.h"

#include "Blueprint/UserWidget.h"
#include "Engine/TimerHandle.h"

#include "ModularWeaponWidgetBase.generated.h"

class APawn;
class UModularWeaponComponent;


/** What the widgets about weapons share: they find the Weapon Component of the owning player's pawn, and follow the player from pawn to pawn. */
UCLASS(Abstract, NotBlueprintable)
class MODULARWEAPONSUI_API UModularWeaponWidgetBase : public UUserWidget
{
	GENERATED_BODY()

public:
	UModularWeaponWidgetBase(const FObjectInitializer& ObjectInitializer);

protected:
	//~ Begin UUserWidget Interface
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	//~ End UUserWidget Interface

	/** The Weapon Component of the pawn. Null while the pawn has none. */
	UModularWeaponComponent* GetWeaponComponent() const { return WeaponComponent.Get(); }

	/**
	 * The widget goes by another Weapon Component from now on. Comes as the widget is constructed too, also without one, and with none as it's
	 * removed. The old one is null when it was destroyed.
	 */
	virtual void NativeOnWeaponComponentChanged(UModularWeaponComponent* OldComponent, UModularWeaponComponent* NewComponent) {}

#if WITH_EDITOR
	/** Whether the Blueprint's designer is empty and it shows that of the Blueprint it's made from, which was checked as that one compiled. */
	bool ShowsParentsDesigner(const UWidgetTree& BlueprintWidgetTree) const;

	/**
	 * Tells whoever compiles the Blueprint that it shows nothing. One made from a game's own C++ class, which can show something by itself, gets a
	 * note rather than a warning.
	 */
	void ReportShowsNothing(const UClass* PluginClass, const FText& Message, class IWidgetCompilerLog& CompileLog) const;
#endif

private:
	UFUNCTION()
	void HandlePawnChanged(APawn* OldPawn, APawn* NewPawn);

	void FindWeaponComponent();

	TWeakObjectPtr<UModularWeaponComponent> WeaponComponent;
	FTimerHandle FindTimer;
};
