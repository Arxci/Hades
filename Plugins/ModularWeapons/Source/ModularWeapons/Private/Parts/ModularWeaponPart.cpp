#include "Parts/ModularWeaponPart.h"

#include "Actions/ModularWeaponAction.h"
#include "ModularWeapon.h"
#include "ModularWeaponComponent.h"
#include "ModularWeaponRules.h"


UModularWeapon* UModularWeaponPart::GetWeapon() const
{
	return GetTypedOuter<UModularWeapon>();
}

UModularWeaponAction* UModularWeaponPart::GetAction() const
{
	const UModularWeaponAction* Self = Cast<UModularWeaponAction>(this);
	return Self ? const_cast<UModularWeaponAction*>(Self) : GetTypedOuter<UModularWeaponAction>();
}

UModularWeaponComponent* UModularWeaponPart::GetWeaponComponent() const
{
	return GetTypedOuter<UModularWeaponComponent>();
}

AActor* UModularWeaponPart::GetUser() const
{
	const UModularWeaponComponent* Component = GetWeaponComponent();
	return Component ? Component->GetOwner() : nullptr;
}

float UModularWeaponPart::GetNumber(const FModularNumber& Number) const
{
	const UModularWeapon* Weapon = GetWeapon();
	return Weapon ? Weapon->GetNumber(Number) : ModularWeaponRules::MakeSafe(Number.Value);
}

UWorld* UModularWeaponPart::GetWorld() const
{
	// Unreal asks the class itself for one too, while a part is made in Blueprint. That one has none.
	const UModularWeaponComponent* Component = GetWeaponComponent();
	return Component ? Component->GetWorld() : nullptr;
}

#if WITH_EDITOR
#include "Misc/DataValidation.h"

#define LOCTEXT_NAMESPACE "ModularWeaponPart"

void UModularWeaponPart::AddWarning(FDataValidationContext& Context, const FText& Warning) const
{
	FText Name = GetClass()->GetDisplayNameText();
	if (const UModularWeaponAction* Action = GetAction())
	{
		FText ActionName = Action->GetClass()->GetDisplayNameText();
		if (Action->Tag.IsValid())
		{
			ActionName = FText::Format(LOCTEXT("ActionWithTag", "{0} ({1})"), ActionName, FText::FromName(Action->Tag.GetTagName()));
		}
		Name = Action == this ? ActionName : FText::Format(LOCTEXT("PartOfAction", "{0} of {1}"), Name, ActionName);
	}
	Context.AddWarning(FText::Format(LOCTEXT("WarningAboutPart", "{0}: {1}"), Name, Warning));
}

#undef LOCTEXT_NAMESPACE
#endif // WITH_EDITOR
