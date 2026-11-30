#pragma once

#include "CoreMinimal.h"

#include "Blueprint/UserWidget.h"
#include "CommonInputSubsystem.h"
#include "CommonInputTypeEnum.h"
#include "Components/Image.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "Engine/Texture2D.h"
#include "GameFramework/Pawn.h"
#include "Types/SlateEnums.h"

#include "Data/InventoryItemCosmetics.h"
#include "Data/InventoryItemDefinition.h"
#include "InventoryComponent.h"
#include "InventoryUITypes.h"

class ULocalPlayer;

namespace InventoryWidgets
{
	inline void CancelLoad(TSharedPtr<FStreamableHandle>& LoadHandle)
	{
		if (LoadHandle.IsValid() && LoadHandle->IsLoadingInProgress())
		{
			LoadHandle->CancelHandle();
		}
		LoadHandle.Reset();
	}

	/**
	 * Puts the definition's icon in Image, loading it first if needed. Hidden while loading, collapsed when there is none.
	 * The image takes the texture's size, so icons keep their shape; a Scale Box fits them to a slot.
	 */
	inline void ShowIcon(UImage* Image, const UInventoryItemDefinition* Definition, TSharedPtr<FStreamableHandle>& LoadHandle)
	{
		CancelLoad(LoadHandle);
		if (!Image)
		{
			return;
		}

		const UInventoryItemCosmetics* Cosmetics = Definition ? Definition->Cosmetics.Get() : nullptr;
		const TSoftObjectPtr<UTexture2D> IconAsset = Cosmetics ? Cosmetics->Icon : TSoftObjectPtr<UTexture2D>();
		if (IconAsset.IsNull())
		{
			Image->SetVisibility(ESlateVisibility::Collapsed);
			return;
		}

		if (UTexture2D* Loaded = IconAsset.Get())
		{
			Image->SetBrushFromTexture(Loaded, /*bMatchSize*/ true);
			Image->SetVisibility(ESlateVisibility::HitTestInvisible);
			return;
		}

		Image->SetVisibility(ESlateVisibility::Hidden);
		const TWeakObjectPtr<UImage> WeakImage = Image;
		LoadHandle = UAssetManager::GetStreamableManager().RequestAsyncLoad(IconAsset.ToSoftObjectPath(), FStreamableDelegate::CreateLambda([WeakImage, IconAsset]()
		{
			if (UImage* LoadedInto = WeakImage.Get())
			{
				LoadedInto->SetBrushFromTexture(IconAsset.Get(), /*bMatchSize*/ true);
				LoadedInto->SetVisibility(ESlateVisibility::HitTestInvisible);
			}
		}));
	}

	/** The container with Tag on the pawn's inventory component, for widgets that bind themselves. */
	inline FInventoryContainerHandle FindPawnContainer(const APawn* Pawn, const FGameplayTag& Tag)
	{
		const UInventoryComponent* Inventory = UInventoryComponent::FindInventoryComponent(Pawn);
		return Inventory && Tag.IsValid() ? Inventory->GetContainer(Tag) : FInventoryContainerHandle();
	}

	inline FInventoryContainerHandle FindPlayerContainer(const UUserWidget& Widget, const FGameplayTag& Tag)
	{
		return FindPawnContainer(Widget.GetOwningPlayerPawn(), Tag);
	}

	/** The color of the first entry whose tag is among the item's tags, or null. */
	inline const FLinearColor* FindTagColor(const TArray<FInventoryTagColor>& TagColors, const FGameplayTagContainer& ItemTags)
	{
		const FInventoryTagColor* Found = TagColors.FindByPredicate([&ItemTags](const FInventoryTagColor& Entry) { return ItemTags.HasTag(Entry.Tag); });
		return Found ? &Found->Color : nullptr;
	}

	/** Whether the local player is using a gamepad now, as Common UI tells input methods apart. */
	inline bool IsGamepadInUse(const ULocalPlayer* LocalPlayer)
	{
		const UCommonInputSubsystem* Input = UCommonInputSubsystem::Get(LocalPlayer);
		return Input && Input->GetCurrentInputType() == ECommonInputType::Gamepad;
	}

	/** How far the cursor has to move, in pixels, for the mouse to take over from keyboard focus. */
	inline constexpr double MouseTakeOverDistance = 2.0;

	/** Whether the cursor moved far enough from From to To for the mouse to take over from keyboard focus. */
	inline bool HasMouseMoved(const FVector2D& From, const FVector2D& To)
	{
		return FVector2D::DistSquared(From, To) >= FMath::Square(MouseTakeOverDistance);
	}

	/**
	 * The cell of an item, at Origin, its top-left cell, and Size cells big, that navigation in Direction leaves it from: its far edge that way,
	 * in From's row for Left, Right, Next and Previous, and in From's column for Up and Down. Next goes on from the item's last cell in the row,
	 * as Right does, and Previous from its first, as Left does. From for any other direction.
	 */
	inline FIntPoint GetItemExitCell(const FIntPoint& From, const FIntPoint& Origin, const FIntPoint& Size, EUINavigation Direction)
	{
		const FIntPoint Last = Origin + Size.ComponentMax(FIntPoint(1, 1)) - FIntPoint(1, 1);
		switch (Direction)
		{
		case EUINavigation::Left:
		case EUINavigation::Previous:
			return FIntPoint(Origin.X, From.Y);
		case EUINavigation::Right:
		case EUINavigation::Next:
			return FIntPoint(Last.X, From.Y);
		case EUINavigation::Up:
			return FIntPoint(From.X, Origin.Y);
		case EUINavigation::Down:
			return FIntPoint(From.X, Last.Y);
		default:
			return From;
		}
	}

	/**
	 * How many of a stack of Item Count its own spot shows while Held Count of it is held: what's left there while part of it is held, and the
	 * whole stack while all of it, or none of it, is.
	 */
	inline int32 GetCountLeftInSpot(int32 ItemCount, int32 HeldCount)
	{
		return HeldCount > 0 && HeldCount < ItemCount ? ItemCount - HeldCount : ItemCount;
	}

	/**
	 * What a left press on an item does: the style's Accept while a gamepad is in use, as Common UI turns a gamepad's Accept into a left press
	 * at the focused cell, which reaches the item drawn over it; Left Click otherwise.
	 */
	inline EInventoryItemPress GetLeftPress(const FInventoryInteractionStyle& Style, bool bGamepad)
	{
		return bGamepad ? Style.Accept : Style.LeftClick;
	}
}
