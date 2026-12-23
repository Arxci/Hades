#include "Widgets/ModularHitMarkerWidget.h"

#include "Animation/WidgetAnimation.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetTree.h"
#include "GameFramework/Actor.h"
#include "MovieScene.h"

#if WITH_EDITOR
#include "Editor/WidgetCompilerLog.h"
#endif

#include "ModularWeaponComponent.h"

#define LOCTEXT_NAMESPACE "ModularHitMarkerWidget"

#if WITH_EDITOR
void UModularHitMarkerWidget::ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledWidgetTree(BlueprintWidgetTree, CompileLog);

	// One made from another hit marker's Blueprint plays that one's animations too.
	bool bHasHitAnimation = false;
	bool bHasZoneAnimation = false;
	for (const UWidgetBlueprintGeneratedClass* WidgetClass = Cast<UWidgetBlueprintGeneratedClass>(GetClass()); WidgetClass; WidgetClass = Cast<UWidgetBlueprintGeneratedClass>(WidgetClass->GetSuperClass()))
	{
		for (const UWidgetAnimation* Animation : WidgetClass->Animations)
		{
			// Unreal binds an animation by the name of its movie scene.
			const FName AnimationName = Animation ? GetFNameSafe(Animation->GetMovieScene()) : FName();
			bHasHitAnimation |= AnimationName == GET_MEMBER_NAME_CHECKED(UModularHitMarkerWidget, HitAnimation);
			bHasZoneAnimation |= AnimationName == GET_MEMBER_NAME_CHECKED(UModularHitMarkerWidget, ZoneAnimation);
		}
	}
	if (bHasHitAnimation || GetClass()->IsFunctionImplementedInScript(GET_FUNCTION_NAME_CHECKED(UModularHitMarkerWidget, OnHitLanded)))
	{
		return;
	}

	if (bHasZoneAnimation)
	{
		CompileLog.Note(LOCTEXT("OnlyZones", "There's no animation named HitAnimation, so only a hit in a zone that counts for more shows, such as a head. That's fine when it's meant. For any other hit, make an animation named HitAnimation."));
	}
	else
	{
		ReportShowsNothing(StaticClass(), LOCTEXT("ShownNowhere", "There's no animation named HitAnimation, and On Hit Landed isn't used, so this Blueprint shows nothing when a hit lands. Make an animation named HitAnimation, such as four lines that flash."), CompileLog);
	}
}
#endif

void UModularHitMarkerWidget::NativeOnWeaponComponentChanged(UModularWeaponComponent* OldComponent, UModularWeaponComponent* NewComponent)
{
	Super::NativeOnWeaponComponentChanged(OldComponent, NewComponent);

	if (OldComponent)
	{
		OldComponent->OnHit.RemoveDynamic(this, &ThisClass::HandleHit);
	}
	if (NewComponent)
	{
		NewComponent->OnHit.AddUniqueDynamic(this, &ThisClass::HandleHit);
	}
}

void UModularHitMarkerWidget::HandleHit(UModularWeaponComponent* Component, UModularWeapon* Weapon, const FModularHit& Hit)
{
	if (Hit.Target == Component->GetOwner())
	{
		return;
	}

	if (Hit.Amounts.ContainsByPredicate([](const FModularHitAmount& Amount) { return Amount.Amount > 0.0f; }))
	{
		PlayMarker(Hit);
	}
	OnHitLanded(Hit);
}

void UModularHitMarkerWidget::PlayMarker(const FModularHit& Hit)
{
	const bool bInZone = ZoneAnimation && Hit.ZoneMultiplier > 1.0f;
	UWidgetAnimation* Marker = bInZone ? ZoneAnimation : HitAnimation;
	const UWidgetAnimation* Other = bInZone ? HitAnimation : ZoneAnimation;
	if (!Marker)
	{
		return;
	}

	if (MarkerFrame == GFrameCounter)
	{
		// One shot can hit several targets, and one marker is enough for all of them. When one of them was a head, that's the one to show.
		if (bZoneMarker || !bInZone)
		{
			return;
		}

		// The other marker started in this very frame. Unreal can only take back what an animation did once it was evaluated.
		FlushAnimations();
	}
	MarkerFrame = GFrameCounter;
	bZoneMarker = bInZone;

	// Both take back what they did, or the one that's stopped would leave its marker on the screen.
	const bool bRestoreState = true;
	StopAnimation(Other);
	PlayAnimation(Marker, 0.0f, 1, EUMGSequencePlayMode::Forward, 1.0f, bRestoreState);
}

#undef LOCTEXT_NAMESPACE
