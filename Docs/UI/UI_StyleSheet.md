# UI style sheet

The one place that says how this game's UI looks and how it is built: colours, text styles, sizes, textures, button styles, input icons, and the rules for adding to them.

**Where this file lives:** `Docs/UI/UI_StyleSheet.md`, in the folder that holds the `.uproject`.

**The file next to it:** `Docs/UI/UI_PlayerSettings.md` says which settings the player gets, what they are called and how the settings menu works.

**How to use it with Claude:** start a UI request with "Read `Docs/UI/UI_StyleSheet.md` first and stay inside it", then fill in the briefing in section 16. When a design is approved or a value changes, this file is updated in the same piece of work, and a line is added to the change log at the bottom.

All sizes are pixels on a 1920 x 1080 screen. All colours are the six characters for the colour picker's Hex sRGB box.

---

## 1. Status

| Area | Status |
|---|---|
| Inventory screen: panel, tabs, grid, item details, condition, footer | Designed and built. You reported the steps done. |
| Item menu, with its shadow | Designed and built. You reported the steps done. |
| Text styles and button styles in sections 6 and 9 | Built. You deleted the old ones. |
| HUD quick slots and the Register Shortcut menu | Designed and built. The quick slots are in your recording of Hades. |
| Input icons, second set: keyboard, mouse, Xbox, PlayStation, Switch | Drawn and delivered: 191 textures, one for every keyboard, mouse and gamepad key the engine has. Not confirmed in the engine. |
| Item descriptions | Eight written to the rule in section 10, five of them from your own text. Not confirmed in the engine. |
| Crosshairs, the ammo counter, and how they and the quick slots come and go | Designed (section 10). The code, the shader and the texture are built. The steps in the editor were tried on copies of your assets in Unreal 5.7.4 on 2026-12-24. Not confirmed in your project. |
| Pause screen, HUD vitals, pickup messages, world markers | Not designed as a set. They use the tokens and styles below. |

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
| Quiet and monochrome | Black, five greys and one white. Colour appears only to carry a state: good, caution, bad. |
| One highlight | Exactly one thing on screen is lit: a white tile or a white row with black text. Glow belongs to the highlighted item only. |
| Square and thin | Square corners on panels, tiles, keys and menus. Lines are 1 pixel. Circles are kept for things that are round in the hand: gamepad buttons, sticks, the hold ring. Crosshairs are the one exception (section 10). |
| Texture, not decoration | Grime and scratches sit over the picture. No gradients, except inside the highlighted tile and at the two ends of the ammo counter's band (section 10). No rounded cards, no coloured fills. |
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
| Smallest text | 18 | Xbox Accessibility Guideline 101: at least 18 px at 1080p on PC, 26 px on console. Checked on learn.microsoft.com, 2026-12-20 |
| Text contrast | at least 4.5 to 1; large text and UI parts at least 3 to 1 | WCAG 2.2, 1.4.3 and 1.4.11. Checked on w3.org, 2026-12-20 |

## 5. Colour

| Token | Hex | Used for | Contrast on 000000 | Contrast on 1E1E1E |
|---|---|---|---|---|
| Black | `000000` | panel, footer strip, text and icons on a lit row or tile | | |
| Plate | `121212` | the plate of an empty cell | | |
| Band | `0F120D` | the band behind the ammo counter, at 85 percent | | |
| Tile | `1E1E1E` | filled tile, key and button face of input icons | | |
| Line | `3D3D3D` | 1 pixel lines: panel edges, tab rule, strip line, rules between blocks | 1.9 | 1.5 |
| Line strong | `5F5F5F` | outline of input icons; text of a disabled button; the line in the ammo counter | 3.3 | 2.6 |
| Text dim | `868686` | captions, closed tabs, prompt names, secondary values | 5.8 | 4.6 |
| Text | `B4B4B4` | sentences, button text, legends of input icons, menu row icons, spare rounds | 10.1 | 8.0 |
| Text bright | `E4E4E4` | headings, open tab, single-line labels, counts, equipped corner, loaded rounds, the lines of a crosshair | 16.5 | 13.1 |
| White | `F8F8F8` | the highlight: selected frame, lit tile, lit row; the dot of a crosshair | 19.8 | 15.7 |
| Good | `40E778` | healthy status, full count | 12.9 | 10.3 |
| Good, muted | `7A9269` | the ammo counter's number while the gun is full | 6.1 | 4.9 |
| Caution | `E0B04A` | middle status | 10.5 | 8.3 |
| Bad | `E0554F` | worst status, low count | 5.6 | 4.4 |

Contrast figures are computed with the WCAG formula.

The band lets a little of the game through. In front of a pure white wall it is `333631`, and the ammo counter's numbers still reach 9.7 to 1 (`E4E4E4`), 5.9 (`B4B4B4`), 3.6 (`7A9269`) and 3.3 (`E0554F`). The last two are only used on large numbers, which need 3 to 1.

The player can give the crosshairs one of four other colours. They are in `UI_PlayerSettings.md`, section 8. They are the player's choice, not part of this palette, and nothing else uses them.

Rules:

- Text uses Text dim or brighter. Line and Line strong are for lines and for disabled text only.
- A state colour never stands alone: the status also shows its word.
- Brush Tint stays `FFFFFF` on textures that carry their own colour.
- Dims over the game: screen content dim is black at 0.75 (yours); the Register Shortcut backdrop is black at 0.85.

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
| `TS_Tab` | | Oswald | Regular | 20 | 80 | `868686` | 1.0 |
| `TS_Tab_Hover` | | Oswald | Regular | 20 | 80 | `B4B4B4` | 1.0 |
| `TS_Tab_Active` | | Oswald | Regular | 20 | 80 | `E4E4E4` | 1.0 |
| `TS_Stat_Item` | | Oswald | Medium | 20 | 0 | `E4E4E4` | 1.0 |
| `TS_LoadedAmmo` | `TS_Stat_Item` | inherited | Regular | 36 | inherited | inherited | inherited |
| `TS_SpareRounds` | `TS_Stat_Item` | inherited | Regular | 19.5 | inherited | `B4B4B4` | inherited |

All fourteen live in `/Game/_/UI/Styles/TextStyle`. Uses Drop Shadow is off in all of them (checked in the project on 2026-12-24). Capital letters are set on the text widget with Transform Policy, not in a style.

Which style for which text:

| The text | Style |
|---|---|
| The one main name or number of a block: screen title, item name, status | `TS_Heading` |
| A small tag in capitals above or beside something | `TS_Caption`, with To Upper on the text |
| One line that names a thing or an action and is not on a button: item name in a message, a count, words beside a key, a marker's title | `TS_Label` |
| A quieter second value on the same line | `TS_Button_Dim` |
| Anything that can wrap: a description, a message body, a question | `TS_Description` |
| Words on a button | nothing on the text; the button's Style gives it (section 9) |
| A tab | `TS_Tab`, `TS_Tab_Hover`, `TS_Tab_Active` through `BS_Button_Tab` |
| A count on a tile | `TS_Stat_Item` |
| The ammo counter's two numbers | `TS_LoadedAmmo` and `TS_SpareRounds`, and nothing else |

One text on a tile carries its own font and is not a style: the quick slot number (Oswald Medium 18, `B4B4B4`). The count beside it changes colour with its fullness: full `40E778`, partly full `E4E4E4`, low `E0554F`.

A label that sits straight on the game picture, with no dark band behind it, may tick Uses Drop Shadow with offset 1, 1 in black.

## 7. Layout numbers

| Thing | Value |
|---|---|
| Grid cell; gap | 96 x 96; 10 |
| Grid, four cells across | 414 |
| Inventory panel (`Content`) | 510 wide, 80 from the right edge, 102 from the bottom |
| Panel inner padding | 48, 64, 48, 0 |
| Tab row | 44 high |
| Space above the grid; above the first rule | 24; 24 |
| Space above item details, second rule, condition | 21 each |
| Footer strip | 102 high. From the bottom: 24 empty, 30 prompts, 14 empty, 24 description line, 10 empty |
| Footer box | right aligned, 128 from the right, 24 from the bottom |
| Between footer prompts | 32 |
| Item menu | 236 wide, inner padding 9, rows 40 high and 218 wide, 8 from the item |
| Menu row | Button Padding 12, 0, 12, 0; Min Height 40 |
| Item details | category 27 high, name 41 high pulled up 3, description 11 below the name and 120 high, which holds four lines |
| Condition block | 414 x 65 |
| Quick-slot cross | tiles 96 x 96, or 202 x 96 for a weapon two cells wide; 10 between a tile and the middle; pad slot 38 x 38 |
| Quick slots on the HUD | 520 x 308, 96 from the left edge, 200 from the bottom |
| Ammo counter on the HUD | 193 x 50, 100 from the right edge, 120 from the bottom |
| Register Shortcut | backdrop black at 0.85, stopping 102 above the bottom so the footer stays bright |

Spacing steps in use: 8, 9, 10, 12, 14, 16, 18, 21, 24, 32, 48, 64. Pick from these before adding another.

## 8. Textures

| Texture | Size | Draw As | Margin | Image Size | Used by |
|---|---|---|---|---|---|
| `T_UI_CellFilled` | 64 x 64 | Box | 0.25 | | background of a filled tile |
| `T_UI_CellHighlight` | 64 x 64 | Box | L 0.0625, T 0.3125, R 0.0625, B 0.3125 | 16, 16 | white tile inside `W_TileHighlight`, slot padding 1 |
| `T_UI_CellGlow` | 160 x 160 | Box | 0.4375 | 16, 16 | glow inside `W_TileHighlight`, slot padding -22 |
| `T_UI_SelectedFrame` | 16 x 16 | Box | 0.25 | | white frame of the item whose menu is open; Tint `F8F8F8` |
| `T_UI_EquippedCorner` | 32 x 32 | Image | | 16, 16 | corner mark of an equipped item; Color and Opacity `E4E4E4` |
| `T_UI_CellEmpty` | 192 x 192 | Image | | 96, 96 | empty cell |
| `T_UI_CellLocked` | 192 x 192 | Image | | 96, 96 | locked cell |
| `T_UI_CellLit` | 192 x 192 | Image | | 96, 96 (16, 16 inside a quick slot or menu entry) | highlighted empty cell |
| `T_UI_MenuPanel` | 16 x 16 | Box | 0.25 | | item menu background with its 1 pixel border |
| `T_UI_MenuShadow` | 176 x 176 | Box | 0.4545 | | shadow around the item menu, slot padding -40, -28, -40, -52 |
| `T_UI_RowHighlight` | 8 x 40 | Image | | 8, 40 | lit menu row |
| `T_UI_TabGlow` | 512 x 128 | Image | | | open tab, 28 high, opacity 0.15 |
| `T_UI_TabLine` | 512 x 4 | Image | | | open tab underline, 2 high, opacity 0.75 |
| `T_UI_GrimeFilm` | 1920 x 1080 | Image | | | full screen, under the panel |
| `T_UI_Scratches` | 3840 x 2160 | Image | | | full screen, over everything |
| `T_UI_AmmoCounter_Band` | 386 x 100 | Image | | 193, 50 | band behind the ammo counter. It carries its own colour and its two soft ends |

Import settings for every UI texture: Compression Settings Uncompressed (RGBA8), Mip Gen Settings NoMipmaps, Texture Group UI, sRGB on. (Older versions of Unreal call that compression UserInterface2D (RGBA).)

Crosshairs have no texture. A shader draws them (section 10).

Rules:

- A Box margin must end past the drawn line, in the plain part of the texture. A margin that ends on the line smears it into a soft band. This is why the 16-pixel frames use 0.25.
- Set Image Size after picking the image. Picking fills it in with the texture's own size.
- An image inside a highlight widget gets an Image Size smaller than its button (16, 16), so it never sets the button's size.

## 9. Button styles

Every style has Single Material off.

| Style | Brushes | Button Padding | Min Height | Text styles |
|---|---|---|---|---|
| `BS_Button_Tab` | none | 0 | 0 | Normal `TS_Tab`; Hovered `TS_Tab_Hover`; Selected and Selected Hovered `TS_Tab_Active`; Disabled `TS_Tab` |
| `BS_Button_Action` | none | 0 | 0 | Normal `TS_Button_Dim`; Hovered and Selected `TS_Button`; Disabled `TS_Button_Disabled` |
| `BS_Button_ContextMenu` | none | 12, 0, 12, 0 | 40 | every state `TS_Button`; Disabled `TS_Button_Disabled` |
| `BS_Button_ContextMenu_Highlight` | `T_UI_RowHighlight`, 8 x 40, on every state but Disabled | 12, 0, 12, 0 | 40 | every state `TS_Button_Inverse`; Disabled `TS_Button_Disabled` |
| `BS_InventoryCell` | `T_UI_CellEmpty` 96 x 96; Disabled `T_UI_CellLocked` | 0 | 0 | none |
| `BS_InventoryCell_Highlight` | `T_UI_CellLit` 96 x 96; Disabled `T_UI_CellLocked` | 0 | 0 | none |
| `BS_QuickSlot` | none | 0 | 0 | none |

| Widget | Style | Highlight Style |
|---|---|---|
| `W_TabButton` | `BS_Button_Tab` | none. The open tab is the Selected state |
| `W_BoundActionButton` | `BS_Button_Action` | it has no such field |
| rows of `W_ItemMenu` (`W_MenuButton`) | `BS_Button_ContextMenu` | `BS_Button_ContextMenu_Highlight` |
| `W_InventoryCell` | `BS_InventoryCell` | `BS_InventoryCell_Highlight`; Holding Style empty |
| `W_QuickSlot`, `W_ShortcutMenuEntry` | `BS_QuickSlot` | none; the look is drawn by widgets inside the tile |

## 10. Components

### Item tile (`W_InventoryItem`)

| Part (the names the code requires) | Draws |
|---|---|
| `Background` | `T_UI_CellFilled`, as a box: the dark tile with its inner shadow |
| `Highlight` | `W_TileHighlight`: the white tile and the glow, shown while highlighted |
| `SelectedMarker` | `T_UI_SelectedFrame`: the white frame, shown while its menu is open |
| `EquippedMarker` | `T_UI_EquippedCorner`, top right, 16 x 16 |
| `QuickSlotNumberText`, the count | the two small texts of section 6 |

| State | Look |
|---|---|
| Normal | dark tile `1E1E1E` with an inner shadow |
| Highlighted | white tile, slightly darker at its top and bottom, with a soft glow reaching 22 past the tile, pulsing. The corner mark turns black on it |
| Menu open on it | stays dark, gets the white frame |
| Equipped | corner mark top right, `E4E4E4` |

The glow is a Box brush, so it keeps its shape on items of 2 x 1 and 2 x 2 cells.

### Cells (`W_InventoryCell`)

Empty: outline, black ring and plate (`T_UI_CellEmpty`). Locked: `T_UI_CellLocked`. Highlighted empty: `T_UI_CellLit`.

### Tabs

Label in capitals with 18 either side. The open tab has a glow 28 high at 0.15 and an underline 2 high at 0.75, both reaching 12 past the button. A tab never takes the highlight.

### Footer prompt (`W_BoundActionButton`)

```
HorizontalBox
├ Overlay                 padding 0, -12, 0, -12
│  └ SizeBox              both overrides off
│     └ InputActionWidget the icon, and the hold ring at 54 x 54
└ Text_ActionName         9 after the icon
```

The row is 30 high with or without a hold. The hold ring is your own material, `M_UI_ProgressRing`, filled through its `Progress` parameter. It is a circle centred on the icon and is not part of this style sheet's textures.

### Item menu (`W_ItemMenu`)

Black panel with a 1 pixel border, 236 wide, soft shadow around it. Rows are 40 high. The lit row is white with black text and a black icon; other rows have `B4B4B4` text and icons. It opens to the right of the item, 8 away, level with its top.

### Quick slots and Register Shortcut

A plus of four tiles around the D-pad. A tile is one grid cell and looks the same as a grid tile: filled, empty, or lit for the weapon in hand. Register Shortcut dims the screen to 0.85 black, shows a `TS_Heading` title, the cross, and one centred `TS_Description` line, and leaves the footer prompts at full brightness.

You decided on 2026-12-22: the quick slots on the HUD stay as they are, with no rounds on the tiles.

On the HUD they show for a moment when one is used, with your own times: in within 0.1 seconds, there for 1 second, out within 0.1. They lie in a box, `QuickSlotBox` in `W_HUDLayout`, which has the same three settings as the ammo counter's: Show Transition, Stay Time and Hide Transition.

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
- Requiem's own shadow gets too faint on a white wall. Three times as strong, the lines in white reach 5.8 to 1 on pure white, 7.7 to 1 on a bright wall and 16.5 to 1 on black, and in the faintest colour, pink, 4.3, 5.8 and 12.3 (measured on the finished shader at 1080p). The arcs and the ends of the lines are fainter on a bright wall: section 17.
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

You decided on 2026-12-22: a copy of the counter of the Resident Evil 2 remake. Two numbers with a line between them, on a dark band. No meter, and no marks for the single rounds. You decided on 2026-12-23: its numbers are in Oswald, like the rest of the HUD. It sits at the bottom right.

| Part | Value |
|---|---|
| Loaded rounds | Oswald Regular 36, which makes the numbers 30 high. `7A9269` when full, `E0554F` at 30 percent or less, `E4E4E4` in between. They end 15 left of the middle of the line |
| Line | 2 wide, 35 high, `5F5F5F`, in the middle of the band |
| Spare rounds | Oswald Regular 19.5, which makes the numbers 16 high, `B4B4B4`, level with the top of the loaded rounds. They start 14 right of the middle of the line |
| Band | `T_UI_AmmoCounter_Band`: `0F120D` at 85 percent, 50 high and 193 wide. Sharp at the top and the bottom. It fades out over 37 at the left end and over 55 at the right end |

| It shows | How |
|---|---|
| When | the player aims, shoots or reloads, or takes a gun in hand |
| Coming | waits 0.1 seconds, then fades in within 0.25 |
| Staying | 2 seconds after the last of these is over |
| Going | fades out within 0.17 seconds. With no gun in hand it is gone at once |

It lies in a box, `AmmoCounterBox` in `W_HUDLayout`, with these times in its Show Transition, Stay Time and Hide Transition. The player can keep it on all the time or turn it off: `UI_PlayerSettings.md`, setting Ammo Counter.

Basis: the sizes, the band and the muted green are measured in your photo of the RE2 remake. The font sizes are computed from the Oswald Regular file: a 0 is 0.826 of the size high. That it comes with the aim, a shot and a weapon change is seen in your recordings of Requiem, and its times are measured there. That a reload shows it, too, is a choice.

### Item descriptions (`W_ItemDetails` > `DescriptionText`)

The box is 414 wide and 120 high: four lines of `TS_Description`. Nothing clips a fifth line, so it would run over the rule and the condition block below.

| Rule | Value |
|---|---|
| Length | Four lines at most. Up to 130 characters, spaces counted, fits without measuring. From 131 to 155 it depends on the words, so it is measured. Above 155 most texts do not fit. |
| Margin | It must still be four lines in a box 380 wide. That is 8% narrower, in case the game draws text slightly wider than the font file measures. |
| Last line | At least two words. |
| Order | What it is, with one detail you could see or touch. Then what it is good for, or what it costs. |
| Voice | Plain statements about the object. No "you", no numbers, no jokes. Health is called vitality. Calibre and gauge as written on the item: 9mm, 12-gauge. |
| Name | Not repeated in the description. The name is printed right above it. |

Measured, not judged by eye: the Libre Franklin Regular file at 20, wrapped at 414 and again at 380. The 130 and 155 come from 40,000 random mixes of the words in these descriptions. The texts live in the item definitions, in Display > Description, and nowhere else.

## 11. Input icons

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

To add an icon: draw it to the first table, name it by the engine's name for the key, import it, add one line to `InputIcons.csv`, and run the script (Tools > Execute Python Script). A second run replaces and adds; it never makes a second row for a key. The build guide's section 10 has every click.

The first version of the script stopped in the editor at the first icon, before it had changed anything: it called the brush command `unreal.WidgetBlueprintLibrary`, and the editor's name is `unreal.WidgetLibrary` (checked against the editor's published Python interface for Unreal 5.6). The script in the build guide and in the zip has the right name since 2026-12-20, and you reported fixing your own copy. Its three Common Input names (`input_brush_data_map`, `key`, `key_brush`) are from memory: that interface does not list the plugin.

## 12. Motion

| Thing | Timing |
|---|---|
| Highlight pulse | 1.2 seconds a cycle, so 0.83 times a second. White tile opacity 1, 0.8, 1. Glow 1, 0.38, 1 |
| Page change | fade in over 0.075 seconds, with a 16 pixel slide and a scale from 97 percent |
| Hold ring | fills while the key is held |
| Crosshair | fades in and out within 0.18 seconds. How it closes and opens is in section 10 |
| Ammo counter | waits 0.1 seconds, fades in within 0.25, stays 2, fades out within 0.17 |
| Quick slots on the HUD | fade in within 0.1 seconds, stay 1, fade out within 0.1 |

Motion is short and tied to an action. Nothing moves for decoration.

## 13. Naming and folders

| Kind | Prefix | Example |
|---|---|---|
| Widget | `W_` | `W_ItemMenu` |
| Text style | `TS_` | `TS_Heading`; a colour variant adds a suffix: `TS_Button_Dim` |
| Button style | `BS_` | `BS_Button_ContextMenu`; the lit version adds `_Highlight` |
| UI texture | `T_UI_` | `T_UI_CellFilled` |
| Input icon | `T_Key_`, `T_Pad_`, `T_Xbox_`, `T_PS_`, `T_Switch_` | `T_Key_E` |
| UI material | `M_UI_`, instances `MI_UI_` | `M_UI_ProgressRing`; `M_UI_Crosshair` with `MI_UI_Crosshair_Handgun`, `MI_UI_Crosshair_Shotgun` and `MI_UI_CenterDot` |

| What | Where |
|---|---|
| Text styles | `/Game/_/UI/Styles/TextStyle`, flat, no subfolders |
| UI textures | `/Game/_/UI/Textures` |
| UI materials | `/Game/_/UI/Materials` |
| Widgets of the HUD | `/Game/_/UI/HUD`; the HUD itself is `/Game/_/UI/W_HUDLayout` |
| Shader files | `Shaders`, beside the `.uproject` file. A material includes one as `/Project/<name>.ush` |
| Input icons | `/Game/_/Input/Icons/<set>` |
| Controller data | `/Game/_/Input` |
| `InputIcons.csv` and `SetInputIcons.py` | `Tools/InputIcons`, beside the `.uproject` file. A suggestion: they are not part of the game, so any folder outside Content works |
| This file, and reference pictures if you keep any | `Docs/UI` |

## 14. Rules for adding or changing anything

1. Look in sections 5 to 11 first. Use what is there.
2. A new colour needs a job no token has. Add it to section 5 with its contrast.
3. A colour variant of a text style is a child class with only Color changed.
4. A text that fits no style is a question to ask, not a new style to make.
5. Before deleting or changing a shared asset, open its Reference Viewer. Only what nothing uses is deleted.
6. A new texture gets a row in section 8 with its Draw As, Margin and Image Size. A new style gets a row in section 6 or 9.
7. Design in 1080p pixels. Box textures at 1 to 1, icons at double size.
8. When a widget's look changes, every other widget that shows the same thing changes with it: a tile is a tile in the grid, on the HUD and in the shortcut menu.
9. A new input icon is a texture, a line in `InputIcons.csv` and a run of the script. Rows are not typed into the controller data by hand, so the list and the engine cannot drift apart.

## 15. Engine behaviour this relies on

| Behaviour | Basis |
|---|---|
| A font Size is pixels at 1080p | checked: `FontDPI=72` in the config |
| A button gives its label the text style of its Style for the current state; Highlight Style replaces Style while the button is the highlight | checked in the project's code |
| A key widget takes its brush, Image Size included, from the controller data | checked in the project's code |
| A quick slot and a menu entry are as big as the biggest thing inside them; their highlight is hidden, not collapsed, so it still takes room | checked in the project's code |
| A Box brush keeps its corners and stretches the middle; the Margin is a fraction of the texture | from memory, and it matched your screenshots |
| Picking an image fills in Image Size | from memory |
| Letter Spacing is in thousandths of the font size | from memory |
| The footer key is drawn at its Image Size, with the hold ring centred on it and shown only for a hold | from memory |
| A material on an image is multiplied by the widget's colour and opacity, and mixes with the picture behind it as screen values, not as light | checked in Unreal 5.7.4 on 2026-12-24 |
| A shader file that changed is only read again after `recompileshaders changed` in the console, or a restart | from memory |

## 16. Briefing for a new design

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

## 17. Open items

| Item | Note |
|---|---|
| Text size on a TV or console | Sentences are 20 and captions 18. That meets the PC figure of guideline 101 and not the console figure of 26. Decide before a TV or console build; a text size option is the usual answer. |
| Low count in red on a filled tile | `E0554F` on `1E1E1E` is 4.4 to 1, just under 4.5. |
| Crosshair on a bright wall | The lines and the dot reach 4.5 to 1 there in every colour. The very ends of the lines do not (2.8 to 3.8 to 1), and neither do the shotgun's arcs (2.5 to 3.3, and their ends 1.6 to 2.1). On a dark wall everything does, and on a middle grey one (`808080`) everything but the ends of the arcs (3.2 to 3.9). A shadow strong enough for the arcs, too, would look like an outline. |
| The shotgun's crosshair | Drawn from one photo. How it moves is made up to fit the handgun's. A recording of it in Requiem would settle it. |
| Caution and Bad colours | Only Good is in an approved picture. The other two are proposals. |
| Greyed look for a menu action that cannot run | Not built. Needs a second row widget and two button styles. |
| Glow on a highlighted empty cell | Not built. Needs a small change to the grid's code. |
| Cells while an item is held, placement preview | Not designed. Holding Style is empty. |
| One outer layout shared by every menu | Wait for a second menu. |
| Box textures at 4K | Made for 1080p; slightly soft when doubled. |
| PlayStation and Switch icon switching | Icons exist. The engine set-up is written from memory and not confirmed. |
| `SetInputIcons.py` in the editor | You reported fixing the wrong command name yourself. The log of the working run was not sent. Until it shows the lines of the build guide's step 10.7, treat the icons as not confirmed. |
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
