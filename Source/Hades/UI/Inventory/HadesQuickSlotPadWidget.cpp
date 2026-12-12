#include "HadesQuickSlotPadWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

#if WITH_EDITOR
#include "Editor/WidgetCompilerLog.h"
#endif

#include "Hades/Inventory/HadesQuickSlotComponent.h"

#define LOCTEXT_NAMESPACE "HadesQuickSlotPadWidget"

UHadesQuickSlotPadWidget::UHadesQuickSlotPadWidget(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	// One for each of the four quick slots, to fill in: slot 1, up, then slot 2, right, slot 3, down, and slot 4, left.
	SlotTextures.SetNum(4);
}

#if WITH_EDITOR
void UHadesQuickSlotPadWidget::ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledWidgetTree(BlueprintWidgetTree, CompileLog);

	// Only where the Blueprint has a designer of its own.
	if (!BlueprintWidgetTree.RootWidget)
	{
		return;
	}

	if (!BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(UHadesQuickSlotPadWidget, PadImage)))
	{
		CompileLog.Warning(LOCTEXT("NoPadImage", "The designer has no Image named PadImage, so nothing shows which slot's weapon is in hand. Name the D-pad's Image PadImage."));
	}

	// A slot without a texture never lights its arm.
	TArray<FString> Missing;
	const int32 NumSlots = GetDefault<UHadesQuickSlotComponent>()->GetNumSlots();
	for (int32 Index = 0; Index < NumSlots; ++Index)
	{
		if (!SlotTextures.IsValidIndex(Index) || !SlotTextures[Index])
		{
			Missing.Add(FString::FromInt(Index + 1));
		}
	}
	if (!Missing.IsEmpty())
	{
		CompileLog.Warning(FText::Format(LOCTEXT("NoSlotTexture", "Slot Textures, in Class Defaults, has no texture for these quick slots: {0}. The D-pad stays plain while the weapon of one of them is in hand. Slot Textures goes in slot order: its first texture is slot 1's."),
			FText::FromString(FString::Join(Missing, TEXT(", ")))));
	}
}
#endif

void UHadesQuickSlotPadWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	if (PadImage)
	{
		PlainBrush = PadImage->GetBrush();
	}
}

void UHadesQuickSlotPadWidget::NativeConstruct()
{
	Super::NativeConstruct();

	// A HUD is often made before the pawn exists, so the quick slots are found again as the pawn changes.
	if (APlayerController* Player = GetOwningPlayer())
	{
		Player->OnPossessedPawnChanged.AddUniqueDynamic(this, &ThisClass::HandlePawnChanged);
	}
	BindQuickSlots(GetOwningPlayerPawn());
}

void UHadesQuickSlotPadWidget::NativeDestruct()
{
	if (APlayerController* Player = GetOwningPlayer())
	{
		Player->OnPossessedPawnChanged.RemoveDynamic(this, &ThisClass::HandlePawnChanged);
	}
	BindQuickSlots(nullptr);

	Super::NativeDestruct();
}

void UHadesQuickSlotPadWidget::HandlePawnChanged(APawn* OldPawn, APawn* NewPawn)
{
	BindQuickSlots(NewPawn);
}

void UHadesQuickSlotPadWidget::HandleQuickSlotsChanged()
{
	Refresh();
}

void UHadesQuickSlotPadWidget::BindQuickSlots(APawn* Pawn)
{
	if (UHadesQuickSlotComponent* Previous = QuickSlots.Get())
	{
		Previous->OnShortcutsChanged.RemoveDynamic(this, &ThisClass::HandleQuickSlotsChanged);
	}

	// The component says so when a weapon changes slots, and when the weapon in hand changes.
	QuickSlots = Pawn ? Pawn->FindComponentByClass<UHadesQuickSlotComponent>() : nullptr;
	if (UHadesQuickSlotComponent* Current = QuickSlots.Get())
	{
		Current->OnShortcutsChanged.AddUniqueDynamic(this, &ThisClass::HandleQuickSlotsChanged);
	}
	Refresh();
}

void UHadesQuickSlotPadWidget::Refresh()
{
	if (!PadImage)
	{
		return;
	}

	// The plain look, with that slot's picture in place of its own. Plain while the hands are empty, the weapon in hand is on no slot, or
	// its slot has no texture.
	const UHadesQuickSlotComponent* Current = QuickSlots.Get();
	const int32 SlotInHand = Current ? Current->GetSlotInHand() : INDEX_NONE;
	UTexture2D* Texture = SlotTextures.IsValidIndex(SlotInHand) ? SlotTextures[SlotInHand].Get() : nullptr;

	FSlateBrush Brush = PlainBrush;
	if (Texture)
	{
		Brush.SetResourceObject(Texture);
	}
	PadImage->SetBrush(Brush);
}

#undef LOCTEXT_NAMESPACE
