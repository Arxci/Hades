# UI style sheet

The one place that says how this game's UI looks and how it is built: colours, text styles, sizes, textures, button styles, menus, low health, messages, input icons, and the rules for adding to them.

**Where this file lives:** `Docs/UI/UI_StyleSheet.md`, in the folder that holds the `.uproject`.

**The files next to it:** `Docs/UI/UI_PlayerSettings.md` says which settings the player gets, what they are called and how the settings menu works. `Docs/UI/README.md` says which document to open for what.

**How to use it with Claude:** start a UI request with "Read `Docs/UI/UI_StyleSheet.md` first and stay inside it", then fill in the briefing in section 17. When a design is approved or a value changes, this file is updated in the same piece of work, and a line is added to the change log at the bottom.

All sizes are pixels on a 1920 x 1080 screen. All colours are the six characters for the colour picker's Hex sRGB box.

---

## 1. Status

| Area | Status |
|---|---|
| Inventory screen: panel, tabs, grid, item details, condition, footer | Designed and built. You reported the steps done. |
| Item menu, with its shadow | Designed and built. You reported the steps done. |
| Text styles and button styles in sections 6 and 9 | Built. You deleted the old ones. |
| Low health, the quick slots, the quick slot menu, the pause menu, the question, and the frame and the objective that the inventory shares with the pause menu | Designed anew (section 10). You approved the page on 2026-12-26. Built, and seen in the game. |
| Input icons, second set: keyboard, mouse, Xbox, PlayStation, Switch | Drawn: 191 textures, one for every keyboard, mouse and gamepad key the engine has. Those of the keyboard, the mouse and the Xbox gamepad are seen in the game. PlayStation's are on their keys, but nobody has looked at them in the game. Switch's are on no keys yet (read on 2027-01-02). |
| Item descriptions | Eight written to the rule in section 10, five of them from your own text. Seen in the game. |
| Crosshairs, the ammo counter, and how they come and go | Designed and built (section 10). Your assets have them (read on 2026-12-26). |
| Messages: hints, notices, pickups and the objective. The band and the green of the ammo counter | Designed (section 11). You approved the picture and the motion on 2026-12-26. The code and the two textures are built. The steps in the editor were tried on copies of your assets in Unreal 5.7.4 on 2026-12-26. Your assets have them (read on 2026-12-26). |
| The Controls screen, the item box, world markers | Not designed as a set. They use the tokens and styles below. |

## 2. Working agreement

How design work on this project is done. These came out of the first round and are not optional.

1. Ask for the widget trees before writing steps. Never write steps against a widget that has not been seen. Say so where one has not been seen.
2. Steps are exact edits: the widget's name, the field, the value to set, and the value it has now.
3. Settings go in tables and layouts in trees. Text stays short.
4. Every section repeats the names it needs. No "as above", no pointing back to an earlier message.
5. Every claim is marked **checked** (read in the code, in a tree that was sent, or measured in a picture) or **from memory** (how the engine is remembered to behave, not run).
6. A question comes with its context, the options, and one recommendation.
7. Nothing new is made while something existing fits. Whatever is replaced gets a fate: kept, renamed, or deleted after the Reference Viewer shows nothing uses it.
8. A widget shared by several screens is not changed for one screen. The difference goes on the placed copy or its slot.
9. Code changes come as a patch file. No commit, push or pull request unless asked.
10. A list that is meant to be complete is compared with its source: the engine's own list, or the project's own files. If it cannot be compared, it is labelled partial. The first input icon set was a list written from memory, and it was 19 keys short.

## 3. Principles

| Principle | What it means in practice |
|---|---|
| Quiet and monochrome | Black, eight greys and one white. Colour appears only to carry a state: good, caution, bad. The blood and the red light at low health are such a state, too (section 10). |
| One highlight | Exactly one thing on screen is lit: a white tile or a white row with black text. Glow belongs to an item: to the lit tile, and to the lit row of a weapon. The lit row of a menu has none. On the HUD, two small things of a message glow for a moment: a key that was pressed, and the diamond of an objective (section 11). |
| Square and thin | Square corners on panels, tiles, keys and menus. Lines are 1 pixel, on a small screen, too: each is a Modular Line (section 15). Circles are kept for things that are round in the hand: gamepad buttons, sticks, the hold ring. There are three exceptions: crosshairs (section 10), the small diamond above an objective (section 11), and the joint, a dot 6 wide where two lines of a panel meet (section 10). |
| Texture, not decoration | Grime and scratches sit over the picture. No gradients, except inside the highlighted tile, at the two ends of a band, and at the ends of the line under an objective (section 11) and of the four lines of a question (section 10). No rounded cards, no coloured fills. |
| Two typefaces | Oswald for names, labels, buttons and tabs. Libre Franklin for sentences. |
| Named by job | A style is named for what it does (`TS_Heading`), never for the widget or screen that first used it. |

Mood references you gave: the inventory of Resident Evil 7, and Grace's inventory in Resident Evil Requiem.

You decided on 2026-12-22: the inventory screen is the style point. Every other screen and the HUD take their tiles, plates, lines, texts and colours from it.

## 4. Reference frame

| Thing | Value | Basis |
|---|---|---|
| Design size | 1920 x 1080 | |
| Font size unit | a Size of 20 is 20 pixels | checked: `FontDPI=72` in the project config |
| Box textures (frames, panels) | 1 texture pixel = 1 screen pixel | |
| Icon and cell textures | drawn at half their size, so they stay sharp at 4K | |
| A window of another shape | What the player reads stays inside 1920 x 1080, in the middle. A dark background, and a line or band that ends at the edge of the screen, goes on to the edge of the window: it lies in a Modular Screen Edge Box | checked in Unreal 5.7.4 on 2026-12-27 |
| Smallest text | 18 | Xbox Accessibility Guideline 101: at least 18 px at 1080p on PC, 26 px on console. Checked on learn.microsoft.com, 2026-12-20 |
| Text contrast | at least 4.5 to 1; large text and UI parts at least 3 to 1 | WCAG 2.2, 1.4.3 and 1.4.11. Checked on w3.org, 2026-12-20 |

## 5. Colour

| Token | Hex | Used for | Contrast on 000000 | Contrast on 1E1E1E |
|---|---|---|---|---|
| Black | `000000` | panel, footer strip, text on a lit row or tile | | |
| Plate | `121212` | the plate of an empty cell | | |
| Band | `000000` | the band behind every message, the ammo counter, the quick slots, and the objective in a menu, at 78 percent (`000000C7`). As the cover, it lies over the whole game behind the pause menu, the quick slot menu and a question | | |
| Tile | `1E1E1E` | filled tile, key and button face of input icons | | |
| Line | `3D3D3D` | 1 pixel lines: panel edges, tab rule, strip line, rules between blocks | 1.9 | 1.5 |
| Line strong | `5F5F5F` | outline of input icons; text of a disabled button; the line in the ammo counter | 3.3 | 2.6 |
| Text dim | `868686` | captions, closed tabs, prompt names, secondary values, the word Empty of a free quick slot, and an action of the item menu that cannot run, whose row is this grey while it is lit; the plus sign between two keys, the line under an objective, the joints of a panel | 5.8 | 4.6 |
| Text | `B4B4B4` | sentences, button text, legends of input icons, menu row icons, spare rounds; the title of an objective that is done | 10.1 | 8.0 |
| Text bright | `E4E4E4` | headings, open tab, single-line labels, counts, loaded rounds, the lines of a crosshair, the diamond of an objective | 16.5 | 13.1 |
| Cell lit | `D3D3D3` | only the Tint over the picture of an empty cell while it is lit. Nothing is drawn in it by itself | | |
| White | `F8F8F8` | the highlight: lit tile, lit row; the dot of a crosshair; a notice for a moment, when it is sent again | 19.8 | 15.7 |
| Good | `40E778` | healthy status, full count: a full gun in the ammo counter, on a tile and in its row, and a full stack | 12.9 | 10.3 |
| Caution | `E0B04A` | middle status | 10.5 | 8.3 |
| Bad | `E0554F` | worst status, low count | 5.6 | 4.4 |

Contrast figures are computed with the WCAG formula.

The band and the cover let a little of the game through. In front of a pure white wall they are `383838`, and what lies on it still reaches 9.2 to 1 (`E4E4E4`), 7.2 (`40E778`), 5.7 (`B4B4B4`), 3.2 (`868686`) and 3.1 (`E0554F`). For a small text, 4.5 to 1 would be right. So on a band and on the cover, the last two are only for a sign, a line, the ammo counter's large number, and small texts that nobody needs to play on: a caption, the word Empty, and the red rounds in a weapon's row, which the ammo counter shows large (section 18).

The player can give the crosshairs one of four other colours. They are in `UI_PlayerSettings.md`, section 8. They are the player's choice, not part of this palette, and nothing else uses them.

Rules:

- Text uses Text dim or brighter. Line and Line strong are for lines and for disabled text only.
- A state colour never stands alone: the status also shows its word, and a low count is a small number. The one exception is the green of a full gun and of a full stack: nothing else says that they are full. The number still says how many there are, so a player who cannot see the green misses nothing they need.
- Brush Tint stays `FFFFFF` on textures that carry their own colour.
- Dims over the game: the cover is black at 78 percent, like the band, behind the pause menu, the quick slot menu and a question. The inventory has none, so the game stays in sight beside its panel, and what stands beside the panel lies on the band: the objective and the condition. The panel and the footer strip are black at 90 percent.

## 6. Typography

Fonts: `Font_Oswald` with typefaces Regular and Medium; `Font_LibreFranklin` with Regular. In both, Regular is called `Default`: pick that name as the Typeface.

| Style | Parent | Font | Typeface | Size | Letter Spacing | Color | Line Height % |
|---|---|---|---|---|---|---|---|
| `TS_Caption` | | Oswald | Regular | 18 | 90 | `868686` | 1.0 |
| `TS_Heading` | | Oswald | Medium | 28 | 12 | `E4E4E4` | 1.0 |
| `TS_Description` | | Libre Franklin | Regular | 20 | 0 | `B4B4B4` | 1.25, Apply Line Height To Bottom Line on |
| `TS_Button` | | Oswald | Regular | 20 | 20 | `B4B4B4` | 1.0 |
| `TS_Button_Dim` | `TS_Button` | inherited | inherited | inherited | inherited | `868686` | inherited |
| `TS_Button_Inverse` | `TS_Button` | inherited | inherited | inherited | inherited | `000000` | inherited |
| `TS_Button_Disabled` | `TS_Button` | inherited | inherited | inherited | inherited | `5F5F5F` | inherited |
| `TS_Label` | `TS_Button` | inherited | inherited | inherited | inherited | `E4E4E4` | inherited |
| `TS_Button_Large` | `TS_Button` | inherited | inherited | 28 | inherited | inherited | inherited |
| `TS_Button_Large_Inverse` | `TS_Button_Large` | inherited | inherited | inherited | inherited | `000000` | inherited |
| `TS_Button_Large_Disabled` | `TS_Button_Large` | inherited | inherited | inherited | inherited | `5F5F5F` | inherited |
| `TS_Tab` | | Oswald | Regular | 20 | 80 | `868686` | 1.0 |
| `TS_Tab_Hover` | | Oswald | Regular | 20 | 80 | `B4B4B4` | 1.0 |
| `TS_Tab_Active` | | Oswald | Regular | 20 | 80 | `E4E4E4` | 1.0 |
| `TS_Stat_Item` | | Oswald | Medium | 20 | 0 | `E4E4E4` | 1.0 |
| `TS_LoadedAmmo` | `TS_Stat_Item` | inherited | Regular | 36 | inherited | inherited | inherited |
| `TS_SpareRounds` | `TS_Stat_Item` | inherited | Regular | 19.5 | inherited | `B4B4B4` | inherited |

All seventeen live in `/Game/_/UI/Styles/TextStyle`. Uses Drop Shadow is off in all of them (checked in the project on 2026-12-24, and in the three large ones on 2026-12-27). Capital letters are set on the text widget with Transform Policy, not in a style.

Every text is a **Modular Text** from the Palette. It shows the size of its style, times the player's setting Text Size.

Which style for which text:

| The text | Style |
|---|---|
| The one main name or number of a block: screen title, item name, status, the objective in a menu, what a question asks | `TS_Heading` |
| A small tag in capitals above or beside something | `TS_Caption`, with To Upper on the text |
| Small words that lead into the name under them, such as `Quick slot for` | `TS_Caption`, as they are typed |
| One line that names a thing or an action and is not on a button: item name in a message, a count, words beside a key, a marker's title | `TS_Label` |
| A quieter second value on the same line | `TS_Button_Dim` |
| The weapon's name in its row; the word Empty in a free one | `TS_Button`; `TS_Button_Dim` |
| Anything that can wrap: a description, a message body, the sentence under a question | `TS_Description` |
| Words on a button | nothing on the text; the button's Style gives it (section 9) |
| A tab | `TS_Tab`, `TS_Tab_Hover`, `TS_Tab_Active` through `BS_Button_Tab` |
| A count on a tile, or at the end of a weapon's row | `TS_Stat_Item` |
| The ammo counter's two numbers | `TS_LoadedAmmo` and `TS_SpareRounds`, and nothing else |

A count changes colour with its fullness: full `40E778`, partly full `E4E4E4`, low `E0554F`. On a lit row it is black, like the name. The count of a stack never turns red, because a small stack is nothing bad.

A label that sits straight on the game picture, with no dark band behind it, may tick Uses Drop Shadow with offset 1, 1 in black.

## 7. Layout numbers

| Thing | Value |
|---|---|
| Grid cell; gap | 96 x 96; 10 |
| Grid, four cells across | 414 |
| Inventory panel (`Panel`) | 510 wide, 80 from the right edge, down to the footer strip |
| Panel inner padding | 48, 64, 48, 0 |
| Tab row | At least 44 high. The two arrows leave 202 for the letters of both names (section 10, Tabs) |
| Space above the grid; above the first rule | 24; 24 |
| Space above and below the item details | 21 each |
| Footer strip | 102 high, and higher with larger text: `W_MenuFooter`, section 10. From the bottom: 22 empty, 30 prompts, 13 empty, 24 description line, 12 empty, and the line at its top |
| Footer box | right aligned, 128 from the right, 10 from the bottom. The prompts stand in the middle of a row that is at least 55 high |
| Between footer prompts | 20 |
| Item menu | at least 236 wide, and wider when a text needs it. Inner padding 9, rows 40 high and at least 218 wide, 8 from the item |
| Row of the item menu | Button Padding 12, 0, 12, 0; Min Height 40 |
| Row of the pause menu | 442 wide, 54 high, and larger when its text needs it; Button Padding 20, 0, 20, 0 |
| Pause menu | rows 108 from the left edge, so their text stands at 128; the list's middle is 40 above the middle of the screen. With larger text the list starts below the objective when it needs the room. 14 between the caption and the first row. Between two groups 16, a line of 1, and 16 |
| Objective in a menu | 128 from the left edge, 64 from the top. The text goes on in the next line at 620. The band reaches 60 past the text on the left, 72 on the right, and 14 above and below |
| Item details | category at least 27 high, name 41 high pulled up 3, description 11 below the name. It gets what is left of the column: nine lines, and with Text Size at 200% three |
| Condition block | 414 x 65, and higher with larger text, 20 above the footer strip. In the inventory 128 from the left edge, on the band, which reaches 60 past it on the left, 72 on the right, 14 above it, and down to the footer strip. In the pause menu 128 from the right edge. Its word has at least 140, and the heartbeat gets the rest |
| Row of a weapon | 356 wide, 40 high, and larger when its text needs it. From the left: 6 empty, the key at 30 x 30, 14 empty, the name. At the right end the rounds, at least 20 after the name, and 14 empty |
| Quick slots on the HUD | a row for each weapon on a slot, 100 from the left edge, 120 from the bottom, level with the ammo counter. The band reaches 60 past the rows on the left, 72 on the right, and 6 above and below |
| Ammo counter on the HUD | 193 x 50, 100 from the right edge, 120 from the bottom |
| Messages | in section 11 |
| Quick slot menu | its middle is 665 from the left edge and 460 from the top, half way between the edge and the inventory's panel. The weapon's picture, 15, its caption and name; 30; the four rows; 30; the sentence. With larger text it starts below the objective behind it when it needs the room. The cover stops at the footer strip, so the prompts stay bright |
| Question | 740 wide, and as high as its words: 300 with a title, one line and two answers, and 54 more for each further answer. Inner padding 48, 42, 48, 40. 8 between the title and the sentence, 30 between the sentence and the answers. An answer is 644 wide and at least 54 high. The four lines go on for 1200 to the sides, and for 700 up and down |

Spacing steps in use: 3 to 16, 18, 20, 21, 22, 24, 28, 30, 32, 40, 42, 48, 60, 64, 72, and for messages 36, 56 and 88. Pick from these before adding another.

## 8. Textures

| Texture | Size | Draw As | Margin | Image Size | Used by |
|---|---|---|---|---|---|
| `T_UI_CellFilled` | 64 x 64 | Box | 0.25 | | background of a filled tile |
| `T_UI_CellHighlight` | 64 x 64 | Box | L 0.0625, T 0.3125, R 0.0625, B 0.3125 | 16, 16 | white tile, Fill Brush of `W_TileHighlight` |
| `T_UI_CellGlow` | 160 x 160 | Box | 0.4375 | 16, 16 | its glow, Glow Brush of `W_TileHighlight` |
| `T_UI_CellEmpty` | 192 x 192 | Image | | 96, 96 | empty cell; highlighted with Tint `D3D3D3` |
| `T_UI_CellLocked` | 192 x 192 | Image | | 96, 96 | locked cell |
| `T_UI_MenuPanel` | 16 x 16 | Box | 0.25 | | item menu background with its 1 pixel border |
| `T_UI_MenuShadow` | 176 x 176 | Box | 0.4545 | | shadow around the item menu, slot padding -40, -28, -40, -52 |
| `Icons/T_UI_ItemAction_*` | 32 x 32; Store and Transfer 64 x 64 | Image | | 28, 28 | the icons of the item menu, and the mark on the tile of the weapon in hand. White, with a black border of 0.5 and a small soft shadow in black, blur 0.5. Exported from Figma at 1x, not at double size: the game leaves out lines this thin when it draws a texture at less than half its size. Store and Transfer, the icons of Store and Take, have no border |
| `Inventory/T_UI_CornerBadge` | 125 x 100 | Image | | 36, 24 | behind the count on a tile, in `W_ItemStat` |
| `Icons/T_UI_Icon_ChevronLeft`, `Icons/T_UI_Icon_ChevronRight` | 64 x 64 | Image | | 14, 14 | the two arrows beside the inventory's tabs, with Tint `868686` |
| `T_UI_RowHighlight` | 8 x 40 | Image | | 8, 40; in `W_RowHighlight` 16, 16 | lit row of a menu; white row, Fill Brush of `W_RowHighlight` |
| `T_UI_RowGlow` | 112 x 96 | Box | 0.4375 | 16, 16 | its glow, Glow Brush of `W_RowHighlight` |
| `T_UI_LineFade` | 128 x 128 | Image | | 128, 1 or 1, 128 | the four lines of a question. It is white and fades toward all four edges; Tint `3D3D3D` |
| `T_UI_TabGlow` | 512 x 128 | Image | | | open tab, 28 high, opacity 0.15 |
| `T_UI_TabLine` | 512 x 4 | Image | | | open tab underline, 2 high, opacity 0.75 |
| `T_UI_GrimeFilm` | 1920 x 1080 | Image | | | full screen, under the panel |
| `T_UI_Scratches` | 3840 x 2160 | Image | | | full screen, over everything |
| `T_UI_Band` | 128 x 8 | Box | L 0.4375, T 0, R 0.4375, B 0 | 128, 8; in the ammo counter 193, 50 | band behind every message, the ammo counter, the quick slots, and the objective in a menu. It is white, and Color and Opacity makes it `000000C7`. Its soft ends are 56 wide. With Draw As Image and 128, 1, it is the line under an objective, in `868686` |
| `T_UI_DiamondGlow` | 192 x 192 | Image | | 48, 48 | glow around the diamond of an objective, slot padding -18.5; Color and Opacity `E4E4E4` |
| `Masks/T_BackgroundMask` | 128 x 128 | Image | | 54, 54 | your own texture: the light behind a key that was pressed, slot padding -9 |
| `Icons/T_WorldMarker_Interactable` | 256 x 256 | Image | | 55.7, 55.7 | the ring of a world marker |
| `T_UI_Marker_Flash` | 384 x 384 | Image | | 72, 72 | the flash behind a world marker as it appears |
| `T_UI_Marker_LabelPlate` | 384 x 168 | Box | 0 | 96, 42 | the plate behind a world marker's words |
| `Icons/T_UI_Icon_ChevronDown` | 64 x 64 | Image | | 16.5, 16.5 | the arrow of a world marker at the edge of the screen |

Import settings for every UI texture: Compression Settings Uncompressed (RGBA8), Mip Gen Settings NoMipmaps, Texture Group UI, sRGB on. (Older versions of Unreal call that compression UserInterface2D (RGBA).)

Crosshairs have no texture. A shader draws them (section 10). The blood at low health is no UI texture, and has import settings of its own (section 10).

Rules:

- A Box margin must end past the drawn line, in the plain part of the texture. A margin that ends on the line smears it into a soft band. This is why the 16-pixel frames use 0.25.
- Set Image Size after picking the image. Picking fills it in with the texture's own size.
- An image inside a highlight widget gets an Image Size smaller than its button (16, 16), so it never sets the button's size.

## 9. Button styles

They lie in `/Game/_/UI/Styles/ButtonStyles`. Every style has Single Material off.

| Style | Brushes | Button Padding | Min Height | Text styles |
|---|---|---|---|---|
| `BS_Button_Tab` | none | 0 | 44 | Normal `TS_Tab`; Hovered `TS_Tab_Hover`; Selected and Selected Hovered `TS_Tab_Active`; Disabled `TS_Tab` |
| `BS_Button_Action` | none | 0 | 0 | Normal `TS_Button_Dim`; Hovered and Selected `TS_Button`; Disabled `TS_Button_Disabled` |
| `BS_Button_ContextMenu` | none | 12, 0, 12, 0 | 40 | every state `TS_Button`; Disabled `TS_Button_Disabled` |
| `BS_Button_ContextMenu_Highlight` | `T_UI_RowHighlight`, 8 x 40, on every state but Disabled | 12, 0, 12, 0 | 40 | every state `TS_Button_Inverse`; Disabled `TS_Button_Disabled` |
| `BS_Button_ContextMenu_Unavailable` | none | inherited | inherited | every state `TS_Button_Dim`; Disabled inherited |
| `BS_Button_ContextMenu_Unavailable_Highlight` | as `BS_Button_ContextMenu_Highlight`, with Tint `868686` | inherited | inherited | inherited |
| `BS_Button_Menu` | none | 12 on every side | 40, and Min Width 350 | every state `TS_Button`; Disabled `TS_Button_Disabled` |
| `BS_Button_Menu_Highlight` | `T_UI_RowHighlight`, 8 x 40, on every state but Disabled | inherited | inherited | every state `TS_Button_Inverse`; Disabled inherited |
| `BS_Button_Large` | none | 20, 0, 20, 0 | 54, and Min Width 442 | every state `TS_Button_Large`; Disabled `TS_Button_Large_Disabled` |
| `BS_Button_Large_Highlight` | `T_UI_RowHighlight`, 8 x 40, on every state but Disabled | inherited | inherited | every state `TS_Button_Large_Inverse`; Disabled inherited |
| `BS_InventoryCell` | `T_UI_CellEmpty` 96 x 96; Disabled `T_UI_CellLocked` | 0 | 0 | none |
| `BS_InventoryCell_Highlight` | `T_UI_CellEmpty` 96 x 96 with Tint `D3D3D3`; Disabled `T_UI_CellLocked` | 0 | 0 | none |
| `BS_QuickSlot` | none | 0 | 0 | none |

While a button is lit, its Highlight Style takes the place of its Style, sizes included. So a highlight style is a child of its normal style and changes no size. `BS_Button_Large` is a child of `BS_Button_Menu`. The two Unavailable styles take the place of those two while the button is locked, so they are children of them. They also have the sound that answers a press: Locked Clicked Sound is `UI_Confirm_07_Cue`, which the inventory plays when something cannot be put down.

`BS_ItemSlot` and `BS_Slot` belong to the item box, which is not designed yet.

| Widget | Style | Highlight Style |
|---|---|---|
| `W_TabButton` | `BS_Button_Tab` | none. The open tab is the Selected state |
| `W_BoundActionButton` | `BS_Button_Action` | it has no such field |
| `W_MenuButton` by itself: the Controls screen. Its child `W_PromptAnswer`, with Min Height 54: the answers of `W_PromptConfirm` | `BS_Button_Menu` | `BS_Button_Menu_Highlight` |
| rows of `W_PauseMenu` (`W_MenuButton`) | `BS_Button_Large` | `BS_Button_Large_Highlight` |
| `W_ItemMenuButton`, a child of `W_MenuButton`: the eight rows of `W_ItemMenu` | `BS_Button_ContextMenu`; Unavailable Style `BS_Button_ContextMenu_Unavailable` | `BS_Button_ContextMenu_Highlight`; Unavailable Highlight Style `BS_Button_ContextMenu_Unavailable_Highlight` |
| `W_GridCell` | `BS_InventoryCell` | `BS_InventoryCell_Highlight`; Holding Style `BS_InventoryCell` |
| `W_QuickSlotMenuEntry` | `BS_QuickSlot` | none; the look is drawn by the row inside it, `W_QuickSlot`, which is no button |

## 10. Components

### Item tile (`W_GridItem`)

| Part | Draws |
|---|---|
| `Icon` | the item's picture |
| `Background` | `T_UI_CellFilled`, as a box: the dark tile with its inner shadow |
| `Highlight` | `W_TileHighlight`: the white tile and the glow, shown while the item is highlighted or its menu is open |
| `EquippedMarker` | `T_UI_ItemAction_Equip`, top right, 28 x 28: the picture of Equip in the item menu |
| `QuickSlotKeyWidget` | `W_InputKey` at 70 percent, top left: the key of the item's quick slot |
| `CornerStat` | `W_ItemStat`, bottom right: the count (section 6) |

The code needs none of these parts. It fills the ones it finds by their names, so a part with another name simply shows nothing. Only `CornerStat` can have any name.

| State | Look |
|---|---|
| Normal | dark tile `1E1E1E` with an inner shadow |
| Highlighted | white tile, slightly darker at its top and bottom, with a soft glow reaching 22 past the tile, pulsing |
| Menu open on it | stays lit, and stops pulsing |
| Equipped | the picture of Equip, top right |

The glow is a Box brush, so it keeps its shape on items of 2 x 1 and 2 x 2 cells.

### The light on a tile and on a row (`W_Highlight`)

A white area, 1 inside the edge, with a glow around it that reaches 22 past the edge. Both pulse together. All of that is in `W_Highlight`, so tiles and rows pulse alike. Its children only pick the two pictures, Fill Brush and Glow Brush: `W_TileHighlight` for a tile of the grid, `W_RowHighlight` for the row of a weapon. What every light needs goes into `W_Highlight`, and what only tiles need goes into `W_TileHighlight`.

### Cells (`W_GridCell`)

Empty: outline, black ring and plate (`T_UI_CellEmpty`). Locked: `T_UI_CellLocked`. Highlighted empty: `T_UI_CellEmpty` with Tint `D3D3D3`.

### Tabs (`W_Tabs`)

The row of tabs is the same widget in every menu, and it has no tabs of its own: each screen types them on its copy.

Label in capitals with 18 either side. The open tab has a glow 28 high at 0.15 and an underline 2 high at 0.75, both reaching 12 past the button. A tab never takes the highlight.

For translators: in the inventory, both names together may have about 19 letters, in every language. A Scale Box around the tabs there, `TabFit` in `W_InventoryScreen`, makes longer ones smaller, so they never lie over the arrows. That is the net, not the plan: every letter should stay as large as it was made. `W_Tabs` itself has no such box, and neither has Controls.

### Footer prompt (`W_BoundActionButton`)

```
HorizontalBox
├ Overlay                 padding 0, -12, 0, -12
│  └ InputActionWidget    the icon, and the hold ring at 54 x 54
└ Text_ActionName         9 after the icon
```

The row is at least 55 high, with or without a hold: Min Height on `W_BoundActionButton`. The hold ring is your own material, `M_UI_ProgressRing`, filled through its `Progress` parameter. It is a circle centred on the icon and is not part of this style sheet's textures.

### The frame of a full-screen menu (`W_MenuFrame`)

What is around every full-screen menu: the blur and the cover over the game, the grime, the footer strip with its line, the prompts, and the scratches over it all. The inventory and the pause menu are built in it, and a new full-screen menu starts with it. Everything dark in it goes on to the edge of the window.

**A new full-screen menu** is a Widget Blueprint with the parent **Modular Activatable Widget**, and this frame goes into it. `Plugins/ModularUI/README.md` has every step: section 2.1, Make your first screen.

| Setting on the copy in a menu | Inventory | Pause menu |
|---|---|---|
| Blur Strength | 0 | 5 |
| Dim Opacity | 0 | 0.78 |

A menu puts its own parts in two places of the frame: Description, the one line above the prompts, and Content, everything above the footer strip.

The strip's height is in one widget, `W_MenuFooter`: at least 102, and higher with larger text. The line above the prompts always has its room, so nothing moves when a sentence comes. The quick slot menu and the question lie over another menu and have no frame. They have a `W_MenuFooter` of their own, so their prompts and their cover match the strip behind them. A menu's own height is never typed as 102: it gets what the footer leaves.

### Objective in a menu (`W_Objective`)

`OBJECTIVE` in `TS_Caption`, and under it what to do in `TS_Heading`, on the band. The inventory and the pause menu have it at the top left. It reads the objective when the menu opens, and without one it is not there.

### Item menu (`W_ItemMenu`)

Black panel with a 1 pixel border, at least 236 wide, soft shadow around it. Each row is a `W_ItemMenuButton`, which has what all eight share: their styles, and the colours of their icons. A copy in the menu sets only its icon and its words, Discard also its hold, and Store and Take the black of their lit icon. Rows are 40 high. The lit row is white with black text; other rows have `B4B4B4` text and icons. The icon on the lit row keeps its own colors, white with black lines. Only Store and Take turn black there: they have no border, so in white nobody would see them. It opens to the right of the item, 8 away, level with its top.

You decided on 2027-01-01 how an action looks that cannot run now, such as Use at full health: it stays in its place, in grey. Its text and icon are `868686`. While it is lit, its row is `868686` instead of white, with black text and icon, and the sentence above the prompts says why it cannot run. A press does nothing but answer: the row shakes once, and a short sound plays.

### Quick slots and the quick slot menu (`W_QuickSlot`, `W_QuickSlotMenu`)

You decided on 2026-12-26: a list of names in both places, without pictures. It takes the place of the plus of four tiles, and of your decision of 2026-12-22 to leave the quick slots as they were.

A row is one widget in both places, `W_QuickSlot`. In the menu it lies in a button, `W_QuickSlotMenuEntry`, which draws nothing itself. A row shows the key of its slot, on the device in use, then the weapon's name and the rounds in it. The lit row is `W_RowHighlight`: white, with the glow and the pulse of a lit tile. The name and the rounds are black on it, and the key stays as it is.

| | On the HUD | In the quick slot menu |
|---|---|---|
| Rows | one for each weapon on a slot. Without any, nothing shows | always all four. A free one says `Empty` |
| The lit row | the weapon in hand | the one the player points at or steps to |
| Behind them | the band | the cover |
| Around them | nothing | above, the weapon's picture, as large as in the inventory, with `Quick slot for` and its name. Below, one sentence that says what the lit row does |

On the HUD they come when the player uses a slot, and when something on them changes: another weapon is in hand, a new one has come, or one is gone. They fade in within 0.15 seconds, stay 2, and fade out within 0.25. They lie in a box, `QuickSlotBox` in `W_HUDLayout`, which has the same three settings as the ammo counter's: Show Transition, Stay Time and Hide Transition. The player can keep them on all the time or turn them off: `UI_PlayerSettings.md`, setting Quick Slots.

In the quick slot menu, the key of a slot lights its row on the keyboard. On a gamepad, up and down go one row on, as in every other list, and left and right do nothing. The rows show the D-pad there, too, because it draws the weapon later. The sentences:

| The lit row | Sentence |
|---|---|
| is free | `Put it on this slot.` |
| has this weapon | `Take it off this slot.` |
| has another weapon, and this one has a slot, too | `Swap places with the Handgun.` |
| has another weapon, and this one has no slot | `Replace the Handgun.` |

### Pause menu (`W_PauseMenu`)

You decided on 2026-12-26: large names on the left, in rows that are all equally wide, so the mouse goes straight down them.

| Part | Look |
|---|---|
| Behind it | the frame, with its blur and the cover |
| `PAUSED` | `TS_Caption` above the rows |
| Row | `W_MenuButton` with `BS_Button_Large`, its text on the left. The lit one is white with black text, and has no glow |
| Between two groups of rows | a line of `3D3D3D` |
| Objective | top left, as in the inventory |
| Condition | bottom right, as high as in the inventory, which has it at the bottom left |
| What the lit row does | one short sentence in the footer: `Back to the game.` |

The order of the rows, also for the ones to come: Resume, Load, Restart; Settings, Controls; Quit to Main Menu, Quit to Desktop. Resume is lit first. After the last row comes the first one again. Quit to Main Menu stays hidden until Main Menu Level on `W_PauseMenu` names a level.

The pause menu also opens by itself, unless a menu is open already: when the gamepad in use goes out, with the notice `The controller is disconnected.`, and when another window comes up. While you play in the editor, only the gamepad opens it. While another window is in front, the game doesn't listen to the gamepad (`Slate.RequireFocusForGamepadInput` in `Config/DefaultEngine.ini`).

### The question (`W_PromptConfirm`)

One widget for every question in the game. You decided on 2026-12-26: a box with the lines and the joints of the inventory's panel.

The box is black, on the cover. Its four lines go on past the corners and fade out, and a joint lies on each corner.

| Part | Rule | Yes | No |
|---|---|---|---|
| Title | What will happen, in the words of the row that asks | `Quit to desktop?` | `Are you sure?` |
| Sentence | What it costs the player. If it costs nothing, there is no sentence, and its place is gone | `You'll start from the beginning next time.` | `Please confirm.` |
| Answers | The first one does it, and says what it does. The last one is `Cancel` | `Quit to Desktop`, `Cancel`. Or `Save and Quit`, `Quit Without Saving`, `Cancel` | `Yes`, `No` |

`Cancel` is lit first, so a key that was pressed by mistake changes nothing. The keys for back mean `Cancel`, too. A click beside the box does nothing.

With any number of answers, the last one is lit first, and back means it. A question that doesn't end with `Cancel` can name another one for both. How to ask one is in `Plugins/ModularUI/README.md`, section 7.

### Sounds of the menus

| When | Sound |
|---|---|
| The inventory opens; closes | `UI_Fader_01_Cue`; `UI_Esc_07_Cue` |
| The pause menu opens; closes | `UI_Fader_07_Cue`; `UI_Esc_07_Cue` |
| The item menu, the quick slot menu, the Controls screen or a question opens; closes | `UI_Confirm_07_Cue`; `UI_Esc_05_Cue` |
| The light moves to another row, button, item or cell, or the mouse comes onto a tab | `UI_Button_04_Cue` |
| A press on an action of the item menu that cannot run | `UI_Confirm_07_Cue` |

You decided on 2027-01-02: any other press is silent, because what it opens or closes has a sound already. A menu has its two in **Open Sound** and **Close Sound**, a button its one in **Highlight Sound**. A tab never takes the light, so its sound is in its style: **Hovered Sound** of `BS_Button_Tab`. What is heard as an item is moved is in **Sounds** on `W_InventoryScreen`.

### Low health

You decided on 2026-12-26: your own blood, only clearer. The amount is the normal one, dried blood stays until the player heals, and the heartbeat is heard for a moment, never all the time.

| | Wounded, under 60 percent | Critical, under 30 percent | A hit |
|---|---|---|---|
| Blood at the edges | a little, dried and brown | more of it, and fresh | fresh, at the edge the hit came from. It is gone within a second |
| Red light at the edges | none | swells with every beat of the heart | at the edge the hit came from. It is gone within a second |
| The picture | loses a little colour, and gets a little darker and softer at the edges | the same, but more | |
| Sound | | six heartbeats as it begins, each one softer | the hit. At critical health also three heartbeats |

Critical begins strongly: it is at its strongest for 1.4 seconds, and calm after 3.4. From 60 percent up, nothing shows.

- **The middle of the screen stays free.** The part of the screen that is more than half covered is 2 to 3 percent while wounded, 7 percent at critical health, and 15 percent in its first seconds (measured on the page you approved).
- **No more than three pulses a second,** however fast the heart beats and however many hits come. That is the limit for flashing.
- **Colour never tells it alone.** Blood has a shape, a hit has a side and a sound, and the word for the condition is in the inventory and in the pause menu.
- **Two player settings change it,** in `UI_PlayerSettings.md`. Screen Effects makes all of it weaker, and at 0 percent a thin trace of the blood is left. Blood at Off turns the blood into gray stains. The red light stays.
- While the game is paused, the blood and the light are hidden, and nothing moves.

Its colours have the hue of `E0554F` (section 5), only darker. The game shines through the blood, so its colour changes with what is behind it. In front of black, it is:

| | Where it is thin | Where it is the thickest |
|---|---|---|
| Fresh blood | `360504` | `240302` |
| Dried blood | `2C0906` | `1A0504` |
| Gray stains | `2A2928` | `161515` |
| Red light | `BD1B12`, added to the picture | |

How it is built: no widget. The material `M_PP_LowHealth` changes the picture of the game itself, so the HUD over it stays sharp. The shader `Shaders/LowHealth.ush` draws it, with one texture, `T_PP_Blood`. All amounts are on `BP_HeroCharacter`, in its Condition Component: Heart, Low Health and Sounds.

`T_PP_Blood` is 512 x 288. What it holds are amounts and not colours, so its import settings are its own: Compression Settings Uncompressed (RGBA8), Mip Gen Settings NoMipmaps, Texture Group UI, sRGB off, X-axis and Y-axis Tiling Method Mirror.

### Crosshairs

You decided on 2026-12-22: a crosshair may use round shapes, diagonal lines and lines of 2 to 3 pixels. That holds for crosshairs only. Everything else in this file stays square, with lines of 1 pixel.

Each kind of weapon has its own crosshair. You decided on 2026-12-23: the handgun's is matched to your recordings of Resident Evil Requiem, and the shotgun's does the same things, only slower.

| | Handgun | Shotgun |
|---|---|---|
| Shape | Four lines: left, right, above, below | Two arcs, left and right |
| Thickness | 2 | 2 |
| Wide | Lines 16 long, starting 35 from the middle | Arcs 77 high, part of a circle with a radius of 80, 148 from the middle |
| Closed | Lines 8 long, starting 11 from the middle, and the center dot | Arcs half as large, 72 from the middle, and the center dot |
| Closing | 0.75 seconds at one speed. Then the last 5 snap shut in 0.08 seconds | 1.37 seconds at one speed. Then the last 22 snap shut in 0.13 seconds |
| Change of size | Only in the snap: the lines get half as long | Only in the snap: the arcs get half as large |
| Walking | The closed look is gone at once: long lines, no dot. Wide after 0.22 seconds, stays wide while the player moves, and starts closing as soon as they stop | the same, wide after 0.3 seconds |
| Crouching | Closes 1.2 times as fast | the same |
| A shot | Wide open at once. It waits 0.5 seconds, then closes again | the same |
| Fade | 0.18 seconds. In: fast at first, then slower. Out: slow at first, then faster | the same |
| Colour | Lines `E4E4E4`, dot `F8F8F8`. With another colour picked by the player, both have that colour | the same |
| Edge | A soft black shadow, no outline. Its blur is 1.5, and it is three times as strong as Requiem's. It stays black in every colour | the same |

Basis: the handgun's sizes and times are measured in your recordings, frame by frame, and so is crouching. The shotgun closes in 1.5 seconds because Requiem's revolver, the slower gun in the recordings, takes 1.48. Its snap of 0.13 seconds is a choice, not measured: in Requiem every gun snaps in 0.08 to 0.1 seconds. The shotgun's shape and wide size are measured in your one photo. The radius of 149 that stood here before was measured wrong. Its closed size is a proposal you approved.

- It is wide when the player starts to aim, closes while they stand still, and opens again when they walk or shoot. You decided this: as in Resident Evil Requiem.
- It shows where the weapon can really hit: the lines stand at the weapon's own spread. Only the snap at the end is a look.
- Crouching makes it close faster. You decided this: do what Requiem does. In your recording of Grace it closes 1.2 times as fast (measured).
- Turning the view never opens it. You decided this. In the recordings of Requiem every opening comes from walking or a shot (checked).
- The center dot is round and 6 across. Every crosshair has the same one, also a crosshair that is added later. It appears at the moment the crosshair is closed, without a fade. You decided this. The player can keep it on all the time or turn it off: `UI_PlayerSettings.md`, setting Center Dot.
- A shot from a closed handgun crosshair hits exactly the middle. You decided this: do what Requiem does. More stagger and more critical hits come later, as they need enemies.
- Requiem's own shadow gets too faint on a white wall. Three times as strong, the lines in white reach 5.8 to 1 on pure white, 7.7 to 1 on a bright wall and 16.5 to 1 on black, and in the faintest colour, pink, 4.3, 5.8 and 12.3 (measured on the finished shader at 1080p). The arcs and the ends of the lines are fainter on a bright wall: section 18.
- The arcs stay equally bright while they move. Drawn the plain way they flicker, because half a pixel of white is darker than half of its light (measured).

How it is built: no texture. The shader `Shaders/Crosshair.ush` draws it, through the material `M_UI_Crosshair`. Each kind of weapon has an instance of that material with its own four numbers. All four are pixels at 1080p.

| Number | What it is | Handgun | Shotgun | A dot alone |
|---|---|---|---|---|
| Gap | from the weapon's spread to where a line begins, while it is wide | 16 | 22 | 16 |
| Focused Gap | the same, once it is closed | 11 | 0 | 11 |
| Length | how long a line is, or how high an arc. 0 leaves only the dot | 16 | 77 | 0 |
| Arc Radius | how round the arcs are. 0 draws four straight lines | 0 | 80 | 0 |

A new kind of weapon needs one more instance of `M_UI_Crosshair`, and one more `W_Crosshair` in `W_HUDLayout` with that instance as its Reticle Material and that kind of weapon in its Show While. No texture and no code.

### Ammo counter

You decided on 2026-12-22: a copy of the counter of the Resident Evil 2 remake. Two numbers with a line between them, on a dark band. No meter, and no marks for the single rounds. You decided on 2026-12-23: its numbers are in Oswald, like the rest of the HUD. You decided on 2026-12-26: it lies on the black band of the messages, and a full gun's number is the green of section 5, as on a tile. It sits at the bottom right.

| Part | Value |
|---|---|
| Loaded rounds | Oswald Regular 36, which makes the numbers 30 high. `40E778` when full, `E0554F` at 30 percent or less, `E4E4E4` in between. They end 15 left of the middle of the line |
| Line | 2 wide, 35 high, `5F5F5F`, in the middle of the band |
| Spare rounds | Oswald Regular 19.5, which makes the numbers 16 high, `B4B4B4`, level with the top of the loaded rounds. They start 14 right of the middle of the line |
| Band | `T_UI_Band`, the same as behind a message (section 11), 50 high and 193 wide |

| It shows | How |
|---|---|
| When | the player aims, shoots or reloads, or takes a gun in hand |
| Coming | waits 0.1 seconds, then fades in within 0.25 |
| Staying | 2 seconds after the last of these is over |
| Going | fades out within 0.17 seconds. With no gun in hand it is gone at once |

It lies in a box, `AmmoCounterBox` in `W_HUDLayout`, with these times in its Show Transition, Stay Time and Hide Transition. The player can keep it on all the time or turn it off: `UI_PlayerSettings.md`, setting Ammo Counter.

Basis: the sizes are measured in your photo of the RE2 remake. The font sizes are computed from the Oswald Regular file: a 0 is 0.826 of the size high. That it comes with the aim, a shot and a weapon change is seen in your recordings of Requiem, and its times are measured there. That a reload shows it, too, is a choice.

### Item descriptions (`W_ItemDetails` > `DescriptionText`)

The box is 414 wide and gets what is left between the name and the footer strip: nine lines of `TS_Description`, seven with Text Size at 125%, five at 150%, and three at 175% and 200%. A text that is longer ends with "…" in the last line that fits. You decided on 2026-12-30: the column keeps its size, nothing in it scrolls, and Inspect shows the whole text later, at every size. So Inspect has to be there before Text Size gets into a menu (section 18).

| Rule | Value |
|---|---|
| Length | Six lines at most, in every language. Up to 190 characters, spaces counted, fits without measuring. From 191 to 230 it depends on the words, so it is measured. Above 230 most texts do not fit. |
| Room for a translation | The German test texts needed up to a quarter more characters. So an English text of up to 150 can be translated without measuring. A longer one is measured in the other language, too. |
| Margin | It must still be six lines in a box 380 wide. That is 8% narrower, in case the game draws text slightly wider than the font file measures. |
| Last line | At least two words. |
| Order | What it is, with one detail you could see or touch. Then what it is good for, or what it costs. |
| Voice | Plain statements about the object. No "you", no numbers, no jokes. Health is called vitality. Calibre and gauge as written on the item: 9mm, 12-gauge. |
| Name | Not repeated in the description. The name is printed right above it. |

Measured, not judged by eye: the Libre Franklin Regular file at 20, each letter rounded to whole pixels, wrapped at 414 and again at 380. That gave the same lines and widths as the game for all 14 texts compared with it, seven in English and seven in German. The 190 and 230 come from 40,000 random mixes of the words in these descriptions, and as many of the German ones. The texts live in the item definitions, in Display > Description, and nowhere else.

## 11. Messages

A message tells the player something while they play, and goes by itself. There are four kinds. Each has one tag, one widget and one place on the screen.

### What is a message, and what is not

Something is a message when all three are true:

1. It answers one of four questions. Which key does what? That is a **hint**. What just happened, or why did it not? A **notice**. What did I take? A **pickup**. What do I do next? An **objective**.
2. It comes because something happened, and not because the player opened a screen.
3. It goes by itself. The player never has to close it.

| Not a message | Why |
|---|---|
| Ammo counter, quick slots, crosshair | They show how things are, not what happened |
| The blood, the red light and the blur at low health | The same |
| World marker | It stands on the thing itself. It stays with Hints off, because without it the player could not see what they can use |
| The keys along the bottom of a menu | They are part of the menu |
| A question, such as `W_PromptConfirm` | The game waits for an answer |
| Subtitles, a note to read, the sign that the game is saving | None of them is built. Each will be a thing of its own, with its own rules |

### The four kinds

| | Hint | Notice | Pickup | Objective |
|---|---|---|---|---|
| Example | **R** `Reload` | `It's locked.` | `9mm Rounds x10` | `Open the item box` |
| Comes | when a key is of use, and the player has not used it by themselves | at once, as the answer to what the player did, or when the gamepad goes out | as the item lands in the inventory | when there is something new to do, and once more when it is done |
| Goes | when all its keys were used, when its moment is over, or after 10 seconds. The one for healing: after 6 | after 4 seconds | after 3.25 seconds | after 6 seconds. When it is done: after 3 |
| Another one comes | The more urgent one shows. The other one waits | It takes the place. The same one again lights up, and its time starts over | The same item adds up in its row. Another one gets a row of its own, up to four | It takes the place |
| A menu opens | It waits, and its time stands still | It shows over the menu | Its time runs on | It waits, and its time stands still |
| Tag | `UI.Message.Hint` | `UI.Message.Notice` | `UI.Message.Pickup` | `UI.Message.Objective` |
| Widget | `W_HintFeed`, with a `W_HintKey` for each key | `W_NoticeFeed` | `W_PickupFeed`, with a `W_PickupRow` for each item | `W_ObjectiveFeed` |
| Where | in the middle, 240 from the top | in the middle, its lower edge 126 from the bottom | 50 from the right, 203 from the top | in the middle, 70 from the top |

Two player settings change them, in `UI_PlayerSettings.md`: Hints off hides hints and nothing else. Message Time keeps all four kinds longer.

### How they look

You decided on 2026-12-26: the style Band. No frame, no icon beside the text, and no colour: a message is only white and grey.

| Part | Value |
|---|---|
| Band | `T_UI_Band` in `000000C7`, which is black at 78 percent. Sharp at the top and the bottom. It fades out over 56 at both ends, and 88 stay empty between each end and the text |
| Hint | 50 high. Keys 36 x 36. Words in `TS_Label`, 9 after their key. 36 between two pairs. Between two keys that are pressed together, a plus sign in `TS_Caption` with 5 on each side |
| Notice | 44 high. `TS_Description`, in the middle. A line breaks at 620, and the second one makes the band grow upwards |
| Pickup | Rows at least 40 high. The picture is 60 x 30, at the right end. The name and its count are in `TS_Label`, 12 before it, and get at least 177.5. The band reaches 40 past the row at both ends |
| Objective | At least 620 wide. From the top: 12 empty, a diamond (a square of 11, turned by 45 degrees, with an outline of 1.5), 8 empty, the title in `TS_Heading`, 8 empty, a line 1 high that fades at both ends. With one line of text, that is 82 |

### How they move

| | Comes | While it is there | Goes |
|---|---|---|---|
| Hint | Fades in within 0.2 seconds. Each key taps once, one 0.3 seconds after the other: it gets smaller (84 percent), a little larger (105) and back, within 0.4 | A key that was pressed lights up within 0.1, and stays lit | 0.3 after the last key has lit up. Fades out within 0.25 |
| Notice | Fades in within 0.1 | Sent again, its text goes from `F8F8F8` back to `B4B4B4` within 0.4 | Fades out within 0.25 |
| Pickup | Fades in within 0.25, while its name is written from left to right, 570 pixels a second | The rows below it move up when it goes, within 0.2 | Fades out within 0.3 |
| Objective | Fades in within 0.25. The line opens from its middle within 0.45, the title is written like a pickup's name, and the diamond glows four times, once a second. Then its glow stays calm at 35 percent. It has a sound | Done: after 0.5, the diamond fills and lights up once, and the title turns to `B4B4B4` | Fades out within 0.4 |

### How they are written

| Kind | Rule | Yes | No |
|---|---|---|---|
| Hint | What the key does. Every word starts with a capital letter, no full stop. A key to hold says so in brackets. Not for Aim, Run and Crouch: there the player chooses between Hold and Toggle | `Turn On Light`, `Turn Valve (Hold)` | `Press G to turn on your flashlight.` |
| Notice | One whole sentence with a full stop. It says what is, and blames nobody | `You have nothing to heal with.` | `No healing items` |
| Pickup | The item's name. From two on, a small x and the number | `9mm Rounds x10` | `Picked up 10 rounds` |
| Objective | What to do, short enough for one line. Only its first word starts with a capital letter, no full stop | `Find the basement key` | `New Objective: Find The Key!` |

### The hints there are

The most urgent one is at the top. This is also their order in the list on `BP_PlayerController`, Hint Component.

| Hint | Shows | Its moment | The moment has to last | Once |
|---|---|---|---|---|
| `DA_Hint_Heal` | Quick Heal, `Use` and the item it would use | Critical health, and something to heal with | 0 seconds | No: every hit shows it again |
| `DA_Hint_Reload` | `Reload` | 30 percent of the rounds or fewer are left in the gun, and there are more in the inventory | 1 second | Yes |
| `DA_Hint_Move` | `Move` | The player stands still | 3 seconds | Yes |

Two more are designed, but not in the project. Their place in the list is between Reload and Move:

| Hint | Shows | Its moment | The moment has to last | Once |
|---|---|---|---|---|
| `DA_Hint_Aim` | `Aim`, `Fire` | A loaded gun in the hand | 2 seconds | Yes |
| `DA_Hint_Light` | `Turn On Light` | The player carries a light, and it is off | 3 seconds | Yes |

- **A player who knows the key never sees the hint:** they use it before the moment has lasted long enough.
- **Once** means that it never comes again after the player has used all its keys in its moment.
- A hint that the player ignored comes back after 60 seconds, three times at most.
- Without a key for the device in use, a hint stays away.
- No hint shows while the player is dead.
- The game knows the hint for healing by its tag, `Hint.CanHeal` in its Show While. Only one hint has it. If none has it, the log says so.

### Adding one

- **A hint** is one more asset in `/Game/_/UI/Messages/Hints`, and one more row in the list on `BP_PlayerController`. No widget and no code.
- **A notice or an objective** is a text on a node: Show Notice, or Set Objective.
- **A new kind** needs a tag, a widget that is a feed, and a row or a column in every table of this section. That should be rare: first try whether one of the four fits.

## 12. Input icons

One set for keyboard, mouse and gamepad.

| Property | Value |
|---|---|
| Image Size | 36, 36 for every icon, in every controller data |
| Picture | 30 x 30, centred, 3 clear pixels on each side |
| Texture | 72 x 72 |
| Face | `1E1E1E` |
| Outline | 1 pixel, `5F5F5F` |
| Legend and lit parts | `B4B4B4`, Oswald Medium |
| Legend sizes | 18 for one character; 16 for two; 14 for three; for four or five, the largest of 14, 12 or 10.5 that fits 24 wide; two lines of 11.5 for Pg Up, Num Lk and the like |
| Shadow | part of the texture: 1 pixel down, soft, black at 60 percent |
| Left and right keys | a triangle in the top left corner (left key) or top right corner (right key); the word is the same |
| Keys that would be wide | symbols: Space, Enter, Backspace, Pause, arrows |
| Gamepad buttons | circle for face buttons, tab shapes for shoulders and triggers, a lit cap for a stick click, a lit arm for a D-pad direction |

Why one size: the hold ring is a fixed circle around the middle of the icon. An icon wider than the ring would stick out of it. So no icon is wider than 30, whatever key it shows.

| Folder under `/Game/_/Input/Icons` | Count | Names | What |
|---|---|---|---|
| `Keyboard` | 128 | `T_Key_<key>` | every keyboard and mouse key the engine has, mouse movement and Any Key included |
| `Gamepad` | 24 | `T_Pad_<part>` | D-pad and sticks, shared by every gamepad |
| `Xbox` | 12 | `T_Xbox_<button>` | A B X Y, LB RB, LT RT, stick click, View, Menu |
| `PlayStation` | 15 | `T_PS_<button>` | shapes, L1 R1, L2 R2, L3 R3, Create, Options, touchpad and its X and Y axis |
| `Switch` | 12 | `T_Switch_<button>` | B A Y X, L R, ZL ZR, stick click, minus, plus |

191 textures in all.

The part of a name after the prefix is the engine's own name for the key (`T_Key_LeftShift`), without `Gamepad_` for pad buttons (`T_Xbox_FaceButton_Bottom`). The engine's spelling is kept where it is odd: `T_Key_Asterix`, `T_Key_LeftParantheses`, `T_Key_RightParantheses`. A name can then be matched to a key without a table.

A new icon follows every row of the first table. If it cannot fit in 30 x 30, it becomes a symbol or a shorter word, never a wider texture.

### Every key has an icon

The set is complete when every keyboard, mouse and gamepad key in the engine's key list has an icon. That is from memory until it is run: `SetInputIcons.py` reads the key list of the engine on your computer and writes two lines to the Output Log, `keyboard and mouse keys of this engine with no icon` and `gamepad keys of this engine with no icon`. Both must end in `none`.

### How the icons get onto the keys

| File | Job |
|---|---|
| `InputIcons.csv` | the one list of which texture goes on which key: 128 lines for keyboard and mouse, 32 for each gamepad, 2 more for the PlayStation touchpad |
| `SetInputIcons.py` | fills Input Brush Data Map on the controller data from that list, with Image Size 36, 36; sets the import settings of section 8 on the textures; compares with the engine's key list. It does not save |

To add an icon: draw it to the first table, name it by the engine's name for the key, import it, add one line to `InputIcons.csv`, and run the script (Tools > Execute Python Script). A second run replaces and adds; it never makes a second row for a key.

**Neither file is in the project** (looked on 2027-01-02): they came with the icons, in a zip. Put them into `Tools/InputIcons`, beside the `.uproject` file, so that they are there for the next icon. Three names in the script are from memory, those of Common Input (`input_brush_data_map`, `key`, `key_brush`): the editor's published Python interface does not list that plugin.

## 13. Motion

| Thing | Timing |
|---|---|
| Highlight pulse, of a tile and of a weapon's row | 1.2 seconds a cycle, so 0.83 times a second. White tile opacity 1, 0.7, 1. Glow 1, 0.3, 1, and it grows by 2 percent |
| Two more pulses, just as fast | the glow of the open tab, `Pulse` in `W_TabButton`, and the spot where an item would land, `PlacementPreviewLoop` in `W_InventoryGrid`. Each is an animation of its own, so change all three together |
| Page change | fade in over 0.075 seconds, with a 16 pixel slide and a scale from 97 percent |
| Hold ring | fills while the key is held |
| Crosshair | fades in and out within 0.18 seconds. How it closes and opens is in section 10 |
| Ammo counter | waits 0.1 seconds, fades in within 0.25, stays 2, fades out within 0.17 |
| Quick slots on the HUD | fade in within 0.15 seconds, stay 2, fade out within 0.25 |
| Inventory | fades in within 0.25 seconds. What is in its panel starts 0.05 later and takes 0.2: it fades in, slides 16 from the right and grows from 97 percent. Fades out within 0.15 |
| Item menu | fades in within 0.15 seconds, while it slides 20 away from its item. Goes the same way |
| An item that gets a new place in the grid | glides there in about 0.06 seconds: Glide Speed 50 on `W_InventoryGrid` |
| Pause menu | fades in within 0.22 seconds. Its parts start 0.03 later and slide 16 into place: the rows and the objective from the left, the condition from the right. Fades out within 0.15 |
| Quick slot menu | fades in within 0.12 seconds, and goes the same way |
| An action that cannot run, when it is pressed | its row shakes once within 0.25 seconds, 4 pixels to a side at most. `Shake` in `W_MenuButton` |
| Question | fades in within 0.18 seconds, while its box grows from 60 percent within 0.26, with its lines and joints. Its words start 0.05 later and take 0.15. Goes the same way |
| Low health | what comes is there within a quarter of a second, and what goes takes two. A hit's light and blood are gone after 0.95 seconds |
| Messages | each kind has its own, in section 11 |

Motion is short and tied to an action. Nothing moves for decoration. The glow of a new objective is the longest, with 4 seconds, because the player should not miss it. Only the heart at critical health beats on, as long as the player does nothing about it.

## 14. Naming and folders

| Kind | Prefix | Example |
|---|---|---|
| Widget | `W_` | `W_ItemMenu` |
| Text style | `TS_` | `TS_Heading`; a variant adds a suffix, for its colour or its size: `TS_Button_Dim`, `TS_Button_Large` |
| Button style | `BS_` | `BS_Button_ContextMenu`; the lit version adds `_Highlight`, the one for what cannot be used now `_Unavailable` |
| UI texture | `T_UI_` | `T_UI_CellFilled` |
| Input icon | `T_Key_`, `T_Pad_`, `T_Xbox_`, `T_PS_`, `T_Switch_` | `T_Key_E` |
| Hint | `DA_Hint_` | `DA_Hint_Reload` |
| UI material | `M_UI_`, instances `MI_UI_` | `M_UI_ProgressRing`; `M_UI_Crosshair` with `MI_UI_Crosshair_Handgun`, `MI_UI_Crosshair_Shotgun` and `MI_UI_CenterDot` |
| What changes the picture of the game itself | material `M_PP_`, texture `T_PP_` | `M_PP_LowHealth` with `T_PP_Blood` |
| Sound | a recording `WAV_`, a cue `SC_` | `WAV_Condition_Heartbeat`, `SC_Condition_Hit` |

| What | Where |
|---|---|
| Text styles | `/Game/_/UI/Styles/TextStyle`, flat, no subfolders |
| Button styles | `/Game/_/UI/Styles/ButtonStyles`, flat, too |
| Fonts | `/Game/_/UI/Fonts`, with a folder for the files of each |
| Messages | `/Game/_/UI/Messages`. The hints are in its folder `Hints` |
| UI textures | `/Game/_/UI/Textures`, with the folders `Icons`, `Inventory`, `Masks`, `Menu`, `Overlays` and `Tabs` |
| UI materials | `/Game/_/UI/Materials` |
| Widgets of the HUD | `/Game/_/UI/HUD`; the HUD itself is `/Game/_/UI/W_HUDLayout` |
| What the HUD and every menu lie in, and the notices over them all | `/Game/_/UI/W_RootLayout` |
| Full-screen menus | `/Game/_/UI/Screens` |
| The question and its answers | `/Game/_/UI/Prompts` |
| What different menus or folders share: the frame, its footer, the menu button, the keys, the footer prompt, the tabs, the lights, the condition, the objective in a menu, a weapon's row and the rounds in it | `/Game/_/UI/Foundation` |
| What the inventory and the item box are made of | `/Game/_/UI/Inventory`, with the folders `Grid`, `List`, `Stat` and `QuickSlotMenu` |
| What the Controls screen is made of, and later the settings menu | `/Game/_/UI/Options` |
| What marks a thing in the world, such as one to pick up | `/Game/_/UI/WorldMarkers` |
| Low health | the material in `/Game/_/Core/Materials/PostProcess`, the texture in `/Game/_/Core/Textures/PostProcess`, the sounds in `/Game/_/Audio/SoundWaves` |
| Shader files | `Shaders`, beside the `.uproject` file. A material includes one as `/Project/<name>.ush` |
| Input icons | `/Game/_/Input/Icons/<set>` |
| Controller data | `/Game/_/Input` |
| `InputIcons.csv` and `SetInputIcons.py` | not in the project yet (section 12). `Tools/InputIcons`, beside the `.uproject` file, is the place for them, as they are not part of the game |
| This file, and reference pictures if you keep any | `Docs/UI` |

What widgets of different folders use lies in `Foundation`. What only the widgets of one folder use stays in that folder. `Screens` is for the menus themselves, not for their parts: a part that different menus share, such as `W_Condition`, lies in `Foundation`, and a part of only one lies in the folder named for it, such as `Options` for Controls. The inventory and the item box count as one menu, so `W_ItemMenu`, its `W_ItemMenuButton` and `W_ItemDetails` stay in `Inventory`. The three lights lie together in `Foundation`, although only tiles use `W_TileHighlight`.

A widget is named for where it belongs, then for what it is: `W_GridCell`, `W_GridItem`, `W_ListSlot`, `W_ItemBoxRow`.

A part inside a widget is named for what it is: `Layers`, `Band`, `KeyBox`. Don't keep the name Unreal gives it, such as `SizeBox_0`. Some older widgets still have such names: rename them when you work on one.

## 15. Rules for adding or changing anything

1. Look in sections 5 to 12 first. Use what is there.
2. A new colour needs a job no token has. Add it to section 5 with its contrast.
3. A colour variant of a text style is a child class with only Color changed.
4. A text that fits no style is a question to ask, not a new style to make.
5. Before deleting or changing a shared asset, open its Reference Viewer. Only what nothing uses is deleted.
6. A new texture gets a row in section 8 with its Draw As, Margin and Image Size. A new style gets a row in section 6 or 9.
7. Design in 1080p pixels. Box textures at 1 to 1, icons at double size. The icons of the item menu are the exception, because of their thin lines (section 8).
8. What looks the same in two places is one widget in both, as the row of a weapon is on the HUD and in the quick slot menu. Where that is not possible, every widget that shows the same thing changes when one does.
9. A new input icon is a texture, a line in `InputIcons.csv` and a run of the script. Rows are not typed into the controller data by hand, so the list and the engine cannot drift apart.
10. A line of 1 pixel is a **Modular Line** from the Palette, never an Image: a small screen can lose an Image that thin.
11. A row or a box with text in it gets a least size (Min Desired Height), not a fixed one (Height Override), so larger text and longer words fit.
12. A text is a **Modular Text** from the Palette, never a Common Text or a Text: only a Modular Text grows with the player's setting Text Size. **Compile** names each one that isn't.
13. A new menu is looked at with the largest text, too: `Hades.TextSize 2` in the console, and `Hades.TextSize 1` for the usual one. Nothing is cut off without "…", lies on other words, or leaves the screen.

## 16. Engine behaviour this relies on

| Behaviour | Basis |
|---|---|
| A font Size is pixels at 1080p | checked: `FontDPI=72` in the config |
| A button gives its label the text style of its Style for the current state; Highlight Style replaces Style while the button is the highlight | checked in the project's code |
| A key widget takes its brush, Image Size included, from the controller data | checked in the project's code |
| A quick slot and a menu entry are as big as the biggest thing inside them; their highlight is hidden, not collapsed, so it still takes room | checked in the project's code |
| A part that is centred moves by the whole of its Padding, not by half of it: 80 at the bottom puts it 80 higher | checked in the code of Unreal 5.7.4 on 2026-12-27 |
| When the parts of a widget are replaced by new ones, the old ones are deleted first, then Compile and Ctrl + S, and only then come the new ones. Otherwise Unreal can bring an old part back over a new one of the same name while it saves | checked in Unreal 5.7.4 on 2026-12-27 |
| A text ends with "…" in the last line that fits when its Overflow Policy is Multi-line Ellipsis, and the Size Box around it has Clipping at Clip to Bounds | checked in the game on 2026-12-30 |
| A Size Box with a collapsed part in it is 0 high, whatever its least height. So the room for the objective is a Spacer beside it in an Overlay | checked in the game on 2026-12-30 |
| Both edges of an Image are rounded to whole pixels. On a screen smaller than 1920 x 1080, both edges of a line can land on the same pixel, and then it is not drawn. A Modular Line keeps one pixel | checked in Unreal 5.7.4 on 2026-12-27, at eight sizes |
| A Box brush keeps its corners and stretches the middle; the Margin is a fraction of the texture | from memory, and it matched your screenshots |
| Picking an image fills in Image Size | from memory |
| Letter Spacing is in thousandths of the font size | from memory |
| The footer key is drawn at its Image Size, with the hold ring centred on it and shown only for a hold | from memory |
| A material on an image is multiplied by the widget's colour and opacity, and mixes with the picture behind it as screen values, not as light | checked in Unreal 5.7.4 on 2026-12-24 |
| A shader file that changed is only read again after `recompileshaders changed` in the console, or a restart | from memory |
| An animation named `ShowAnimation` plays with every message, however long the message stays. One that ends invisible takes the text away while the message is still there | checked in the game on 2026-12-26 |
| An animation only reaches its last key if its end lies after that key. With the red end marker right on it, some keys of a hint stayed one pixel off after their tap. So the marker goes just past the last key | checked in Unreal 5.7.4 on 2026-12-30 |
| A picture cannot get brighter than it is: Unreal cuts its colour off at 1. That is why a pressed key gets a light behind it | checked in the code of Unreal 5.7.4 on 2026-12-26 |
| The outline of a Rounded Box only fades along with its widget while Use Brush Transparency is on | checked in Unreal 5.7.4 on 2026-12-26 |

## 17. Briefing for a new design

Copy this into a new chat and fill it in.

```
Read Docs/UI/UI_StyleSheet.md first and stay inside it.

Screen or widget:
What it has to show:
Where it appears, and what is behind it (the black panel, or the game picture):
Input (keyboard and mouse, gamepad, both) and the actions it needs:
Widgets that already exist for it (paste each tree with Copy as text):
Shared widgets it must not change:
What I want back (a picture to approve first, or steps straight away):
Anything fixed that you must not change:
```

## 18. Open items

| Item | Note |
|---|---|
| Text size on a TV or console | Sentences are 20 and captions 18. That meets the PC figure of guideline 101 and not the console figure of 26. With Text Size at 150% every text meets it. Decide before a TV or console build whether that is the default there. |
| Inspect | It has to be there before Text Size gets into a menu: with larger text the inventory cuts most descriptions, and Inspect is where the player reads the whole one. Its key has to stand in the footer. |
| Thin lines that are still Images | `Line` in `W_ObjectiveFeed`, `HeaderRule` in `W_Panel`, `HeaderRule` and `FooterRule` in `W_ItemBoxScreen`. The first one is missing at 1366 x 768 and at 1280 x 800. They become Modular Lines when these widgets are worked on. |
| Low count in red | `E0554F` on `1E1E1E`, on a filled tile, is 4.4 to 1, just under 4.5. On a band in front of a pure white wall, it is 3.1 to 1. For the ammo counter's large number, 3 to 1 is enough. For the small one in a weapon's row it is not, but the ammo counter shows the same number. |
| Captions in front of a bright wall | On a band or the cover, `868686` is 3.2 to 1 in front of a pure white wall, and 3.6 in front of the brightest wall in your test level (measured). For a small text, 4.5 would be right. Those texts are only captions and the word Empty. |
| Crosshair on a bright wall | The lines and the dot reach 4.5 to 1 there in every colour. The very ends of the lines do not (2.8 to 3.8 to 1), and neither do the shotgun's arcs (2.5 to 3.3, and their ends 1.6 to 2.1). On a dark wall everything does, and on a middle grey one (`808080`) everything but the ends of the arcs (3.2 to 3.9). A shadow strong enough for the arcs, too, would look like an outline. |
| The shotgun's crosshair | Drawn from one photo. How it moves is made up to fit the handgun's. A recording of it in Requiem would settle it. |
| Glow on a highlighted empty cell | Not built. Needs a small change to the grid's code. |
| Cells while an item is held, placement preview | Not designed. Holding Style is the normal style, so nothing shows it yet. |
| The Controls screen and the item box | They do not use the frame `W_MenuFrame` yet, and have no room for larger text: at 200%, a long description in the item box leaves the screen. |
| Quit to Main Menu | It is in the pause menu, but hidden, until there is a main menu. |
| Low health on an HDR screen | Not looked at. Its colours are made for a normal screen. |
| Box textures at 4K | Made for 1080p; slightly soft when doubled. |
| PlayStation and Switch icon switching | PlayStation's icons are on their keys, in `BP_GamepadControllerData_PlayStation`, but nobody has looked at them in the game. Switch's have no controller data yet. |
| Item descriptions | The names of the handgun's ammunition and of the two injectors, and what the injectors do, are assumed. The box that shows a recipe's result in the crafting menu was not measured. |
| The engine's key list | 128 keyboard and mouse keys and 34 gamepad keys, from memory. The script's two `with no icon` lines settle it. |

## Change log

| Date | Change |
|---|---|
| 2026-12-20 | First version: inventory screen, item menu, quick slots and Register Shortcut, input icons (second set). |
| 2026-12-20 | Input icons: 21 added, so 191. Mouse movement (MouseX, MouseY, Mouse2D), the ten shifted symbols, the five keys of other keyboards, Any Key, and the two PlayStation touchpad axes. New: working agreement 10, the two parts under section 11, rule 9 of section 14. |
| 2026-12-20 | Item descriptions: the rule for the details box, in section 10. Section 11: the wrong command name in the script corrected. |
| 2026-12-22 | Crosshairs may use round shapes, diagonal lines and lines of 2 to 3 pixels: the exception in section 3, and a new part in section 10. |
| 2026-12-22 | The inventory screen is the style point for every other screen and the HUD: section 3. |
| 2026-12-22 | Section 10: the crosshairs of the handgun and the shotgun, what a closed crosshair does, the dot that can always stay on, the ammo counter, and quick slots without rounds. Section 1: their status. |
| 2026-12-22 | After you tried them in the browser. Section 10: turning the view never opens a crosshair, the shotgun's arcs slide left and right (how they close is still to pick), the center dot is a setting of its own, and the ammo counter is as small as in Requiem, on a band, without marks. Section 3: the ends of that band may fade. |
| 2026-12-23 | Section 10: the handgun's crosshair matches your recordings of Requiem: the fade, the snap, and a soft shadow in place of the outline. The shotgun's closes the same way, only slower, collapses in the snap, and has the center dot. The ammo counter is a copy of the RE2 remake's, with Oswald numbers. Section 5: the muted green. Section 12: the crosshair. |
| 2026-12-23 | New file `UI_PlayerSettings.md`: which settings the player gets, what they are called, and how the settings menu works. |
| 2026-12-23 | Section 10: the shotgun's snap of 0.13 seconds is marked as a choice, as the revolver's snap had been measured wrong. New: a crosshair starts closing as soon as the player stops walking, it closes faster while they crouch, how it fades out, and one difference to Requiem that is still open. |
| 2026-12-24 | Crosshairs, ammo counter and quick slots as they were built. Section 10: rounder arcs for the shotgun (a radius of 80, not 149), a shadow three times as strong as Requiem's, walking and crouching as measured, how a crosshair is built and how to add one, and when the ammo counter and the quick slots come and go. Section 5: the band's colour. Section 6: the three styles for counts, and that Regular is called `Default`. Section 7: where both stand on the HUD. Section 8: the band's texture, and the compression's name in Unreal 5.7. Sections 12, 13, 15 and 17: their motion, their names and folders, how Unreal mixes a material, and what is still faint on a bright wall. |
| 2026-12-26 | New section 11: messages. The ammo counter lies on their band, and the number of a full gun and of a full stack is `40E778`: sections 5, 6, 8 and 10. The olive band and the muted green are gone. Section 3: two exceptions. Sections 13, 14, 16 and 18: motion, names, three facts about the engine, and what is still open. The sections from Input icons on have moved up by one, so the lines above can name a number that is one too low. |
| 2026-12-27 | Low health, quick slots, shortcut menu, pause menu and question designed anew, to match the inventory. Section 10: a part for each of them, for the frame that full-screen menus share, and for the objective in a menu. Your decision of 2026-12-22 on the quick slots no longer counts. Sections 3 to 9: the cover, the joint, three text styles, the button styles of the menus, the new sizes and textures. Section 13: their motion. Sections 3, 15 and 16: a line of 1 pixel is a Modular Line, and a row grows with its text. Section 18: three items are done, six are new. Also corrected, because the project no longer had it that way: the marks on a tile, the highlighted cell, the footer's sizes, two hints that were never made, and the button styles of the menus that were missing. |
| 2026-12-29 | Round 2 of the UI review. Sections 7 and 10: an item description has room for six lines, so a translation fits, with new limits for its length, and the condition block stands 60 lower. The item menu grows with its text, and a click beside it closes it. How long the names of the tabs may be, and where an objective in a menu breaks. Corrected, because the game has it that way: the least height of a tab, the pulse of what is lit, and what the D-pad does in the shortcut menu. The other way round, the game now does what this file says for the page change, the shotgun's snap and `9mm Rounds x10`. Sections 5, 8 and 10, and rule 7: the icons of the item menu come from your Figma file, at 1x because of their thin lines, and on the lit row they keep their own colors. |
| 2026-12-30 | Round 4 of the UI review: names and folders. The shortcut menu is called quick slot menu, as the player reads Quick Slot everywhere. Section 14: which folder a widget lies in, the three folders that were missing, and how a widget is named. Section 10: one light with a child for tiles and one for rows, one row of tabs for every menu, and the footer prompt without its empty box. Section 13: the two other lights that pulse as fast. Section 16: where an animation ends. |
| 2026-12-30 | Round 5 of the UI review: room for larger text, and questions with more than two answers. Every text is a Modular Text and grows with the setting Text Size: sections 6 and 15. The footer strip grows with its texts, everything above it goes by it, and `W_MenuFooter` is the one place for its height: sections 7 and 10. Your decisions: the inventory's condition stands at the bottom left, and an item's description gets the rest of the column and ends with "…" where that isn't enough: sections 5, 7 and 10. The question has as many answers as it needs, each a `W_PromptAnswer`: sections 7, 9 and 10. Section 16: how a text is cut, and the room for a part that isn't there. Section 18: the messages and the menus were looked at with larger text, so two items are gone, and Inspect is new. |
| 2027-01-01 | Round 6 of the UI review. An action of the item menu that cannot run is grey, as you decided, says why, and answers a press with a shake and a sound: sections 5, 9, 10, 13 and 14. So section 18 has one item less. A weapon's row is one widget on the HUD and in the quick slot menu, `W_QuickSlot` in the folder Foundation: sections 9, 10, 14 and 15. |
| 2027-01-02 | Round 7 of the UI review. Your decisions: a tab makes a sound under the mouse, the quick slot menu and the Controls screen have the sounds of the item menu, and a press stays silent. New in section 10: the sounds of the menus, and what a new menu starts from. New in section 15: **Compile** names a text that isn't a Modular Text. The rows of the item menu are `W_ItemMenuButton`: sections 9, 10 and 14. Corrected, because the game has it that way: what is confirmed (section 1), the greys and the tint of a lit cell (3 and 5), the spacing steps (7), seven textures (8), the parts of a tile (10), how the inventory and the item menu open (13), and where the button styles, the fonts and the root layout lie (14). Section 12 no longer tells how the script's first version went wrong, and says that its files are not in the project. |
