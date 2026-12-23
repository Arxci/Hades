#pragma once

#include "CoreMinimal.h"

#include "Widgets/ModularWeaponWidgetBase.h"

#include "ModularWeaponAmmoWidget.generated.h"

class UModularWeapon;
class UTextBlock;


/**
 * Shows the rounds in the first magazine of the weapon the owning player's pawn has out, and those left to load it with. With several weapons out,
 * it goes by the first. It hides with empty hands, and for a weapon that uses no ammo, such as a knife.
 */
UCLASS(Abstract, Blueprintable, meta = (DisableNativeTick))
class MODULARWEAPONSUI_API UModularWeaponAmmoWidget : public UModularWeaponWidgetBase
{
	GENERATED_BODY()

public:
	UModularWeaponAmmoWidget(const FObjectInitializer& ObjectInitializer);

#if WITH_EDITOR
	virtual void ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, class IWidgetCompilerLog& CompileLog) const override;
#endif

	//~ Begin UWidget Interface
	virtual void SetVisibility(ESlateVisibility InVisibility) override;
	//~ End UWidget Interface

protected:
	//~ Begin UUserWidget Interface
	virtual void NativeConstruct() override;
	//~ End UUserWidget Interface

	//~ Begin UModularWeaponWidgetBase Interface
	virtual void NativeOnWeaponComponentChanged(UModularWeaponComponent* OldComponent, UModularWeaponComponent* NewComponent) override;
	//~ End UModularWeaponWidgetBase Interface

	/** The rounds changed, or another weapon came out, including as the widget first shows. Spare is -1 when they never run out. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Ammo")
	void OnAmmoShown(UModularWeapon* Weapon, int32 Rounds, int32 MagazineSize, int32 Spare);

	/**
	 * What Ammo Text says. {Rounds}, {Size} and {Spare} are the numbers, such as {Rounds} / {Spare}. For a weapon without a magazine, such as a
	 * bow, it's {Spare} alone.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ammo")
	FText AmmoFormat;

	/** What {Spare} says when rounds never run out. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ammo")
	FText EndlessText;

	UPROPERTY(BlueprintReadOnly, Category = "Ammo", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> AmmoText;

private:
	UFUNCTION()
	void HandleWeaponChanged(UModularWeaponComponent* Component, UModularWeapon* Weapon);

	/** Shows the weapon that is out as it is now. */
	void Refresh();

	/** Hides the widget, or gives it back the visibility it had. */
	void SetHidden(bool bNewHidden);

	/** What it shows now. The weapon is unset while it's hidden. */
	TWeakObjectPtr<UModularWeapon> ShownWeapon;
	int32 ShownRounds = 0;
	int32 ShownSize = 0;
	int32 ShownSpare = 0;

	bool bHidden = false;

	/** The visibility it has while it isn't hidden: the designer's, or the one the game set last. */
	ESlateVisibility UsualVisibility = ESlateVisibility::HitTestInvisible;
};
