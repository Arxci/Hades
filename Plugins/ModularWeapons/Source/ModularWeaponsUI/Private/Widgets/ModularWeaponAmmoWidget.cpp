#include "Widgets/ModularWeaponAmmoWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/TextBlock.h"

#if WITH_EDITOR
#include "Editor/WidgetCompilerLog.h"
#endif

#include "Actions/ModularWeaponAction.h"
#include "ModularWeapon.h"
#include "ModularWeaponComponent.h"
#include "ModularWeaponDefinition.h"
#include "Parts/ModularWeaponCost.h"

#define LOCTEXT_NAMESPACE "ModularWeaponAmmoWidget"

namespace
{
	bool HasMagazine(const UModularWeapon& Weapon)
	{
		return Weapon.GetDefinition() && !Weapon.GetDefinition()->Magazines.IsEmpty();
	}

	/** Whether it has a magazine, or shoots straight from what its user carries, such as a bow. */
	bool UsesAmmo(const UModularWeapon& Weapon)
	{
		return HasMagazine(Weapon) || Weapon.GetActions().ContainsByPredicate([](const UModularWeaponAction* Action)
		{
			const UModularWeaponAction_Attack* Attack = Cast<UModularWeaponAction_Attack>(Action);
			return Attack && Attack->Costs.ContainsByPredicate([](const UModularWeaponCost* Cost) { return Cost && Cost->IsA<UModularWeaponCost_Ammo>(); });
		});
	}
}


UModularWeaponAmmoWidget::UModularWeaponAmmoWidget(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	AmmoFormat = LOCTEXT("AmmoFormat", "{Rounds} / {Spare}");

	// The sign for infinity.
	EndlessText = LOCTEXT("EndlessText", "\u221E");
}

#if WITH_EDITOR
void UModularWeaponAmmoWidget::ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledWidgetTree(BlueprintWidgetTree, CompileLog);

	if (ShowsParentsDesigner(BlueprintWidgetTree))
	{
		return;
	}

	const bool bHasText = BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(UModularWeaponAmmoWidget, AmmoText)) != nullptr;
	const bool bHasEvent = GetClass()->IsFunctionImplementedInScript(GET_FUNCTION_NAME_CHECKED(UModularWeaponAmmoWidget, OnAmmoShown));
	if (!bHasText && !bHasEvent)
	{
		ReportShowsNothing(StaticClass(), LOCTEXT("ShownNowhere", "The designer has no Text Block named AmmoText, and On Ammo Shown isn't used, so this Blueprint shows no rounds. Name a Text Block AmmoText."), CompileLog);
	}
}
#endif

void UModularWeaponAmmoWidget::SetVisibility(ESlateVisibility InVisibility)
{
	// A game's own choice, such as a player who turns it off, waits until there are rounds to show.
	UsualVisibility = InVisibility;
	if (!bHidden)
	{
		Super::SetVisibility(InVisibility);
	}
}

void UModularWeaponAmmoWidget::NativeConstruct()
{
	// The one from the designer, before anything hides it.
	if (!bHidden)
	{
		UsualVisibility = GetVisibility();
	}

	Super::NativeConstruct();
}

void UModularWeaponAmmoWidget::NativeOnWeaponComponentChanged(UModularWeaponComponent* OldComponent, UModularWeaponComponent* NewComponent)
{
	Super::NativeOnWeaponComponentChanged(OldComponent, NewComponent);

	if (OldComponent)
	{
		OldComponent->OnWeaponDrawn.RemoveDynamic(this, &ThisClass::HandleWeaponChanged);
		OldComponent->OnWeaponPutAway.RemoveDynamic(this, &ThisClass::HandleWeaponChanged);
		OldComponent->OnWeaponUnequipped.RemoveDynamic(this, &ThisClass::HandleWeaponChanged);
		OldComponent->OnAmmoChanged.RemoveDynamic(this, &ThisClass::HandleWeaponChanged);
	}
	if (NewComponent)
	{
		NewComponent->OnWeaponDrawn.AddUniqueDynamic(this, &ThisClass::HandleWeaponChanged);
		NewComponent->OnWeaponPutAway.AddUniqueDynamic(this, &ThisClass::HandleWeaponChanged);
		NewComponent->OnWeaponUnequipped.AddUniqueDynamic(this, &ThisClass::HandleWeaponChanged);
		NewComponent->OnAmmoChanged.AddUniqueDynamic(this, &ThisClass::HandleWeaponChanged);
	}
	Refresh();
}

void UModularWeaponAmmoWidget::HandleWeaponChanged(UModularWeaponComponent* Component, UModularWeapon* Weapon)
{
	Refresh();
}

void UModularWeaponAmmoWidget::Refresh()
{
	const UModularWeaponComponent* Component = GetWeaponComponent();
	UModularWeapon* Weapon = Component ? Component->GetDrawnWeapon() : nullptr;
	const bool bHasAmmo = Weapon && UsesAmmo(*Weapon);
	SetHidden(!bHasAmmo);
	if (!bHasAmmo)
	{
		ShownWeapon.Reset();
		return;
	}

	const int32 Rounds = Component->GetRounds(Weapon);
	const int32 MagazineSize = Component->GetMagazineSize(Weapon);
	const int32 Spare = Component->GetSpareRounds(Weapon);
	if (ShownWeapon == Weapon && ShownRounds == Rounds && ShownSize == MagazineSize && ShownSpare == Spare)
	{
		return;
	}
	ShownWeapon = Weapon;
	ShownRounds = Rounds;
	ShownSize = MagazineSize;
	ShownSpare = Spare;

	if (AmmoText)
	{
		const FText SpareText = Spare == INDEX_NONE ? EndlessText : FText::AsNumber(Spare);
		FFormatNamedArguments Args;
		Args.Add(TEXT("Rounds"), Rounds);
		Args.Add(TEXT("Size"), MagazineSize);
		Args.Add(TEXT("Spare"), SpareText);
		AmmoText->SetText(HasMagazine(*Weapon) ? FText::Format(AmmoFormat, Args) : SpareText);
	}
	OnAmmoShown(Weapon, Rounds, MagazineSize, Spare);
}

void UModularWeaponAmmoWidget::SetHidden(bool bNewHidden)
{
	if (bHidden != bNewHidden)
	{
		bHidden = bNewHidden;
		Super::SetVisibility(bHidden ? ESlateVisibility::Collapsed : UsualVisibility);
	}
}

#undef LOCTEXT_NAMESPACE
