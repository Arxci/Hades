#include "InventoryEditorUI.h"

#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateNoResource.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateTypes.h"
#include "Styling/StyleColors.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#include "InventoryEditorStyle.h"

#define LOCTEXT_NAMESPACE "InventoryEditorUI"

namespace InventoryEditorUI
{
	FLinearColor Blue()
	{
		return FLinearColor(FColor(47, 129, 247));
	}

	FLinearColor Green()
	{
		return FLinearColor(FColor(63, 185, 80));
	}

	FLinearColor Purple()
	{
		return FLinearColor(FColor(163, 113, 247));
	}

	FLinearColor Amber()
	{
		return FLinearColor(FColor(210, 153, 34));
	}

	FLinearColor Red()
	{
		return FLinearColor(FColor(248, 81, 73));
	}

	FLinearColor Grey()
	{
		return FLinearColor(FColor(110, 110, 110));
	}

	const FSlateBrush* WhiteBrush()
	{
		static const FSlateColorBrush Brush(FLinearColor::White);
		return &Brush;
	}

	const FSlateBrush* RoundedBrush()
	{
		static const FSlateRoundedBoxBrush Brush(FLinearColor::White, 6.0f);
		return &Brush;
	}

	const FSlateBrush* NoBrush()
	{
		static const FSlateNoResource Brush;
		return &Brush;
	}

	const FSlateBrush* PanelBrush()
	{
		static const FSlateRoundedBoxBrush Brush(FStyleColors::Background, 6.0f, FStyleColors::Hover, 1.0f);
		return &Brush;
	}

	const FSlateBrush* DotBrush()
	{
		static const FSlateRoundedBoxBrush Brush(FLinearColor::White, 4.0f);
		return &Brush;
	}

	const FSlateBrush* HollowDotBrush()
	{
		static const FSlateRoundedBoxBrush Brush(FLinearColor::Transparent, 4.0f, Grey(), 1.5f);
		return &Brush;
	}

	const FButtonStyle& FlatButtonStyle()
	{
		static const FButtonStyle Style = FButtonStyle()
			.SetNormal(FSlateNoResource())
			.SetHovered(FSlateRoundedBoxBrush(FStyleColors::Hover, 4.0f))
			.SetPressed(FSlateRoundedBoxBrush(FStyleColors::Header, 4.0f))
			.SetDisabled(FSlateNoResource())
			.SetNormalPadding(FMargin(0.0f))
			.SetPressedPadding(FMargin(0.0f));
		return Style;
	}

	TSharedRef<SWidget> MakeHeader(const TAttribute<FText>& Subtitle, const TSharedRef<SWidget>& Actions)
	{
		// The name is the slot that gives way: the window's actions keep their size, and the header clips whatever is still too wide.
		return SNew(SBorder)
			.BorderImage(WhiteBrush())
			.BorderBackgroundColor(FStyleColors::Header)
			.Padding(FMargin(16.0f, 10.0f))
			.Clipping(EWidgetClipping::ClipToBounds)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				[
					SNew(SImage)
					.Image(FInventoryEditorStyle::Get().GetBrush("ModularInventory.Logo"))
				]
				+ SHorizontalBox::Slot()
				.FillWidth(1.0f)
				.VAlign(VAlign_Center)
				.Padding(12.0f, 0.0f, 12.0f, 0.0f)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot()
					.AutoHeight()
					[
						SNew(STextBlock)
						.Text(LOCTEXT("Title", "Modular Inventory"))
						.Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 15))
						.OverflowPolicy(ETextOverflowPolicy::Ellipsis)
					]
					+ SVerticalBox::Slot()
					.AutoHeight()
					[
						SNew(STextBlock)
						.Text(Subtitle)
						.Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 9))
						.ColorAndOpacity(FSlateColor::UseSubduedForeground())
						.OverflowPolicy(ETextOverflowPolicy::Ellipsis)
					]
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				[
					Actions
				]
			];
	}

	TSharedRef<SWidget> MakeSidebarLabel(const TAttribute<FText>& Text)
	{
		return SNew(STextBlock)
			.Text(Text)
			.Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 8))
			.ColorAndOpacity(FSlateColor::UseSubduedForeground());
	}

	TSharedRef<SWidget> MakeSidebarRow(const TAttribute<bool>& IsCurrent, const TAttribute<FText>& Tooltip, FOnClicked OnClicked, const TSharedRef<SWidget>& Content)
	{
		// Whether the row is current is asked as it's drawn, so a list needn't be built again when another row becomes current.
		auto CurrentBrush = [IsCurrent]() -> const FSlateBrush*
		{
			return IsCurrent.Get() ? RoundedBrush() : NoBrush();
		};

		return SNew(SButton)
			.ButtonStyle(&FlatButtonStyle())
			.ContentPadding(FMargin(0.0f))
			.ToolTipText(Tooltip)
			.OnClicked(OnClicked)
			[
				SNew(SBorder)
				.BorderImage_Lambda(CurrentBrush)
				.BorderBackgroundColor(FStyleColors::Header)
				.Padding(0.0f)
				[
					SNew(SHorizontalBox)
					// The current row is marked with a bar in the accent color.
					+ SHorizontalBox::Slot()
					.AutoWidth()
					[
						SNew(SBox)
						.WidthOverride(3.0f)
						[
							SNew(SBorder)
							.BorderImage_Lambda(CurrentBrush)
							.BorderBackgroundColor(FStyleColors::AccentBlue)
						]
					]
					+ SHorizontalBox::Slot()
					.FillWidth(1.0f)
					[
						Content
					]
				]
			];
	}

	TSharedRef<SWidget> MakeTab(const TAttribute<FText>& Label, const TAttribute<FText>& Tooltip, const FSlateColor& Color, const TAttribute<bool>& IsSelected, FOnClicked OnClicked)
	{
		// Two signs of the selected tab: its label in the full text color rather than dimmed, and the line under it in the tab's color.
		return SNew(SButton)
			.ButtonStyle(&FlatButtonStyle())
			.ContentPadding(FMargin(10.0f, 6.0f, 10.0f, 0.0f))
			.ToolTipText(Tooltip)
			.OnClicked(OnClicked)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot()
				.AutoHeight()
				.HAlign(HAlign_Center)
				[
					SNew(STextBlock)
					.Text(Label)
					.Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 10))
					.ColorAndOpacity_Lambda([IsSelected]() { return IsSelected.Get() ? FSlateColor::UseForeground() : FSlateColor::UseSubduedForeground(); })
				]
				+ SVerticalBox::Slot()
				.AutoHeight()
				.Padding(0.0f, 5.0f, 0.0f, 0.0f)
				[
					SNew(SBox)
					.HeightOverride(2.0f)
					[
						SNew(SBorder)
						.BorderImage(WhiteBrush())
						.BorderBackgroundColor(Color)
						.Visibility_Lambda([IsSelected]() { return IsSelected.Get() ? EVisibility::HitTestInvisible : EVisibility::Hidden; })
					]
				]
			];
	}

	TSharedRef<SButton> MakeFlatButton(const TAttribute<FText>& Label, const TAttribute<FText>& Tooltip, FOnClicked OnClicked, const TAttribute<bool>& IsEnabled, const TAttribute<EVisibility>& Visibility)
	{
		return SNew(SButton)
			.ButtonStyle(&FlatButtonStyle())
			.ContentPadding(FMargin(10.0f, 5.0f))
			.ToolTipText(Tooltip)
			.IsEnabled(IsEnabled)
			.Visibility(Visibility)
			.OnClicked(OnClicked)
			[
				SNew(STextBlock)
				.Text(Label)
				.Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 10))
			];
	}
}

#undef LOCTEXT_NAMESPACE
