#pragma once

#include "CoreMinimal.h"

// For FOnClicked, TAttribute and EVisibility, which the button's arguments use.
#include "Widgets/Input/SButton.h"

struct FButtonStyle;
struct FSlateBrush;

/**
 * The look the plugin's editor windows share, the Icon Studio and the guide, so they read as one plugin's tools: the same header, the
 * same rows down the side, the same flat buttons, tabs and colors.
 */
namespace InventoryEditorUI
{
	// The plugin's colors, those GitHub draws its alerts in. The guide's alerts use them, and the Icon Studio tells its kinds of settings
	// apart by them.
	FLinearColor Blue();
	FLinearColor Green();
	FLinearColor Purple();
	FLinearColor Amber();
	FLinearColor Red();
	FLinearColor Grey();

	/** White, so whatever draws it tints it with a color. */
	const FSlateBrush* WhiteBrush();

	/** Rounded, and white, so a border tints it with its background color. */
	const FSlateBrush* RoundedBrush();

	const FSlateBrush* NoBrush();

	/** Cards: a raised panel with a faint outline. */
	const FSlateBrush* PanelBrush();

	/** A dot, white so it's drawn in any color, for an 8 by 8 box. */
	const FSlateBrush* DotBrush();

	/** A ring in grey, for an 8 by 8 box: drawn untinted, as its outline keeps its own color. */
	const FSlateBrush* HollowDotBrush();

	/** Rows down the side, tabs and other flat buttons: nothing until hovered. */
	const FButtonStyle& FlatButtonStyle();

	/**
	 * The window's header: the plugin's logo and name, a line under the name, and the window's own actions at the right. The name and the
	 * line shorten with an ellipsis when the window is narrow, and nothing in the header is drawn outside it.
	 */
	TSharedRef<SWidget> MakeHeader(const TAttribute<FText>& Subtitle, const TSharedRef<SWidget>& Actions);

	/** A small capitalized label over a list down the side, such as CONTENTS. */
	TSharedRef<SWidget> MakeSidebarLabel(const TAttribute<FText>& Text);

	/** A row of a list down the side: a flat button that, while IsCurrent, is filled and has a bar in the accent color at its left. */
	TSharedRef<SWidget> MakeSidebarRow(const TAttribute<bool>& IsCurrent, const TAttribute<FText>& Tooltip, FOnClicked OnClicked, const TSharedRef<SWidget>& Content);

	/**
	 * A tab of a row of tabs: a flat button with a label, underlined in Color while IsSelected. The label keeps one weight, so the row
	 * doesn't shift when another tab is chosen.
	 */
	TSharedRef<SWidget> MakeTab(const TAttribute<FText>& Label, const TAttribute<FText>& Tooltip, const FSlateColor& Color, const TAttribute<bool>& IsSelected, FOnClicked OnClicked);

	/** A flat button with a label, as the header and the toolbars use. */
	TSharedRef<SButton> MakeFlatButton(const TAttribute<FText>& Label, const TAttribute<FText>& Tooltip, FOnClicked OnClicked,
		const TAttribute<bool>& IsEnabled = true, const TAttribute<EVisibility>& Visibility = EVisibility::Visible);
}
