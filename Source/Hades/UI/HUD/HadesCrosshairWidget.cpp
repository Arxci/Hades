#include "HadesCrosshairWidget.h"

#include "Blueprint/WidgetTree.h"

#if WITH_EDITOR
#include "Editor/WidgetCompilerLog.h"
#endif

#include "Hades/Player/HadesPlayerSettings.h"

#include "ModularWeaponsTags.h"

#define LOCTEXT_NAMESPACE "HadesCrosshairWidget"

UHadesCrosshairWidget::UHadesCrosshairWidget(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	ShowWhile.RequireTags.AddTag(ModularWeaponsTags::Weapon_Action_Aim);
}

#if WITH_EDITOR
void UHadesCrosshairWidget::ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledWidgetTree(BlueprintWidgetTree, CompileLog);

	if (!ShowsParentsDesigner(BlueprintWidgetTree) && !BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(UHadesCrosshairWidget, Dot)))
	{
		CompileLog.Warning(LOCTEXT("NoDot", "The designer has no widget named Dot, so the crosshair shows nothing outside aiming for a player whose Crosshair setting is Always. Name an Image Dot, in the middle of the lines."));
	}
}
#endif

void UHadesCrosshairWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	DesignerColor = GetColorAndOpacity();
}

void UHadesCrosshairWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (UHadesPlayerSettings* Settings = UHadesPlayerSettings::Get(GetOwningLocalPlayer()))
	{
		Settings->OnCrosshairChanged.RemoveAll(this);
		Settings->OnCrosshairChanged.AddUObject(this, &ThisClass::FollowSettings);
	}
	FollowSettings();
}

void UHadesCrosshairWidget::NativeDestruct()
{
	if (UHadesPlayerSettings* Settings = UHadesPlayerSettings::Get(GetOwningLocalPlayer()))
	{
		Settings->OnCrosshairChanged.RemoveAll(this);
	}

	Super::NativeDestruct();
}

void UHadesCrosshairWidget::FollowSettings()
{
	const UHadesPlayerSettings* Settings = UHadesPlayerSettings::Get(GetOwningLocalPlayer());
	const EHadesCrosshair Crosshair = Settings ? Settings->GetCrosshair() : EHadesCrosshair::WhileAiming;
	SetVisibility(Crosshair == EHadesCrosshair::Off ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	SetAlwaysShowDot(Crosshair == EHadesCrosshair::Always);
	if (Settings)
	{
		SetCrosshairColor(Settings->GetCrosshairColor() * DesignerColor);
		SetCrosshairSize(Settings->GetCrosshairSize());
	}
}

#undef LOCTEXT_NAMESPACE
