#include "HadesCrosshairWidget.h"

#include "Hades/Player/HadesPlayerSettings.h"

#include "ModularWeaponsTags.h"

UHadesCrosshairWidget::UHadesCrosshairWidget(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	ShowWhile.RequireTags.AddTag(ModularWeaponsTags::Weapon_Action_Aim);
}

void UHadesCrosshairWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	SetVisibility(ESlateVisibility::HitTestInvisible);
	DesignerColor = GetColorAndOpacity();
}

void UHadesCrosshairWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (UHadesPlayerSettings* Settings = UHadesPlayerSettings::Get(GetOwningLocalPlayer()))
	{
		Settings->OnChanged.RemoveAll(this);
		Settings->OnChanged.AddUObject(this, &ThisClass::FollowSettings);
	}
	FollowSettings();
}

void UHadesCrosshairWidget::NativeDestruct()
{
	if (UHadesPlayerSettings* Settings = UHadesPlayerSettings::Get(GetOwningLocalPlayer()))
	{
		Settings->OnChanged.RemoveAll(this);
	}

	Super::NativeDestruct();
}

void UHadesCrosshairWidget::FollowSettings()
{
	if (const UHadesPlayerSettings* Settings = UHadesPlayerSettings::Get(GetOwningLocalPlayer()))
	{
		SetVisibility(Settings->GetCrosshair() == EHadesCrosshair::Off ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
		SetShowDot(Settings->GetCenterDot() == EHadesCenterDot::WhileAiming);
		SetCrosshairColor(UHadesPlayerSettings::FindCrosshairColor(Settings->GetCrosshairColor()) * DesignerColor);
		SetCrosshairSize(Settings->GetCrosshairSize());
	}
}
