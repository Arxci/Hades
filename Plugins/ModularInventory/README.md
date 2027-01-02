# Modular Inventory

A data-driven inventory system for Unreal Engine 5.7. Items live in grid, slot or list containers, can carry containers of their own, can be equipped with Gameplay Ability System grants and visible meshes, and can be crafted or rolled from loot tables. Everything is set up with data assets in the editor and can be used from Blueprint or C++. The plugin is for singleplayer games and has no replication.

![Overview of the plugin: data assets in the Content Browser, the registry and components at runtime, and the UI and editor tools](Docs/Images/architecture.png)

**Where to start:** chapters 1 to 5 are for doing. They set the plugin up, make the first items, build a screen, and give the steps for things such as a chest or a pouch. From 6 on, the chapters are for looking things up.

## Contents

1. [Overview](#1-overview)
2. [Installation and project setup](#2-installation-and-project-setup)
3. [Quick start](#3-quick-start)
4. [Build an inventory screen](#4-build-an-inventory-screen)
5. [How-to guides](#5-how-to-guides)
6. [Core concepts](#6-core-concepts)
7. [Data assets](#7-data-assets)
8. [Components](#8-components)
9. [Grids: placement, rotation and sockets](#9-grids-placement-rotation-and-sockets)
10. [Equipment](#10-equipment)
11. [Loot tables](#11-loot-tables)
12. [Crafting](#12-crafting)
13. [Widgets and their parts](#13-widgets-and-their-parts)
14. [Input](#14-input)
15. [Making room](#15-making-room)
16. [Item menus](#16-item-menus)
17. [Numbers on items](#17-numbers-on-items)
18. [Shortcuts](#18-shortcuts)
19. [Tabs and chests](#19-tabs-and-chests)
20. [Editor tools](#20-editor-tools)
21. [Loading and the Asset Manager](#21-loading-and-the-asset-manager)
22. [Game Features](#22-game-features)
23. [Scripting reference](#23-scripting-reference)
24. [Debugging and testing](#24-debugging-and-testing)
25. [Troubleshooting](#25-troubleshooting)
26. [Saving (not implemented yet)](#26-saving-not-implemented-yet)
27. [Design notes](#27-design-notes)

---

## 1. Overview

### 1.1 Features

| Area | What you get |
| --- | --- |
| Containers | Grids with items of any size that can turn 90 degrees, tagged slots, and ordered lists. Each container can have filters, and limit what the player can do to it. |
| Capacity | Storage that fits the game: fixed grids, grids that grow as upgrades add cells (up to a limit or without one), grids that grow to fit whatever is put in them, slots and lists that unlock, capacity upgrade items such as pouches, upgrades that let items stack higher, and an optional carry limit such as weight. |
| Nesting | Items can carry containers, such as a backpack's storage or a rifle's attachment slots, to any depth. |
| Stacks | Stacking, splitting, merging and swapping, or making room: the items in the way move aside. Per-kind stack rules, and per-container stack bonuses from upgrades. |
| Item state | Tags and numeric tag values per item (durability, charge, ammo), plus fragments for structured data. |
| Equipment | Equipment slots that grant abilities, effects, attribute sets and tags, spawn meshes or actors on the character, and link anim layers. Grants scale with item level. |
| Sockets | Items in a grid can boost the items next to them. |
| Loot | Weighted pools, nested tables, tag conditions and random tag values. |
| Crafting | Recipes with consumed ingredients and tools, tag requirements, fixed and random outputs. |
| Safety | Every change is a transaction: it fully succeeds or is fully undone. |
| UI | Common UI screens and widgets for mouse, keyboard, gamepad and touch, with one highlight for all of them, as Modular UI's menus have: drag and drop, placement previews, items that move aside for the one moved, item menus and actions, recipe menus listing what an item makes, a description line, tabbed pages, numbers on items, details with stat comparisons, shortcut bars, and what the player has equipped. Every key the screens and item menus bind is an Enhanced Input action the player can rebind, and any of the screen's actions can be a hold. |
| Shortcuts | Quick slots that point at items the owner carries, follow them as they move, and move on to the next of the same kind. |
| Editor | A Modular Inventory menu on the Level Editor toolbar with this guide and the tools, an Inventory section in the Add menu, one-click item creation, an icon generator whose looks are Icon Style assets, with a live studio that also shows the icon on a grid widget of your own, icon thumbnails, a socket preview, live loot drop rates, extra validation and automatic Asset Manager setup. |
| Debugging | A Gameplay Debugger category, Unreal Insights scopes, automation tests, and a console command to give items. |

### 1.2 Modules

| Module | Type | Contents |
| --- | --- | --- |
| `ModularInventory` | Runtime | Data assets, the registry and subsystem, Inventory and Equipment components, loot, crafting, the Game Feature action. |
| `ModularInventoryUI` | Runtime | The Inventory UI Subsystem, the screen, menu and widget base classes, and item actions. Needs Common UI and Modular UI. |
| `ModularInventoryEditor` | Editor | Editor tools and the documentation window. It is never part of a packaged game. |

### 1.3 Requirements

- Unreal Engine 5.7.
- The plugins **Gameplay Abilities**, **Game Features**, **Common UI** and **Modular UI**, and **Data Validation** for the editor. Modular Inventory turns them on for you. Modular UI is a separate plugin, so copy it into your project's `Plugins` folder too.
- An Ability System Component on actors that equip items, for the GAS grants only. Meshes, actors and anim layers work without one.

### 1.4 Glossary

| Term | Meaning |
| --- | --- |
| Item | One stack of something in a container: a record in the registry, not a UObject. |
| Item Definition | The data asset describing a kind of item: its size, rules, tags and visuals. |
| Handle | How you refer to an item or container: `FInventoryItemHandle`, `FInventoryContainerHandle`. |
| Container | A grid, slot set or list holding items. Built at runtime from a Container Layout. |
| Placement | Where an item sits in its container: a cell and rotation for grids, an index for slots and lists. |
| Storage | The containers new items go into: by default everything an Inventory Component holds except equipment slots. A container's **New Items** changes that ([8.1](#81-inventory-component)). |
| Equipment container | A slot container whose layout has **Equipment** ticked. |
| Tag value | A number on an item, keyed by a gameplay tag. |
| Fragment | Any struct stored on a definition, item or container. |
| Context tags | Tags passed in when rolling loot or crafting, tested by conditions and requirements. |
| Capacity | How much a container can hold now: usable cells, unlocked slots, or the most items in a list. The rest is locked. See [6.7](#67-capacity-storage-that-grows). |
| Grid Growth | Whether a grid grows past its Grid Size: not at all, as upgrades add cells, or to fit its items. See [6.7](#67-capacity-storage-that-grows). |
| Capacity upgrade | An item with an Inventory Capacity Upgrade, such as a pouch: it adds room to one of its user's containers, or lets items stack higher there. |
| Stack bonus | How much higher matching items stack in one container than their definition says, from stack size upgrades. |
| Carry limit | An optional limit on the total of a tag value, such as weight, across everything an Inventory Component holds. See [6.9](#69-carry-limit). |
| Player Access | What a container lets the player do to its items through the UI. See [6.8](#68-player-access). |

---

## 2. Installation and project setup

### 2.1 Install the plugin

1. Copy the `ModularInventory` folder into your project's `Plugins` folder, so you have `YourProject/Plugins/ModularInventory/ModularInventory.uplugin`.
2. If your C++ code uses the plugin, add the modules to your module's `.Build.cs`:

   ```csharp
   PublicDependencyModuleNames.AddRange(new string[] { "ModularInventory", "ModularInventoryUI" });
   ```

   `ModularInventoryUI` is only needed if your C++ touches the widgets or the UI subsystem.
3. Close the editor. Right-click your `.uproject` and choose **Generate Visual Studio project files**.
4. Build the **Development Editor** configuration in your IDE.
5. Start the editor. Under **Edit > Plugins**, check that **Modular Inventory** is enabled.

> If the editor says *"The following modules are missing or built with a different engine version: ModularInventoryEditor"*, the plugin's modules weren't compiled. Close the editor, regenerate project files and build again from your IDE.

### 2.2 Asset Manager

The plugin needs two entries in **Project Settings > Game > Asset Manager > Primary Asset Types to Scan**. Both are saved in `Config/DefaultGame.ini`; commit that file afterwards.

**GameFeatureData**, required by the Game Features plugin that Modular Inventory turns on. On the first start the editor asks:

> *Asset Manager settings do not include an entry for assets of type GameFeatureData, which is required for game feature plugins to function. Add entry to PrimaryAssetTypesToScan?*

Click **Yes**. The question then never comes back. If it keeps coming back, the entry wasn't saved: you clicked No, or `Config/DefaultGame.ini` is read-only. Add the entry by hand:

1. Open **Project Settings > Game > Asset Manager**.
2. Next to **Primary Asset Types to Scan**, click **+**.
3. Expand the new element and set:

   | Field | Value |
   | --- | --- |
   | Primary Asset Type | `GameFeatureData` |
   | Asset Base Class | `GameFeatureData` |
   | Has Blueprint Classes | off |
   | Is Editor Only | off |
   | Directories | `/Game/Unused` (any folder works; Game Feature data is found per plugin) |
   | Rules > Cook Rule | Always Cook |

4. Restart the editor.

**InventoryItem**, which gives every item definition an ID. There's nothing to do: as soon as the project has an item definition, the editor adds this entry by itself and says so in a notification. Commit `Config/DefaultGame.ini` afterwards.

| Field | Value |
| --- | --- |
| Primary Asset Type | `InventoryItem` |
| Asset Base Class | `InventoryItemDefinition` |
| Directories | `/Game` |
| Rules > Cook Rule | Always Cook |

- An `InventoryItem` entry the project already has is left as it is, so you can change its folders or rules.
- Item definitions saved by a version of the plugin from before items had this type are resaved once, so their IDs update.
- Nothing is changed while cooking or running unattended, such as on a build machine. If `Config/DefaultGame.ini` can't be written, the notification says so, and every item definition shows a validation warning when saved until the entry is there; make the file writable and open the editor again, or add the entry by hand as above.

See [21. Loading and the Asset Manager](#21-loading-and-the-asset-manager) for what the IDs are used for.

### 2.3 Gameplay tags

Containers, slots, item kinds and item numbers are all identified by gameplay tags. The plugin only defines `Inventory.Item.Level`; you create the rest.

To add tags, open **Project Settings > Project > GameplayTags**, click **Manage Gameplay Tags**, then click **+**, type the tag name, and save it to `DefaultGameplayTags.ini`.

A good starting set:

| Purpose | Example tags | Used in |
| --- | --- | --- |
| Container names | `Container.Inventory`, `Container.Equipment`, `Container.Backpack`, `Container.Pickup`, `Container.Chest` | Inventory Component containers, item containers, the UI's Container Tag |
| Equipment slots | `Equipment.Slot.Hand.Main`, `Equipment.Slot.Hand.Off`, `Equipment.Slot.Head`, `Equipment.Slot.Back` | Slot layouts, Equip Rules, Starting Equipment, slot widgets |
| Item kinds | `Item.Type.Weapon`, `Item.Type.Light`, `Item.Type.Ammo`, `Item.Type.Key`, `Item.Type.Consumable` | Item Definition tags, filters, recipes |
| Item numbers | `Item.Stat.Durability`, `Item.Stat.Charge`, `Item.Stat.Damage` | Tag values, loot ranges, sockets |
| Context | `Station.Workbench`, `Difficulty.Hard`, `Location.Basement` | Loot conditions, recipe requirements |
| Built in | `Inventory.Item.Level` | Item level; equipment grants scale with it |

Slot tags are matched hierarchically: equip rules that allow `Equipment.Slot.Hand` fit both `Equipment.Slot.Hand.Main` and `Equipment.Slot.Hand.Off`.

### 2.4 Common UI input

Only needed for the widgets. Every key the screens and item menus bind is an Enhanced Input action players can rebind, set up as Modular UI's guide describes under **Input actions**: one input action per key, its keys mapped in an Input Mapping Context for menus, such as `IMC_UI`, and the action set in the widget's field. There are no data table rows or UI action tags to fill in. Common UI only routes these keys with **Project Settings > Engine > General Settings > Default Classes > Game Viewport Client Class** set to `CommonGameViewportClient`, or a class based on it.

- **Accept and Back** stay your project's Common UI defaults (**Project Settings > Game > Common Input Settings > Input Data**). If menus already work with a gamepad, nothing changes here. Keys that go Back as well, such as the right mouse button, are Modular UI's **Extra Back Keys** setting. Action bars show Back with Back's own key, such as Escape; to show the right mouse button there instead while the mouse is in use, see Showing another key for Back in Modular UI's guide, under Action bars. A screen's or item menu's **Confirm Display Name**, such as Select, says what Accept does there, beside Accept's key.
- **Move, Item Menu, Rotate, Split, Transfer, Take All and Sort** are input actions on the inventory screen ([4.6](#46-the-screen)), and each item action can have one of its own ([16.1](#161-actions)). For each:
  1. Create an Input Action, such as `IA_UI_Rotate`: **Value Type** Digital (bool), a **Description**, which action bars show as its name, and **Consume Lower Priority Enhanced Input Mappings** unticked. Give it **Player Mappable Key Settings** with a unique **Name**, so players can rebind it.
  2. Map its keys in `IMC_UI`, such as:

     | Input action | Example keys |
     | --- | --- |
     | `IA_UI_Rotate` | R; Gamepad Face Button Top |
     | `IA_UI_Split` | Left Shift; Gamepad Left Shoulder |
     | `IA_UI_ItemMenu` | Tab; Gamepad Face Button Left |
     | `IA_UI_Transfer` | T; Gamepad Right Shoulder |

  3. Set it in the screen's field, such as **Rotate Input Action**.
- **The key that opens the screen**, such as an inventory key, closes it too when it's in the screen's **Close Input Actions**, and a tab's **Shortcut Input Action** opens that tab ([19.1](#191-pages-tabs-on-an-inventory-screen)). Set the same input action in each place it should work.
- **A hold**, such as sorting only once the key has been held for a moment, is a **Hold** trigger on the input action itself, with its **Hold Time Threshold**: a trigger on its mapping in `IMC_UI` isn't read. A Modular Bound Action Button in the action bar shows it filling ([4.6](#46-the-screen)). An item action's key presses its button: Modular UI doesn't time a Hold trigger on it.
- **Tab** moves focus, which wins over any action mapped to it, until Modular UI's **Tab Navigation** is off, in **Project Settings > Plugins > Modular UI**. Turn it off to map Tab, such as to Item Menu below.

Add `IMC_UI` for the player above the gameplay contexts, with a higher **Priority**, and keep it added during gameplay: Common UI only routes a menu action to the widget that bound it, and while a menu with the Menu input mode is active, the game doesn't get the key. Register it with Enhanced Input's user settings, so the keys players choose are used. Each action is bound while the player is doing something it's for, such as Rotate while an item is held, as the screen's **Action Availability** says. See [14](#14-input) for what they do.

Action bars and key widgets show the key the player mapped, and follow rebinding.

> Why **Consume Lower Priority Enhanced Input Mappings** off and a higher priority: Enhanced Input drops a lower-priority context's mapping of a key that a higher-priority action consumes. With both settings, a key shared by a menu action and a gameplay action, such as R for Rotate and Reload, stays mapped to both. Common UI's Enhanced Input support needs **Project Settings > Game > Common Input Settings > Enable Enhanced Input Support** on; Epic describes it as limited ([Using CommonUI with Enhanced Input](https://dev.epicgames.com/documentation/en-us/unreal-engine/using-commonui-with-enhnaced-input-in-unreal-engine)).

---

## 3. Quick start

This builds a working inventory: a character that starts with a flashlight in hand and batteries in its inventory. Each step only uses what earlier steps created.

![The setup order: gameplay tags, rules, container layouts, items, actors, screen, test](Docs/Images/quickstart.png)

**Step 1. Create the tags.** Add `Container.Inventory`, `Container.Equipment`, `Equipment.Slot.Hand.Main`, `Item.Type.Light` and `Item.Stat.Charge` (see [2.3](#23-gameplay-tags)).

**Step 2. Create folders.** For example `Content/Inventory/Rules`, `Content/Inventory/Layouts`, `Content/Inventory/Items` and `Content/UI/Inventory`.

**Step 3. Create the rules.** In the Content Browser, click **Add > Inventory**:

| Asset | Type | Settings |
| --- | --- | --- |
| `SR_Battery` | Stack Rules | Max Stack Size `10`, Can Split on |
| `ER_HandItem` | Equip Rules | Slots: `Equipment.Slot.Hand` |

**Step 4. Create the container layouts.**

| Asset | Settings |
| --- | --- |
| `CL_Inventory` | Type **Grid**, Grid Size `6 × 4` |
| `CL_Equipment` | Type **Slots**, **Equipment** ticked, Slots: one element with Tag `Equipment.Slot.Hand.Main` and Display Name `Main Hand` |

**Step 5. Create the items.** Right-click your battery mesh (or its icon texture) and choose **Create Inventory Item**. Do the same for the flashlight. Then open each definition:

| Asset | Settings |
| --- | --- |
| `DA_Battery` | Size `1 × 1`, Stack Rules `SR_Battery`, Tags `Item.Type.Consumable` |
| `DA_Flashlight` | Size `1 × 2`, Equip Rules `ER_HandItem`, Tags `Item.Type.Light`, Tag Values `Item.Stat.Charge = 100` |

Items made from a mesh get an icon rendered from it. After changing an item's Size, right-click it and choose **Generate Item Icons** so the icon takes the new shape ([20.3](#203-item-icons)).

Open `DA_Flashlight_Cosmetics`. Under **Pieces**, add a **Static Mesh** piece and set:

- Mesh: the flashlight mesh;
- Attach Component: the name of your first-person mesh component;
- Attach Socket: the hand socket;
- First Person Primitive Type: First Person.

**Step 6. Commit the Asset Manager entry.** Creating the first item added the `InventoryItem` entry to `Config/DefaultGame.ini`, as a notification said ([2.2](#22-asset-manager)). Commit that file with your items.

**Step 7. Set up the character.** Open your character Blueprint and add an **Inventory Component** and an **Inventory Equipment Component** (**Add > Inventory**). Select the Inventory Component and set:

| Field | Value |
| --- | --- |
| Containers | `Container.Inventory` + `CL_Inventory`, and `Container.Equipment` + `CL_Equipment` |
| Preload Cosmetics | on |
| Starting Equipment | Slot `Equipment.Slot.Hand.Main`, Item Definition `DA_Flashlight` |
| Starting Items | Definition `DA_Battery`, Count `3` |

**Step 8. Test.** Press Play. The flashlight appears in your hand. Open the console with the backquote key (`` ` ``) and type `Inventory.Give DA_Battery 5`. Press the apostrophe key (`'`) and turn on the **Inventory** category: the inventory grid now holds one stack of 8 batteries.

**Step 9. Add a screen.** Follow [4. Build an inventory screen](#4-build-an-inventory-screen).

---

## 4. Build an inventory screen

Six widgets make an inventory screen, and two of them are optional. Make them in this order, as the later ones use the earlier ones. A widget finds its parts by their names, so name each part as it's written here; what the widgets themselves are called, such as `W_InventoryItem`, is up to you. Everything else they can do is in [13](#13-widgets-and-their-parts) and the chapters after it.

![A typical inventory screen: a grid, equipment slots, a details panel and an action bar, each labelled with its widget class](Docs/Images/ui-screen.png)

### 4.1 Item widget

A Widget Blueprint with parent **Inventory Item Widget**, named `W_InventoryItem`.

- Root: an **Overlay**.
- Add an **Image** named `Icon`, straight inside the Overlay. Set both alignments to **Center**, not Fill: the grid sizes the icon to the item's cells and turns it with the item. Anywhere else, the icon takes its texture's size, so long items stay long. Put the item widget in a **Scale Box** set to **Scale to Fit** to fit it into a slot. A shortcut slot or a shortcut menu's entry can size it to the item's cells instead, with Item Cell Size ([18.4](#184-a-slot-as-big-as-its-item)): leave the Scale Box out there.
- For a stack's count, place an **Inventory Stat Widget** of your own, such as a `W_ItemStat` holding a Text Block named `ValueText`, aligned bottom right, with one entry in its **Stats**: Source Stack Count ([17](#17-numbers-on-items)). It shows a stack's count, a count of one included, and is collapsed for items that don't stack.
- Optionally a `Highlight` widget, such as a lit frame, shown while the item is the one the highlight is on, or the one acted on. In a grid, it's how the highlight shows on items, so give it a cue beside color, such as an outline ([14.10](#1410-a-cue-beside-color)).
- Optionally a `SelectedMarker`, such as a corner badge: it shows the item acted on in a look of its own, while its item menu is open or another item is being chosen to combine with it. Untick **Highlight When Selected** then.
- Optionally, for Make Room ([15.4](#154-items-that-move-aside)), a short fade as an item moves aside: a widget animation, such as one named `MovedAside`, 0.07 s long, taking Render Opacity from 1 to 0.7 and back, played from **On Moved Aside** when Is Moved Aside is true.

### 4.2 Cell widget

Parent **Inventory Cell Widget**, named `W_InventoryCell`.

- It's a Common UI button. Create a **Common Button Style** (Add › Blueprint Class › CommonButtonStyle) with normal, pressed and disabled looks, and set it as the cell's **Style**: the look of a cell that isn't the highlight. The normal looks are what empty cells show, and the disabled look is what locked cells show: for example, a cross on a dark tile for an empty cell, and a plain darker tile for a locked one. Give its Normal Hovered the same look as its Normal Base: the pointer lights a cell by making it the highlight, so a cell under a still pointer that isn't the highlight mustn't look lit.
- Create a second style, such as Style with a lit outline, and set it as **Highlight Style**, beside Style: the look of the one cell showing the highlight while nothing is held. In a grid, that's an empty cell, as an item shows the highlight with its own `Highlight`. Give its Normal Base and Normal Hovered the lit look alike: Common UI draws Normal Hovered only while the pointer, or the cursor hidden on the highlight, is on the cell, and Normal Base while the pointer is in the cell's half of a gap in a grid, or, with Always Show Highlight on, anywhere else, such as off the grid. Compiling the cell notes the two differing, and an empty Highlight Style while Always Show Highlight is on, as the cell with the highlight then looks lit only while the pointer is on it. A style with Common UI's **Single Material** ticked is drawn with its one material in every state, so its Normal Base and Normal Hovered aren't used, and compiling doesn't check them: anything that changes its look under the pointer is up to the cell's graph and the material. Make the change easy to see: at least 3:1 contrast with Style, over at least a 2-pixel outline or a fill, as WCAG 2.4.13 (Focus Appearance) asks.
- Optionally a **Holding Style**: every cell's look while an item is held, such as cells whose outlines only show then, as the held item, drawn where it would land, is the highlight. Keep its Normal Hovered the same as its Normal Base too.
- Give Holding Style the same Disabled look as Style if the grid has locked cells: they never take the highlight, but show Holding Style while an item is held. Leave every style's Hovered sound empty: the screen's **Hover Item** and **Hover Empty Spot** play once each time the player moves the highlight ([14.12](#1412-sounds)).
- Give its designer a root widget, such as an empty **Overlay**.
- Optionally a `LockedMarker`, such as a padlock, shown only on locked cells on top of the disabled look. Leave it out when the disabled look is enough.
- Leave Common UI's **Selectable**, **Locked** and **Requires Hold** unticked, **Is Focusable** ticked, and no **Triggering Input Action**: compiling the cell warns about each otherwise ([13.4](#134-inventory-cell-widget-and-inventory-slot-widget)).

### 4.3 Grid widget

Parent **Inventory Grid Widget**, named `W_InventoryGrid`.

- Root: a **Canvas Panel** named `GridCanvas`.
- Directly inside it, a **Border** named `PlacementPreview` with a white brush. Its position and size don't matter; the grid moves it.
- Class Defaults: Container Tag `Container.Inventory`, Cell Size `64`, Cell Class `W_InventoryCell`, Item Class `W_InventoryItem`. Optionally a **Glide Speed**, such as 20, so items glide to new cells rather than jump.
- In the Event Graph, add **On Placement Preview Changed** and switch on the action: set PlacementPreview's brush color, such as Place green, Merge blue, Swap yellow (items trade places, or move aside to make room), Invalid red.

### 4.4 Details panel

Optional. Parent **Inventory Item Details Widget**, named `W_ItemDetails`, with an Image `Icon` and Text Blocks `NameText` and `DescriptionText`. For a side panel, tick **Follow Hovered Item**: it shows the item the highlight is on, or the held item. For a tooltip, leave it off and set `W_ItemDetails` as the item widget's **Mouse Tooltip Class**. A tooltip shows only while the mouse rests on an item, so for players who step with the keys or a gamepad, add a side panel too.

### 4.5 Equipment slot

Optional. Parent **Inventory Slot Widget**, named `W_EquipmentSlot`: an Overlay with a background, and a Size Box (64 × 64) holding a Scale Box (Scale to Fit, Down Only) holding an Overlay with two `W_InventoryItem`: `ItemWidget`, and over it `HeldItemWidget`, which shows the held item while it's aimed at the slot, where it would land. Give it the cells' Style, Highlight Style and Holding Style, Container Tag `Container.Equipment`, and set **Slot Tag** on each one you place.

### 4.6 The screen

A Widget Blueprint with parent **Inventory Screen Widget**, which is a Modular Activatable Widget, so it can pause the game and play an open reveal.

- Place `W_InventoryGrid`, named **`MainGrid`**, so the highlight starts on its first cell, for every input. Without one, it starts on the first grid cell, list entry or slot of the page that opens, in designer order, and compiling the screen notes it. Place your slots and `W_ItemDetails` beside it.
- Give the screen a background that takes clicks, such as an Image filling it with Visibility set to Visible. A click on empty space only reaches the screen through something there that's hit-testable, so without it, a right-click there doesn't go Back with Right Mouse Button in Modular UI's Extra Back Keys, nor put back or turn the held item as Held Right Click says, with or without a mouse drag ([14.2](#142-interaction-style)). With Keep Focus on, as it is by default, or Always Show Highlight, a press there that nothing uses keeps focus, and the highlight with it, where it is.
- For item menus, under **Inventory Screen › Item Menus**, set **Item Menu Class** ([16](#16-item-menus)) and **Item Menu Layer**, the Modular UI layer they open on, above the screen's own, such as `UI.Layer.Modal`. Without a layer, they open in a **Common Activatable Widget Stack** named `ItemMenuStack`, placed over the rest of the screen and filling it. Compiling the screen warns about an Item Menu Class that has neither.
- Set **Interaction Style** ([14.2](#142-interaction-style)), and **Sounds**, under **Inventory Screen › Sound** ([14.12](#1412-sounds)).
- Under **Inventory Screen › Actions**, set the input actions you want for **Move**, **Item Menu**, **Rotate**, **Split**, **Transfer**, **Take All** and **Sort** ([2.4](#24-common-ui-input)), and under **Modular UI › Input**, **Confirm Display Name**, such as Select: what Accept does, shown beside Accept's key. It only names Confirm: with the mouse and keyboard, the screen binds Confirm, for a press of Accept's key that reaches the screen rather than a cell, whether or not it has a name. Compiling the screen warns about each of those input actions without a Description, which action bars show as its name, and about any set while Common UI's Enhanced Input support is off. Place a **Modular Bound Action Bar** (Modular UI) to show them: it keeps the buttons that stay and only adds and removes the ones that change, where a Common Bound Action Bar rebuilds all of them on every change, which flickers as a menu opens. Make its Action Button Class a child of **Modular Bound Action Button** to show which actions are holds and fill a ring as one is held, and untick its **Clickable Buttons** for a bar that only shows keys, as console games do. **Action Availability** says when each is bound, and so shown:

  | Action Availability | Bound | The action bar |
  | --- | --- | --- |
  | By Item, the default | Each item action only for an item it works on, as most inventories show them: Select, Move and Item Menu over an item, Split over a stack that can split, Transfer over an item that can go across, and while an item is held, Rotate for one that turns, wherever it's aimed. Sort and Take All only while browsing | Changes as the highlight moves from an empty spot to an item, or from one kind of item to another, never as a held item moves. A Modular Bound Action Bar adds and removes only the buttons that change; a Common Bound Action Bar rebuilds them all, which shows as a flicker |
  | By Mode | The actions for what the player is doing: browsing the items, holding one, or choosing one, for a bar of the actions every item has then, such as Move, Item Menu and Close. Split, Rotate and Transfer, which only some items have, are bound for every item too, Transfer while there's a transfer container, and an action pressed where it doesn't apply, such as Split over an item that doesn't stack, or Item Menu over an empty spot, answers with the Can't Place sound. Sort and Take All only while browsing | Stays as it is while the highlight moves, changing only as the player picks something up, puts it down, or opens a menu |

  Either way, Confirm never shows on a page without items, and while an item is held, Move is still bound, but shown only while Confirm isn't, as both put the item down.
- Optionally add a description line along the bottom: a Text Block named `DescriptionText`, inside a `DescriptionPanel` such as a Border, and fill in the hint texts ([19.4](#194-the-description-line)).
- Optionally put the screen's parts on pages, such as Map, Items and Crafting, with a Tab List and a Modular Page Switcher ([19.1](#191-pages-tabs-on-an-inventory-screen)).
- Optionally show what the player has equipped, such as the weapon in hand and the light carried, with Inventory Equipped Item Widgets beside the details panel ([18.7](#187-equipped-item-widgets)).
- Open the screen by pushing it onto one of your Common UI layer stacks. Close it with **Close Widget**, or the **Close Input Actions** under Modular UI › Input, such as the key that opened it; tick **Show Close Input Actions** to show them in the action bar too.

The screen takes menu input and shows the cursor (set **Input Config**, under Modular UI › Input, to Game And Menu to keep the game's input too; its key then reaches the game while it's open, so check that it isn't open yet before you push it). Back cancels choosing an item, then puts back the held item, then closes the screen. Closing puts back whatever is held as the close starts, with Put Back, so nothing follows the pointer while the screen goes, and drops whatever was chosen. While an item is held, action bars show Back's key named **Put Back Display Name**, under Inventory Screen › Actions, Cancel by default, whether or not Common UI's **Is Back Action Displayed in Action Bar** shows Back otherwise, and whether Common UI's Input Data sets Back up as a **Default Back Action** row or an **Enhanced Input Back Action**. Put Back Display Name shows while Common UI's **Is Back Handler**, under Back, is on, as inventory screens have it by default; left empty, Back stays as it is while holding too. Once nothing is held, Back shows, and is named, as Common UI's Back settings say again: shown as Is Back Action Displayed in Action Bar says, and named **Override Back Action Display Name** (UE 5.6 and later), or Back's own name while that's empty.

### 4.7 The screen's functions and events

For a graph of your own, such as a button you add:

| Function or event | What it does |
| --- | --- |
| Sort Items | Sorts Main Grid's container as **Sort Settings** say, putting back the held item first, such as for a Sort button. **On Sorted** then says whether it could: a grid can be too full to fit everything again. |
| Open Item Menu (Item, Menu Class) | Opens a menu beside the item, as the screen opens Item Menu Class. |
| Run Action (Action, Item, Count), Run Default Action (Item) | Runs an item action, or the first of Default Actions that can run, without asking its prompt. |
| Set Transfer Container (Container) | The other side, such as a chest's container, until the screen closes ([19.2](#192-chests-backpacks-and-other-containers)). |
| Open Page, Get Open Page, Set Start Page, Set Start Tab | The page shown, and the one the screen opens on next ([19.1](#191-pages-tabs-on-an-inventory-screen)). |
| Set Inventory Shown, Is Inventory Shown | Whether the items are on screen, for tabs of your own. With Tab List and Pages, the screen does it by itself. |
| Find Item Widget (Item), Find Item Widget At (Screen Position) | The widget that shows an item, and the one at a point on the screen. |
| **On Item Menu Requested** (event) | An item asked for its menu. Without an Item Menu Class, open a menu of your own here, then call its Set Screen and Set Item. |

---

## 5. How-to guides

### 5.1 A flashlight that uses battery charge

In the hand, the simplest way:

1. `DA_Flashlight`: Tag Values `Item.Stat.Charge = 100`, Equip Rules for the hand slot.
2. While the light is on, drain it: Equipment Component › **Get Equipped Item** (`Equipment.Slot.Hand.Main`), then Inventory Subsystem › **Add To Tag Value** (Item, `Item.Stat.Charge`, -drain). Add it up and write it in steps, such as once a second, rather than every frame: every change to an item is a change each widget showing it hears about.
3. When the charge reaches 0, turn the light off. Read it with **Get Tag Value**.
4. To swap the battery: Inventory Component › **Remove Items** (Query: Definitions `DA_Battery`, Count 1). If it returns 1, **Set Tag Value** (flashlight, `Item.Stat.Charge`, 100).

In a slot of its own, as many survival games keep the light: one at a time, never in the grid, switched with its own key.

1. Make a Slots layout with **Equipment** ticked and one slot, such as `Equipment.Slot.LightSource`, and add it to the Inventory Component's Containers with its own tag and **New Items** Take, so the first light the player picks up goes straight in, and is equipped ([8.1](#81-inventory-component)).
2. Give the grid's layout a Filter that leaves out lights, such as a Tag Query without `Item.Type.Light`, so they never land in the grid. With the slot full, another light has nowhere to go: offer a swap with **Can Equip Item**, and **Equip Item** puts the old light where the new one was, such as in the pickup.
3. Give the light's equip rules that slot, an **Actor** piece in its cosmetics for the light itself ([10.4](#104-equipment-actors-and-mutable)), and an ability with the light key's **Input Tag** ([10.5](#105-abilities-that-need-their-item)). The ability finds the actor with **Get Spawned Pieces** and switches it.
4. Have the actor keep whether it's on as a tag value of its item, such as `Item.State.LightOn` at 1, so it comes back as it was when it's equipped again, and drain the charge while it's on, as above.
5. Show it with an Inventory Equipped Item Widget whose Slots is the light's slot and whose Active Tag is the on state ([18.7](#187-equipped-item-widgets)).

### 5.2 A backpack

1. `CL_Backpack`: Grid 4 × 4.
2. `DA_Backpack`: Containers `Container.Backpack` + `CL_Backpack`; Equip Rules with Slots `Equipment.Slot.Back`.
3. Add a `Equipment.Slot.Back` slot to the equipment layout.
4. Worn or carried, its grid joins the owner's storage after the root containers. Show it with a second grid ([19.2](#192-chests-backpacks-and-other-containers)).

### 5.3 A key that opens a door

On interact: player's Inventory Component › **Count Items** (Query: Definitions `DA_Key_Basement`). If it's above 0, open. To use the key up, **Remove Items** with the same query and Count 1. For a family of keys, tag them `Item.Type.Key.Basement` and query by tag instead.

### 5.4 A pickup

1. An actor Blueprint with a Static Mesh component, an Inventory Component (Containers `Container.Pickup` + a List layout) and your interaction component.
2. Set Starting Items on each placed instance.
3. On interact: for each container in **Get Containers**, and each item in Inventory Subsystem › **Get Container Items**, call the player's **Take Item** (Item, Count 0, Allow Partial on). What doesn't fit stays. Capacity upgrades, such as pouches, are used up as they're taken. To grey out the prompt while nothing fits, ask **Can Take Item** first.
4. When **Count Items** with an empty query is 0, destroy the pickup.
5. To show the item: set the mesh from the first item's Cosmetics › **World Mesh**. Do it in the construction script for placed pickups, so the level saves the mesh.

### 5.5 A chest

1. An actor with an Inventory Component (Containers `Container.Chest` + a Grid layout), plus Starting Loot for random contents.
2. On interact, open a screen with two grids: one with Container Tag `Container.Inventory` for the player, and one for the chest.
3. Call **Set Container** on the chest grid with the chest's **Get Container** (`Container.Chest`). The player drags items between them.
4. Call the screen's **Set Transfer Container** with the same container, each time the screen opens, as closing it clears it. Without this step, Transfer, Take All, Shift and a click, and the item menu's Transfer do nothing ([19.2](#192-chests-backpacks-and-other-containers)).

### 5.6 A two-handed weapon

Equip Rules: Slots `Equipment.Slot.Hand.Main`, Blocked Slots `Equipment.Slot.Hand.Off`. Equipping fails while the off hand holds something, and nothing can enter the off hand while it's equipped.

### 5.7 Weapon attachments

1. `CL_RifleAttachments`: Slots with **Equipment** ticked; slots `Attachment.Optic` and `Attachment.Muzzle`.
2. `DA_Rifle`: Containers `Container.Attachments` + `CL_RifleAttachments`.
3. `DA_RedDot`: Equip Rules with Slots `Attachment.Optic`. Cosmetics: a Static Mesh piece with Attach Socket set to the rifle mesh's optic socket.
4. While the rifle is equipped, the red dot is applied too, and its piece attaches to the rifle's first piece.
5. To change the rifle's own numbers or tags, fill in the attachment's **Attachment Value Modifiers**, such as a scope's zoom, and **Attachment Granted Tags**, such as `Item.Trait.Silenced` for a suppressor ([7.1](#71-item-definition)).

### 5.8 Random durability on loot

In the loot entry, add Tag Values: `Item.Stat.Durability`, Min 20, Max 60, Whole Number on. Each drop gets its own value, and stacks only merge with equal durability.

### 5.9 A consumable

Add **Inventory Item Use** to the item definition's **Fragments**. The **Use** item action ([16.2](#162-the-built-in-actions)), a shortcut, or Inventory Component › **Use Item** then uses it: it applies Effect to the user, sends Event Tag, and uses up Count Used of the stack.

| Field | Default | Description |
| --- | --- | --- |
| Effect | None | Applied to the user as it's used, such as healing. Needs an ability system on the user. |
| Effect Level | 1 | The level Effect is applied at. |
| Event Tag | empty | Sent to the user as a gameplay event, with the item's definition as its Optional Object, so an ability can do the rest, such as play an animation. |
| Count Used | 1 | How many of the stack one use takes. 0 keeps the item, such as a map. |
| User Requirements | empty | Tags the user's ability system must have, or must not have, for the item to be usable, or a tag query, such as not while poisoned. |
| Unmet Requirements Reason | empty | What Use says while User Requirements stop the item, such as "Already full" or "Not while poisoned". Empty gives no reason. |

**The item's numbers reach its effect.** Every tag value the item has, its definition's and its own, goes to Effect as a **Set By Caller** magnitude under its own tag, at its effective value, socket and attachment bonuses included. So one effect can serve many items: give a small potion `Item.Stat.Potency = 25` and a large one `Item.Stat.Potency = 50`, and give the effect one modifier whose magnitude is Set By Caller with the data tag `Item.Stat.Potency`. Each potion then applies its own number, and a food can do the same with its own value. An effect that reads none of these values works as it did.

**Why an item can't be used.** While User Requirements stop an item, **Can Use Item** is false and **Get Use Blocked Reason** gives its Unmet Requirements Reason. The two share one check, so they never disagree. Get Use Blocked Reason is empty in every other case, such as an item the component doesn't hold or a stack too small. The Use action shows the reason only when its entry's **When Unavailable** is **Show Disabled**; with Hide, Use isn't listed while the item can't be used. Data validation warns about a reason without User Requirements, as it could never show.

### 5.10 Storage that grows during play

The player starts with a small inventory, and each pouch they find adds two cells. The grid always shows whole rows: when the new cells start a new row, the row appears with the cells still to come disabled. Full is full: what doesn't fit is turned away.

**What the player sees**

1. A new game: the inventory is a 4 × 2 grid.
2. They find a pouch on a shelf and take it. It never goes into the inventory: a message says they can carry more, and a third row appears, its first two cells usable and the last two disabled.
3. The next pouch fills in that row, and the one after starts a fourth. Once the inventory is at its biggest, a pickup with another pouch says there's no room for it.

**What the designer makes**

1. **Tags**: `Container.Inventory` for the inventory.
2. **The layout**, `CL_Inventory`: Type Grid, Grid Size `4 × 2`, the inventory the player starts with; **Grid Growth** With Upgrades; **Max Rows** `5`, the most it can grow to, room for six pouches. Max Rows `0` lets it grow as long as there are pouches.
3. **The character**: on its Inventory Component, add the container `Container.Inventory` + `CL_Inventory`. That's all it needs.
4. **The pouch**: an item definition `DA_Pouch`. Under **Fragments**, add **Inventory Capacity Upgrade**: Container Tag `Container.Inventory`, Kind Room, Amount `2` (or 1, or 3), Apply When Taken on.
5. **The pickup**: any pickup that takes its items with the player's **Take Item**, **Take All** or **Add Item** ([5.4](#54-a-pickup)), holding `DA_Pouch`.
6. **The screen**: an Inventory Grid Widget for `Container.Inventory`. Its cell's button style gives empty cells their normal look, such as a cross, and cells not added yet their disabled look, such as a plain dark tile ([19.3](#193-locked-cells-and-player-access)). Leave room below the grid for the rows it will gain.
7. **The message**: bind the character's Inventory Component **On Capacity Upgraded** and show the upgrade's Display Name.

To start with a pouch already used, add `DA_Pouch` to the Inventory Component's **Starting Items**: it's applied as play begins, so the player starts with 10 cells. From a Blueprint, **Add Item By Definition** (`DA_Pouch`, 1) on the Inventory Component does the same at any time. For storage the player upgrades by hand, such as a backpack they carry until they find a workbench, untick **Apply When Taken** and offer the **Apply Capacity Upgrade** item action. For a reward that isn't an item, call the Inventory Component's **Add Container Capacity** (`Container.Inventory`, 2). To start a harder difficulty with less room and the same layout, tick the container's **Starting Capacity** and set it to `6`: the second row then shows its last two cells disabled.

### 5.11 Key items the player can't move

1. `CL_KeyItems`: Type List, Capacity 0 (no limit), Filter Tag Query `Item.Type.KeyItem`, **Player Access** Read Only.
2. The inventory's layout gets the opposite filter, so key items never land there: Tag Query None of `Item.Type.KeyItem`.
3. Add both containers to the character's Inventory Component. Picked-up key items go to the key items list by themselves, as it's the only container that accepts them.
4. Show the list with an Inventory List Widget. The player can look at key items and open their item menus, but can't pick them up, move them, or put anything in the list. Your code still adds and removes them, such as when a key is used up.
5. To keep item actions such as Discard away from key items, leave them out with each action's **Item Filter**. So that nothing can drop them, add their tag to the Inventory Component's **Undroppable Tags** ([8.1](#81-inventory-component)).

### 5.12 Storage that never fills up

Every pickup is taken: the grid adds rows as items need them, and loses them again as it empties.

1. **The layout**: Type Grid, Grid Size such as `10 × 4`, the least it shows; **Grid Growth** To Fit Items; **Max Rows** `0` for no limit.
2. **The screen**: an Inventory Grid Widget in a **Scroll Box**, as the grid can grow past the screen. It always draws a free row below the last for the player to put items in.
3. To keep it in check some other way, such as by weight, add a carry limit ([5.13](#513-a-weight-limit)).

### 5.13 A weight limit

1. **Tags**: a tag value for weight, such as `Item.Stat.Weight`, and give each item definition its weight under **Tag Values**.
2. **The character**: on its Inventory Component, set **Carry Limit**, **Carried Value Tag** `Item.Stat.Weight`, and **Max Carried**, such as `120`.
   - **Refuse** turns away what would go past it. Pickups with stacks take as many as can be carried.
   - **Allow Over** takes everything, and fires **On Over Carry Limit Changed**: slow the character down while it's over.
3. **The screen**: show **Get Carried** and **Get Max Carried**, such as `86 / 120`, refreshed on **On Inventory Changed**.
4. **Strength**: call **Set Max Carried** when it changes, such as from an attribute or a perk.

### 5.14 Ammo that stacks higher

An ammo case lets the player carry more ammo in each cell, instead of adding cells.

1. **The ammo**: its Stack Rules set how many stack to begin with, such as 30.
2. **The upgrade**: an item definition `DA_AmmoCase`. Under **Fragments**, add **Inventory Capacity Upgrade**: Container Tag `Container.Inventory`, Kind Stack Size, Amount `10`, Stack Items a Tag Query of `Item.Type.Ammo`.
3. Picked up, it's used at once: ammo now stacks to 40 in the inventory. Each further case adds 10 more. A Stack Count stat with Show Max on shows the new limit ([17.2](#172-stats)).
4. Ammo moved to a chest keeps its stack whole there, but chests stack it no higher than its Stack Rules unless they have a bonus of their own.

### 5.15 Choosing a setup for your game

| Your game is like | Containers | Layout settings | Also |
| --- | --- | --- | --- |
| Minecraft, Terraria | A storage grid and a hotbar | Grid, Grid Growth None; the hotbar a Slots layout, or an Inventory Shortcut Component pointing into the grid | Stack Rules per item |
| Diablo II, Escape from Tarkov | A grid, with items of different sizes; backpacks that are items | Grid, Grid Growth None; backpack items carry their own grid ([5.2](#52-a-backpack)) | Rotation, sockets |
| Requiem, the Resident Evil games | An inventory grid, key items list, item box | Inventory: Grid Growth With Upgrades, Max Rows as far as pouches go; key items: List, Player Access Read Only ([5.11](#511-key-items-the-player-cant-move)) | Pouches ([5.10](#510-storage-that-grows-during-play)); Combine as a recipe menu ([19.5](#195-recipe-menus-what-an-item-makes)); Map, Items and Crafting pages ([19.1](#191-pages-tabs-on-an-inventory-screen)) |
| Resident Evil 4 | An attaché case bought bigger | Grid per case size | Set Container Layout swaps the case |
| Resident Evil 7 | An inventory grid where the items in the way move aside for the one moved | Inventory: Grid Growth With Upgrades | The screen's Interaction Style: Put On Another Item Make Room, Make Room Anywhere In Grid on, Snap Held Item on; the grid's Glide Speed about 50; an On Moved Aside fade on the item widget; a short tick in Sounds › Move Held, with a Sound Concurrency of Max Count 1 and Stop Oldest if it's any longer ([15.5](#155-a-setup-like-resident-evil-7s)) |
| Stardew Valley | A grid that gains whole rows | Grid Growth With Upgrades | Upgrades whose Amount is the number of columns |
| Baldur's Gate 3, Divinity: Original Sin 2 | One grid that never fills | Grid Growth To Fit Items, Max Rows 0 ([5.12](#512-storage-that-never-fills-up)) | Carry Limit Allow Over ([5.13](#513-a-weight-limit)) |
| Skyrim, Fallout | One list sorted by category | List, Capacity 0 | Carry Limit Allow Over; list widgets with filters and sorting |
| Zelda: Breath of the Wild | Lists or slots per category, each earned bigger | One List per category with a Capacity, or Slots with Usable Slots | Room upgrades per container tag |
| The Last of Us | Ammo with a carried maximum | Stack Rules on the ammo | Stack Size upgrades ([5.14](#514-ammo-that-stacks-higher)) |
| Diablo III, Path of Exile stashes | Tabs | One container per tab, each its own tag | A tab bar showing one grid at a time ([4.6](#46-the-screen)) |

---

## 6. Core concepts

### 6.1 Items are records

Items are rows in one registry per world, owned by the **Inventory Subsystem**. You refer to them with handles. A handle remembers the slot and the slot's generation, so it can never reach an item that later reused the slot.

![A table of item records with valid, stale and unset handles pointing at it](Docs/Images/records.png)

- A handle stays valid while its item exists, wherever the item moves: other containers, other actors, inside other items.
- `IsSet()` only says the handle was ever set. To know whether the item still exists, ask **Is Valid Item** on the subsystem.
- Containers work the same way with `FInventoryContainerHandle`.

### 6.2 Containers

![The three container types: a grid with items of different sizes, tagged slots and an ordered list](Docs/Images/container-types.png)

| Type | Placement | Behaviour |
| --- | --- | --- |
| Grid | `Cell` (top-left) and `Rotated` | Items take `Size` cells and may turn. See [9](#9-grids-placement-rotation-and-sockets). |
| Slots | `Index` | One item per slot. Each slot has a tag, a display name and its own filter. |
| List | `Index` (insert position) | Ordered. Item size is ignored. `Capacity` limits the count; 0 means unlimited. |

Containers are created at runtime from a **Container Layout**: by an Inventory Component on begin play, or with every item that carries containers.

### 6.3 Containers inside items

![A tree from a character to its containers, the items in them and the containers those items carry](Docs/Images/nesting.png)

- Containers listed under an item definition's **Containers** are created with each item and destroyed with it. They move with the item, contents included.
- An item can't be put inside itself, directly or through other items (error `Would Contain Itself`).
- Items that carry containers never stack.
- Containers inside **equipped** items count as storage. A worn backpack holds new items; a backpack in the inventory grid also does, but after the grid.

### 6.4 Tags, tag values and item level

| | Definition | Item |
| --- | --- | --- |
| Tags | **Tags** on the definition | The definition's tags plus tags added to the item at runtime |
| Tag values | **Tag Values** on the definition: the defaults | Values set on the item. An item only stores a value once it differs from the default |

- **Defaults stay live.** Changing a definition's default changes every existing item that hasn't set its own value.
- **Stacking.** Two stacks merge only if they have the same definition and identical item state: tags, tag values and instance fragments. A battery at 50% charge doesn't merge with a full one.
- **Item level** is the tag value `Inventory.Item.Level`. Items without it are level 1. Equipment grants scale with it ([10.2](#102-what-equipping-does)).
- **Effective values** add socket bonuses ([9.2](#92-sockets)). Plain values and tags ignore sockets.

### 6.5 Item queries

`FInventoryItemQuery` describes which items match. It is used by container and slot filters, recipe ingredients, socket targets, and searches such as Find, Count and Remove Items.

| Field | Meaning | Empty means |
| --- | --- | --- |
| Definitions | The item must be one of these definitions. | any definition |
| Tag Query | Tested against the item's tags, its definition's included. | any tags |
| Value Conditions | Each condition compares a tag value: Equal, Not Equal, Less, Less Or Equal, Greater, Greater Or Equal. All must pass. | no conditions |

An empty query matches every item. Examples:

| Want | Query |
| --- | --- |
| Only ammo in a pouch | Tag Query: Any Tags Match `Item.Type.Ammo` |
| Weapons with durability left | Tag Query `Item.Type.Weapon`; Value Condition `Item.Stat.Durability` Greater `0` |
| A specific key | Definitions: `DA_Key_Basement` |

### 6.6 Transactions and errors

![Operations change records inside a transaction: a failure rolls everything back, success commits and notifies listeners once](Docs/Images/transactions.png)

Every operation is all or nothing. Listeners hear about committed changes once, with the full set of changed items and containers.

| Operation | What it does |
| --- | --- |
| Add | Creates items from an item spec. Tops up matching stacks first unless a placement is given. |
| Remove | Removes a count from a stack, or the whole stack. |
| Move | Moves a stack, or part of one, to a container. Joins a stack if dropped on one. |
| Move Making Room | Moves a stack, or part of one, onto a grid spot, and the items in the way move aside: into the space it leaves, keeping their places beside one another, or if asked, to the nearest free spot in the grid ([9.1](#91-placement-and-rotation)). Joins a stack there first, as Move does. |
| Swap | Trades two items' places. Whole stacks only. |
| Split | Splits part of a stack into a new stack. |
| Merge | Moves count from one stack into another of the same kind. |
| Rotate | Turns a grid item a quarter, in place. |
| Sort | Orders a grid's or list's items, merging partial stacks first, as below. A grid puts each item on the first spot that fits; one too full to fit everything again stays as it was. |
| Equip / Unequip | Moves an item into or out of an equipment slot. |
| Batch | Runs several operations; if one fails, all are undone. An operation finds a free spot by itself; with its **Auto Place** off, it uses its **Placement**. |

**Sorting.** The Inventory Subsystem's **Sort Container** sorts biggest first in a grid, then by name. **Sort Container By**, and an inventory screen's Sort, with its **Sort Settings** under **Inventory Screen › Sorting**, take these settings:

| Sort setting | What it does |
| --- | --- |
| Keys | Compared in order: two items go by the first key they differ by, and keep their order if none. **Size**, biggest first, by how many cells each takes, which lists ignore; **Name** and **Category**, A to Z; **Tag Order**; **Tag Value**, highest first; **Count**, biggest stack first. |
| Tag Order | For the Tag Order key: item tags in the order their items go, such as weapons, then ammo, then healing. |
| Value Tag | For the Tag Value key: the tag value items are ordered by, such as a price or a weight. |
| Reverse | Flips every key's order at once, such as smallest first, then Z to A. |
| Merge Stacks | Partial stacks of the same kind are merged first, so fewer spots are taken. On by default. |

Items without a key's tag or value, those with none of Tag Order's tags and those without the Value Tag value, come last for that key, Reverse or not. Compiling an inventory screen notes a Tag Value key without a Value Tag, and a Tag Order key while Tag Order has no tags, as such a key orders nothing.

Calls that can fail return or output an `EInventoryError`:

| Error | Meaning |
| --- | --- |
| None | Success. |
| Invalid Item / Invalid Container | The handle is stale or was never set. |
| Invalid Definition | No definition, or no recipe. |
| Invalid Count | The count is negative or more than the stack holds. |
| Invalid Tag / Invalid Fragment | Missing tag or fragment type. |
| Out Of Bounds | Outside the grid, on a locked cell or slot, or no such slot. Making room, a locked cell is Out Of Bounds even with an item in the way. |
| Occupied | The spot is taken. Making room: nothing can move aside, such as for part of a stack, or an item from another container, without Anywhere In Grid. |
| Rejected | A container or slot filter refused the item. |
| Not Equippable | The equip rules don't allow the slot, another item blocks it, or the owner fails the requirements. |
| Cannot Rotate | The item can't turn, or turning doesn't fit. |
| Cannot Stack | Different kind or state, not stackable, or the stack is full. |
| Would Contain Itself | The target container is inside the item being moved. |
| No Space | Nothing fits anywhere. Making room: an item in the way has nowhere to go. |
| Missing Ingredients | Not enough ingredients for the recipe. |
| Requirements Not Met | The recipe's requirements or Is Available refused. |
| At Max Capacity | The container can't grow any more: every cell or slot it can have is unlocked, or it has no limit to raise. |
| Over Carry Limit | Taking it would carry more than the Inventory Component's carry limit allows ([6.9](#69-carry-limit)). |

### 6.7 Capacity: storage that grows

A container's **capacity** is how much it can hold now. Whatever is past it is locked: nothing can go there, and inventory widgets draw it disabled.

| Type | Capacity is | It grows |
| --- | --- | --- |
| Grid | How many cells are usable, counted row by row from the top left | As its layout's **Grid Growth** says, below |
| Slots | How many slots are unlocked, from the first | Up to every slot the layout has |
| List | The most items it holds | Without end. A list without a limit has nothing to unlock |

**Grids.** A grid layout's **Grid Size** is the grid the player starts with. **Grid Growth** decides what happens next, and **Max Rows** is how far it can grow, 0 for no limit:

| Grid Growth | When the grid is full | How it grows | Such as |
| --- | --- | --- | --- |
| None | New items are turned away | It doesn't | Minecraft, Diablo II, a backpack of fixed size |
| With Upgrades | New items are turned away | Capacity upgrades, or Add Container Capacity, add cells after the last one. When added cells start a new row, the whole row is shown, with the cells not added yet disabled | Requiem and the Resident Evil games, Stardew Valley, a stash bought bigger |
| To Fit Items | New items are always taken | It adds rows as items need them, and loses empty rows at the bottom again, down to Grid Size | Baldur's Gate 3, Divinity: Original Sin 2 |

A 4 × 2 grid growing **With Upgrades** up to Max Rows 5, given pouches that add two cells each:

| Pouches | Capacity | The grid shows |
| --- | --- | --- |
| 0 | 8 | 4 × 2, every cell usable |
| 1 | 10 | 4 × 3: the third row's first two cells usable, its last two disabled |
| 2 | 12 | 4 × 3, every cell usable |
| 6 | 20 | 4 × 5, every cell usable. It can't grow any more: another pouch is turned away with **At Max Capacity** |

A grid growing **To Fit Items** shows the rows its items reach, never fewer than Grid Size, and a free row below them for the player to put items in. Move the last item up to the top, and the grid shrinks back. It never runs out of room before Max Rows, so capacity upgrades find nothing to add; to cap it by cells instead, and let upgrades raise the cap, give it a Starting Capacity where it's used.

Where a container's capacity comes from, the first that applies:

1. **At runtime**: capacity upgrade items ([7.11](#711-inventory-capacity-upgrade)), **Add Container Capacity** and **Set Container Capacity** on the Inventory Component, by container tag, and **Add Capacity** and **Set Capacity** on the Inventory Subsystem, by container handle. This is stored on the container, and saved with it.
2. **Where the layout is used**: the optional **Starting Capacity** of an Inventory Component's container ([8.1](#81-inventory-component)), or of an item definition's container ([7.1](#71-item-definition)), such as a harder difficulty starting the same 4 × 2 inventory with 6 usable cells.
3. **On the layout** ([7.5](#75-container-layout)): every cell of Grid Size, or for a grid growing To Fit Items as much as Max Rows allows; **Usable Slots**, or else every slot; **Capacity** for a list.

One layout serves every stage of an upgrade path, every difficulty and every character. Make another layout only for another shape. **Set Container Layout** swaps the shape itself, such as the Resident Evil 4 attaché case bought bigger; the container then follows the new layout's capacity.

Capacity never takes items away: locking a cell or slot an item sits on, or shrinking a list below what it holds, fails and changes nothing. Growing stops at the most the layout allows, and adding capacity fails with **At Max Capacity** once there's nothing left to unlock, so an upgrade can tell it isn't needed.

**Bigger stacks.** A container can also let items stack higher than their definitions say, such as ammo that stacks to 40 instead of 30 once the player finds an ammo case. That's a **stack bonus**: a capacity upgrade of the kind Stack Size adds one ([7.11](#711-inventory-capacity-upgrade)), and so do **Add Container Stack Bonus** on the Inventory Component and **Add Stack Bonus** on the Inventory Subsystem. Bonuses stay with the container and add up. A stack bigger than a container allows, such as one moved from the inventory into a chest, stays whole there but takes no more.

### 6.8 Player access

A layout's **Player Access** says what the player may do to its containers' items through the inventory UI. Code is never limited by it: pickups, crafting and quest scripts still add, move and remove items freely.

| Player Access | The player can | Such as |
| --- | --- | --- |
| Full | Take items out, put items in and move them around | A player's inventory, backpacks, chests |
| Take Only | Take items out and move them around inside, but not put anything in | A corpse's loot, a shop's stock |
| Put Only | Put items in, but not take them back out or move them | A donation box, a quest turn-in, an offering |
| Read Only | Look at the items and open their item menus, and nothing else | Key items that come and go by themselves |

Item menus work on items the player can't move, so a key item can still be examined, used or combined. For rules about single items rather than whole containers, such as an item that can't be discarded, use the item actions' **Item Filter** ([16.1](#161-actions)).

### 6.9 Carry limit

An Inventory Component can limit the total of a tag value across everything it holds, such as weight. It's off unless you turn it on, in the component's **Carry Limit** settings ([8.1](#81-inventory-component)):

| Carry Limit | What happens past Max Carried | Such as |
| --- | --- | --- |
| None | Nothing: only the room in its containers limits it | Most games with grids |
| Refuse | Items that would take the total past **Max Carried** are turned away, with **Over Carry Limit** | Survival games with a hard limit |
| Allow Over | Items are always taken; the component is over its limit, and fires **On Over Carry Limit Changed**, for the game to slow the owner down | Skyrim, Fallout, Baldur's Gate 3 |

- **Carried Value Tag** is the tag value that adds up, such as `Item.Stat.Weight`. Each item counts its value times its count, and an item counts everything inside it, so a full backpack weighs what's in it. Equipped items count too.
- With **Refuse**, every way in keeps to it: pickups, chests, dragging in the inventory UI, and code using the Inventory Subsystem. A partial pickup, such as Take Item with Allow Partial, takes as much of a stack as can be carried and leaves the rest.
- **Get Carried**, **Get Max Carried**, **Get Carry Room** and **Is Over Carry Limit** tell the game where it stands, such as for a weight bar. **Set Max Carried** changes the limit at runtime, such as for a strength bonus. Lowering it never drops anything.

### 6.10 Inventory Component or Inventory Subsystem?

Both change the same inventory. They're meant for different jobs:

| Use | For | Works by | Such as |
| --- | --- | --- | --- |
| **Inventory Component** | Gameplay: an actor's inventory | Container tags, and items it should take | Give an item, take a pickup's item, take everything from a chest, use an upgrade, add capacity, craft, read the carry limit |
| **Inventory Subsystem** | Anything else, on any container or item | Handles | Put an item on an exact cell, look into a chest's container, read or change an item's tag values, sort, equip into a given slot, run a batch |

Start with the Inventory Component. It applies the actor's rules: capacity upgrades are used as they're taken instead of being stored, new items go to its storage containers in order, and its events fire. The Inventory Subsystem does exactly what it's asked to the container it's given: its Add Item on the inventory's container stores a pouch rather than using it.

Handles are for items and containers that already exist. You get them from the Inventory Component's Get Container, Find Items or Add Item, from widgets and item menus, and from events. To create an item you don't need one: **Add Item** takes an item spec, a definition and a count, and **Add Item By Definition** takes just those two.

### 6.11 The inventory process, end to end

What happens to an item from the moment it exists until it's gone, and which part of the plugin handles each step.

**1. Setting up (data, before play)**

- An **Item Definition** describes a kind of item: size, stack rules, tags and tag values, equip rules, fragments such as a capacity upgrade, and cosmetics ([7.1](#71-item-definition)).
- A **Container Layout** describes a container: grid, slots or list, how it grows, its filter and its Player Access ([7.5](#75-container-layout)).
- An **Inventory Component** on an actor lists its containers, each a tag and a layout, plus starting items, equipment and loot, and an optional carry limit ([8.1](#81-inventory-component)).

**2. Begin play**

The Inventory Component creates its containers in the world's registry, places its starting equipment, adds its starting items (capacity upgrades among them are applied, not stored), and rolls its starting loot.

**3. Coming in**

An item enters an inventory in one of these ways, each ending in the same registry checks:

| Way in | Call | Notes |
| --- | --- | --- |
| A new item | Inventory Component › Add Item, Add Item By Definition, Add Loot | Creates the item in storage, topping up stacks first |
| From somewhere else | Inventory Component › Take Item, Take All, Transfer Item | Moves an existing item, such as a pickup's or a chest's |
| By the player | The inventory UI: dragging, Shift Click Transfers, Take All | Goes through the Inventory UI Subsystem ([16.5](#165-inventory-ui-subsystem)) |
| Crafting | Inventory Component › Craft, Craft From Items | Uses up ingredients, then adds the results, all or nothing |
| Exactly placed | Inventory Subsystem › Add Item At, Move Item To, Move Item Making Room | For code that chooses the cell or slot; Move Item Making Room moves the items in the way aside ([9.1](#91-placement-and-rotation)) |

Every way in passes the same checks, in this order: the container's **Filter**; the **entry check**, which applies equip requirements and the owner's **carry limit**; then room: free cells or a free slot within the container's **capacity**, or a stack with space below its **stack limit**. The inventory UI also follows **Player Access**. A capacity upgrade taken by an Inventory Component with its container is applied instead of stored.

**4. While it's held**

- Its state lives on its record: count, tags, tag values such as durability, and fragments ([6.4](#64-tags-tag-values-and-item-level)). Change it with the Inventory Subsystem's Set Tag Value, Add Item Tag and the fragment functions.
- Equipping is a move into an equipment slot; the Equipment Component then grants abilities, effects and visuals ([10](#10-equipment)).
- Neighbouring items' sockets and attached items change its effective values ([9.2](#92-sockets)).
- Every change runs in a transaction and is reported once committed ([6.6](#66-transactions-and-errors), [23.6](#236-events-what-fires-when)).

**5. Going out**

| Way out | Call |
| --- | --- |
| Used up | Inventory Component › Remove Items (by query); Inventory Subsystem › Remove Item (one stack) |
| Handed over | Inventory Component › Transfer Item; the other component's Take Item |
| Dropped by the player | Inventory Component › Drop Item ([8.1](#81-inventory-component)), such as from the item menu's **Drop** action, or from On Dropped Outside, for a mouse drag let go outside the inventory |
| Consumed by crafting | Craft, Craft From Items |
| With its owner | End play destroys a component's containers and everything in them; move items first if they should stay |

---

## 7. Data assets

Create each of these asset types with **Add > Inventory** in the Content Browser, or right-click an empty area of a folder. Only an item menu's **Inventory Item Action Set** isn't there ([16.1](#161-actions)).

![Anatomy of an item: the definition, the shared rule assets it hard-references, and the cosmetics whose visuals are soft references](Docs/Images/item-anatomy.png)

### 7.1 Item Definition

What a kind of item is. Every item record points at one.

| Category | Field | Default | Description |
| --- | --- | --- | --- |
| Display | Display Name | empty | Shown by widgets and pickups. |
| Display | Category | empty | What kind of item it is, in a word or two, such as Weapon. Details panels show it in `CategoryText`, and grids and lists can sort by it. |
| Display | Description | empty | Multi-line text for details panels. |
| Display | Cosmetics | None | The Item Cosmetics asset holding the visuals. |
| Shape | Size | 1 × 1 | Cells taken in grids: X wide, Y tall. Ignored by slots and lists. |
| Shape | Can Rotate | on | Whether the item may turn a quarter in grids. |
| Rules | Stack Rules | None | None: the item never stacks. |
| Rules | Equip Rules | None | None: the item can't be equipped. |
| Tags | Tags | empty | What kind of item this is. Matched by queries and filters. |
| Tags | Tag Values | empty | Starting numbers, such as `Item.Stat.Charge = 100`. |
| Containers | Containers | empty | Tag + Layout pairs, each with an optional **Starting Capacity** ([6.7](#67-capacity-storage-that-grows)). Every item of this kind carries these containers. |
| Sockets | Footprint | | Editor preview of cells and sockets ([20.4](#204-item-definition-details)). |
| Sockets | Sockets | empty | Boosts for neighbouring items ([9.2](#92-sockets)). |
| Attachment | Attachment Value Modifiers | empty | For an item that's attached to another ([5.7](#57-weapon-attachments)): tag + value, added to the other item's effective tag values, such as a scope's zoom. |
| Attachment | Attachment Granted Tags | empty | Added to the other item's effective tags, such as `Item.Trait.Silenced` for a suppressor. |
| Fragments | Fragments | empty | Structs shared by all items of this kind, such as a use sound, or the plugin's **Inventory Capacity Upgrade** ([7.11](#711-inventory-capacity-upgrade)). |
| Fragments | Instance Fragments | empty | Structs copied onto each new item as its own state, such as a magazine. |

- **Asset Manager ID:** `InventoryItem:<asset name>`, so item definition names must be unique across the project.
- **Stack size:** taken from the Stack Rules. It is always 1 without Stack Rules, or when the item carries containers.
- **Validation** checks the size, container layouts, duplicate container tags, empty sockets, fragments, capacity upgrades without a container, an item use's Unmet Requirements Reason without User Requirements ([5.9](#59-a-consumable)), and Asset Manager registration. The editor also checks for items sharing a name, and for missing or wrongly shaped icons ([20.9](#209-data-validation)).

### 7.2 Item Cosmetics

Everything visual about an item, all soft references. It is separate from the definition so that loading definitions never loads meshes or textures, and so artists and designers can edit different assets. Several definitions can share one.

| Category | Field | Description |
| --- | --- | --- |
| Display | Icon | Texture for widgets and Content Browser thumbnails. |
| Display | World Mesh | Static mesh for the item lying in the world. |
| Equipment | Pieces | What appears on the owner while the item is equipped. See below. |
| Equipment | Anim Layers | Anim layer classes linked while equipped. |
| Assets | Assets | Any other assets keyed by tag: sounds, effects, materials. Your code loads them. |

**Pieces.** Add one or more. Choose the type from the dropdown.

| Piece | Own fields | Spawns |
| --- | --- | --- |
| Actor | Actor Class | An actor attached to the owner. If it implements **Inventory Equipment Actor Interface**, it gets **On Equipped** (Equipment, Item, Slot) right after spawning. |
| Static Mesh | Mesh | A static mesh component. |
| Skeletal Mesh | Mesh, Follow Parent Pose, Anim Class | A skeletal mesh component. **Follow Parent Pose** copies the pose of the mesh it attaches to, for clothing and armour. Otherwise **Anim Class** animates it. |

Fields on every piece:

| Field | Description |
| --- | --- |
| Attach Component | A component tag or name on the owner. None attaches to the character mesh, or the root. Pieces of attachments attach to their parent item's first piece instead. |
| Attach Socket | Socket or bone name on that component. |
| Relative Transform | Offset from the socket. |
| First Person Primitive Type | For first-person rendering: **First Person** for the first-person view, **World Space Representation** for the world body. |

**Anim Layers.** Each element has a **Target Mesh** (component tag or name; None uses the character mesh) and a **Layer Class**. When several equipped items link the same layer interface, the last one equipped wins. When an item is unequipped, the remaining items' layers are linked again.

### 7.3 Stack Rules

How items of a kind stack. Share one asset between items, such as one for all ammo.

| Field | Default | Description |
| --- | --- | --- |
| Max Stack Size | 10 | Most items in one stack. |
| Can Split | on | Whether a stack may be divided. Off: stacks always move whole. |

### 7.4 Equip Rules

Where an item can be equipped and what it grants. Share one asset between items, such as one for all pistols.

| Category | Field | Description |
| --- | --- | --- |
| Slots | Slots | Slot tags the item fits. A slot matches if its tag is one of these or a child of one. |
| Slots | Blocked Slots | Slots in the same container that must stay empty while equipped, such as the off hand for a two-handed weapon. |
| Requirements | Owner Requirements | Tags the owner's Ability System Component must have (Require Tags) or must not have (Ignore Tags), or a tag query. |
| Requirements | Attribute Requirements | Each an **Attribute** of the owner's ability system, such as a level or strength, and the **Min Value** it has to have. An owner without an ability system always passes, here and above. |
| Granted | Abilities | Ability class, **Level** (default 1), **Scale With Item Level** (default on) and an optional **Input Tag**, added to the granted ability's dynamic source tags so a key can activate it ([10.5](#105-abilities-that-need-their-item)). |
| Granted | Effects | Effect class, **Level** and **Scale With Item Level**. |
| Granted | Attribute Sets | Attribute set classes added while equipped. |
| Granted | Owner Tags | Loose tags added to the owner while equipped. |

**Level scaling.** With Scale With Item Level on, the granted level is `Level + ItemLevel - 1`:

| Level | Item level | Granted level |
| --- | --- | --- |
| 1 | 1 | 1 |
| 1 | 3 | 3 |
| 2 | 3 | 4 |
| 2 | 3, scaling off | 2 |

If the item's level changes while it's equipped, the grants are updated in place.

### 7.5 Container Layout

The shape and rules of a container. It is shared by every container built from it, on actors or inside items.

| Category | Field | Shown for | Description |
| --- | --- | --- | --- |
| Layout | Type | all | Grid, Slots or List. |
| Layout | Grid Size | Grid | Columns × rows: the grid each container starts with. Every cell of it is usable. Default 4 × 4. |
| Layout | Grid Growth | Grid | Whether the grid grows past Grid Size: **None**; **With Upgrades**, as capacity upgrades add cells, turning away what doesn't fit; or **To Fit Items**, adding rows whenever an item doesn't fit ([6.7](#67-capacity-storage-that-grows)). Default None. |
| Layout | Max Rows | Grid, with Grid Growth | The most rows the grid can grow to. 0 for no limit. |
| Layout | Slots | Slots | Each slot has a **Tag**, a **Display Name** and a **Filter**, which applies on top of the layout's. |
| Layout | Usable Slots | Slots | How many slots each container starts with unlocked, from the first. 0 unlocks them all. |
| Layout | Capacity | List | The most items each container starts able to hold; 0 means unlimited. |
| Layout | Equipment | Slots | The slots are equipment: only items whose equip rules allow the slot fit, and an Equipment Component applies them. |
| Rules | Filter | all | Query every item must match. Empty accepts anything. |
| Rules | Player Access | all | What the player may do to the items through the inventory UI: Full, Take Only, Put Only or Read Only ([6.8](#68-player-access)). Code is never limited by it. |
| Tags | Tags | all | Tags for your own logic. |
| Fragments | Fragments / Instance Fragments | all | Static data, and per-container state. |

Grid Size, Usable Slots and Capacity are where containers start. Grid Growth and Max Rows say how a grid grows, slots unlock up to the last one, and lists grow without end. Where a layout is used, a Starting Capacity can start a container elsewhere, and capacity can grow at runtime ([6.7](#67-capacity-storage-that-grows)).

### 7.6 Loot Table

Random item generation. See [11. Loot tables](#11-loot-tables) for how a roll works.

| Level | Field | Default | Description |
| --- | --- | --- | --- |
| Pool | Min Rolls / Max Rolls | 1 / 1 | How many times the pool rolls. |
| Pool | Condition | empty | Tag query against the context tags. Empty always passes. |
| Pool | Entries | | What a roll can pick. |
| Entry | Type | Item | **Item**, **Table** (roll another table) or **Nothing**. |
| Entry | Item / Table | | What to give or roll. |
| Entry | Min Count / Max Count | 1 / 1 | Item: how many. Table: how many times to roll it. |
| Entry | Weight | 1 | Chance relative to the pool's other entries. |
| Entry | Condition | empty | Tag query; entries that fail are skipped. |
| Entry | Tag Values | | Item only: Tag, Min, Max, Whole Number. Random starting values. |
| Drop Rates | Simulation Rolls / Simulation Context | 1000 | Editor-only live odds ([20.6](#206-loot-table-drop-rates)). |

### 7.7 Recipe

Turns ingredients into items. See [12. Crafting](#12-crafting).

| Field | Description |
| --- | --- |
| Display Name | Name for crafting menus. |
| Tags | Tags for your own logic, such as a category. |
| Requirements | Tag query against the context tags: the station's tags you pass, plus the crafter's. Empty always passes. |
| Ingredients | Each has a **Query**, a **Count** and **Consume**. Consume off makes it a tool that is required but kept. **Display Item** is what recipe menus show for it, such as one item standing for a tag query; without one they show the query's first definition, or the first held item that matches. |
| Outputs | Item specs added on every craft. |
| Random Outputs | A loot table rolled on every craft and added to the outputs. |
| Fragments | Anything else your game needs, such as craft time. |

To add custom rules, make a Blueprint child of the recipe class and override **Is Available**.

### 7.8 Recipe Book

A list of recipes, such as everything a workbench can make. **Get Recipes** returns its own recipes followed by any added by Game Features.

### 7.9 Item specs

An item spec says what to create. It is used by Starting Items, Starting Equipment, recipe outputs, Add Item and loot results.

| Field | Default | Description |
| --- | --- | --- |
| Definition | | The item definition. |
| Count | 1 | How many. |
| Tag Values | empty | Set on the new item, replacing the definition's defaults. |
| Tags | empty | Added to the item's tags. |
| Fragments | empty | Replace the definition's instance fragment of the same type, or add a new one. |

### 7.10 Suggested names

| Asset | Prefix | Example |
| --- | --- | --- |
| Item Definition | `DA_` | `DA_Flashlight` |
| Item Cosmetics | `DA_` + `_Cosmetics` | `DA_Flashlight_Cosmetics` |
| Stack Rules | `SR_` | `SR_Ammo` |
| Equip Rules | `ER_` | `ER_HandItem` |
| Container Layout | `CL_` | `CL_Inventory` |
| Loot Table | `LT_` | `LT_Drawer` |
| Recipe | `RCP_` | `RCP_Torch` |
| Recipe Book | `RB_` | `RB_Workbench` |
| Item icon | `T_` + `_Icon` | `T_Flashlight_Icon` |

The editor tools name the item definitions, cosmetics and icons they create this way. Change the prefixes in the settings ([20.8](#208-settings)).

### 7.11 Inventory Capacity Upgrade

A fragment the plugin provides. Add it to an item definition's **Fragments** to make the item let one of its user's containers hold more: a pouch that adds two cells, a ring slot earned during play, a satchel that holds five more items, or an ammo case that lets ammo stack higher. No code is needed.

| Field | Default | Description |
| --- | --- | --- |
| Container Tag | | The Inventory Component's container it upgrades, such as `Container.Inventory`. That's how it knows which container: the component that uses it upgrades its own container with this tag. |
| Kind | Room | **Room** adds cells to a grid, slots to slots, or items to a list. **Stack Size** lets matching items stack higher in the container. |
| Amount | 1 | How much one of the item adds. Room: cells for a grid, added after the last one; slots; items for a list. Stack Size: how many more of each matching item one stack holds. |
| Stack Items | empty | Stack Size only: which items stack higher, such as a Tag Query of `Item.Type.Ammo`. Empty means every item that stacks. |
| Apply When Taken | on | An Inventory Component with that container uses the item up as it takes it, with Add Item, Take Item, Take All or Add Loot, so it never needs room. Off, the item is kept like any other until **Apply Capacity Upgrade** uses it, such as from an item menu. |

- Only Inventory Components with the container apply it. A chest or a pickup holding the item keeps it like any other.
- Room needs room to add: a grid that grows **With Upgrades**, a grid started smaller than its Grid Size with a Starting Capacity, locked slots, or a list with a Capacity. Growing stops at the most the layout allows, such as a grid's **Max Rows**: +2 with one cell left adds that one. Once the container can't grow any more, taking an upgrade that's applied when taken fails with **At Max Capacity** and leaves it where it was. **Can Take Item** says so beforehand, so a pickup can show it can't be taken.
- Each upgrade used up fires the component's **On Capacity Upgraded**, such as to tell the player.
- Moving the item into the inventory by hand in the UI stores it, as dragging only moves items. The **Apply Capacity Upgrade** item action ([16.2](#162-the-built-in-actions)) uses an upgrade the player carries.

---

## 8. Components

### 8.1 Inventory Component

Gives an actor its own containers. Use it on characters, chests, drawers and pickups. It's the gameplay way in to an actor's inventory, by container tag; the Inventory Subsystem works on any container by handle ([6.10](#610-inventory-component-or-inventory-subsystem)).

| Field | Description |
| --- | --- |
| Containers | Tag + Layout pairs, each with an optional **Starting Capacity**: how much the container holds when play begins, instead of its layout's ([6.7](#67-capacity-storage-that-grows)), and **New Items**: whether items the component takes in can go into it. **Auto** (default): storage does and equipment slots don't. **Take**: new items can go in, equipment slots included, which equips them, such as a single light source slot the light the player finds goes straight into. **Skip**: only moving an item there puts it there, such as a stash. Each becomes a root container on begin play. The order matters for where new items go. |
| Preload Cosmetics | Keeps the cosmetics of everything held here loaded ([21.2](#212-when-soft-assets-load)). Turn it on for the player only. |
| Starting Items | Item specs added on begin play. |
| Starting Equipment | Slot + item spec. Each is placed straight into the first equipment container that has that slot. |
| Starting Loot | A loot table rolled on begin play, such as a drawer's contents. |
| Starting Loot Context | Context tags for that roll. |
| Carry Limit | **None** (default), **Refuse** or **Allow Over**: whether a total of Carried Value Tag across everything it holds, such as weight, limits what it takes ([6.9](#69-carry-limit)). |
| Carried Value Tag | The tag value that adds up, such as `Item.Stat.Weight`. |
| Max Carried | The most it can carry before it's over its limit. Default 100. |
| Dropped Item Class | The actor Drop Item puts a dropped item into, such as a pickup. It needs an Inventory Component of its own with room for the item, and no starting items. **Without one, Drop Item destroys the item.** |
| Drop Distance | How far in front of the owner a dropped item lands, on the floor below. Default 60 cm. |
| Undroppable Tags | Items with any of these tags can't be dropped, such as `Item.Type.KeyItem`. |

**Lifecycle**

1. **Begin play** creates the containers with their Starting Capacity, places the Starting Equipment, adds the Starting Items, rolls the Starting Loot, then starts preloading if it's on. Items that don't fit are logged as warnings.
2. **End play** destroys the containers and everything in them. Move items elsewhere first if they should survive, such as with Transfer Item.

**Where new items go**

![Storage order: root containers in the order listed, then containers inside items; equipment slots are skipped, unless their New Items is Take](Docs/Images/storage-order.png)

Equipment slots are skipped unless their container's New Items is **Take**, and containers whose New Items is **Skip** are always skipped. An item only goes into an equipment slot its equip rules allow, so a Take slot only fills with what it's for. Items leaving an equipment slot, such as one unequipped or one making way for another, go to **Get Stow Containers**, which never has equipment slots, so they don't land in another slot by themselves.

**Functions**

| Function | Description |
| --- | --- |
| Find Inventory Component (Actor) | Static. The first Inventory Component on an actor. |
| Get Containers / Get Container (Tag) | Root containers, or the one with a tag. |
| Get Storage Containers / Get Equipment Containers | The containers new items go into, as their New Items says, and the equipment slot containers. |
| Get Stow Containers | Where items leaving an equipment slot go: the storage containers without equipment slots. |
| Takes New Items (Container) | Whether new items can go into one of its containers, at any depth. |
| Owns Container / Owns Item | Whether something is inside this component, at any depth. |
| Add Item (Spec, Allow Partial) | Creates items in storage and returns how many were added. Out Items lists the stacks touched. A capacity upgrade applied when taken is applied instead ([7.11](#711-inventory-capacity-upgrade)). |
| Add Item By Definition (Definition, Count, Allow Partial) | Add Item with nothing but a definition and a count, such as to give the player an item from a Blueprint. |
| Add Loot (Table, Context Tags, Allow Partial) | Rolls a table and adds the results. The owner's ability tags join the context. |
| Take Item (Item, Count, Allow Partial) | Moves an item from anywhere into this storage. Count 0 takes the whole stack. A capacity upgrade applied when taken is used up instead. |
| Transfer Item (Item, Target, Count, Allow Partial) | Moves an item into another component's storage. |
| Remove Items (Query, Count) | Removes matching items from everything held. Count 0 removes all of them. Returns how many were removed. |
| Find Items (Query) / Count Items (Query) | Searches everything held, equipment and nested containers included. |
| Get Container Capacity / Get Container Max Capacity (Container Tag) | How much the container holds now, and the most it can grow to. -1 for no limit. |
| Add Container Capacity / Set Container Capacity (Container Tag, Count) | Adds room to the container, or sets it, such as two cells for a story reward. Adding fails with At Max Capacity when it can't grow any more. |
| Add Container Stack Bonus (Container Tag, Item Query, Amount) | Lets matching items stack Amount higher in the container. |
| Apply Capacity Upgrade (Item) / Can Apply Capacity Upgrade (Item) | Applies the item's Inventory Capacity Upgrade to the container its Container Tag names and uses one of the item up, wherever it is. Upgrades with Apply When Taken apply as they're picked up, so this is for the others, such as from the Apply Capacity Upgrade item action. |
| Use Item (Item) / Can Use Item (Item) / Get Use Blocked Reason (Item) | Uses the item as its Inventory Item Use says, whether that would work now, and why not when only its User Requirements stop it ([5.9](#59-a-consumable)). |
| Drop Item (Item, Count) / Can Drop Item (Item) | Takes Count of the item, 0 for the whole stack, out of the inventory and into an actor of Dropped Item Class in front of the owner, or destroys it without one. The item menu's **Drop** action calls it ([16.2](#162-the-built-in-actions)). |
| Get Carried / Get Max Carried / Set Max Carried / Get Carry Room / Is Over Carry Limit | The carry limit ([6.9](#69-carry-limit)). |
| Can Craft / Craft / Craft Preferring / Get Craft Error / Get Craftable Times / Get Craftable Recipes / Get Recipes Using | See [12](#12-crafting). |
| **On Inventory Changed** (event) | Fires once per committed change touching any of its containers, nested ones included. |
| **On Capacity Upgraded** (event) | A capacity upgrade was applied to one of its containers: the container's tag and the upgrade's definition, once for each upgrade used up. |
| **On Over Carry Limit Changed** (event) | It went over its carry limit, or back under it. |
| **On Item Used** (event) | Use Item used an item: its definition says what it was, as the item itself can be used up. |
| **On Item Dropped** (event) | Drop Item took an item out: its definition, how many, and the actor it went into, or none when it was destroyed. |

### 8.2 Inventory Equipment Component

Applies whatever sits in the owner's equipment slots. It has no settings.

- **Needs** an Inventory Component on the same actor. Its equipment slots are that component's containers whose layout has **Equipment** ticked.
- **For GAS grants**, the actor must expose an Ability System Component through the Ability System Interface.

| Function | Description |
| --- | --- |
| Find Equipment Component (Actor) | Static. |
| Equip Item (Item, Slot) | Moves the item into the first equipment container with that slot. Whatever is in the way, the slot's item or one the equip rules keep apart from it, takes the spot the item left, such as a pickup's, or goes to storage. Fails when there's no room for it. |
| Can Equip Item (Item, Slot) | Whether Equip Item would work now, without changing anything, such as to offer swapping an item lying in the world for the one in its slot. |
| Find Equipment Container (Slot) | The owner's first equipment container with the slot. |
| Find Slot For (Item) / Find Equipped Item For (Item) | A slot the item's equip rules allow, an empty one first; and the item it would replace, to compare them. |
| Equip In Place (Item, Slot) | Equips an item the owner carries without moving it, such as a weapon in hand that keeps its place in a grid. Its equip rules must allow the slot; use a slot no equipment container has. Whatever was equipped in place in that slot stops being equipped, and the item stays equipped until unequipped or until it leaves the inventory. |
| Unequip Item (Item) / Unequip Slot (Slot) | Moves the item to a free spot in storage. An item equipped in place just stops being equipped. |
| Get Equipped Item (Slot) | The item in a slot. |
| Get Equipped Items | Every applied item, attachments included, parents first. |
| Is Equipped (Item) | |
| Get Spawned Pieces (Item) | The actors and components an item spawned. Empty until its cosmetics finish loading. |
| Get Item For Ability (Ability Spec Handle) | The equipped item that granted an ability. |
| **On Item Equipped / On Item Unequipped** (events) | Item and slot. |
| **On Item Cosmetics Applied** (event) | Item and slot. What an equipped item's cosmetics add is there now, such as its mesh: right after On Item Equipped, or later when that still had to load. |

### 8.3 Inventory Shortcut Component

Shortcut slots that point at items the owner carries, without moving them: quick slots, favourites, a weapon wheel. A slot follows its item wherever it moves in the owner's inventory. Activating a slot only reports it, so each game decides what that does: draw a weapon, use a potion, cast. Needs an Inventory Component on the same actor. For a hotbar that holds the items themselves, use a Slots container instead.

| Field | Default | Description |
| --- | --- | --- |
| Slots | 4 | One entry per slot: an optional **Tag**, such as the input tag of the key that activates it, a **Display Name**, a **Filter** on top of the component's, and an optional **Input Action**, the slot's key (below). |
| Filter | empty | What can go on any slot. Empty takes any item. |
| Auto Assign New Items | off | Items the owner gains go on the first empty slot that takes them, unless an item of the same kind has a slot already. What the owner starts with counts too. |
| Auto Assign Filter | empty | Only new items that match are put on a slot by themselves. |
| Follow Same Kind | on | When a slot's item goes away, such as a stack used up or merged into another, the slot points at another item of the same kind the owner has. Off, it empties. |

| Function | Description |
| --- | --- |
| Find Shortcut Component (Actor) | Static. |
| Assign Item (Slot, Item) | Puts the item on the slot, taking it off any other. An item already on the slot is left without one. False when the owner doesn't have it or the slot doesn't take it. |
| Assign Or Swap Item (Slot, Item) | As Assign Item, except that when the item is on another slot and this slot has an item, the two trade slots, such as when the player moves a shortcut onto a taken slot of a bar. Where the item there doesn't suit the slot it would move to, it's left without a slot, as with Assign Item. |
| Would Swap Item (Slot, Item) | Whether Assign Or Swap Item would trade the two, such as to tell the player before they pick. False for an empty slot, the item's own slot, and an item on no slot. |
| Assign To Free Slot (Item) | Puts the item on the first empty slot that takes it, unless it has one already. Returns the slot, or -1. |
| Clear Slot (Slot), Clear All Slots | Empties one slot, or all of them. The items stay where they are. |
| Swap Slots (Slot A, Slot B) | Trades two slots' items, when each slot takes the other's. An empty slot can be swapped with. |
| Activate Slot (Slot) / Activate Slot With Tag (Tag) | Reports the slot as activated, an empty one too, with its item, through **On Shortcut Activated**, or a C++ subclass's Native On Shortcut Activated. |
| Bind Slot Inputs (Input Component, Trigger Event) | Binds each slot's input action, so it activates the slot: once as it's pressed, by default. Slots without one are left out. Call it once per input component. |
| Get Slot Input Action (Slot) | The input action that activates the slot: its **Input Action** by default. Override it to find the action another way, such as by the slot's Tag in an input config of your own. |
| Select Slot (Slot), Get Selected Slot | One slot can be the selected one, such as a hotbar's. -1 selects none. |
| Cycle Selected Slot (Step, Skip Empty) | Moves the selection Step slots on, such as 1 for the mouse wheel down and -1 for up, wrapping around the ends. With Skip Empty, empty slots are passed over, unless every slot is empty. |
| Activate Selected Slot | Activate Slot for the selected slot, such as with a hotbar's Use key. Nothing while no slot is selected. |
| Accepts Item (Slot, Item) | Override it to say whether a slot takes an item, on top of Filter and the slot's own, such as only what the owner can hold. True by default. It's asked for items put on slots by hand, by Auto Assign New Items and by Follow Same Kind alike. |
| Get Slot Item, Get Slot Items, Find Slot Of Item, Find Slot With Tag, Get Num Slots, Get Slot Tag, Get Slot Display Name, Can Assign | |
| **On Shortcuts Changed** / **On Shortcut Activated** / **On Shortcut Selected** (events) | A slot's item changed; a slot was activated; another slot was selected, or none. |

**A slot's key.** Give the slot an **Input Action**, map a key to that action in an Input Mapping Context the player has, and call **Bind Slot Inputs** once with the pawn's Enhanced Input Component, such as from its Setup Player Input Component: pressing the key then calls Activate Slot. Shortcut widgets show the key the player has mapped to the action, so rebinding the key changes both ([18.1](#181-shortcut-widgets)). Bind the action yourself instead, and call Activate Slot or Activate Slot With Tag, to activate a slot on something other than its own key.

**The selected slot** is for bars where one key acts on whichever slot is selected, such as a hotbar stepped through with the mouse wheel: Cycle Selected Slot moves it and Activate Selected Slot activates it. A game whose slots each have a key of their own never needs it.

Show the slots with Inventory Shortcut Widgets ([18.1](#181-shortcut-widgets)).

---

## 9. Grids: placement, rotation and sockets

### 9.1 Placement and rotation

![Grid coordinates with a three-cell item placed unrotated and rotated](Docs/Images/grid-coordinates.png)

- X grows to the right and Y grows down. Cell (0,0) is the top-left.
- An item's placement is its top-left cell.
- Rotating turns an item a quarter clockwise and swaps its size: (3,1) becomes (1,3).
- **Rotate Item** turns an item in place if it still fits. Moves can also set the Rotated flag of the target placement.

**Making room.** **Move Item Making Room**, on the Inventory Subsystem, moves an item onto a spot in a grid as Move Item To does, but the items in the way move aside instead of the move failing, as in Resident Evil 7's inventory. An inventory screen does the same with Interaction Style's Make Room ([15.4](#154-items-that-move-aside)). It's one transaction, all or nothing:

1. **A plain move first.** A free spot, or a stack under the spot's top-left cell that takes the whole count, needs nothing moved aside. Every refusal but Occupied stands, such as Cannot Stack for a full stack, Out Of Bounds for a locked cell, or Rejected for a filter.
2. **The items in the way** are every other item on a cell the moved item would cover. **The cells it leaves** are its old cells the spot doesn't cover, when the whole stack moves inside its own grid. Part of a stack leaves none, as the rest stays where it was, and neither does an item from another container: then only **Anywhere In Grid** can move items, and without it, the result is **Occupied**. The rest of the moved item's own stack never moves aside: aimed partly over it, the result is Occupied too.
3. **Keeping their arrangement.** When the cells it leaves have the shape of the cells it newly covers, every item in the way moves by the one offset that carries the one onto the other, so they stay beside one another as they were.
4. **Else into the space it leaves,** biggest first, by how many cells each takes, then from the top-left in reading order: each on the first spot lying wholly on the cells it left, then each still without one on the first spot covering at least one of them, its other cells free.
5. **Else, with Anywhere In Grid,** each item still without a spot goes to the free spot nearest where it was, counting columns plus rows between top-left cells, ties going to the first in reading order. Otherwise the result is **No Space**, and nothing moves.

Always:

- The moved item lands exactly on the spot given, never on a locked cell, which is Out Of Bounds even with an item in the way.
- Nothing in the way turns, joins a stack or leaves its grid.
- Items in the way stay within the rows the grid has, plus, for a grid growing To Fit Items, as many rows below its last as the moved item is tall.
- The moved item's carry limit is checked as Move Item To checks it. Items in the way stay in their grid, so they're never weighed again.
- **Out Moves** lists where each item in the way went, by where each was, top row first, and only on success. The moved item isn't in it.

In (column, row) from 0, with every other cell full where it says so:

| Grid | Moved | What happens | Step |
| --- | --- | --- | --- |
| 4 × 2 | A 2 × 1 on (0,0)-(1,0) down onto (0,1)-(1,1), over two 1 × 1 items there | They move up into (0,0) and (1,0), in the same order | 3, offset (0, −1) |
| 4 × 2 | The same 2 × 1 one cell right, onto (1,0)-(2,0), over a 1 × 1 on (2,0) | It moves to (0,0), past the moved item | 3, offset (−2, 0) |
| 4 × 2, full | A 1 × 1 on (0,0) onto the far half of a 2 × 1 on (1,0)-(2,0), at (2,0) | The 2 × 1 goes onto (0,0)-(1,0): the two trade places | 4 |
| 4 × 2, full | The same 1 × 1 onto the near half, at (1,0) | No Space: the only spot covering (0,0) needs (1,0). In a grid with room elsewhere, Anywhere In Grid would move the 2 × 1 to the nearest free 2 × 1 spot | 5 |
| 3 × 3, (2,0) taken | A 2 × 2 on (0,0)-(1,1) onto (1,1)-(2,2), over a 1 × 1 on (2,1) and a 2 × 1 on (1,2)-(2,2) | The 2 × 1 goes first, onto (0,0)-(1,0), then the 1 × 1 onto (0,1). In reading order, the 1 × 1 would have taken (0,0), leaving the 2 × 1 no room | 4 |

### 9.2 Sockets

![A torch whose socket reaches the cells above it, how those cells turn with the item, and a sword in a socket cell getting a damage bonus](Docs/Images/sockets.png)

A socket lets an item affect neighbouring items in a grid. Sockets do nothing in slot or list containers.

| Field | Description |
| --- | --- |
| Cells | Cells relative to the item's top-left cell, **before rotation**. (0,-1) is directly above it; (Width,0) is to the right of its top-right cell. |
| Filter | Which items are affected. Empty affects any item. |
| Value Modifiers | Tag + value, added to affected items' effective tag values. |
| Granted Tags | Added to affected items' effective tags. |

- When the item turns, every socket cell (x, y) becomes (Size.Y − 1 − y, x).
- Read the results with **Get Effective Tag Value** and **Get Effective Item Tags**. **Get Socket Sources** lists the items affecting an item.
- Filters and queries never see socket bonuses, so placing an item can't change what its neighbours accept.
- Check your sockets with the Footprint preview ([20.4](#204-item-definition-details)).

---

## 10. Equipment

![What equipping does: the equip rules check, then GAS grants, pieces, anim layers and attachments](Docs/Images/equipment.png)

### 10.1 Making an item equippable

1. Give the item an **Equip Rules** asset whose **Slots** include the slot's tag, or a parent tag.
2. Give the owner a container whose layout is **Slots** with **Equipment** ticked and a slot with that tag.
3. Put the item in the slot with **Equip Item**, by dragging it onto a slot widget, or with **Starting Equipment**.

To equip an item without moving it, skip step 2 and call **Equip In Place** instead. The item keeps its spot, in a grid say, and everything in [10.2](#102-what-equipping-does) still applies.

### 10.2 What equipping does

| Part | Behaviour |
| --- | --- |
| Abilities | Granted at their level. The Equipment Component is the ability's source object, so **Get Item From Ability** finds the item. |
| Effects | Applied at their level. |
| Attribute Sets | Added to the owner's Ability System Component. |
| Owner Tags | Added as loose tags. |
| Pieces | Assets load asynchronously; then actors or meshes spawn and attach. |
| Anim Layers | Linked on the target mesh. |
| Attachments | Items in the equipped item's own equipment containers are applied too. Their pieces attach to the parent item's first piece. |

Moving the item out of the slot removes all of it. Changing the item's level updates ability and effect levels in place.

### 10.3 First-person setups

- Set **Attach Component** to the name of your first-person arms mesh, and **First Person Primitive Type** to First Person.
- To also show the item on the world body, for shadows and reflections, add a second piece attached to the body mesh with **World Space Representation**.
- Linked anim layers for the arms need **Target Mesh** set to the arms mesh.

### 10.4 Equipment actors and Mutable

Use an **Actor** piece for anything a mesh can't do: lights, physics, Mutable characters. Implement **Inventory Equipment Actor Interface** on the actor. **On Equipped** gives you the Equipment Component, the item handle and the slot, so the actor can read the item's tag values and fragments. For example, it can build a Customizable Object instance from them.

### 10.5 Abilities that need their item

Inside an ability granted by an item, call **Get Item From Ability** (Self). With the handle, read the item's state through the Inventory Subsystem, such as **Get Tag Value** `Item.Stat.Charge`. To reach the actor an Actor piece spawned for the item, such as a light to switch on, look through **Get Spawned Pieces** (Item) on the Equipment Component.

**Keys for item abilities.** Give the grant an **Input Tag** in the equip rules, such as `Input.LightSource`. It's added to the granted ability's dynamic source tags, so an ability system component that activates abilities by the input tag of the key pressed, as Lyra's does, activates it while the item is equipped, and nothing answers the key while it isn't. One ability class can then answer a different key on each item, such as a fire ability on two weapons. The plugin only passes the tag on: reading it is your ability system component's job, by checking `Spec.GetDynamicSpecSourceTags()` as well as the ability's own tags. This is how to give items their own inputs, such as reload, fire, inspect or a light's switch, without the item knowing about keys.

---

## 11. Loot tables

### 11.1 How a roll works

![A loot table rolling: pool conditions, weighted entries, counts and random tag values producing item specs](Docs/Images/loot.png)

1. Each pool whose **Condition** passes rolls a random number of times between **Min Rolls** and **Max Rolls**.
2. Each roll picks one entry by **Weight**, among entries whose **Condition** passes and whose weight is above 0.
3. **Item** gives a random count between Min and Max, and rolls any **Tag Values** ranges.
4. **Table** rolls that table Count times. Tables nest up to 16 deep.
5. **Nothing** gives nothing. Its weight is the chance of an empty roll.

Rolls are deterministic for a given random stream, so a fixed seed gives the same loot every time.

### 11.2 Using loot tables

| Where | How |
| --- | --- |
| Containers that start filled | Inventory Component › **Starting Loot** and **Starting Loot Context** |
| On an event | Inventory Component › **Add Loot** (Table, Context Tags, Allow Partial) |
| Results without adding them | **Roll Loot Table** (Table, Context Tags, Seed). Seed -1 is random. Returns item specs. |
| Crafting | Recipe › **Random Outputs** |

### 11.3 Checking the odds

Open the table and look at its **Drop Rates** section. Set **Simulation Context** to the tags a real roll would have; the rates update as you edit the table ([20.6](#206-loot-table-drop-rates)).

---

## 12. Crafting

![Crafting: storage and context tags go into a recipe; ingredients are taken and outputs added in one transaction](Docs/Images/crafting.png)

### 12.1 Rules

- Ingredients come from the crafter's storage containers. Each item counts toward one ingredient only.
- Tools (Consume off) must be present but are kept.
- The context tags are what you pass, plus the crafter's ability system tags. **Requirements** and **Is Available** are tested against them.
- Crafting is all or nothing. If the outputs don't fit, nothing is consumed and the error says why.
- **Times** crafts several at once, still all or nothing.

### 12.2 Crafting from Blueprint

| Node | Use |
| --- | --- |
| Can Craft (Recipe, Context Tags, Times) | Enable or disable a craft button: the requirements and ingredients. |
| Get Craft Error (Recipe, Context Tags, Times) | Why crafting would fail now, or None: Requirements Not Met, Missing Ingredients, or No Space for what it makes. It tries the craft and undoes it, so unlike Can Craft it checks room for the results too. |
| Get Craftable Times (Recipe, Context Tags, Max Times) | How many times it can be made at once now, such as "x3" beside a recipe. 0 when it can't be. |
| Craft (Recipe, Context Tags, Times) | Crafts. Outputs the new items and the error. |
| Craft Preferring (Recipe, Preferred Items, Context Tags, Times) | Crafts, taking ingredients from Preferred Items first, such as the stack the player picked the recipe for. |
| Get Craftable Recipes (Book, Context Tags) | Lists what can be made now, such as for a workbench menu. |
| Get Recipes Using (Book, Item) | Lists the recipes an item is an ingredient of, such as what a scrap of metal could make. |

Pass the station's tags as Context Tags, such as `Station.Workbench`. Recipes requiring them won't be craftable elsewhere.

For a menu listing what an item makes, see [19.5](#195-recipe-menus-what-an-item-makes).

### 12.3 Custom availability

For rules that tags can't express, such as a story flag, make a Blueprint child of **Inventory Recipe**, override **Is Available**, and create recipe assets from that class.

---

## 13. Widgets and their parts

For looking a widget up while you design it: the parts it finds by name, its settings, its events, and what compiling it warns about. The steps to build them are in [4](#4-build-an-inventory-screen).

### 13.1 How the UI works

![One interaction model: the mouse drag path and the gamepad focus path both call the Inventory UI Subsystem, which uses the registry](Docs/Images/ui-architecture.png)

- One **Inventory UI Subsystem** per player holds the interaction: the held item (count and rotation), where it's aimed, the hovered item (the one the highlight is on) and the selected item (the one acted on), the item being chosen for another, and the transfer container.
- **Holding changes nothing.** Only placing moves items, so cancelling or closing the screen is always safe.
- Previews use the registry's **Dry Run**: the real operation, always undone. They can't disagree with the actual move, and that includes where Make Room would move the items in the way ([15.4](#154-items-that-move-aside)).
- **One highlight, Modular UI's.** The items follow Modular UI's highlight rule, as every Modular UI menu does: the highlight is the grid cell, slot or list entry with keyboard and gamepad focus, which the pointer moving onto it, a click, or a step of the keys or a gamepad puts there. Accept, the screen's actions and the details panel act on it, whatever the player used ([14.6](#146-one-highlight-for-the-mouse-the-keys-and-a-gamepad)).
- Common UI handles focus, Accept and Back. Cells, slots and shortcut buttons are Common UI buttons; item menu, recipe menu and shortcut menu entries are Modular Buttons. UMG drag and drop is used only for the mouse.
- What clicks, Accept, double-clicks and long presses do is the **Interaction Style** ([14.2](#142-interaction-style)), which each inventory screen sets while it's open.
- Widgets follow the containers' capacity and Player Access by themselves: locked cells and slots draw disabled, and the player can't move what a container doesn't allow ([19.3](#193-locked-cells-and-player-access)).

### 13.2 Widget classes

Every widget class is abstract: make a Blueprint child of each and design it. Named widgets are found by name in the designer and are optional unless marked **required**.

| Parent class | What it is |
| --- | --- |
| Inventory Screen Widget | The screen: binds the actions, handles Back, opens item menus, plays sounds, shows its pages and says what to do in its description line. |
| Inventory Grid Widget | A grid container: its cells, its items and where the held item would land. |
| Inventory Cell Widget | One cell of a grid. A Common UI button. |
| Inventory Slot Widget | One slot, such as an equipment slot, or one entry of a list. A Common UI button. |
| Inventory List Widget | A list container, filtered and sorted for display. |
| Inventory Item Widget | One item: its icon, count, numbers and highlight. Dragged with the mouse. |
| Inventory Item Details Widget | An item's name, description, traits and stats: a side panel or a tooltip. |
| Inventory Stat Widget | One number of an item, as text, as a bar, or both: placed in a widget that shows an item, or made by a details panel for each of its rows ([17](#17-numbers-on-items)). |
| Inventory Item Menu Widget | A menu of item actions beside an item ([16](#16-item-menus)). |
| Inventory Item Action Button | One entry of an item menu. A Modular Button. |
| Inventory Recipe Menu Widget | An item menu listing what the item makes ([19.5](#195-recipe-menus-what-an-item-makes)). |
| Inventory Recipe Menu Entry | One recipe of a recipe menu: what it makes, how many the player has, what it takes. A Modular Button. |
| Inventory Recipe Ingredient Widget | One ingredient in a recipe menu entry. |
| Inventory Shortcut Widget | One slot of an Inventory Shortcut Component, to look at: on a HUD, in a shortcut button or in a shortcut menu's entry ([18.1](#181-shortcut-widgets)). |
| Inventory Shortcut Button | A shortcut slot the player fills and empties, around an Inventory Shortcut Widget ([18.5](#185-a-slot-the-player-fills)). A Common UI button. |
| Inventory Shortcut Menu Widget | An item menu listing the shortcut slots, to put the item on one ([18.6](#186-shortcut-menus)). |
| Inventory Shortcut Menu Entry | One slot of a shortcut menu, around an Inventory Shortcut Widget. A Modular Button. |
| Inventory Equipped Item Widget | What the player has equipped in one or more slots, such as the weapon in hand or the light carried, and whether it's active ([18.7](#187-equipped-item-widgets)). |

### 13.3 Inventory Grid Widget

| Part | Details |
| --- | --- |
| Named widgets | **`GridCanvas`** (Canvas Panel, required), `PlacementPreview` (any widget, directly inside Grid Canvas, as the grid moves and sizes it through its canvas slot; it can be Collapsed in the designer, as the grid shows and hides it), and an animation named `PlacementPreviewLoop` |
| Settings | **Container Tag**: finds that container on the owning player's Inventory Component; leave empty and call Set Container for chests and backpacks. **Cell Size**, **Cell Gap**: pixels per cell and between cells. The grid gives its cells their size, so a cell's, or its style's, Min Width and Min Height only apply to slots and list entries. **Cell Class**: one per cell, needed for the highlight, which is the cell with focus; without it, only the items show. **Item Class**: one per item, and the held item drawn where it would land. **Glide Speed**: how fast everything in the grid glides to new cells, for every input: Placement Preview, the held item drawn where it would land, items moved aside to make room for it, and items that move for any other reason, such as being put down, traded or sorted. They arrive in about 3 divided by Glide Speed seconds at any frame rate: 20 takes about 0.15 s, and 50 about 0.06 s. 0, the default, jumps. **Draw Grid Lines** (under Lines): thin lines between the cells, drawn under them, with their color, thickness and overhang, shown while it's on. **Horizontal Navigation Edge**, **Vertical Navigation Edge** (under Navigation): what the arrow keys and a gamepad do at the grid's edges, each **Leave**, the default, for whatever is beside the grid, such as slots, **Wrap** round to the other end of the row or column, or **Stop**; Tab and Shift+Tab follow Vertical Navigation Edge. While an item is held, the arrow keys, the D-pad and the stick move it to the next spot that way where it's drawn somewhere new and covers no locked cell, and each acts once no such spot is left in the row or column: Leave goes on to what's beside the grid, Wrap goes round to the first such spot from the other end, or keeps the held item where it is if there's none, and Stop keeps it where it is ([14.5](#145-stepping-a-held-item)). **Preview Loop Actions**, **Preview Loop Play Mode**, **Preview Loop Speed** and **Restart Preview Loop On Change** (under Placement Preview): when and how Placement Preview Loop plays ([15.3](#153-placement-preview-loop)) |
| Drawing | The cells, with the grid lines under them; the items over the cells, the highlighted item above the others, so a glow around it can spill over its neighbours; items moved aside to make room above those; then Placement Preview; and the held item on top |
| Rows | The grid draws its layout's Grid Size, plus each row it has grown into, always whole, and for a grid growing To Fit Items a free row below ([19.3](#193-locked-cells-and-player-access)). Leave room for it to grow downward, or put it in a Scroll Box |
| Designer preview | **Preview Grid Size**, **Preview Added Cells** and **Preview Items** (under Designer Preview) draw a grid with items in the designer only. Preview Added Cells draws the grid as upgrades grow it: 2 on a 4 × 2 grid draws a third row with its last two cells disabled. A Preview Item's **Icon**, when set, is drawn instead of its definition's icon. In C++, an editor tool can set the grid's size and its items with `SetDesignerPreview`, which draws no added cells, and read the size of the cells with `GetCellSize`, as the Icon Studio does to show an icon on the grid ([20.3](#203-item-icons)) |
| Compile checks | A warning when Placement Preview isn't directly inside Grid Canvas; when Item Class is empty; and when the Item Class has neither a widget named `Highlight` nor a graph that uses On Highlight Changed or On Hovered Changed, as nothing then shows which item the player is on (each of these two is a note on an abstract Blueprint, or one made from a class of your own, which may do it in C++). A note when Cell Class is empty, which suits only a grid that displays items: put its Grid Canvas in a Size Box then. Where the grid is placed, a warning while it has no Container Tag, unless a graph there, or one of the grid's own, calls Set Container. Only a note with **Is Variable** ticked, as another Blueprint can then call it: Unreal ticks it on each grid you place, unless the project turns off **Authorize Automatic Widget Variable Creation**, in Project Settings › User Interface. Only a note, too, on a grid made from a class of your own, which may find its container in C++. An inventory screen's `MainGrid` gets the warning either way |
| Events | On Container Refreshed, On Placement Preview Changed (Action), On Placement Preview Shown |
| Functions | Set Container, Get Container, Get Cell Widget (Cell), Get Item Widget (Item) |

### 13.4 Inventory Cell Widget and Inventory Slot Widget

| Part | Details |
| --- | --- |
| Named widgets | `LockedMarker` (optional, any widget, shown only while locked, on top of the style's disabled look). Slots also: `ItemWidget` (your item widget, hidden while empty), `HeldItemWidget` (optional, another item widget laid over Item Widget: it shows the held item while it's aimed at the slot, where it would land) and `NameText` (the item's name, for list rows) |
| Settings | Under **Style**: the Common UI button **Style**, the look of a cell that isn't the highlight; **Highlight Style**, the look of the cell showing the highlight while nothing is held, an empty grid cell, or a slot or list entry with its item or without one, never a grid cell under an item, whose item's own Highlight shows it; and **Holding Style**, every cell's look while an item is held. An empty Highlight Style or Holding Style uses Style. Slots also: **Container Tag** and **Slot Tag** |
| Events | On Cell Locked Changed, On Highlight Changed (the cell started or stopped being highlighted, in Highlight Style's look; never for a grid cell under an item), and the Common UI button events. Slots also: On Slot Item Changed, On Placement Preview Changed |
| Functions | Get Container, Get Placement, Get Item, Is Locked, Is Highlighted (the cell shows the highlight in Highlight Style's look). Slots also: Set Container, Set Container Placement, Get Item Widget |
| Compile checks | A warning for an empty designer; an empty Style (a note instead on an abstract cell, or one made from a cell class of your own); Common UI's **Selectable**, **Locked** or **Requires Hold** ticked, **Is Focusable** unticked, or a **Triggering Input Action** set, as each keeps cells from working as cells. A note when Style's, Highlight Style's or Holding Style's Normal Hovered differs from its Normal Base (Style's only with a Highlight Style), never for a style with Common UI's **Single Material** ticked, as Common UI draws every state of it with its one material; when Highlight Style is empty while Modular UI's **Always Show Highlight** is on; and when one of the three has a Hovered sound. Where a slot is placed, a warning while it has no Container Tag, as for a grid |

A cell or slot needs a root widget in its designer, such as an empty Overlay: Common UI only builds a button around designer content. An Inventory Stat Widget placed in a slot's designer shows a stat of the slot's item, such as its count in a column of a list's rows, and compiling the slot checks the ones placed there ([17.7](#177-compile-checks)). Grids and slot widgets lock the cells past their container's capacity themselves, so leave Common UI's Locked unticked. A cell takes no Triggering Input Action, as Accept presses the highlighted cell, and Common UI's Display Input Action When Not Interactable does nothing on one.

### 13.5 Inventory List Widget

| Part | Details |
| --- | --- |
| Named widgets | **`EntryPanel`** (any panel, required): a Wrap Box for tiles, a Vertical Box for rows. Put it in a Scroll Box for long lists |
| Settings | **Container Tag**, **Entry Class** (required: an Inventory Slot Widget, the list giving each entry its place: leave its Container Tag and Slot Tag empty, as an entry with either finds that place again as the player's pawn changes), **Show Empty Entry** (an entry after the items while the list has room, for the keys and a gamepad to put items on; without it, an item dropped anywhere else on the list goes to its end), **Display Filter**, **Sort By** (Container Order, Name, Category, Tag Value or Count), **Sort Tag**, **Sort Descending** |
| Compile checks | A warning when Entry Class is empty, as the list then shows no items (a note instead on an abstract list, or one made from a class of your own), and when Entry Class has a Container Tag or a Slot Tag. Where the list is placed, a warning while it has no Container Tag, as for a grid |
| Functions | Set Container, Get Container, Get Entry Widget (Index), Get Item Widget (Item), Set Display Filter, Set Sort |

Display Filter and Sort By only change what's shown, such as one tab per kind of item over a single inventory: the container keeps every item, in its own order. What the arrow keys, a gamepad, Tab and Shift+Tab do at the list's ends is Entry Panel's own **Navigation**, set in the designer: Wrap goes round to the other end, and Stop keeps the highlight on the entry at the end. A drop that an entry refuses is refused for the whole list: the item goes back, rather than to the list's end.

### 13.6 Inventory Item Widget

| Part | Details |
| --- | --- |
| Named widgets | `Icon` (Image), `Background` (covers the item's cells), `Highlight` (shown while the item is highlighted: the item the highlight is on, or the item acted on, as Highlight When Hovered and Highlight When Selected say), `SelectedMarker` (optional, shown while the item is acted on: its item menu is open, or another item is being chosen for it), `NameText`, `TagTint` (Image tinted by Tag Colors). An Inventory Stat Widget placed in the designer, under any name, shows a stat of the item ([17](#17-numbers-on-items)) |
| Settings | Under Inventory › Item › **Highlight**: **Highlight When Hovered**, **Highlight When Selected**. Under **Moving**: **Left Behind Opacity** (how much of the item still shows in its own spot while the whole stack is held: 0, the default, leaves the spot empty, as the held item is drawn where it would land; 1 leaves it as it is, such as to show where Cancel puts it back), **Drag Visual Class** (carries the held item under the cursor in a mouse drag without Snap Held Item; none uses the item widget's own class), **Drag Cell Size** (the drag visual's cells, for a drag that starts outside a grid). Under Inventory › Item itself: **Tag Colors**, **Mouse Tooltip Class** (a details widget shown beside the cursor while the mouse rests on the item: the mouse only, never the keys or a gamepad) |
| Events | On Item Changed, On Held Changed (the whole stack picked up or put down), On Held Item Shown, On Put Down, On Hovered Changed (it became, or stopped being, the item the highlight is on, in its own spot), On Selected Changed (the item acted on), On Highlight Changed, On Moved Aside (where a grid draws it to make room for the held item changed, [15.4](#154-items-that-move-aside)) |
| Functions | Set Item, Show Preview (a definition without an inventory, such as in a shop; the preview's Icon, when set, is drawn instead of the definition's), Begin Drag (while an item is held, the drag carries that one instead), Get Item, Get Definition, Get Count (in its own spot, the stack less any part of it held), Is Held (the whole stack), Is Partly Held, Get Held Count, Is Item Hovered, Is Selected, Is Highlighted, Is Drag Visual, Is Moved Aside |
| Compile checks | A warning when Tag Colors has entries while the designer has no Image named `TagTint`, as they then color nothing, checked where the Blueprint has a designer of its own; and when the designer has a widget named `CountText`, which nothing fills: an Inventory Stat Widget shows the count. A note for a Selected Marker while Highlight When Selected is on. The checks of each Inventory Stat Widget placed in the designer ([17.7](#177-compile-checks)). A missing `Highlight` is for the grid to say ([13.3](#133-inventory-grid-widget)), as an item in a slot or a list entry can do without one |

In a grid, Highlight is how the highlight shows on the item's cells: the whole item lights, whichever of its cells has focus, and stays lit as the pointer crosses its cells. In a slot or list entry with a Highlight Style of its own, the slot shows the highlight instead, and the item's Highlight only shows that the item is acted on. Only the item's own spot, in a grid, slot or list entry, is hovered, as Is Item Hovered and On Hovered Changed say, besides a preview from Show Preview while it's drawn lit: a shortcut slot, an equipped item's display or a shortcut menu entry showing the item never is, so the hover lights the item in one place. They still show the item acted on, as Highlight When Selected and Selected Marker say. The item acted on can be highlighted while the player points at or steps to another, such as while choosing an item to combine with it: give it a look of its own with Selected Marker, such as a corner badge or a pulsing outline, and untick Highlight When Selected, so the two never look alike.

While part of a stack is held, such as after a split, its own spot shows what's left with its real count, at full opacity: hold 6 of a stack of 12, and the spot shows 6. Left Behind Opacity only fades the item while all of it is held, and only in its own spot, in a grid, slot or list entry: a shortcut slot or an equipped item's display showing it stays as it is. On Held Changed only fires then: splitting the held stack fires it with false, as the spot shows what's left. The part held, drawn where it would land, aimed back over its own spot, is drawn over what's left there, so the two counts overlap, and put down there, it rejoins the stack. With Interaction Style's Make Room, the held item's own spot in a grid is drawn empty while the held item is aimed at that grid, whatever Left Behind Opacity says, as the items in its way may move into it.

### 13.7 Inventory Item Details Widget

| Part | Details |
| --- | --- |
| Named widgets | `Icon`, `NameText`, `CategoryText`, `DescriptionText`, `TraitsText`, `StatPanel` (gets a Stat Class row for each stat that applies to the item). An Inventory Stat Widget placed in the designer, under any name, shows a stat of the panel's item by itself |
| Settings | **Follow Hovered Item** (a side panel: the held item while one is held, with the held part's count while part of a stack is held, else the item the highlight is on, else nothing; leave off for tooltips, which show the whole stack), **Hide Without Item**, **Tag Colors** (each entry titled by its tag), **Stats** (each titled by its label), **Stat Class** (an Inventory Stat Widget), **Compare With Equipped**, **Traits**, **Trait Separator** |
| Events | On Item Changed |
| Functions | Set Item, Get Item |
| Compile checks | A warning for Stats without a Stat Class or a panel named `StatPanel`, Traits without a `TraitsText`, and Tag Colors without a `NameText`, as each then shows nothing. A note for Compare With Equipped without Stats. For each of Stats, a warning for a Tag Value stat without a Tag, and a note for a Custom stat while the Stat Class widget's Blueprint doesn't override Resolve Custom Value. A note when the Stat Class widget has Stats of its own, which the panel's rows don't use. The checks of each Inventory Stat Widget placed in the designer ([17.7](#177-compile-checks)). A warning when the designer has a widget named `CountText`, which nothing fills: an Inventory Stat Widget shows the count |

A details panel that follows the hovered item keeps showing the last one while the pointer crosses gaps and empty space, as long as Modular UI's project setting **Always Show Highlight** is on ([14.6](#146-one-highlight-for-the-mouse-the-keys-and-a-gamepad)). Off, the panel empties then.

### 13.8 Inventory Stat Widget

| Part | Details |
| --- | --- |
| Named widgets | `ValueText` (Text Block: the number), `Bar` (Progress Bar: how full the stat is, collapsed for a stat without a maximum), `LabelText` (Text Block: the stat's Label), `DifferenceText` (Text Block: a details panel's comparison, collapsed otherwise). Each is optional |
| Settings | Under Inventory › Stat: **Stats** (what it may show, in order: it shows the first that applies to its item; each titled by its source and tag; empty for a row of a details panel), **Keep Space When Empty**, **Max Format**, **Better Color**, **Worse Color** |
| Events | On Stat Changed (it started showing a stat, or the stat's numbers changed). Override Resolve Custom Value for Custom stats |
| Functions | Set Item, Get Item, Set Stat |
| Compile checks | A warning when the designer has none of the four named widgets and On Stat Changed isn't used, as the widget then shows nothing (a note instead on a Blueprint made from a stat widget class of your own), checked where the Blueprint has a designer of its own; and for each of Stats with Show Max off while only `Bar` is there to show it, as that stat then shows nothing. For each of Stats, a warning for a Tag Value stat without a Tag, a note for a Custom stat while the Blueprint doesn't override Resolve Custom Value, and a note for a stat listed after one that applies to every item, as it can never show |

---

## 14. Input

For most games, [14.1](#141-controls) and [14.2](#142-interaction-style) are enough: what each key does, and the settings that change it. The other sections say exactly what happens in each case.

### 14.1 Controls

| Action | Mouse | Gamepad and keyboard |
| --- | --- | --- |
| Pick up | Drag an item, or click it with Left Click set to Pick Up | Accept on the highlighted cell, with Accept set to Pick Up, or the screen's Move action |
| Pick up half a stack | Shift + drag, or with the screen's **Split While Browsing** set to Focused Or Hovered Stack, Split over the stack | Split on the highlighted stack, with Split While Browsing set to Focused Stack or Focused Or Hovered Stack; or pick up, then Split |
| Put down | Release over the target, or click | Accept on the highlighted cell, or Move |
| Where it lands | The cell it's held by goes on the cell under the cursor | The cell it's held by goes on the highlighted cell |
| Rotate | The screen's Rotate action, a right-click or the mouse wheel as the style says, or the tab keys with the screen's **Tab Keys Rotate Held Item** | The Rotate action, or the tab keys with **Tab Keys Rotate Held Item** |
| Split | The Split action halves the held count; at one it goes back to the whole stack. A drag that starts while an item is held, such as part of a stack after a split, carries the held item | same |
| Cancel | Back, or a right-click as Held Right Click says, during a mouse drag too, which then ends; a drag let go where it can't go, or ended with Escape or Alt+Tab ([14.11](#1411-holding-with-the-mouse)) | Back |
| Item menu | Right-click, as the style says | The Item Menu action, or Accept as the style says |
| Move to the other side | Shift + click, with Shift Click Transfers | The Transfer action |

In a grid, an item is held by the cell it's picked up by: the cell under the cursor, or the highlighted cell, else its middle cell.

### 14.2 Interaction Style

The **Interaction Style** on the screen, under **Inventory Screen › Interaction**, sets the rest. Its defaults are drag and drop with click to move:

| Setting | Default | What it does |
| --- | --- | --- |
| Left Click | Pick Up | What a left click on an item does while nothing is held: Pick Up, Open Item Menu, Default Action or None. A drag picks the item up, or while an item is held, carries that one. A click with a hand that moves still counts as a click ([14.11](#1411-holding-with-the-mouse)). |
| Right Click | Open Item Menu | The same for a right-click. |
| Accept | Pick Up | The same for Accept on the highlighted cell, the one with focus, whether the player points with the mouse or steps with the keys or a gamepad, so the gamepad can open menus while the mouse picks items up, or the other way round. |
| Double Click | None | Such as Default Action to use or equip an item. |
| Long Press / Long Press Time | Open Item Menu / 0.5 s | What holding a finger on an item does on a touch screen. Long Press Time shows while Long Press does something. |
| Pointer Highlights Empty Spots | on | While browsing, an empty grid cell, slot or list entry the pointer moves onto takes the highlight, as a step onto one does. Off, only items take the highlight from the pointer, as many inventories played with the mouse do: over an empty spot, the highlight stays where it was with Always Show Highlight, and nothing is highlighted there without it. A click on an empty spot highlights it either way, and while an item is held, the pointer aims it at the spot under it, empty or not. |
| Snap Held Item | off | How a mouse drag shows the held item. On, grids draw it on the cells it would land on, it stays on the last cells aimed at as the pointer leaves them, and the drag let go anywhere puts it there. Off, a drag visual carries it under the cursor, it stops being aimed as the pointer leaves an inventory widget, and the drag let go over nothing fires On Dropped Outside and puts it back. Every other hold, by the keys, a gamepad, a click, the Move action or a split, is drawn on the cells it would land on and keeps its aim, whatever this says. |
| Put On Another Item | Trade Places | What putting the held item down on other items does. **Refuse**: it's refused, with Can't Place. **Trade Places**: the two trade places, when the whole stack is held, and in a grid only with an item taking the same cells. **Pick Up Other**: as Trade Places, then the other item is held, from the spot the held one left, to put down somewhere else. **Make Room**: the items in its way move into the space it leaves, as grids show while it's aimed ([15.4](#154-items-that-move-aside)). Whatever it says, a stack of the same kind with room for the held item is joined first, and an equipment slot makes way, sending what was in it to its owner's storage; with Pick Up Other, that item is held then, from the storage it went to. Snap Held Item works with every value. |
| Make Room Anywhere In Grid | off | Shown while Put On Another Item is Make Room. Items in the held item's way that don't fit in the space it leaves go to the nearest free spot in their grid instead, nearest to where each was, as do the items in its way in a grid it doesn't come from, and when only part of a stack is held, which leaves no space behind. Off, they only go into the space it leaves, so it can go only where they fit there. |
| Held Right Click | As Usual | What a right-click does while an item is held, during a mouse drag too. **As Usual**: Right Click decides, as with nothing held, so with Open Item Menu a right-click on an item asks for its menu, which puts the held item back, and with Pick Up it puts the held item down there, as a click does; a quick slot's Right Click Clears decides too ([18.5](#185-a-slot-the-player-fills)), and a right-click that nothing uses goes on, such as Back with Right Mouse Button in Modular UI's Extra Back Keys, which puts the held item back. **Put Back** puts the held item back as the button goes down, and ends a mouse drag that carried it, so letting go of the left button then drops nothing. **Rotate** turns the held item, and a mouse drag goes on, so the right button doesn't put it back, while Modular UI's **Back Icon Keys**, with Right Mouse Button in it, still shows that button as Back's key in action bars, named by Put Back Display Name while an item is held. Put Back and Rotate work anywhere on an inventory screen, a quick slot included, and leave a quick slot as it is, on the screen or off it: one drawn outside the screen, such as on a HUD beside it, does nothing on a right-click while an item is held then ([18.5](#185-a-slot-the-player-fills)). Letting go of the right button never puts the held item down while a menu of the game takes input, as the open screen does: during a mouse drag, Modular UI then keeps the right button's press and release from Slate, which would end the drag as a drop at the release ([14.11](#1411-holding-with-the-mouse)). |
| Wheel Rotates Held | off | The mouse wheel turns the held item, anywhere on an inventory screen except over something that scrolls. |
| Shift Click Transfers | off | Shift and a click moves an item to the other side, such as from a chest into the player's inventory. |

Held items in a grid land as close to where they're aimed as fits, never partly off the edge or in rows that are wholly locked. The arrow keys, the D-pad and the stick never step one onto a locked cell either; the pointer, Tab and Shift+Tab can still aim one partly over locked cells, and a turn can leave one over them, where it's refused with Out Of Bounds and its hint ([14.5](#145-stepping-a-held-item)). Except with Make Room, aimed even partly over one item of the same size that it would join or trade places with, the held item lands exactly on that item, so a trade never depends on what space is free; over any other item, and always with Make Room, it stays where it's aimed.

### 14.3 Split while browsing

The screen's **Split While Browsing**, under Inventory Screen › Actions and shown while Split Input Action is set, says what Split does while nothing is held: **Off**, nothing; **Focused Stack**, the default, picks up half the highlighted stack, rounded down, held by its highlighted cell, as Pick Up does, while the player steps with the keys or a gamepad; **Focused Or Hovered Stack** does that whether the player steps or points, the highlighted cell being the one under the cursor while they point. Split then halves the held part again, Accept or Move puts it down, and Back puts it back. Use Focused Or Hovered Stack only for a Split key the mouse doesn't use as a modifier, such as Left Ctrl: Shift + drag and Shift + click use Shift, so with Split on Left Shift, Shift going down to drag would split first. By Item, Split shows in action bars over a stack it can halve, so players find it; By Mode, it shows over every item. For an exact count, add the built-in **Split** item action, which asks how many ([16.2](#162-the-built-in-actions)). However part of a stack is taken, it plays the Split sound.

### 14.4 Keyboard and gamepad navigation over items

In a grid, each cell is a focus stop, but an item bigger than one cell is one stop while nothing is held: from any of its cells, the arrow keys, the D-pad and the stick go where Slate's own navigation would go from the item's far edge, in the row or column focus is in, so one press leaves the item; Tab and Shift+Tab skip the rest of its cells in that row, and go on from its last cell there, or its first, bounded as Slate's own navigation bounds them from that cell, so they leave an item bigger than one cell for where they'd go from a one-cell item at that spot. Arriving, focus lands on the item's cell nearest where it came from, and the whole item lights. At the grid's edges, presses go as its Horizontal Navigation Edge and Vertical Navigation Edge say, leaving an item included, for the arrow keys, a gamepad, Tab and Shift+Tab alike, and never past the screen while its Navigation Edge is Stop, the default. Where an edge stops Tab or Shift+Tab with nothing further in tab order, the press does nothing, as an arrow key toward that edge does. A press on an item with the mouse gives focus to the cell under it, so keys go on from there.

### 14.5 Stepping a held item

While an item is held and aimed at a grid, with focus on one of that grid's cells, each press of the arrow keys, the D-pad or the stick moves it to the next spot that way where it's drawn somewhere new and covers no locked cell. In open space that's the next cell. A press passes over the spots where the held item would land where it's drawn already, or cover a locked cell, to the next one that moves it, so a press away from the grid's edge moves it at once, however far toward the edge it was aimed. Next to an item of its size that it would join or trade places with, one press puts it on that item, as it lands exactly on such an item, and the next takes it off, except with Make Room, where it lands where it's aimed. Once no such spot is left that way in the grid, the grid's Horizontal Navigation Edge and Vertical Navigation Edge act: Leave goes on to what's beside the grid, Wrap goes round to the first such spot from the other end, or keeps the held item where it is if there's none, and Stop keeps it where it is. Tab and Shift+Tab go cell by cell, aiming the held item at each cell in turn, as the pointer does, so a press of them can leave it drawn where it was, or partly over locked cells. No marker shows which of the held item's cells holds it: each press moves the whole item, so the player never needs to know, and taking the mouse back shows the cursor on the cell with focus, the one the held item is aimed at, which is on the held item, or can be beside it after it snapped onto an item of its size. Each step plays Move Held, as [14.12](#1412-sounds) says. Known limits:

- once it snapped onto an item of its size, the next step goes on from the cell it's aimed at, not from where it's drawn, so it can move the held item diagonally;
- a turn, or arriving from outside the grid, such as from a slot, can leave it over locked cells, refused, until a step moves it off them;
- Leave to a widget that isn't an inventory cell or slot, such as a quick slot or a button, moves focus there while the held item stays drawn in the grid where it was, without Move Held;
- while focus is off the cells of the grid the held item is aimed at, such as on a quick slot the pointer moved onto, a press doesn't step it: with First Press Shows Highlight on and Always Show Highlight off, the first press after the mouse only takes focus back to the cell the held item is aimed at; otherwise focus moves on from where it is, as Slate's navigation goes, and the grid cell or slot it reaches aims the held item there, even over locked cells;
- an item longer or wider than the grid never steps in it, as no spot there covers only the grid's unlocked cells: each press does what the edge says.

### 14.6 One highlight for the mouse, the keys and a gamepad

The items follow Modular UI's highlight rule, as every Modular UI menu does (Modular UI's guide, under The highlight): the highlight is the grid cell, slot or list entry with keyboard and gamepad focus. The pointer moves it, a click puts it where it clicks, and the arrow keys, Tab and a gamepad step it one stop at a time. Its item is the **hovered item**, which the details panel shows and Accept, Confirm, Move, Item Menu, Split and Transfer act on; an empty spot has none. The hovered item can stay while the highlight is somewhere else, such as on the item's menu, so the details panel keeps showing it, but the hover doesn't light it then: the menu has the highlight. With its menu open, the item is the one acted on, so it shows Selected Marker, if it has one, and Highlight too while Highlight When Selected is on, the default ([13.6](#136-inventory-item-widget)). As the menu closes, Common UI gives focus back a frame later: with Always Show Highlight on, while the player steps with the keys or a gamepad, and while the player points with the pointer resting on the item, the item stays the one acted on until the highlight shows again, so it doesn't go dark in between. The screen asks again each frame meanwhile, and lets the item go once none of those holds, such as when the pointer leaves the item before the highlight is back, so it never stays lit with nothing about to highlight it. While the player points with Always Show Highlight off and the pointer isn't on the item, it stops being the one acted on as the menu closes. The keyboard works as a gamepad does here; only the prompts differ, as Common UI counts the keyboard as the mouse and keyboard.

- **The pointer** gives the highlight to the spot it really moves onto, so content appearing or sliding under a still pointer never takes it, and neither does a move with a mouse button held. In a grid, the grid says which cell the pointer is on: each cell takes half of the gap on each side of it, and an item covers its cells, so the highlight moves on as the pointer crosses the middle of a gap, and an item bigger than one cell takes it by the cell under the pointer, and keeps it as the pointer crosses its other cells: an item's cells are one place for the pointer, so the item stays lit, its On Hovered Changed doesn't fire again, and Hover Item doesn't play again, with Always Show Highlight on or off. Nothing under a menu or dialog drawn over the grid takes it, a locked cell never does, the pointer over one being as over a gap, and an empty spot does only with Pointer Highlights Empty Spots.
- **Over nothing**, such as beside the grid, Modular UI's **Always Show Highlight**, in Project Settings › Plugins › Modular UI, under Highlight, decides for the whole game. On, the default, the highlight stays where it was: still lit, still the hovered item, in the details panel, and what Accept acts on, as console inventories keep it. Off, nothing is highlighted while the pointer is over nothing: the highlight's look, the hovered item and the details panel clear together, and the spot the pointer then moves onto plays its Hover Item or Hover Empty Spot, the spot it left included, as the player brings the highlight back.
- **The keys and a gamepad** always show the highlight. Only the arrow keys, Tab and a gamepad's D-pad and stick start stepping; shortcut keys, such as I, Escape, the tab keys or Sort, never do, so a screen opened with one goes on with the input the player had. While the player steps, the cursor goes onto the highlight and hides there, as Common UI does for a gamepad; moving the mouse 2 pixels, a mouse button or the wheel shows it there again, and the player points again.
- **The first press after the mouse.** With Always Show Highlight off, Modular UI's **First Press Shows Highlight**, beside it and on by default, makes the first arrow key, Tab or gamepad direction after the mouse show the highlight where it is, rather than move it, when the player couldn't see it: on the spot focus is on, or else where the highlight comes back to. A first press where the highlight shows already, such as on the spot under the pointer, moves at once, and so does every press while an item is held and focus is on the cell it's aimed at, as the held item, drawn where it would land, is the highlight then and always shows. With focus elsewhere then, such as on a quick slot the pointer moved onto, the first press takes focus back to that cell, and the held item stays where it is ([14.5](#145-stepping-a-held-item)). With Always Show Highlight on, the highlight always shows, so every press moves.
- **Focus stays on the screen.** Modular UI's **Keep Focus**, under Modular UI › Navigation, on by default, gives focus back to where the highlight comes back to when it's lost to nothing, the game viewport or the screen itself, such as after a click on a tab or an action bar button, which take no focus, or on empty space where nothing on the screen takes clicks, or as the screen opens before its cells are drawn; with Always Show Highlight on, the screen does so whatever Keep Focus says. With either on, a press on the screen that nothing uses, such as on its background, doesn't lose focus at all: focus stays where it is, so the highlight doesn't go out for a frame. Through the frame focus is away after a click on a tab or an action bar button, the cell keeps the highlight, as Modular UI's buttons do (Modular UI's guide, under Screens, Staying lit): the highlight's look, the hovered item, the details panel and a held item's aim stay as they are, and nothing plays as focus comes back. So the first key always works, and in the editor, a gamepad press switches the prompts, which Common UI only does while the game viewport is in the focus path. Keep Focus and Always Show Highlight keep focus this way only while the UI alone takes input, not with Input Config Game And Menu. A navigation press while focus is on the screen itself goes to where the highlight comes back to as well.
- **While another window has the keyboard**, such as another application's, nothing shows the highlight, and the hover lights no item; it shows again as the game's window is the active one again. While the game plays in the editor's own viewport, focus on the editor's panels leaves the cells without focus, which does the same. A held item stays drawn where it would land meanwhile.

### 14.7 Which setting wins

Where two settings speak about the same thing:

| Setting | And | What happens |
| --- | --- | --- |
| Modular UI's **Keep Focus**, on the screen | Modular UI's **Always Show Highlight**, in the project settings | With Always Show Highlight on, the screen keeps its focus, and Keep Focus changes nothing, ticked or not. With it off, Keep Focus decides. |
| **Horizontal Navigation Edge** and **Vertical Navigation Edge**, on a grid | Modular UI's **Navigation Edge**, on the screen | The grid answers first. Its Wrap or Stop decides at the grid's edge, and the screen is never asked. Its Leave, the default, lets the press go on to whatever is beside the grid, and at the screen's own edge the screen's Navigation Edge decides: Stop, the default, keeps focus on the screen. |
| **Pointer Highlights Empty Spots**, in Interaction Style | Modular UI's **Always Show Highlight** | They answer different questions. Pointer Highlights Empty Spots: whether the pointer moving onto an empty spot gives it the highlight. Always Show Highlight: whether the highlight stays where it was while the pointer is on something that doesn't take it. With the first off, the pointer over an empty spot leaves the highlight where it was with Always Show Highlight on, and leaves nothing highlighted with it off. |
| **Start On Last Highlight**, on the screen | **Focus Pages**, on the tab list | Start On Last Highlight only decides where the highlight starts as the screen opens. As a page that shows items shows again, the screen puts the highlight back where it was on that page itself, whatever Focus Pages says. Focus Pages decides only for pages without items. |
| **Held Right Click**, in Interaction Style | **Right Click**, in Interaction Style; **Right Click Clears**, on a shortcut button; Modular UI's **Extra Back Keys** | While an item is held, Held Right Click comes first: its Put Back and Rotate answer a right-click anywhere on the screen, and nothing else sees it. With As Usual, and while nothing is held, the spot under the cursor answers: Right Click on an item, and Right Click Clears on a shortcut slot that has an item. Only a right-click nothing used goes on to Extra Back Keys, which go Back with Right Mouse Button among them. An item menu open over the screen answers with its own Right Click setting, as every context menu does. |

### 14.8 Where the highlight starts and comes back

Wherever the game puts the highlight, it plays no sound, and shows at once while the player steps with the keys or a gamepad, and while they point with Always Show Highlight on; with it off, nothing is lit for the pointer until it's on a spot, and the player's pointer moving onto that spot then plays its sound, as it brings the highlight there.

- **As the screen opens**, on Main Grid's first cell, or with **Start On Last Highlight**, under Inventory Screen › Navigation, on the spot highlighted when the screen last closed: the item, wherever it is now, or the empty spot, while it's still there on the page that opens. Closed on a page without items, the spot highlighted as the items were left counts. An item that went, such as one used up, starts on Main Grid's first cell.
- **As an item menu closes**, on its item's cell, or the cell aimed at last if the item went, for every input. While the player points, the spot under the still pointer then takes it, with either Always Show Highlight setting, once a frame has been drawn, as the pointer gives it, but without a sound, as the player pointed there last; over a spot that doesn't take it from the pointer, or over nothing, it stays on the cell it came back to. The same goes as any menu or dialog over the screen closes, as Modular UI's guide says under The highlight.
- **As a page with items shows again**, where the highlight was on that page: each page that shows items keeps its own.
- **While an item is held**, on the cell it's aimed at.

### 14.9 The highlight's look

The cell showing the highlight shows its **Highlight Style** while nothing is held: an empty grid cell, or a slot or list entry, with its item or without one. A grid cell under an item never does: the item's own `Highlight` shows the highlight in the item's shape, the whole item lit whichever of its cells has focus, and still lit as the pointer crosses its cells. A slot or list entry with a Highlight Style hides only its item's hover highlight, so the item acted on still shows there, as Highlight When Selected and Selected Marker say. While an item is held, every cell shows Holding Style, and the held item, drawn where it would land, is the highlight. Without a Highlight Style, a cell shows the highlight only through Style's hovered look, while the pointer, or the cursor hidden on the highlight, is on it: with Always Show Highlight on, it keeps the highlight once the pointer leaves it, such as off the grid, but looks like a cell without it then, and compiling the cell notes this. Give Highlight Style the same lit look in Normal Base and Normal Hovered, as Common UI draws Normal Base while the pointer is in a grid cell's half of a gap, or off the cell. **Is Highlighted** and **On Highlight Changed** say when a cell shows Highlight Style, for anything a style can't show. A grid cell under an item never does: its item's On Highlight Changed fires instead.

### 14.10 A cue beside color

Give the highlight, the item acted on and the held item a cue beside color, such as an outline, a marker or a shape, so players who can't tell the colors apart still see which is which, as WCAG 1.4.1 (Use of Color) asks:

- the highlight: an outline in the cells' Highlight Style and the item widget's `Highlight`, not only a tint;
- the item acted on: a `SelectedMarker` of its own, such as a corner badge, with Highlight When Selected unticked;
- the held item: a frame or a shadow on the item widget standing in for it, which **Is Drag Visual** says, such as shown from **On Held Item Shown**.

The three can show at once, such as while choosing an item to combine with another, so give each its own look.

### 14.11 Holding with the mouse

While an item is held, the pointer aims it at the cell under it, empty or not, locked included, each half of a gap going to the cell beside it. It aims as the player moves the mouse: content moving under a still pointer doesn't aim it. After a menu or dialog over the screen closes while the player points, the held item goes with the highlight to the spot under the still pointer once a frame has been drawn, without Move Held. A locked cell refuses it, with its hint, and a press there leaves the highlight where it was; a press on a gap is a press on its cell, which puts the item down there. One item is in hand at a time: a drag that starts while an item is held carries that item, whichever item the drag starts on. A mouse drag ends:

- let go where the item lies, if it was never aimed anywhere else, turned or split meanwhile: that's a click with a hand that moved, which Slate takes for a drag after a few pixels, so nothing is put down or put back, and the press does what Left Click says: with Pick Up, the item stays in hand. With None, where a click does nothing, the item is put down as after any other drag. An item taken away and brought back is put down there instead, without a click, as that's how a player takes a drag back. A drag that carries an item held already is never a click either, and one that starts on the item whose menu is open closes that menu without opening it again;
- let go over an inventory widget: the item is put down there, or refused there once, with Can't Place, then put back. A drop a list entry refuses is refused for the whole list;
- let go anywhere else: with Snap Held Item, the item goes down where it's drawn, at the spot aimed at last. With nothing aimed at, On Dropped Outside fires, and the item is put back after. Without Snap Held Item, while it's still aimed somewhere, such as at a slot the keys stepped to, it's put back;
- with Escape, the mouse button still down, or while the game's window isn't the active one, such as after Alt+Tab: the item is put back;
- with Accept, the mouse button still down: the item is put down where the pointer aims, as letting go there would, with or without Snap Held Item. The highlight moves there first, so what's put down has it, and the drag ends as the next case says. Refused there, or with nothing aimed at, Can't Place plays once and the drag goes on. In C++, the screen's `PlaceDraggedItem` does this;
- once nothing it carries is held, such as after a right-click's Put Back, Back from a gamepad or a thumb button, an item menu opening, or Pick Up Other: it ends at the end of that frame, nothing more is put down, and letting go of the left button is an ordinary release, which clicks nothing with Common UI's default **Click Method**.

A drag only ends the hold it carries: an item picked up meanwhile some other way, such as with the Move action, stays held. The drag visual shows the held item, with the cell it's held by under the cursor, after a turn too, and goes as soon as nothing is held, such as after a right-click puts the item back mid-drag, and the drag itself ends at the end of that frame. While a menu of the game takes input, as the open screen does, a right-click during a drag does what it does without one, as Held Right Click says, and letting go of it never ends the drag; letting go of the left button drops, as always. Known limits:

- with Click Method set to Mouse Up on cells or item menu entries, the left release after a drag that ended early clicks what's under the pointer, such as putting down the item Pick Up Other just gave;
- mouse handlers of your own in Blueprint, such as On Mouse Button Down on a widget inside the screen, get no presses during a drag: Slate passes none to any widget, and the screen passes a right-click on only to the quick slot or item under the pointer.

### 14.12 Sounds

The screen's **Sounds**, under **Inventory Screen › Sound**, each optional, play while it's active; the game putting the highlight somewhere is silent. Each plays while the game is paused behind the screen.

| Sound | Plays |
| --- | --- |
| Hover Item | The player moved the highlight onto an item, with the mouse, the keys or a gamepad, while nothing is held: once each time it comes onto the item, not again as it crosses another of the item's cells, and again as the player brings it back after it went out, such as after the pointer left the item for nothing with Always Show Highlight off, or after another button had the highlight. Never as the game puts the highlight there, such as as the screen opens, a page comes back or a menu over the screen closes |
| Hover Empty Spot | The same, onto an empty grid cell, slot or list entry. None, the default, keeps empty spots silent |
| Pick Up | Picked up the whole stack |
| Move Held | The held item moved on to other cells, or another slot or entry, as it's aimed: once for each step, with any input, once a frame at most, and with the mouse and a gamepad at most once each Move Held Interval; never as it's picked up, turned or split, nor as it goes with the highlight to the still pointer once a menu over the screen closes. While an item is held, it's the only sound a step plays |
| Move Held Interval | Not a sound: the least time from one Move Held to the next while the mouse or a gamepad's D-pad or stick moves the held item, 0.06 s by default, shown while Move Held is set. A quick sweep with the mouse can cross a cell each frame, and a diagonal, with the mouse across a cell's corner or with the stick, steps through the cell beside it first, so without it their ticks run together; a step sooner than this after the last Move Held moves the held item without the sound. Each press of the keys that moves the held item plays Move Held, however soon, so a held key plays it at the pace of the system's key repeat, about 30 a second by default on Windows. With any input, steps in the same frame play it once. 0 plays it for each step, once a frame at most. Above 0.1 s, how often the engine repeats a held D-pad direction by default, a held D-pad plays it on fewer steps, and above 0.125 s, how often it repeats a stick pushed all the way, so does such a stick |
| Put Down | Put down on a free spot |
| Merge | Put down onto a stack it joined, part of a stack put back on the rest of it included. None plays Put Down |
| Swap | Put down where other items were, which moved: trading places, or with Make Room, moving the items in its way aside. None plays Put Down |
| Can't Place | Putting the held item down, or turning it, was tried where it can't, such as on another item, a locked cell, or with nothing aimed at: once for each press, and for the mouse wheel once for each spot aimed at. A drag let go where it can't go plays it once, then Put Back. By Mode, an action pressed where it doesn't apply plays it too |
| Rotate | The held item turned a quarter turn |
| Split | Took part of a stack: picked up part of it, with Split While Browsing, a Shift + drag or an item menu's Split, halved the held stack, or went back to the whole stack. Picking up part of a stack plays Pick Up while this is None |
| Put Back | Put back where it was: with Back, a right-click as Held Right Click says, during a mouse drag too, after a refused or cancelled drag, and as the screen starts to close or its items page is left |

Leave the Hovered sounds of the cells' button styles empty, as Common UI plays those each time the cursor enters a cell, the cursor hidden on the highlight included, so they'd play beside these.

Each Move Held plays to its end, so a sound longer than the time from one to the next plays over itself, such as a double tick in a sweep, or most sounds at a held key's pace. Give the sound a **Sound Concurrency**, in its Concurrency Set, with **Max Count** 1, **Resolution Rule** Stop Oldest, **Retrigger Time** 0 and **Voice Steal Release Time** 0.01, so each Move Held cuts off the one before. Move Held Interval paces the mouse and a gamepad; the keys are never paced, so a held key ticks at the system's key repeat, and the concurrency keeps those ticks from stacking, while Retrigger Time 0 adds no pace of its own.

### 14.13 A gamepad's Accept on an item

Common UI turns a gamepad's Accept into a left press at the highlighted cell, which reaches the item drawn over the cell, so such a press does what the style's **Accept** says, not Left Click.

---

## 15. Making room

### 15.1 Placement preview

![The four preview actions: Place, Merge, Swap and Invalid](Docs/Images/placement-preview.png)

Grids and slots receive **On Placement Preview Changed** with one of: None, Place, Merge, Swap, Invalid. None means nothing is held over this widget. Swap means other items move for the held one: an item it trades places with, or with Make Room, the items moving aside. While it's Invalid, the Inventory UI Subsystem's **Get Target Error** says why, such as Occupied, Out Of Bounds for a locked cell, No Space for items in the way with nowhere to go, or Rejected for a container that won't take the item, and the screen can say it in its description line with **Invalid Hints** ([19.4](#194-the-description-line)). Slots and list entries get it as grids do, and show the held item where it would land in their **Held Item Widget**.

### 15.2 Where the held item is drawn

Every hold is drawn on the cells it would land on, with Item Class, and keeps its aim as the pointer leaves the spot aimed at, except a mouse drag without Snap Held Item, which a drag visual carries under the cursor; the Inventory UI Subsystem's **Is Held Item Snapped** says which. It stays drawn there while the game's window isn't the active one. Placement Preview covers those cells, under the held item, and both glide from one step to the next at the grid's **Glide Speed**, for every input.

### 15.3 Placement Preview Loop

An animation named `PlacementPreviewLoop` on the grid plays on a loop while the preview shows one of its **Preview Loop Actions**, such as a pulse, and stops otherwise, which puts back what it animated; None never plays it. **Preview Loop Play Mode**, such as Ping Pong, and **Preview Loop Speed** say how it plays, and **Restart Preview Loop On Change** starts it over each time the action changes, such as from Swap to Invalid. They're under **Inventory › Grid › Placement Preview**. Don't animate Placement Preview's Brush Color, which On Placement Preview Changed sets.

### 15.4 Items that move aside

With the screen's Interaction Style › **Put On Another Item** set to **Make Room**, the held item goes on the cells it's aimed at, and the items in its way move into the space it leaves, keeping their places beside one another, by the rule in [9.1](#91-placement-and-rotation). Each time the target changes, the Inventory UI Subsystem works out where they'd go, with the real operation run as a dry run: the **plan**. The put-down runs the same operation for real, so what the grid draws is what happens, and moving away, cancelling or closing has nothing to undo. While the held item is aimed at a grid:

- the held item is drawn on the cells aimed at, never snapped onto another item, so it moves a whole cell at a time and every cell can be reached;
- its own spot in its grid is drawn empty, whatever the item widget's Left Behind Opacity says, so the items moving into it are never drawn over it;
- each item in its way is drawn where the plan puts it, gliding there at Glide Speed, above the other items and under Placement Preview and the held item. Its item widget's **Is Moved Aside** says so, and **On Moved Aside** fires: true as it starts being drawn aside, and again for another spot; false as it's back home, or as the held item is put down and that spot becomes its own. Play a short effect on true only, such as a quick fade while it glides, as false may come without any movement;
- Placement Preview shows Swap while items move aside, Place on a free spot, Merge on a stack it joins, and Invalid where they can't move.

Each step of the held item plays Move Held, once a frame at most, and with the mouse and a gamepad at most once each Move Held Interval; the items gliding aside play nothing. The put-down plays Swap while items moved aside, and On Hold Event says Swapped, or else Put Down or Merge. A refused put-down plays Can't Place once, and the hold goes on.

| Case | What happens |
| --- | --- |
| Items in the way that don't fit the space it leaves | Refused with No Space, and nothing moves, unless **Make Room Anywhere In Grid** lets them go to the nearest free spots in the grid. A small item put on a larger one trades places with it from the larger one's far half, which leaves the larger one room, and is refused from its near half |
| Part of a stack held, or an item from another container | It leaves no space behind, so only Make Room Anywhere In Grid moves items for it; without it, Occupied |
| A stack of the same kind under it | Joined first, if it takes the whole count, and nothing moves aside. A full stack refuses it, with Cannot Stack |
| Locked cells | The held item never lands on one, Out Of Bounds, even over other items, and items in the way never go onto one |
| A grid that grows | Items in the way stay within the rows the grid draws |
| Another grid | One item taking exactly the cells aimed at trades places, as Trade Places does; with Make Room Anywhere In Grid, the items there move to the nearest free spots in that grid |
| A slot or a list | As Trade Places: the item in a slot trades places, an equipment slot makes way, and a list takes the item in |
| A grid the player may not take items out of (Put Only or Read Only) | Nothing moves aside there |
| Turning or splitting the held item | The plan is worked out again for the new shape or count: items glide to new spots, or home |
| The pointer leaving the grid | The aim stays, and so does the plan, except in a mouse drag without Snap Held Item, which loses its aim there: the items glide home |
| Cancel, or closing the screen | Every item glides home, or the screen closes: nothing was changed |

**Get Target Moves** and **Find Target Move**, on the Inventory UI Subsystem, give the plan to a Blueprint, such as to tell a trade from items moving aside: Get Target Moves lists each item, its container and its spot, by where each is now, top row first, and is empty for a trade with a slot or another grid. On Target Changed fires each time it changes.

### 15.5 A setup like Resident Evil 7's

Put On Another Item Make Room, Make Room Anywhere In Grid on, Snap Held Item on, the grid's Glide Speed about 50, an On Moved Aside fade on the item widget ([4.1](#41-item-widget)), and a short tick in the screen's Sounds › Move Held, with the Sound Concurrency that [14.12](#1412-sounds) describes if it's any longer than a tick. Put On Another Item back on Trade Places or Pick Up Other turns it off.

---

## 16. Item menus

An **item action** is something the player can do with an item, such as Use, Equip, Combine or Discard. An **item menu** lists the actions that apply to an item beside it.

### 16.1 Actions

An item menu lists the actions in its Class Defaults, under **Item Menu › Actions**: first those of **Action Set**, an **Inventory Item Action Set** that several menus can share, then those of **Actions**, which only this menu has. With neither, the menu opens with nothing to pick, and compiling it warns, or only notes it on a menu made from a class of your own. Compiling says nothing where a graph adds the entries, which takes an **Entry Button Class** ([16.4](#164-the-menus-buttons)), or has the **On Clicked** event of a button placed in the menu. Make an Action Set with **Add › Miscellaneous › Data Asset**, and pick that class.

Use the built-in actions ([16.2](#162-the-built-in-actions)), or make your own: a Blueprint or C++ child of **Inventory Item Action** that overrides **Can Run**, to say whether it works for an item now, and **Run**, to do it. Every action entry has:

| Field | Description |
| --- | --- |
| Display Name, Description, Icon | What its entry shows, and what Description Text, the menu's and the screen's, says while it's highlighted. |
| Input Action | A key that runs it while the menu is open, by pressing its button: an input action players can rebind, mapped in your menu context ([2.4](#24-common-ui-input)). The button shows the key in its `KeyWidget`, on a Modular Button, or in Common UI's `InputActionWidget`, not in the action bar. Modular UI doesn't time a Hold trigger on it, and compiling the menu warns about one; while the action confirms by holding its button, its key has to be held for the button's hold time instead. Optional. |
| Item Filter | Only items that match are offered the action at all, such as Tag Query `Item.Type.Consumable` for Use, or one leaving out `Item.Trait.NoDiscard` for Discard. |
| When Unavailable | While Can Run says no: **Hide** leaves it out, and **Show Disabled** lists it with its button locked, so it can still be highlighted, and Description Text says **Get Unavailable Reason**, such as "Not enough space". A press on it runs nothing and says the reason again. |
| Prompt, Prompt Text, Prompt Confirm Label | Run at once, Confirm first, or ask for a Quantity. `{Item}`, `{Count}` and `{Max}`, the most there is to choose, are filled in. A Quantity goes from 1 to the item's count, or to all but one for Split, and starts at half; an action of your own says otherwise with **Get Quantity Range**. Prompt Text, and Prompt Confirm Label, the confirm button's label on buttons that are Modular Buttons, show while Prompt asks something. |
| Confirm By | Shown when Prompt is Confirm: how it confirms. **Menu Default** does as the menu's **Confirm Style** says; **Prompt** asks yes or no; **Hold** has the player hold its button instead, with no question, such as for Discard. Held, it runs once its button has been held for the button's hold time, and letting go first does nothing. Only while it can run: one listed disabled is pressed at once, to say why it can't. |
| Keeps Menu Open | The menu lists the actions again after it runs, such as for Equip and Unequip. |
| Button Name | Use a button placed in the menu's designer instead of making one. A placed Modular Button shows the action's Display Name and Icon when the action sets them, in the designer too, and its own otherwise. |

### 16.2 The built-in actions

| Action | What it does |
| --- | --- |
| Move | Picks the item up, such as for gamepads. |
| Split | Asks how many, and picks those up. |
| Transfer | Moves the item to the other side, such as a chest ([19.2](#192-chests-backpacks-and-other-containers)). |
| Use | Uses the item, as its Inventory Item Use says ([5.9](#59-a-consumable)). |
| Drop | Asks first, then takes the item out of the inventory: into an actor of the Inventory Component's **Dropped Item Class**, or without one, the item is destroyed ([8.1](#81-inventory-component)). |
| Equip | Equips it in **Slot**, or with None, in one its equip rules allow, an empty one first. With **Equip In Place**, it stays where it is in the inventory. |
| Unequip | Puts it back into storage, or only ends Equip In Place. |
| Apply Capacity Upgrade | Uses a capacity upgrade the player carries ([7.11](#711-inventory-capacity-upgrade)). **At Max Capacity Reason** is what it says once the container can't grow any more. |
| Assign Shortcut | Opens its **Menu Class**, a shortcut menu, to put the item on a slot ([18.6](#186-shortcut-menus)). |
| Craft | Opens its **Menu Class**, a recipe menu that lists what the item makes ([19.5](#195-recipe-menus-what-an-item-makes)). |

The screen's **Default Actions** take an action set as well: the first one that can run is what a press set to Default Action does, such as a double-click.

### 16.3 The menu

A Widget Blueprint with parent **Inventory Item Menu Widget**, set as the screen's **Item Menu Class**. It opens on the screen's **Item Menu Layer**, or without one in its `ItemMenuStack` ([4.6](#46-the-screen)):

- **`MenuPanel`** (required): the menu itself, inside a full-screen Canvas Panel with Size To Content ticked, so it can be moved beside the item. Give the root a full-screen, hit-testable border so presses outside the menu reach it.
- `ActionPanel` (such as a Vertical Box) gets a button of **Action Button Class** for each action. `ItemNameText` and `DescriptionText` are optional.
- For prompts: `PromptPanel` with `PromptText`, `ConfirmButton` and `CancelButton`, and for counts `QuantitySlider` and `QuantityText`.
- **Placement** (Toward Center, Right, Left, As Designed or At Cursor, which opens at the cursor while the player points, and as Toward Center while they step), **Menu Gap** and **Screen Padding**, neither shown with As Designed, decide where it opens. **Outside Click** decides what a click off it does: **Close** only closes it, **Pass Through** closes it and goes on to the item under it, and **Block** does nothing, so the menu stays open until the player picks an action or goes Back. **Right Click** is **Project Default**, the default, which is Back while Right Mouse Button is in Modular UI's Extra Back Keys and Pass Through otherwise; **Back**, as in games where the right mouse button means Back; **Pass Through**, so right-clicking another item opens its menu instead; or **Ignore**. They're Modular UI context menu settings; see its guide.
- **Open Transition** fades, slides and grows the menu out of the item, and **Close Reverses Open** sends it back the same way, or **Close Transition** plays instead; animations named `OpenAnimation` and `CloseAnimation` play too. **Action Timing** runs a picked action as the menu starts closing, or once it has closed.
- To have the menu slide out from behind the item, as a drawer does, rather than appear over it: put everything the menu shows, its background included, in a widget named `MenuContent` inside `MenuPanel`, leave Menu Panel itself without a background, and tick **Slide From Behind Anchor**. Menu Panel then clips what's inside it, and Menu Content slides in from the item's side by its own size, so it seems to come out from under the item. With Placement Toward Center, it comes out of whichever side the menu opens on. Menu Panel cuts off a shadow reaching past the menu's edge too: for one, add a `MenuClip` (Modular UI's guide, under Context menus).
- Give it a **Confirm Display Name**, such as Select, and a Modular Bound Action Bar on the screen shows Back and Confirm while it's open. They're bound once, so they don't flicker or swap places as the mouse moves over the actions.
- **Confirm Style** decides how actions whose Prompt is Confirm do so, unless an action's **Confirm By** says otherwise: **Prompt** asks, and **Hold** has the player hold the action's button instead, as section 7 of Modular UI's guide describes. Give the buttons a hold time: **Hold Data** on the button, or the project's **Default Hold Data** in **Project Settings › Game › Common Input Settings**; without one, a held action asks with its prompt instead, and the log says so. **Hold Description Format**, such as `{Description} Hold to confirm.`, says it's a hold where Description Text says what the action does.

The menu closes by itself when its item leaves the inventory, and when its screen closes. As it closes, the highlight comes back to its item's cell, or to the cell aimed at last if the item went, for every input; while the player points, the spot under the still pointer then takes it, without a sound, with either Always Show Highlight setting ([14.8](#148-where-the-highlight-starts-and-comes-back)). With Always Show Highlight on, while the player steps, and while the player points with the pointer resting on the item, its item stays the one acted on until the highlight is back, so Highlight When Selected keeps it lit. An action that opens another menu in its place, such as Assign Shortcut, closes it without its Close Sound, so only the new menu's Open Sound plays. With Left Click set to Open Item Menu, the second click of a double-click on the item goes to the item, closing the menu, only when the style's Double Click does something; with Double Click None, the menu stays open.

With **Show Description On Screen**, on by default, what the highlighted action does shows in the screen's description line too, such as along the bottom of the screen, as console inventories say it; turn it off when the menu's own `DescriptionText` says it instead. Write each action's **Description** as what it does, such as "Use the item.", not what the item is.

### 16.4 The menu's buttons

**Action Button Class** is a child of **Inventory Item Action Button**, a Modular Button, so it shows the highlight with its **Highlight Style**, as every Modular Button does: the action's name in `Label` (a Common Text), its icon in `Icon`, its key in `KeyWidget`, and `ReasonText` for why it can't run. The button of an action that can't run is locked, whether it was made or placed, and shows Modular Button's **Unavailable Style**, such as a greyed-out look, and **Unavailable Highlight Style** while it's the highlight (Modular UI's guide, under Buttons, tabs, keys and meters). For actions held to confirm, it can have a `HoldFill`, an Image or a Progress Bar that fills as the button is held, with **Hold Progress Parameter**, **Completed Fill Time**, **Hold Fill Covers Padding** and **On Hold Progress**, Modular Button's, under Modular Button › Hold, and its action's key holds too. With Hold Fill Covers Padding, the fill reaches the button's edges under Unavailable Style's Button Padding as well. Whether an action confirms by a hold is checked again as the input method changes, as each has its own hold time: where the one in use has none, it asks with its prompt instead.

**Entry Button Class** is only for entries Add Entry makes: the actions go on buttons placed by their Button Name, or else on Action Button Class buttons made in `ActionPanel`, and compiling the menu notes an Entry Button Class on a menu with actions. It warns about an action that can't be listed at all, with no button placed for it and no Action Button Class or Action Panel, a Button Name that names no button in the designer, as the action then goes on a made button, and an Assign Shortcut action without a Menu Class, as it's then never offered.

### 16.5 Inventory UI Subsystem

Get it with **Get Inventory UI Subsystem** (it needs the player). Screens and widgets call it for you; call it yourself for your own controls.

| Group | Functions and events |
| --- | --- |
| Style | Set Style, Get Style |
| Holding | Begin Hold (Item, Count; 0 = whole stack: one item at a time, so another item held is put back first, with Put Back, and the item held already keeps its hold as it is), Can Begin Hold, Cancel Hold (puts the held item back, with Put Back), Rotate Held (refused, with Refused, where the held item can't turn), Can Rotate Held, Split Held, Can Split Held, Split Hovered (picks up half the hovered stack, held by the cell aimed at when that's one of its cells, or else by its middle cell), Can Split Hovered, Set Held Count, Is Holding, Get Held Item, Get Held Count, Is Held Rotated, Get Held Size, Get Held Grab Cell (the held item's cell it's held by, from its top-left as it's turned now), Is Held Item Snapped (the held item is drawn on the cells it would land on and keeps its aim: every hold but a mouse drag without Snap Held Item), Is Holding Part Of Stack (only part of its stack is held; read as On Hold Event's Picked Up fires, it tells a split from a whole pick-up). In C++, `BeginDragHold` holds an item for a mouse drag, or takes the hold over, and `IsHeldByDrag` says whether the held item is carried by one; a hold that ends while its drag goes on, such as for a right-click's Put Back, ends the drag at the end of that frame |
| Placing | Place Held (Container, Placement: on a free spot, onto a stack it joins, trading places, or with Make Room, moving the items in its way aside), Press Placement, Activate Placement, Pick Up Or Place (Count: puts the held item down, or picks up Count of the hovered item, 0 for the whole stack), Activate Aimed, Preview Placement. A press that can't put the held item down, nothing aimed at included, is refused, with On Hold Event's Refused |
| Target | Set Target, Clear Target, Get Target Container, Get Target Placement, Get Target Action, Get Target Error, Get Landing Placement, Get Landing Placement At (Container, Placement: where the held item would land aimed there, worked out as Get Landing Placement does for the target, without aiming it there; Placement as it is outside a grid, and while nothing is held), Get Target Moves and Find Target Move (Item): where Make Room would move the items in the held item's way ([15.4](#154-items-that-move-aside)) |
| Hover and selection | Set Hovered Item, Get Hovered Item (the item the highlight is on: none for an empty spot, and with Always Show Highlight off, none while the pointer is over nothing), Is Hovered Item Highlighted (whether the grid cell, slot or list entry with focus shows the highlight now: the hovered item's spot, or an empty spot, where Get Hovered Item is none; false while an item is held, and while focus is somewhere else, such as on the item's menu, where the hovered item can stay; Set Hovered Item changes the hovered item, not this; item widgets show the hover only while this is true, and only in the hovered item's own spot), Set Selected Item, Get Selected Item (the item acted on: its item menu is open, and once it closes, until the highlight shows again ([14.8](#148-where-the-highlight-starts-and-comes-back)), or another item is being chosen for it; never the highlight) |
| Highlight | In C++, cells call `ReportHighlightMoved` as they take the highlight, which broadcasts `OnHighlightMoved` (Container, Placement, bByPlayer), for the screen's Hover Item and Hover Empty Spot. Cells call `ReportHighlightShown` while they have focus, and `ReportHighlightLeft` as they lose it, unless it goes to another cell of their item, and as they're destroyed. Each broadcasts `OnHoveredItemHighlightChanged` as Is Hovered Item Highlighted changes, for the item widgets, and for inventory screens, which forget the spot they last played Hover Item or Hover Empty Spot for once the highlight goes out, so the player bringing it back there hears it again |
| Item menus | Request Item Menu, Request Default Action |
| Choosing | Begin Choosing Item (for "use this on that", such as combining), Cancel Choosing Item, Is Choosing Item, Get Choosing For |
| Transfer | Set Transfer Container, Get Transfer Container, Transfer Item, Can Transfer Item, Take All, Can Take All |
| Reset | Clear Interaction: drops the hold, the choosing, the target, the hover and the selection, with no event for the hold. In C++, a screen of your own calls `BeginInteraction` as it opens and `EndInteraction` once nothing of it shows any more instead, so it never drops what a screen opened meanwhile has selected |
| Events | On Held Item Changed, On Hold Event (for sounds), On Item Put Down, On Target Changed, On Hovered Item Changed, On Selected Item Changed, On Item Menu Requested, On Default Action Requested, On Item Chosen, On Dropped Outside ([23.6](#236-events-what-fires-when)) |

---

## 17. Numbers on items

An **Inventory Stat Widget** shows one number of an item, as text, as a bar, or both: a tag value such as a charge or a durability, a stack's count, or a number the game works out. Make a Widget Blueprint with parent **Inventory Stat Widget**, design how the number looks in it, and place it wherever an item's number should show. To show two numbers at once, place two.

### 17.1 The stat widget's parts

Each named widget is optional:

| Named widget | What it shows |
| --- | --- |
| `ValueText` (Text Block) | The number, as the stat's Format says. |
| `Bar` (Progress Bar) | How full the stat is: its value out of its maximum. Collapsed for a stat without a maximum, such as every stat with Show Max off. |
| `LabelText` (Text Block) | The stat's Label. |
| `DifferenceText` (Text Block) | How much better or worse the item is than another, which a details panel's rows show ([17.8](#178-item-details-stats-traits-and-comparing)). Collapsed otherwise. |

Anything else in the designer, such as a patch behind the number, shows and hides with the widget. In its own designer, and in the designer of a widget it's placed in, it shows as you left it.

### 17.2 Stats

**Stats**, under Inventory › Stat, lists what the widget may show, in order: it shows the **first that applies** to its item, so one spot shows whichever number an item has, such as its charge, or else its stack's count. Set it in the stat widget's Class Defaults, or on a placed copy for a spot that shows something else. For an item none of them applies to, and until it's given an item, the whole widget is collapsed, with everything in it. With **Keep Space When Empty**, it's hidden instead and keeps its room, so what's beside it stays where it is, such as a column of counts in a list's rows. While it shows a stat, its Visibility is Not Hit-Testable (Self & All Children), so it never takes the pointer from what it's drawn over.

| Stat field | Description |
| --- | --- |
| Source | **Tag Value**: a number stored on the item under a tag, shown for items that have it, their definition's included. **Stack Count**: how many are in the stack. **Custom**: a number the game works out, in Resolve Custom Value ([17.6](#176-custom-numbers-and-other-meters)). |
| Tag | The tag value shown, such as `Item.Stat.Durability`, with the bonuses of the item's attachments and sockets, so a number reads the same wherever it's shown. With a Custom source, it names the number for Resolve Custom Value. Shown while Source isn't Stack Count. |
| Count | Which items a Stack Count shows a count for: **Stacks above one**, so a single item shows none; **Items that can stack**, the default, so a single one reads 1; or **Every item**, so one that can't stack reads 1 too. Shown while Source is Stack Count. |
| Label | The stat's name, in `LabelText`. |
| Format | What `ValueText` says: `{Value}` is the value, and with Show Max, `{Max}` is its maximum and `{Percent}` how full it is, out of 100, such as `x{Value}`, `{Value}/{Max}` or `{Percent}%`. Empty leaves it to the stat widget: the value, or for a stat with a maximum, the stat widget's **Max Format**, `{Value} / {Max}` by default. |
| Show Max, Max Tag | Show Max reads what's full as well as the value: it fills `Bar`, and gives `{Max}` and `{Percent}`. For a tag value, that's the value of Max Tag, shown while Show Max is on, and without a Max Tag, or for items without it, the value the definition starts Tag at. For a stack's count, it's the most the stack holds where it is. |
| Hide When Full | Left out while the value is full, so only a spent or worn item shows it. Shown while Show Max is on. |
| Tint By Fullness, Colors | Colors `ValueText` and `Bar` by how full the value is, such as green when full and red when empty: Colors has a Low, a Partly Full and a Full color, picked by Low Fraction and Full Fraction, or blended with Blend. Off, they keep the designer's colors. Shown while Show Max is on. |
| Item Filter (under Advanced) | Only items that match show it, by their tags. Empty shows it for every item with the number. |
| Fractional Digits (under Advanced) | The most decimal places the value, its maximum and a comparison's difference show, from 0 to 3, halves rounding away from zero. |
| Hide When Zero (under Advanced) | Left out while the value is 0. |
| Lower Is Better (under Advanced) | Less is better, such as weight, so a details panel's comparison colors the difference the other way. |

### 17.3 A full stack in a color of its own

For a count that turns green once the stack can't hold more, give the Stack Count entry **Show Max**, so it knows the most the stack holds, a **Format** of `{Value}`, so the text stays the count alone, and **Tint By Fullness**. Under Colors, Full is the color of a full stack, and Partly Full that of every other: leave Low Fraction at 0.

### 17.4 Where it gets its item

An item widget, a slot or list entry, a shortcut widget, an equipped item widget and a details panel each give their item to every stat widget in their designer, each time they show another item or refresh the one they show, so a stat widget placed there needs no wiring. They look inside the user widgets placed there too, at any depth, so a stat widget can sit in a widget of your own; they don't look inside another of the five, which gives its own item. In an item widget and in a slot or list entry, a Stack Count counts what the item widget counts: what's left in its spot while part of the stack is held. In a details panel, it counts what the panel does. On a grid's designer preview, a stat widget in the item widget shows the preview item's numbers.

Anywhere else, such as on a HUD, give it the item yourself: call **Set Item** on the stat widget, or **Show Item On Stat Widgets**, of the Inventory UI Function Library, on the widget it's placed in, which gives the item to every stat widget in that widget's designer, as the five do. An unset item shows nothing. A stat widget with Stats that nothing has given an item by the frame after it's constructed, and that isn't inside one of the five, says so in the log, once for each stat widget class.

### 17.5 When it refreshes

Wherever it's placed, a stat widget works its number out again each time the inventory reports a change to its item, and each time what it's placed in shows its item again, such as when its screen opens again. It fills its named widgets every time, colors included, so a tint lasts; On Stat Changed fires only when what it shows changes. With a Custom stat in its Stats, it does so on every change to any item, as the number may come from other items. A number that moves by itself, such as a cooldown, has to be written to the item to show, such as with Set Tag Value.

### 17.6 Custom numbers and other meters

**Custom numbers.** For a stat whose Source is Custom, override **Resolve Custom Value** in the stat widget's Blueprint, under Functions › Override, or in a C++ child class: return true with the number and what's full, or false to leave the stat out. The stat's Tag says which number is asked for, so one function serves several, and Get Item is the item. What's full counts only while the stat's Show Max is on, and Item Filter, Hide When Zero and Hide When Full apply as to any other stat.

**Other meters.** `Bar` is a Progress Bar. For any other meter, such as a row of segments, use **On Stat Changed**, which gives the stat, its value and its maximum each time the widget starts showing a stat, or the stat's numbers change.

**Set Stat** fills the widget with a stat and numbers of your own, whatever its Stats say, until it's next given an item with Set Item.

### 17.7 Compile checks

Compiling a stat widget warns when its designer has none of the four named widgets and On Stat Changed isn't used, as it then shows nothing, with a note instead on a Blueprint made from a stat widget class of your own, which may show the stat in C++; and for each of its Stats with Show Max off while only `Bar` is there to show it. Both are checked where the Blueprint has a designer of its own. For its Stats, it warns about a Tag Value stat without a Tag, and notes a Custom stat while the Blueprint doesn't override Resolve Custom Value, and a stat listed after one that applies to every item, a Stack Count with Count set to Every Item, no Item Filter and no Hide When Full, as it can never show. Compiling one of the six widgets checks the Stats of each stat widget placed in its designer the same way, as a placed copy's can differ, and notes one whose Stats is empty, as it shows nothing of the item unless a graph fills it with Set Stat.

### 17.8 Item details: stats, traits and comparing

A details widget lists an item's **Stats**, each as a row of **Stat Class**, an Inventory Stat Widget, in `StatPanel`. Each entry has the fields of a stat widget's Stats: its Source, Tag, Label, Format, Show Max and the others ([17](#17-numbers-on-items)). A stat widget placed by hand shows the first of its Stats that applies; the panel makes a row for **every** stat that applies to the item, in order, and leaves out the others: a Tag Value the item doesn't have, a stat whose Item Filter the item doesn't match, and one left out by Hide When Zero or Hide When Full. The panel fills each row from the panel's Stats, so leave the Stats of the Stat Class widget empty, and a Custom stat is worked out by the Stat Class widget's Resolve Custom Value. The panel fills its rows again each time the inventory reports a change to its item, or to the equipped item it's compared with; with a Custom stat among its Stats, it does so on every change to any item, as a stat widget placed by hand does. A value reads the same in a row as on a stat widget placed by hand: with the bonuses of the item's attachments and sockets, and rounded the same way.

With **Compare With Equipped**, each Tag Value row also shows how much better or worse the item is than the one equipped where it would go, in the row's `DifferenceText`, in the Stat Class widget's **Better Color** or **Worse Color**, which a stat's Lower Is Better swaps; a difference too small to show at the stat's Fractional Digits isn't shown.

An Inventory Stat Widget placed in the panel's designer shows a stat of the panel's item by itself, from its own Stats, such as a count beside the name.

**Traits** are tags named in words, such as Two-Handed for `Item.Trait.TwoHanded`, listed in `TraitsText` with **Trait Separator** between them; traits that sockets and attachments grant are listed too. `CategoryText` shows the item definition's Category, and **Tag Colors** color `NameText` by the item's tags, such as its rarity.

---

## 18. Shortcuts

### 18.1 Shortcut widgets

An **Inventory Shortcut Widget** shows one slot of the owning player's Inventory Shortcut Component ([8.3](#83-inventory-shortcut-component)): its item, its name, its number and its key. It's only to look at, so one Widget Blueprint serves wherever a slot shows, and the slot looks the same there:

| Where | How |
| --- | --- |
| Where the slot is only looked at, such as on a HUD | Place the shortcut widget itself. It follows the player's slot, and finds it again as the player gets another pawn. |
| Where the player fills and empties the slot, such as on a bar of the inventory screen | Put it in an **Inventory Shortcut Button**, which takes the click, the drop and the right-click ([18.5](#185-a-slot-the-player-fills)). |
| Where the player picks a slot for an item | Put it in an **Inventory Shortcut Menu Entry**, for a shortcut menu ([18.6](#186-shortcut-menus)). The menu says when its entries show their slots again, so a menu that closes stays as it was, whatever the pick changed. |

| Part | Details |
| --- | --- |
| Named widgets | `ItemWidget` (your item widget, hidden while the slot is empty), `NameText` (the item's name, or Empty Text), `SlotNameText` (the slot's Display Name), `NumberText` (1 for the first slot), `EmptyMarker` (shown only while the slot is empty), `FilledMarker` (shown only while the slot has an item; see [18.2](#182-an-empty-slot-and-a-filled-slot)), `KeyWidget` (a Modular Input Key Widget: the key the player has mapped to the slot's input action, which follows rebinding; it shows on an empty slot too, unless it's placed inside `FilledMarker`), `SelectedMarker` (shown while the slot is the selected one, such as a frame on a hotbar), `Highlight` and `EmptyHighlight` (shown while the slot is lit; see [18.3](#183-a-lit-slot)) |
| Settings | **Slot Index**, or **Slot Tag** to follow a slot by its tag; inside a button or a menu's entry, theirs count instead. **Empty Text**, what `NameText` says while the slot is empty. **Item Cell Size**, **Item Cell Gap** and **Max Item Cells** size the slot to its item's cells ([18.4](#184-a-slot-as-big-as-its-item)) |
| Events | On Shortcut Changed, On Shortcut Activated (to flash it; never in a menu's entry), On Selected Changed (the slot became the selected one, or stopped being it), On Highlight Changed (the slot was lit, or put out) |
| Functions | Set Slot Index, Get Slot Index, Get Slot Item, Get Shortcuts, Set Highlighted, Is Highlighted, Is In Menu Entry. In C++, Native On Refresh shows more of the slot, and Should Refresh For decides which inventory changes refresh it |
| Compile checks | A warning when Item Cell Size is set while the designer has no Inventory Item Widget named `ItemWidget`, as it then does nothing; when `FilledMarker`, `EmptyMarker` or `ItemWidget` is placed where it can't do its work ([18.2](#182-an-empty-slot-and-a-filled-slot)); and when `Highlight` or `EmptyHighlight` is placed where a lit slot wouldn't show it ([18.3](#183-a-lit-slot)). Checked where the Blueprint has a designer of its own |

**A number of the slot's item**, such as its count, shows in an Inventory Stat Widget placed in the designer of the shortcut widget, which gives it the slot's item. Compiling the shortcut widget checks it ([17.7](#177-compile-checks)).

### 18.2 An empty slot and a filled slot

`EmptyMarker` and `FilledMarker` are opposites, with the same names and the same meaning on an Inventory Shortcut Widget and an Inventory Equipped Item Widget ([18.7](#187-equipped-item-widgets)): `EmptyMarker` shows only while there's no item and `FilledMarker` only while there is one. Each is collapsed the rest of the time and never takes the pointer. Both are optional, and each works without the other, and without **Empty Text**, which is only what `NameText` says while there's no item.

- **What goes in them.** Whatever only one of the two states shows, such as a dimmed background in `EmptyMarker` and the usual background in `FilledMarker`. Only one background is drawn at a time then, where two stacked backgrounds show one through the other for as long as the widget fades (Modular UI's guide, under Fades and stacked layers).
- **Anything inside `FilledMarker` shows only on a filled slot**, such as `KeyWidget` on an Inventory Shortcut Widget, for a key that an empty slot shouldn't show.
- **Where they go.** Side by side, never one inside the other, as each is collapsed whenever the other shows. Keep `ItemWidget` outside both: it's hidden while there's no item, not collapsed, so it keeps its space, and a slot that takes its size from it stays the same size.
- **Compile checks.** A warning for each placement that would never show, without a word: `FilledMarker` inside `EmptyMarker`, `EmptyMarker` inside `FilledMarker`, and `ItemWidget` inside `EmptyMarker`; and for `ItemWidget` inside `FilledMarker`, where it no longer keeps its space while there's no item.

### 18.3 A lit slot

`Highlight` and `EmptyHighlight` show while the slot is lit. A shortcut menu's entry lights its slot while it's the highlight; on a HUD, **Set Highlighted** is yours to call, such as for the slot of the weapon in hand. Neither pair stands in for the other: `EmptyMarker` and `FilledMarker` say what the slot holds, and `Highlight` and `EmptyHighlight` that it's lit.

| The designer has | While the slot is lit |
| --- | --- |
| `Highlight` only | `Highlight` shows, on a filled and an empty slot alike. |
| `Highlight` and `EmptyHighlight` | `Highlight` shows on a filled slot and `EmptyHighlight` on an empty one, never the two at once. |
| `EmptyHighlight` only | `EmptyHighlight` shows on an empty slot. Nothing shows on a filled one, so light it another way, such as with the Highlight Style of a menu's entry. |

`EmptyHighlight` is optional, and is for an empty slot whose lit look differs from a filled one's, such as a lit outline in place of a lit background. Like `Highlight`, it's hidden the rest of the time, which keeps its space, so nothing moves; it never takes the pointer; and in the designer it shows as you left it. A slot whose item is taken off it while it's lit changes from one widget to the other at once. For whatever the two can't do, such as dark words while the light is behind them, use **On Highlight Changed**.

Compiling the shortcut widget warns about each placement that would leave a lit slot looking unlit: `EmptyHighlight` inside `FilledMarker`, which is collapsed whenever `EmptyHighlight` would show; `Highlight` inside `FilledMarker` without an `EmptyHighlight`, as an empty slot would light nothing; `Highlight` inside `EmptyMarker`, as a filled slot would light nothing; and one of `Highlight` and `EmptyHighlight` inside the other, as the inner one would never show. `EmptyHighlight` inside `EmptyMarker` is fine. An unlit background under either one shows through it while a menu fades, so hide it from On Highlight Changed while the slot is lit (Modular UI's guide, under Fades and stacked layers).

### 18.4 A slot as big as its item

Three settings lay the slot's item out on cells, as a grid does:

| Setting | Default | Description |
| --- | --- | --- |
| Item Cell Size | 0 | Lays `ItemWidget` out on cells this size, as a grid does, upright however the item lies in its container: a 2 × 1 item is two cells wide, its icon unstretched, and the slot is one cell while it's empty. Match the grid's Cell Size. At 0, Item Widget has its icon's own size instead, for a slot of one fixed size: put it in a Scale Box set to Scale to Fit then. |
| Item Cell Gap | 0 | The space between those cells, for items bigger than one cell. Match the grid's Cell Gap. Shown while Item Cell Size is set. |
| Max Item Cells | 0 × 0 | The most cells the item covers, across and down, such as 2 × 1 for a slot that's never more than two cells wide and one tall. An item with more cells that way is drawn smaller, to fit, keeping its shape. 0 is no limit that way, so 0 × 0 shows every item at its full size. Shown while Item Cell Size is set. |

With Item Cell Size set, the slot takes its size from the item, so leave the Scale Box out: use an item widget whose `Icon` sits straight inside its Overlay, as a grid's does ([4.1](#41-item-widget)), and let the slot size to its content. Lay the slots out so that one changing size doesn't move the others, such as each in a Canvas Panel with Size To Content, or in a Size Box as big as the biggest item shown.

### 18.5 A slot the player fills

An **Inventory Shortcut Button** is a Common UI button for a slot the player puts items on and takes them off, such as on a bar of the inventory screen. While an item is held, clicking the button, pressing Accept on it or dropping a dragged item on it puts the item on the slot and puts the held item back where it was, as the slot only points at it. A drag dropped on a slot that refuses it, with On Assign Refused, puts the held item back too.

| Part | Details |
| --- | --- |
| Named widgets | **`ShortcutWidget`** (required): your shortcut widget, which shows the slot |
| Settings | **Slot Index**, or **Slot Tag** to follow a slot by its tag. **Right Click Clears** empties a slot that has an item; on an empty slot the right-click goes on, such as to Back with Right Mouse Button in Modular UI's Extra Back Keys. While an item is held, the inventory screen's Held Right Click decides, unless it's As Usual: its Put Back and Rotate answer a right-click on a slot on the screen, during a mouse drag too, and leave the slot as it is, on the screen or off it, so a slot drawn outside the inventory screen, such as on a HUD beside it, does nothing on a right-click while an item is held then ([14.2](#142-interaction-style)) |
| Events | On Assign Refused (the held item doesn't suit the slot) |
| Functions | Set Slot Index. In C++, `RightClick` does what a right-click on the slot does, which the inventory screen asks it for during a mouse drag, as Slate gives no widget a press then, and `NativeOnAssignRefused` comes before On Assign Refused |

It's a plain Common UI button: it has no Highlight Style, and doesn't follow Modular UI's highlight rule as cells and Modular Buttons do. On a menu where the keys or a gamepad can step onto it, it takes focus, but shows only what its Style's Hovered look shows while the cursor is on it, says nothing in the description line, and with Always Show Highlight on stays unlit while the pointer is elsewhere. So it suits a slot the player fills with a click or a drop. For slots the player steps through on a menu, use a shortcut menu ([18.6](#186-shortcut-menus)), whose entries are Modular Buttons.

### 18.6 Shortcut menus

The built-in **Assign Shortcut** item action opens its **Menu Class**, a Widget Blueprint with parent **Inventory Shortcut Menu Widget**, where the screen opens item menus, replacing the item menu. Without a Menu Class the action is never offered, and compiling an item menu that lists it warns about that ([16.4](#164-the-menus-buttons)). The menu lists the player's shortcut slots: picking one puts the item on it, moving it from any other slot, and picking the slot it's on already takes it off. It's an item menu, so beside the item it's a context menu like any other; for a modal picker, set Placement to As Designed, lay Menu Panel out in the middle of the screen, and give the root a dim full-screen backdrop. **Close On Pick**, on by default, closes it once a slot is picked; off, it stays open showing the slots as they are now. **Assign Hint**, **Clear Hint** and **Refused Hint** say in Description Text what picking the highlighted slot does, or that a slot refused the item, as **On Assign Refused** fires and the menu stays open. In Assign and Clear Hint, and in the two hints for a slot that's taken, below, `{Item}` is the name of the item on the highlighted slot, as in `Take {Item} off this slot.`

**A slot that's taken.** **Taken Slot** decides what picking a slot that holds another item does, while the menu's item is on a slot of its own:

| Taken Slot | What happens |
| --- | --- |
| Replace (default) | The menu's item takes the slot, and the item that was on it is left on no slot. |
| Swap | The two items trade slots, as a hotbar does when one entry is dropped on another. Where the other item doesn't suit the slot it would move to, such as one its Filter refuses, the menu's item takes the slot as Replace does. |

An item on no slot always takes the slot, with either, as it has none to give in trade. **Swap Hint**, shown while Taken Slot is Swap, is what Description Text says while picking the highlighted slot would trade the two items, such as `Swap places with {Item}.`, and **Replace Hint**, with either, while the menu's item would take the slot and leave the other item on none, such as `Replace {Item}.` Left empty, each says Assign Hint. The trade itself is the component's Assign Or Swap Item ([8.3](#83-inventory-shortcut-component)).

**The menu's entries** are made one of two ways, never both:

| Way | Set up | For |
| --- | --- | --- |
| Listed | Set **Slot Entry Class**, and name a panel `EntryPanel`, such as a Vertical Box. The menu makes one entry per slot in it, in order. Entry Panel is emptied each time the menu opens, so put no entries of your own in it. | Slots in a row or a column, however many the component has. |
| Placed | Put an entry for each slot in the designer, anywhere inside Menu Panel but Entry Panel, give each its own **Slot Index**, and leave Slot Entry Class empty. A placed entry for a slot the component doesn't have is hidden, not collapsed, so the layout keeps its shape. | A layout of your own, such as the spokes of a wheel. |

Compiling the menu warns about each way this goes wrong without a word: placed entries together with a Slot Entry Class (every slot would show twice, or, without an Entry Panel, the class does nothing); a Slot Entry Class without a panel named `EntryPanel`, or a menu with neither, as it then shows no slots; two placed entries with the same Slot Index; and a placed entry outside Menu Panel, which the menu doesn't count as one of its entries. **Get Slot Entry (Slot Index)** returns the entry showing a slot while the menu is open, such as to send a direction key straight to the entry on that side in a layout of your own.

An entry, a Widget Blueprint with parent **Inventory Shortcut Menu Entry**, is a Modular Button around an Inventory Shortcut Widget, which shows the slot, such as the one on the HUD, so a slot looks the same in both. The entry lights it while it's the highlight ([18.3](#183-a-lit-slot)):

| Part | Details |
| --- | --- |
| Named widgets | **`ShortcutWidget`** (required): your shortcut widget. Beside it, a Modular Button's own, such as `Highlight` |
| Settings | **Slot Index**, for entries placed in the menu's designer. A Modular Button's own, such as **Highlight Style**, which shows on a filled and an empty slot alike |
| Events | On Shortcut Slot Shown (Shown Slot Index, Item), such as to mark the slot the item is on already. Modular Button's On Highlight Changed |
| Compile checks | Modular Button's. An entry that shows the highlight in no way is noted while Always Show Highlight is on; one whose shortcut widget has a widget named `Highlight`, or uses On Highlight Changed, shows it |

**A slot's key.** The key an entry's shortcut widget shows in its `KeyWidget` lights that entry while the menu is open, as stepping there does, and Accept or a click then picks it, so a player who knows the slot by its key gets there at once. An entry whose shortcut widget has no `KeyWidget` shows no key, so none lights it. An input action the menu uses itself, such as its Confirm Input Action, keeps what it does there, and so does its key: where a slot has the same one, the menu's own comes first. The arrow keys and a gamepad's D-pad go on stepping through the entries, also where a slot has one of them.

**The highlighted entry is drawn over the others** while the entry sits straight in a Canvas Panel: its ZOrder there is one higher while it's the highlight, so a look that reaches past the entry, such as a glow in its `Highlight` widget, isn't covered by the entries beside it. Other panels draw their children in the designer's order, whichever is the highlight.

### 18.7 Equipped item widgets

An **Inventory Equipped Item Widget** shows what the owning player has equipped, such as the weapon in hand or the light carried, on an inventory screen or a HUD. Unlike a slot widget, it's only a readout: it takes no clicks, and can show whichever of several slots has an item, such as whatever is in either hand.

| Part | Details |
| --- | --- |
| Named widgets | `ItemWidget` (your item widget; hidden while nothing is equipped), `NameText` (the item's name, or Empty Text), `EmptyMarker` (shown only while nothing is equipped), `FilledMarker` (shown only while an item is shown; both as on an Inventory Shortcut Widget, in [18.2](#182-an-empty-slot-and-a-filled-slot)), `ActiveMarker` (shown while the item is active) |
| Settings | **Slots**: the equipment slots it shows, in order; the first with an item equipped is shown, such as a right hand then a left hand. **Active Tag**: the item is active while it has this tag, or a tag value above 0 for it, such as a state a light sets to 1 while it's on. **Empty Text** |
| Events | On Equipped Item Changed (Item, Slot), On Active Changed. In C++, Native On Refresh shows more of the item, and Should Refresh For decides which inventory changes refresh it |
| Functions | Set Slots, Get Shown Item, Get Shown Slot, Is Shown Item Active, Get Equipment Component |
| Compile checks | A warning when `FilledMarker`, `EmptyMarker` or `ItemWidget` is placed where it can't do its work ([18.2](#182-an-empty-slot-and-a-filled-slot)). Checked where the Blueprint has a designer of its own |

A number of the item shown, such as the charge a light has left, shows in an Inventory Stat Widget placed in the designer, which is given that item; compiling the widget checks the ones placed there ([17.7](#177-compile-checks)).

It follows equipping and unequipping, changes to the item itself, such as rounds fired or a light switched off, and the player's pawn changing. Slots can be equipment container slots or slots items are equipped in place to ([10.1](#101-making-an-item-equippable)).

---

## 19. Tabs and chests

What else a screen can have: tabs, the items of a chest or a backpack beside the player's, locked cells, the line along the bottom that says what to do, and a menu of recipes.

### 19.1 Pages: tabs on an inventory screen

An inventory screen can have pages, such as Map, Items and Crafting, as survival horror inventories do:

1. Add a **Modular Tab List** named **`TabList`** with a Tab Button Class, and a tab for each page, in order. Give each a **Tab Id**, such as `Items` and `Crafting`, and optionally a **Description** for the description line and a **Shortcut Input Action**, an input action that opens it directly.
2. Add a **Modular Page Switcher** named **`Pages`** holding the pages, in the same order. A Common Activatable Widget Switcher already there can be swapped with **Replace With**.
3. Set **Opening Page**, under Inventory Screen › Pages, to the index of the page the screen opens on, usually the one with the grids.

A page without items starts on its tab's **Focus Widget**, or else on its first button, slider or other control. A page with nothing that takes focus, such as a picture of a map, leaves the keys and a gamepad only what's beside the pages, so give it something to land on, such as a button for each marker.

The items work on every page that shows items, and the screen finds those by itself: a page holding a grid, list or slot widget, at any depth, inside other user widgets too, such as a crafting page with its own grid or an item box page. Changing pages while an item is held puts it back, with Put Back, to a page without items, such as a map, and to another page with items alike. In C++, override **Does Page Show Items** to decide otherwise, such as by the page's tab. Each page that shows items keeps its own highlight: coming back to one, the highlight goes back to the spot it was on there, silently, once the page is drawn, as the tab list and the screen agree on it. It shows there at once while the player steps with the keys or a gamepad, and while they point with Always Show Highlight on, so the details panel shows its item at once ([14.8](#148-where-the-highlight-starts-and-comes-back)). The page switcher brings each page in with a quick fade and a short slide from the side it comes from, and nothing on a page lights up as it slides under the cursor. Modular UI's guide, under Pages, explains why its transition replaces the Common Animated Switcher's own.

To open the screen on another page, such as a crafting key opening it on its crafting page, call **Set Start Tab** (or **Set Start Page**) as the screen is pushed, before it shows. In C++, Modular UI's `PushStreamedWidgetToLayer` takes a function that sets the widget up first:

```cpp
UI->PushStreamedWidgetToLayer(ModularUIGameplayTags::UI_Layer_GameMenu, InventoryScreenClass, /*bSuspendInput*/ true,
 [](UCommonActivatableWidget& Widget)
 {
  if (UInventoryScreenWidget* Screen = Cast<UInventoryScreenWidget>(&Widget))
  {
   Screen->SetStartTab(TEXT("Crafting"));
  }
 });
```

While the screen is open, the crafting tab's **Shortcut Input Action** opens that tab, and with the tab list's **Shortcut Toggles Screen**, on by default, pressed on that tab it closes the screen, so one key opens the crafting page, switches to it and closes it, as an inventory key does for the items. Set the same input action as the key that opens the screen on that page and as the tab's Shortcut Input Action.

With the screen's **Tab Keys Rotate Held Item**, under **Inventory Screen › Interaction**, the tab list's Next Tab and Previous Tab keys turn the held item instead of changing pages while an item is held, whichever item it is, so they never change pages mid-move: an item that can't turn answers with Can't Place. They change pages again once it's put down. Action bars show Next Tab's key named Rotate while the held item can turn and Rotate Input Action's own prompt doesn't show.

### 19.2 Chests, backpacks and other containers

Any grid, list or slot widget can show any container. Leave **Container Tag** empty and call **Set Container** with a handle:

| Container | Handle |
| --- | --- |
| A chest's storage | Chest's Inventory Component › **Get Container** (Tag) |
| A backpack's storage | Inventory Subsystem › **Find Item Container** (Backpack Item, `Container.Backpack`) |
| A worn backpack | Equipment Component › **Get Equipped Item** (`Equipment.Slot.Back`), then Find Item Container |

Dragging between widgets works without extra code: all containers share one registry. Refresh a backpack grid when the backpack changes, from **On Item Equipped** and **On Item Unequipped**.

For a chest, call the screen's **Set Transfer Container** with the chest's container each time it opens. The Transfer and Take All actions, Shift-clicks and the Transfer item action then move items between it and the player. Items taken from the chest go into the player's storage as the player's Inventory Component takes items, so a capacity upgrade in a chest is applied, not stored.

### 19.3 Locked cells and Player Access

Widgets show containers as their capacity and Player Access say ([6.7](#67-capacity-storage-that-grows), [6.8](#68-player-access)):

- **Locked cells and slots** are disabled: they draw with the button style's Disabled look, and the `LockedMarker` if the cell has one, can't be clicked and never take the highlight: the keys and a gamepad skip them, the arrow keys, the D-pad and the stick never step a held item onto one, and the pointer over one is as over a gap. While an item is held, the pointer still aims it at a locked cell, where it's refused with Out Of Bounds and its hint, and a press there leaves the highlight where it was. **On Cell Locked Changed** fires as they lock and unlock, such as to play an unlock animation as an upgrade is picked up.
- **A grid widget always draws whole rows**: its layout's Grid Size, plus each row the grid has grown into ([6.7](#67-capacity-storage-that-grows)). Growing With Upgrades, a 4 × 2 grid given two more cells shows a third row, its first two cells usable and its last two disabled. Rows it hasn't grown into aren't drawn, so the widget grows downward as the grid does.
- **A grid growing To Fit Items** also draws a free row below its last, or as many as the held item is tall, so the player always has somewhere to put an item down. Its rows come and go as items do.
- **How cells look** is up to the cell's button style: empty cells use its normal looks and disabled cells its Disabled look, such as a cross on a dark tile for an empty cell and a plain darker tile for one not added yet. A `LockedMarker`, such as a padlock, is optional.
- A held item keeps out of rows that are wholly locked, as it keeps inside the grid's edges, and can't be turned into a shape that only fits the locked part. Stepped in a grid with the arrow keys, the D-pad or the stick, it never covers a locked cell: each press moves it to the next spot that way that covers none ([14.5](#145-stepping-a-held-item)). The pointer, Tab and Shift+Tab can still aim it partly over locked cells in a row that isn't wholly locked, and a turn, or arriving from outside the grid, can leave it over some, where it's refused with Out Of Bounds and its hint until it moves off them.
- **Player Access** decides what the player can pick up and where they can put it: items in Put Only and Read Only containers can't be picked up, and nothing can be put into Take Only and Read Only containers. Lists that can't be put into show no empty entry. Item menus still open for every item.
- **Preview Added Cells** shows a grid grown by upgrades in the designer, its disabled cells included.

### 19.4 The description line

The line along the bottom of a console inventory says what the player can do right now. It never says what an item is: the details panel shows that ([17.8](#178-item-details-stats-traits-and-comparing)), so while the player browses the items, the line is empty. An inventory screen has Modular UI's description line: a Text Block named **`DescriptionText`**, optionally inside a **`DescriptionPanel`**, which hides while there's nothing to say. It says, the first that has something:

| What it says | When | From |
| --- | --- | --- |
| What the highlighted option of an item menu does, such as "Use the item.", or why it can't run | An item menu is open over the screen | The action's **Description**, said by the menu, with its **Show Description On Screen** |
| What picking the highlighted recipe does, such as "Craft Handgun Ammo.", or why it can't be made | A recipe menu is open | The recipe menu's **Recipe Description**, or its Uncraftable Reasons ([19.5](#195-recipe-menus-what-an-item-makes)) |
| Why the held item can't go where it's aimed | An item is held over a spot it can't go | **Invalid Hints** by reason, else **Invalid Hint**, such as "Not enough space." for No Space, which with Make Room means the items in the way have nowhere to go, and "Something's in the way." for Occupied, which with Make Room means nothing can move aside |
| Where to put the held item, such as "Select an area to place this item." | An item is held | **Move Hint** |
| Which item to choose, such as "Select an item to combine with." | An item is being chosen for another, such as after Combine | **Choose Hint** |
| What a highlighted button does | A Modular Button is the highlight, such as a Sort button, or the pointer is on a tab while nothing on the screen shows the highlight | Its **Description** |
| What the screen is for | Nothing else says anything | **Default Description**, empty for most inventories |

A grid cell, slot or list entry showing the highlight takes the line and says nothing in it, so a button's description isn't kept while the player browses the items, empty spots included. A Blueprint screen can add its own modes with Modular UI's **Show Description**, such as "Select a slot." while it waits for one, and give the line back with empty text.

Descriptions and hints say what to do; details say what something is. A tooltip is a box beside the cursor, an item widget's **Mouse Tooltip Class**, and a message is something gameplay says that comes and goes, such as "Not enough space.", shown by Modular UI's message feeds. See Modular UI's guide for the description line on other screens, such as an options menu.

### 19.5 Recipe menus: what an item makes

A recipe menu lists what an item can be crafted into, as survival games' Combine does: each recipe that takes the item, with what it makes, how many of that the player has, how many times it can be made now, and what it takes. Picking one crafts it, taking from the item the menu is for first.

**It's optional.** Nothing opens a recipe menu unless an item menu has a **Craft** action with a **Menu Class**. To combine the classic way instead, with the player picking the second item in the inventory, run the Inventory UI Subsystem's **Begin Choosing Item** from an action of your own, and in **On Item Chosen** craft the recipe of **Get Recipes Using** that takes both items, with the Inventory Component's **Craft Preferring** and the two items preferred. The screen's **Choose Hint** says what to do meanwhile. A game can offer both, such as the list for what recipes make and choosing for anything else, as an action that decides per item.

**The action.** Add a **Craft** item action to your item menu ([16](#16-item-menus)), and set:

| Field | Description |
| --- | --- |
| Display Name, Description | Such as Combine, and "Combine items to make something new." |
| Menu Class | Your recipe menu. It opens where the screen opens item menus, replacing the item menu. |
| Recipe Book | The recipes it offers. None uses the menu's own Recipe Book. In C++, override `GetRecipeBook` to find them elsewhere, such as on the player. |
| Context Tags | Tags the recipes are checked with, such as the station the screen is open at. |
| Only When Craftable | Offered only while one of the item's recipes can be made now. Off, it's offered while the item takes part in any. |

**The menu.** A Widget Blueprint with parent **Inventory Recipe Menu Widget**. It's an item menu ([16](#16-item-menus)), so it has `MenuPanel` and can open beside the item, or in the middle of the screen with Placement As Designed over a dim backdrop.

- **`RecipePanel`** (such as a Vertical Box, inside Menu Panel): gets a **Recipe Entry Class** entry for each recipe. Leave it empty. Compiling the menu warns while it has no Recipe Panel or no Recipe Entry Class, as it then lists nothing.
- `ItemNameText`: the item's name, as a header. `DescriptionText`, optional: what picking the highlighted recipe does, or why it can't be made, which the screen's description line says too.
- `OutputItem`, `OutputIcon`, `OutputNameText`, `OutputDescriptionText`: what the highlighted recipe makes, such as a details panel beside the list. They empty while no recipe shows the highlight, such as while the pointer is over nothing with Always Show Highlight off; **On Recipe Highlighted** fires as a recipe becomes the highlight, and the menu's On Entry Highlighted with no entry as none is.

| Setting | Description |
| --- | --- |
| Recipe Book, Context Tags | The recipes it lists when whoever opens it gives none, and tags they're checked with on top of the action's. |
| When Uncraftable | **Show Disabled** lists recipes that can't be made now, with why, so the player sees what the item could make; **Hide** leaves them out. |
| Craft Prompt, Craft Prompt Text, Craft Prompt Confirm Label | What picking a recipe asks first: nothing, crafting it once; Confirm; or Quantity, how many times, from one to as many as can be made. `{Item}`, `{Count}` and `{Max}` are filled in. Craft Prompt Text and Craft Prompt Confirm Label show while Craft Prompt asks something. |
| Close On Craft | The menu closes once a recipe is crafted. Off, it stays open with the new counts. It always closes once its item is used up. |
| Recipe Description | What the description line says for a recipe that can be made: what picking it does, "Craft {Name}." by default. `{Name}`, `{Count}`, `{Held}` and `{Craftable}` are filled in, and `{Description}`, though what it makes belongs in `OutputDescriptionText`. |
| Uncraftable Reasons, Uncraftable Reason | What it says for one that can't, by reason, such as "Not enough materials." for Missing Ingredients and "Not enough space." for No Space. |
| Max Craft Times | The most times one recipe is counted, and crafted at once. **On Recipe Crafted** says how many times the recipe was crafted in its Times, so never more than this, whatever Craft Recipe was asked for. |

**The entry.** A Widget Blueprint with parent **Inventory Recipe Menu Entry**, a Modular Button, so it shows the highlight with its **Highlight Style**, as every Modular Button does. Each named widget is optional: `OutputItem` (an Inventory Item Widget showing what it makes, in a Scale Box), `OutputIcon`, `NameText` (a Common Text), `OutputCountText` (such as x10, in **Output Count Format**), `HeldText` (how many the player has, in **Held Format**), `CraftableText` (how many times it can be made now, in **Craftable Format**), `ReasonText`, and **`IngredientPanel`** (such as a Horizontal Box) with an **Ingredient Class** widget for each ingredient and an **Ingredient Separator Class** widget, such as a plus sign, between them. A recipe that can't be made locks its entry: it can still be highlighted, so the player sees why, and a press on it makes nothing and says why again. It shows Modular Button's **Unavailable Style**, such as a greyed-out look, and **Unavailable Highlight Style** while it's the highlight (Modular UI's guide, under Buttons, tabs, keys and meters).

**The ingredient.** Parent **Inventory Recipe Ingredient Widget**: `ItemWidget` or `Icon`, `NameText`, `CountText` in **Count Format** (`{Count}` needed, `{Held}` held, such as `{Held}/{Count}`), tinted **Missing Color** while there isn't enough, unless **Tint When Missing** is off, and `ToolMarker` for tools, which are needed but kept. What it shows for an ingredient is its **Display Item** ([7.7](#77-recipe)).

For example, a recipe turning scrap and gunpowder into handgun ammo: Ingredients Scrap × 1 and Gunpowder × 1, Outputs Handgun Ammo × 10. The scrap's recipe menu lists Handgun Ammo x10, how much handgun ammo the player carries, and Scrap 1 + Gunpowder 1, with every other recipe that takes scrap below it.

---

## 20. Editor tools

| Tool | Where |
| --- | --- |
| Add › Inventory | Content Browser **Add** menu ([20.1](#201-add--inventory)) |
| Create Inventory Item | Right-click static meshes or textures ([20.2](#202-create-inventory-item)) |
| Generate Item Icons, Edit Item Icon, Icon Styles | Right-click item definitions; **Edit Item Icon...** in an item's details; **Icon Style** under Add › Inventory ([20.3](#203-item-icons)) |
| Documentation, Icon Studio, Generate All Item Icons, Message Log, Settings | The **Modular Inventory** menu on the Level Editor toolbar ([20.11](#2011-the-modular-inventory-menu-and-this-guide)) |
| Asset Manager setup | By itself, once the project has an item definition ([20.7](#207-asset-manager-setup)) |
| Cosmetics Create button, Icon preview, Footprint | An item definition's details ([20.4](#204-item-definition-details)) |
| Drop Rates | A loot table's details ([20.6](#206-loot-table-drop-rates)) |
| Validation | On save, and right-click › **Validate Assets** ([20.9](#209-data-validation)) |

Tools that skip or fail on some assets list them in **Window › Message Log › Modular Inventory**, also **Message Log** in the toolbar menu. Click an asset's name there to find it.

### 20.1 Add › Inventory

The plugin's asset types have their own entry under **Inventory** in the Content Browser's **Add** menu and in the right-click menu: Item Definition, Item Cosmetics, Container Layout, Stack Rules, Equip Rules, Loot Table, Recipe, Recipe Book, Icon Style. Only an **Inventory Item Action Set** isn't there: make it with **Add › Miscellaneous › Data Asset** ([16.1](#161-actions)).

### 20.2 Create Inventory Item

![Create Inventory Item turns a mesh and a texture into an item definition and its cosmetics](Docs/Images/create-item.png)

1. Select one or more **Static Meshes** and/or **Textures** in the Content Browser.
2. Right-click and choose **Create Inventory Item**.
3. For each asset, an item definition and its cosmetics are created in the same folder and selected.
   - Meshes become the **World Mesh** and textures the **Icon**.
   - Selecting exactly one mesh and one texture makes a single item with both.
   - Items made from a mesh alone get a generated icon ([20.3](#203-item-icons)). Turn this off with **Generate Icons For New Items** ([20.8](#208-settings)).
   - Names follow the Naming settings. With the defaults, `SM_FlashlightBattery` gives `DA_FlashlightBattery` and `DA_FlashlightBattery_Cosmetics`, and the Display Name "Flashlight Battery".
4. The new assets are unsaved. Fill in the rest, then **Save All**. Moving them to another folder is fine.

### 20.3 Item icons

Inventory widgets stretch an icon over the item's cells, so a 1 × 3 item needs an icon three times as tall as it is wide. The icon generator renders the item's **World Mesh** in exactly that shape, with a transparent background, in the look of its Icon Style.

| Action | Where | What it does |
| --- | --- | --- |
| Icon Studio | The Modular Inventory toolbar menu | Opens the Icon Studio, described below, on the item it showed last. |
| Edit Item Icon... | Right-click one or more item definitions, or **Edit Item Icon...** in an item's details | Opens the Icon Studio on the item. With several, the studio's list shows only those until you clear that there. |
| Generate Icon | The Icon Studio, under the preview | Renders the item shown, with its settings in the studio. |
| Generate All | The Icon Studio, under the list, while items have changes there | Generate Icon for every item with changes in the studio, each with its own settings there. |
| Generate Item Icons | Right-click one or more item definitions | Renders an icon for each item, with the settings its icon was generated with. |
| Generate All Item Icons | The Modular Inventory toolbar menu | Generate Item Icons for every item in the project, such as after changing Pixels Per Cell. |
| Update Icons | The Style tab of the Icon Studio | Generate Item Icons for every item whose generated icon uses the style shown there, such as after changing that style. |

The two in the Icon Studio's preview and list use the settings you changed there. The other three use the settings each icon was generated with, so a change made in the studio and not generated yet isn't in the icons they make: it stays in the studio, still waiting for Generate Icon.

**Generate All Item Icons** and **Update Icons** go through every item in the project, and **Generate All** through every item with changes, so they aren't available while the game is playing in the editor.

**What gets made**

- A texture named like `T_FlashlightBattery_Icon`, next to the item's cosmetics or in the **Icon Folder**, assigned to the cosmetics' **Icon**.
- Its size is the item's cells times **Pixels Per Cell**: a 1 × 3 item gets 128 × 384 pixels by default.
- It uses the texture settings for UI: UserInterface2D compression and the UI texture group. It has mipmaps, so it stays clean when drawn much smaller, such as in a shortcut slot.
- The changed assets are left unsaved, like any other edit.
- Before rendering a mesh, the generator waits until it can be drawn as it looks: the mesh built, every shader its materials need compiled, and every texture they use fully loaded. That way icons don't come out with the default material or low-resolution textures, but the first icons of a session, or of meshes nobody has opened yet, can take a while.
- The patterns a style's Wear and Grain draw aren't random: they come from the item's asset name. An item gets the same pattern every time it's generated, on any machine, and items with other names get other patterns. Renaming the item changes its pattern.

**Generated and hand-made icons**

- A generated texture remembers what it was made with: how its item was framed, and what the item has of its own under This Item in the Icon Studio, which is the style it picked, its Saturation and its Kept Colors. Generating again re-renders it with its style and the settings as they are now, but with the same framing and the same things of its own, so every item keeps its angle.
- Any other texture is hand-made, and the tools never change it. Generate Item Icons skips items with hand-made icons, and items whose cosmetics have **Generate Icon** turned off. **Generate Icon** in the Icon Studio makes a new texture and switches the item to it, turns the cosmetics' Generate Icon back on, and leaves the hand-made texture as it is. **Generate All** does the same for each item it generates.
- What a texture remembers is stored as editor-only data on the texture and isn't packaged.

**Icon Styles**

An **Icon Style** is an asset that holds a look for generated icons: how the camera sees the mesh, how it's lit, and what's done to the picture afterwards. Icons that share a style share its look, and change together when it changes, once they're generated again. Make one with **Add › Inventory › Icon Style**, or with **Create Icon Style...** in the Icon Studio, which is there while the icon it shows has the built-in look. Styles are for the editor only: they aren't packaged, and nothing in the game reads them.

An icon uses the first of these that there is:

1. the **Style** picked for its item under This Item in the Icon Studio;
2. the project's **Default Icon Style** ([20.8](#208-settings));
3. the built-in look, which is every setting below at its default: a plain render in full color, with no shadow.

A new style has every setting at its default, so it changes nothing until you edit it. Open a style like any asset, or edit it under the Icon Studio's Style tab, where the preview follows every change.

| Group | Setting | Default | What it does |
| --- | --- | --- | --- |
| Camera | Field Of View | 15 | Lower looks flatter, closer to an orthographic camera. |
| Camera | Padding | 0.06 | Empty space kept around the mesh, as a fraction of the icon. |
| Camera | Default Rotation | Roll 20, Pitch 0, Yaw 120 | How new icons turn the mesh. The camera looks along X with Z up, so this shows a mesh modelled facing X from three-quarters, top tipped toward the camera. An icon that already exists keeps its own rotation, and so does an item the Icon Studio has shown since the editor started: only **Reset Framing** gives them this one. |
| Lighting | Exposure | 1 | How bright the whole picture is: 2 is twice as bright. |
| Lighting | Ambient Intensity | 1 | Soft light from every direction, like an overcast sky. Lower leaves the sides the lights don't reach darker. |
| Lighting | Lights | key, fill, rim | Each light shines one way everywhere, like the sun, and casts no shadow. **Direction** is seen from the camera: Yaw 0 shines away from it, Yaw 90 to the right, Pitch -90 straight down. Each also has an **Intensity** and a **Color**. |
| Surface | Occlusion | 0 | Darkens the parts of the mesh that are tucked in behind or under others, such as under a handle, as dirt and shade do. |
| Surface | Cavity | 0 | Draws thin dark lines into the creases of the mesh, such as seams, grooves and where two parts meet. |
| Surface | Edge Highlight | 0 | Draws thin light lines along the outward edges of the mesh, as paint worn off its corners would show. |
| Surface | Rim | 0 | Above 0, lightens the parts of the mesh that face away from the camera, so its outline glows. Below 0, darkens them instead. |
| Surface | Wear | 0 | Roughens the picture as use would: patchy stains, grime around the creases, chipped edges and a few scratches. It chips what Edge Highlight draws and gathers around what Cavity draws. |
| Surface | Wear Size | 8 | How large Wear's stains and scratches are, in icon pixels. Shown while Wear is above 0. |
| Color | Saturation | 1 | How much color the icon has: 1 leaves it as it is, 0 is black and white, 2 is twice as vivid. An item can have its own, and keep single colors, under This Item in the Icon Studio. |
| Color | Darkest Color | black | What the icon's black becomes. A dark color rather than black gives it a faded, printed look, tinted that color in its darkest parts. |
| Color | Brightest Color | white | What the icon's white becomes. A light color rather than white dims its brightest parts and tints them that color. |
| Tone | Auto Levels | 0 | Stretches each icon's own brightness so its darkest part is black and its brightest white. 1 does it fully, so dark meshes and light ones come out equally readable; 0 leaves them as lit. |
| Tone | Brightness | 0 | Lightens or darkens the middle tones, and leaves black and white where they are. |
| Tone | Contrast | 0 | Above 0, pushes dark tones darker and light ones lighter. Below 0, pulls both toward grey. |
| Finish | Local Contrast | 0 | Brings out the mesh's larger shapes by adding contrast between neighbouring areas, without changing the icon as a whole. |
| Finish | Sharpen | 0 | Crisps up fine detail, which icons lose when they're drawn small. |
| Finish | Grain | 0 | Speckles the icon like a photograph's grain, strongest in its middle tones. |
| Finish | Grain Size | 1 | How large the speckles are, in icon pixels. Shown while Grain is above 0. |
| Shadow | Draw Shadow | off | Bakes a soft shadow of the mesh into the icon, under it, so items stand out on any tile. Icons get a little more room around the mesh for it. The four settings below are shown while it's on. |
| Shadow | Shadow Color | black, alpha 0.85 | The shadow's color. Its alpha is how dark the shadow is where it's thickest. |
| Shadow | Shadow Softness | 10 | How far the shadow fades out, in icon pixels. 0 gives a hard edge. |
| Shadow | Shadow Spread | 2 | Grows the shadow by this many icon pixels before it's softened, so it hugs the mesh like a dark outline. |
| Shadow | Shadow Offset | 0, 2 | Moves the shadow, in icon pixels: X to the right, Y down. |

How the groups work together:

- **Camera** and **Lighting** set up the pictures taken of the mesh. Everything else works on those pictures afterwards, in this order: Surface; Saturation; Auto Levels, Brightness, then Contrast; Darkest Color and Brightest Color; Local Contrast, Sharpen, then Grain; and the shadow last.
- So Auto Levels evens out whatever Lighting and Surface left dark or bright. Darkest Color and Brightest Color come after Contrast, so no amount of Contrast pushes the icon past them. Local Contrast, Sharpen and Grain come later still, so their detail and speckles can go a little past those two colors. The shadow is never tinted or speckled.
- **Surface** follows the shape of the mesh: how far each part is from the camera and which way it faces, normal maps included. It doesn't read colors, so a crease that's only painted into a texture isn't found. Where the renderer can't tell which way the surface faces, such as with forward shading, that's worked out from the distances instead, which is a little rougher.
- **Wear** leans on two of its neighbours: its chipped edges are what's left of Edge Highlight's lines, so they show only while Edge Highlight is above 0, and its grime gathers in Cavity's lines, so it shows only while Cavity is above 0. Its stains and scratches show either way.
- Wear Size, Grain Size and the shadow's Softness, Spread and Offset are in icon pixels, so they don't follow **Pixels Per Cell**: after doubling Pixels Per Cell, double them for the same look. The lines Cavity and Edge Highlight draw, the grime Wear gathers around them and what Sharpen crisps are a few pixels wide whatever the icon's size, with no setting for it, so they look finer on larger icons.
- What's left at its default costs nothing. An icon whose style and item change nothing in Surface, Color, Tone and Finish is rendered exactly as icons were before styles existed.

**Icon Studio**

The Icon Studio frames, styles and generates item icons, in a tab that docks like any other. **Icon Studio** in the Modular Inventory menu opens it on the item it showed last, and **Edit Item Icon...** opens it on the selected item. Every item in the project is listed beside the preview, so one click shows another, and what you change for an item stays in the studio when you show another item or close the studio.

| Part | Where | What's in it |
| --- | --- | --- |
| Header | Along the top | **Save**, **Browse**, which shows the item in the Content Browser, and **Search items** |
| List | Left | Every item, and **Generate All** while items have changes |
| Preview | Middle | The icon, what it's shown on, **Compare**, the state of the item's icon, **Revert** and **Generate Icon** |
| Settings | Right | The tabs **This Item**, **Style** and **Project** |

Drag the line between two columns to share the width out differently. Each column keeps a width it can be used at, and clips what doesn't fit rather than drawing it over the next column.

The list, on the left:

- Every item definition in the project, in order of name. Each row has the item's icon, its name and a mark: a blue dot (●) while the item has changes in the studio that its icon doesn't have yet, or a ring (○) while it has no icon. The item shown is highlighted. Hover over a row for the item's path and the state of its icon.
- Items and their icons load in the background, so the list appears at once and fills in without making the editor wait. It looks again every 2 seconds for items added, renamed or deleted.
- **Search items** lists only the items whose names have every word you type, in any order, ignoring case. Enter shows the first.
- **Edit Item Icon...** on several items lists only those, under **Opened items (N) ×**. Click that to list every item again.
- Under the list, while items have changes, **Generate All** generates the icon of each of them with its own settings in the studio, in one progress window. Its tooltip names them.

The preview, in the middle:

- It's the real icon, at its exact shape, and follows every change made on the right. **Drag** to turn the mesh, **right-drag** to move it, and **scroll** to zoom. Hold **Shift** while dragging to turn it in steps of 15°.
- **Icon** and **In Inventory** choose what the preview shows. Icon is the icon as large as it fits, to frame it. In Inventory is the icon on a grid, at the size an inventory draws it: on the project's **Inventory Preview Widget** ([20.8](#208-settings)), which is a grid widget of your own, with its cells and its item widget, or on a plain grid with cells of 64 pixels while that setting is empty, or while its widget is abstract or can't be loaded, which the line under the preview then says. The grid is one cell larger than the item on every side.
- The three swatches beside them, dark, grey and light, change what's behind the icon, to judge it on the kind of tile it will sit on. They change the preview only, never the icon. In the In Inventory view they color the plain grid's cells; a grid widget of your own draws its own.
- The line under the preview says what the mouse does. Its tooltip lists every key.
- When there's nothing to show, the preview says why: no item is picked, the item no longer exists, or it has no cosmetics or no World Mesh, with **Open Item** or **Open Cosmetics** to give it one. The first time a mesh is shown, the preview says **Preparing** while the editor makes the mesh ready to draw, which can take a while for a mesh nobody has opened yet, as What gets made says above.
- The bar at the bottom says the state of the item's icon: **Up to date**, **Changes not generated**, **Not generated yet**, **Hand-made icon**, **No World Mesh** or **Item no longer exists**. Its tooltip says what Generate Icon will do: create a texture, create a new one and leave a hand-made icon as it is, or update the item's generated icon.
- **Revert** puts everything under This Item back to what the item's generated icon was made with, or, for an item without one, to what it had when the studio first showed it. It can be clicked while the item has changes.
- **Generate Icon** renders the icon as the preview shows it and writes it to the item's icon texture, which is left unsaved until **Save**. Nothing is written before that.
- The preview follows the item: change its size, its World Mesh, or a material or texture the mesh uses, and the preview updates.

**Compare**, beside Icon and In Inventory, shows a reference beside the item: to match one item's icon to another's, or to see a change against the icon as it is, before you generate it. It changes no icon.

- In the Icon view, the reference is on the left, and the item on the right as **Generate Icon** would make it. Both are drawn as if each had the cells of the larger of the two, so a cell is the same size on both sides: beside a 2 × 1 item, a 1 × 1 item is half as wide. Only the right side takes the mouse and the keys.
- The reference is the item's icon as it is now, generated or hand-made, captioned **SAVED ICON** and drawn on the item's cells, as an inventory draws it. While the item has no icon, the left side says so.
- **Pin**, above the item, makes that item, with its settings as they are at that moment, the reference instead, captioned **PINNED · DA_Torch**. It stays while you show other items, so you can match each of them to it. It's drawn with its style as the style is now, so a change to the style shows on both sides. **Pin** again replaces it, and **Unpin** goes back to each item's own icon. The pin lasts until the editor closes, or until its item is deleted.
- While the item shown is the one pinned, **Restore** puts its settings back to those it had when it was pinned. Ctrl+Z undoes it.
- In the In Inventory view, both go on one grid: the reference, one empty cell, then the item, with one empty cell all round. The line under the preview says which is which. **Pin**, **Unpin** and **Restore** are in the Icon view.

The settings, on the right, are under three tabs. Each tab has a color of its own and a line that says how far a change under it reaches:

| Tab | What's in it | What a change here changes |
| --- | --- | --- |
| This Item | **Reset Framing**, **Rotate 90°** and **Pick Kept Color**; **Rotation**, **Zoom** and **Offset**, which frame the mesh; **Style**; **Saturation**; **Kept Colors** | This item's icon alone, once you click **Generate Icon**. Until then they're kept in the studio only. |
| Style | The name of the style the item's icon uses, whether it's the item's own or the project's default, and how many generated icons use it; **Update Icons** and **Browse**; every setting of the style, as in the table above. The name says **Built-in look** when there's no style | Every icon that uses the style, once those icons are generated again, which **Update Icons** does. The tab edits the style asset itself: a star after the tab's name and the style's means the style isn't saved yet. The built-in look can't be edited: **Create Icon Style...** makes a style, where you choose, and makes it the project's Default Icon Style. |
| Project | **All Settings...**; **Default Icon Style**, **Pixels Per Cell**, **Supersampling** and **Inventory Preview Widget**, from the project's settings ([20.8](#208-settings)) | Every generated icon in the project, once the icons are generated again, except Inventory Preview Widget, which changes no icon. Changes are written to `Config/DefaultEditor.ini` at once, as the Project Settings window writes them. **All Settings...** opens that window. |

Under This Item, **Reset Framing** puts the mesh back the way a new icon frames it, and **Rotate 90°** turns it a quarter of the way round in the picture, to stand a long item up or lay it down. **Pick Kept Color**, then a click on the mesh, adds the color clicked to the item's Kept Colors, described below. The preview shows the mesh's own colors until the click. **Cancel Pick**, or Esc, leaves it.

**Keys**

Keys work where the keyboard is. A click on the preview gives it the keyboard, and the studio also gives it the keyboard as it opens and on **Pick Kept Color**. A click on a row of the list gives that row the keyboard.

| Where the keyboard is | Key | What it does |
| --- | --- | --- |
| The preview | F | Reset Framing |
| The preview | R | Rotate 90° |
| The preview | Hold C | Shows the reference instead, marked with what it is: **Saved icon**, or **Pinned · DA_Torch** while an item is pinned |
| The preview | Enter | Generate Icon |
| The preview | Esc | Leaves Pick Kept Color |
| The preview | Page Up, Page Down | Shows the item before or after this one in the list as it's shown, going round at either end |
| The preview | Ctrl+Z; Ctrl+Y or Ctrl+Shift+Z | Undo; redo |
| A row of the list | Up, Down | Shows the item above or below |
| A row of the list | Page Up, Page Down | Shows the item ten rows up or down |
| A row of the list | Home, End | Shows the first or the last item |
| The search box | Enter | Shows the first item listed |
| Anywhere in the studio | Ctrl+S | Save |

A whole drag is one step to undo, and so is a run of the wheel. The steps are the editor's own, so one made on an item stays in the editor's history after you show another item: undoing it then changes the item it was made on.

**Where changes are kept, and Save**

| What you change | Where it's kept | How it's kept for good |
| --- | --- | --- |
| This Item's settings, for each item | In the studio, until the editor closes. Showing another item, or closing the studio, keeps them | **Generate Icon** writes them into the icon texture, and **Save** saves that |
| The style, under Style | In the style asset itself, which the change leaves unsaved | **Save**, or any of the editor's saves |
| The project's settings, under Project | `Config/DefaultEditor.ini`, written at once | Nothing more to do |

**Save** in the header saves the assets the studio changed that aren't saved yet: the icon textures it generated, the cosmetics that got a new texture, and the style under the Style tab. It says how many there are, as in **Save (3)**, and its tooltip names them.

The two marks mean two things. A blue dot (●) beside an item in the list means the studio's settings for it aren't in its icon yet: **Generate Icon** or **Revert** clears it. A star after the Style tab's name, and the style's, means the style isn't saved yet, as on the editor's own asset tabs: **Save** clears it.

Closing the editor doesn't warn about changes that were never generated, so generate the icons you want to keep, such as with **Generate All**, before you quit.

The studio opens again as you left it: the same view, backdrop, Compare on or off, tab and item, remembered for each project and each user.

**What one item has of its own**

A style's Saturation is for every icon that uses it. Under This Item, one item can differ:

- **Style** gives the item a style other than the project's Default Icon Style. Empty uses the project's.
- **Saturation**, once its checkbox is ticked, is used for this item's icon instead of its style's Saturation.
- **Kept Colors** are colors this item's icon keeps, whatever Saturation takes out of the rest, such as the colored band that tells two medicines apart on a black and white icon. **Pick Kept Color** adds one by clicking it on the mesh. Each has a **Color**; a **Range**, which is how unlike Color a color may be and still be kept: 0.1 keeps colors close to it, 0.3 its neighbours too, such as orange with red, and 1 every color; and a **Saturation**, which is how much color the kept parts have: 1 is as the mesh shows them, 2 twice as vivid, 0 none.
- A color is told by where it is around the color wheel, so its lighter and darker shades are kept with it, while greys, black and white have no color to keep. It's looked for in the mesh's own colors, before the style changes them. Where two Kept Colors overlap, the later one in the list decides.

**How an icon is framed**

1. The mesh is turned by the item's **Rotation**. An icon's first framing turns the mesh by its style's **Default Rotation**, and long meshes also to lie along the long side of their cells. That framing is made when the item's first icon is generated or when the Icon Studio first shows the item, and again on **Reset Framing**.
2. The camera fits what's visible of the mesh to the icon, keeping the style's **Padding** around it, and room for the style's shadow when it draws one.
3. The item's **Zoom** and **Offset** adjust the result.

The fit depends on the style's Field Of View, Padding and shadow, so changing those moves the mesh a little in every icon that uses the style, while each icon keeps its own Rotation, Zoom and Offset.

**Two example styles**

Each table lists what to set; what isn't listed stays as a new style has it. They're starting points, to adjust in the Icon Studio on your own meshes. Their sizes in icon pixels suit 256 Pixels Per Cell. At 128, halve Wear Size and the shadow's Softness, Spread and Offset, and set Grain Size to 1.

A worn black and white look, for light tiles:

| Group | Setting | Value |
| --- | --- | --- |
| Lighting | Ambient Intensity | 0.27 |
| Lighting | Lights | Two, both white: Pitch -34, Yaw 65, Intensity 4, and Pitch -17, Yaw -150, Intensity 2.5 |
| Surface | Occlusion | 0.8 |
| Surface | Cavity | 0.8 |
| Surface | Edge Highlight | 0.3 |
| Surface | Wear | 0.7 |
| Surface | Wear Size | 8 |
| Color | Saturation | 0 |
| Color | Darkest Color | sRGB hex `120F0D` |
| Color | Brightest Color | sRGB hex `BDB3A3` |
| Tone | Auto Levels | 1 |
| Tone | Brightness | -0.15 |
| Tone | Contrast | 0.45 |
| Finish | Local Contrast | 0.7 |
| Finish | Sharpen | 0.4 |
| Finish | Grain | 0.75 |
| Finish | Grain Size | 1.4 |

A clean look in full color with a drop shadow, for any tile:

| Group | Setting | Value |
| --- | --- | --- |
| Lighting | Ambient Intensity | 1.8 |
| Lighting | Lights | Two, both white: Pitch -47, Yaw 39, Intensity 1.1, and Pitch -10, Yaw -50, Intensity 0.35 |
| Surface | Occlusion | 0.4 |
| Tone | Auto Levels | 0.4 |
| Tone | Contrast | 0.1 |
| Finish | Sharpen | 0.4 |
| Shadow | Draw Shadow | on |
| Shadow | Shadow Color | black, alpha 0.7 |
| Shadow | Shadow Softness | 14 |
| Shadow | Shadow Spread | 2 |
| Shadow | Shadow Offset | 0, 6 |

### 20.4 Item definition details

These appear while a single item definition is open.

| Row | What it does |
| --- | --- |
| Display › Cosmetics | Has a **Create** button while empty. It makes cosmetics next to the item, named after it, and assigns them. |
| Display › Icon | The icon stretched over the item's cells, exactly as inventory widgets show it, so a wrongly shaped icon looks wrong here too. **Edit Item Icon...** opens the Icon Studio ([20.3](#203-item-icons)). |
| Sockets › Footprint | A picture of the item's cells and the cells its sockets reach. See below. |

![The Footprint preview in an item definition: grey item cells and numbered socket cells, unrotated and rotated](Docs/Images/footprint.png)

In the Footprint, grey cells are the item; colored cells are the cells each socket reaches, numbered like the Sockets array. The **Rotated** view appears when the item can rotate. It redraws as you edit.

### 20.5 Thumbnails

Item definitions and cosmetics use the item's icon as their Content Browser thumbnail. Assets made before the editor module was installed show it once they're opened or saved.

### 20.6 Loot table drop rates

A loot table's **Drop Rates** section shows how the table behaves, and updates as you edit it:

| Column | Meaning |
| --- | --- |
| Chance | The share of rolls that contain the item. |
| Count | The fewest and most of it that one roll gave, when it dropped. |
| Per Roll | How many a roll gives on average, counting the rolls where it didn't drop. |

Above the table is how often a roll gives nothing at all.

- **Simulation Rolls** is how many rolls are simulated. More rolls give steadier numbers.
- **Simulation Context** holds the tags a real roll would have, such as `Difficulty.Hard`, for pool and entry conditions.
- The rolls use a fixed seed, so the numbers only change when the table does. Editing any loot table updates them, since tables can roll other tables.
- Both settings are for the editor only and aren't saved with the table.

### 20.7 Asset Manager setup

There's no tool to run. When the editor starts, and whenever an item definition is made while items have no IDs, the editor:

1. adds the `InventoryItem` entry described in [2.2](#22-asset-manager) to `Config/DefaultGame.ini`, if the project has an item definition and no such entry;
2. resaves item definitions that still carry an ID from an older version of the plugin;
3. reloads the Asset Manager settings, so the IDs work at once.

A notification says what it did. When there's nothing to do, which is every time once the entry is committed, nothing happens. It never runs while cooking or running unattended.

### 20.8 Settings

**Project Settings › Plugins › Modular Inventory**, also **Settings** in the Modular Inventory toolbar menu. They are saved in `Config/DefaultEditor.ini`; commit that file so the whole team names assets and renders icons the same way.

| Category | Setting | Default | Description |
| --- | --- | --- | --- |
| Naming | Item Prefix | `DA_` | Put before item definition names. |
| Naming | Cosmetics Prefix / Suffix | `DA_` / `_Cosmetics` | Put around cosmetics names. |
| Naming | Icon Prefix / Suffix | `T_` / `_Icon` | Put around generated icon names. |
| Naming | Source Prefixes | `SM_`, `SK_`, `T_`, `TX_`, `UI_` | Dropped from mesh and texture names when naming items. All the prefixes and suffixes above are dropped too. |
| Naming | Rename Item Assets | on | Renaming or moving an item definition takes its cosmetics and its icon along, when they're named after it and sit where the tools put them: the cosmetics beside the item, the icon beside the cosmetics or in Icon Folder below them. Others are left alone. |
| Icons | Default Icon Style | empty | The look of every generated icon whose item doesn't pick a style of its own in the Icon Studio ([20.3](#203-item-icons)). Empty gives them the built-in look: a plain render in full color, with no shadow. Generate the icons again after changing it. |
| Icons | Pixels Per Cell | 128 | Icon pixels per grid cell. Generate the icons again after changing it. |
| Icons | Supersampling | 2 | Renders this many times larger and shrinks the result, for smooth edges. |
| Icons | Icon Folder | empty | A folder next to the cosmetics, such as `Icons`, or a full path, such as `/Game/UI/Icons`. Empty saves icons beside the cosmetics. Icons that already exist stay where they are when this changes. |
| Icons | Generate Icons For New Items | on | Create Inventory Item renders icons for items made from a mesh alone. |
| Icons | Inventory Preview Widget | empty | The grid widget the Icon Studio's In Inventory view draws the icon in, so you see it the way your inventory shows it: your own Blueprint of Inventory Grid Widget. Empty draws it on a plain grid instead. Changes no icon. |

The Icon Studio's Project tab shows Default Icon Style, Pixels Per Cell, Supersampling and Inventory Preview Widget, and saves them the same way.

How icons look, such as the camera, the lighting and the shadow, isn't set here but in Icon Style assets ([20.3](#203-item-icons)).

### 20.9 Data validation

Every plugin asset checks itself when saved, and when you right-click a folder and choose **Validate Assets**. Problems appear in the Message Log, such as:

- missing layouts or tables;
- duplicate container tags;
- Min above Max;
- empty sockets;
- invalid fragments;
- an item use's Unmet Requirements Reason without User Requirements, so it could never show;
- items not registered with the Asset Manager.

The editor adds these item checks:

| Check | Result |
| --- | --- |
| Another item definition has the same asset name. Item IDs are asset names, so the two would share one. | Error |
| The item has no icon, so inventory widgets show nothing for it. | Warning |
| The icon's shape doesn't match the item's cells, so widgets stretch it. | Warning |

### 20.10 Inventory.Give

A console command for Play In Editor and development builds:

```
Inventory.Give <ItemAssetName> [Count]
Inventory.Give DA_Battery 5
```

It adds the items to the local player's pawn's Inventory Component, topping up stacks first. Use the asset name, not the display name. An unknown name prints the list of registered items. It needs the `InventoryItem` Asset Manager entry, which the editor adds by itself ([20.7](#207-asset-manager-setup)).

### 20.11 The Modular Inventory menu and this guide

The **Modular Inventory** button on the Level Editor toolbar, beside the play buttons, opens a menu with everything the plugin adds to the editor that isn't tied to a selected asset:

| Entry | What it does |
| --- | --- |
| Documentation | Opens this guide in the editor's documentation window, described below. |
| Icon Studio | Opens the Icon Studio on the item it showed last ([20.3](#203-item-icons)). |
| Generate All Item Icons | [20.3](#203-item-icons). |
| Message Log | What the tools skipped or couldn't do, and why. |
| Settings | [20.8](#208-settings). |

**The documentation window** shows this guide, the plugin's `README.md`, a chapter at a time:

- The chapters are listed on the left, with the sections of the open chapter under it. The first page introduces the plugin and links every chapter.
- **Search the guide** finds the chapters and sections that mention every word you type, shows where, and highlights the words. Enter opens the first.
- Links between chapters open the chapter at the section. **Back**, or the mouse's back button, returns to where you were.
- Code samples are colored as a code editor colors them, for C++, C#, JSON, ini files and other C-like languages, and have a **Copy** button.
- Table columns are always wide enough for code that can't wrap, such as a long function name.
- The window reads the guide again whenever it's saved, so it stays current as the plugin changes. It opens where you left it.

---

## 21. Loading and the Asset Manager

### 21.1 Item IDs

Every item definition is a primary asset of type `InventoryItem`, named after the asset: `InventoryItem:DA_Flashlight`.

- **Finding items without loading them**: `Inventory.Give`, debug menus, crafting lists.
- **Saving**: a save should store this ID instead of an object path, so moving assets between folders doesn't break saves.
- **Cooking**: with **Always Cook**, every item is packaged, even one that only a save game refers to.

Item definitions in Game Feature plugins need their own scan entry; see [22](#22-game-features).

### 21.2 When soft assets load

![When each soft asset loads by default, and with Preload Cosmetics ticked](Docs/Images/loading.png)

- Definitions hard-reference their rules and cosmetics assets, which are small. Visuals are soft references inside the cosmetics.
- By default, visuals load asynchronously when needed and unload once nothing uses them. Each user holds its own handle: a widget for its icon, an equipped item for its pieces.
- **Preload Cosmetics** on an Inventory Component keeps every visual of everything it holds loaded. Menus and equipping then never wait. Use it on the player, not on chests and pickups.
- Placed pickups can avoid popping in by setting their mesh in the editor, for example in the construction script. The level then saves the mesh and loads it with the level.

### 21.3 Why there are no asset bundles

Asset bundles only collect soft references from the primary asset itself, and the visuals live in a separate cosmetics asset. A bundle's loaded state is also global per asset. That suits loading a whole set at once, like a level, better than a single widget needing one icon. Per-use handles plus Preload Cosmetics cover both cases.

---

## 22. Game Features

The **Add Inventory Content** game feature action extends existing content while a Game Feature plugin is active, and removes the extension when it deactivates. Use it for DLC or optional content.

| Field | Description |
| --- | --- |
| Loot Pools | Each element has a **Table** and **Pools**. The pools roll after the table's own. |
| Recipes | Each element has a **Book** and **Recipes**. The recipes are added to the book. |

To use it:

1. Make sure the GameFeatureData Asset Manager entry exists ([2.2](#22-asset-manager)).
2. Create a Game Feature plugin: **Edit › Plugins › Add**, choose **Game Feature (Content Only)**.
3. Open the plugin's Game Feature Data asset. Under **Actions**, add **Add Inventory Content** and fill in the tables and books.
4. If the plugin has its own item definitions, add `InventoryItem` to the Game Feature Data's **Primary Asset Types to Scan** with the plugin's content folder.
5. Activate the feature: set its initial state, or use the Game Features subsystem.

---

## 23. Scripting reference

### 23.1 Getting the objects you need

| Object | Blueprint | C++ |
| --- | --- | --- |
| Inventory Component | **Find Inventory Component** (Actor) | `UInventoryComponent::FindInventoryComponent(Actor)` |
| Equipment Component | **Find Equipment Component** (Actor) | `UInventoryEquipmentComponent::FindEquipmentComponent(Actor)` |
| Inventory Subsystem | **Get Inventory Subsystem**, or **Get World Subsystem** with Inventory Subsystem | `UInventorySubsystem::Get(WorldContext)` |
| Registry | | `UInventorySubsystem::Get(this)->GetRegistry()` |
| Inventory UI Subsystem | **Get Inventory UI Subsystem** (Player Controller) | `UInventoryUISubsystem::Get(LocalPlayer)` |

### 23.2 Common tasks

| Task | Node(s) |
| --- | --- |
| Give items | Inventory Component › Add Item By Definition (Definition, Count), or Add Item (Spec, Allow Partial) for tag values and tags too |
| Does the player have it | Inventory Component › Count Items (Query) > 0 |
| Use up items | Inventory Component › Remove Items (Query, Count) |
| Use up one specific stack | Inventory Subsystem › Remove Item (Item, Count) |
| List items | Inventory Component › Find Items (Query) |
| Read an item | Inventory Subsystem › Get Item Definition, Get Item Count, Get Tag Value, Get Item Tags |
| Change an item | Inventory Subsystem › Set Tag Value, Add To Tag Value, Remove Tag Value, Add Item Tag, Remove Item Tag |
| Equip or unequip | Equipment Component › Equip Item, Unequip Item, Unequip Slot |
| Grow or shrink a container | Inventory Component › Add Container Capacity (Container Tag, Count) or Set Container Capacity; or give an item an Inventory Capacity Upgrade |
| Let items stack higher | Inventory Component › Add Container Stack Bonus (Container Tag, Item Query, Amount); or a capacity upgrade of the kind Stack Size |
| Use a capacity upgrade the player carries | Inventory Component › Apply Capacity Upgrade (the item menu's Apply Capacity Upgrade action calls it) |
| A weight limit | Inventory Component › Carry Limit settings; Get Carried, Get Max Carried, Set Max Carried, Is Over Carry Limit, On Over Carry Limit Changed |
| What's in a slot | Equipment Component › Get Equipped Item (Slot) |
| Hand items over | Inventory Component › Transfer Item / Take Item |
| Fill from a loot table | Inventory Component › Add Loot |
| What an item can make | Inventory Component › Get Recipes Using (Book, Item), then Get Craftable Times and Get Craft Error for each; or a recipe menu ([19.5](#195-recipe-menus-what-an-item-makes)) |
| React to changes | Inventory Component › On Inventory Changed; Equipment Component › On Item Equipped / Unequipped |
| Struct data | Get Definition Fragment, Get Item Fragment, Set Item Fragment, Get/Set Container Fragment |
| The item behind an ability | Get Item From Ability (Ability) |

Fragment nodes have a wildcard struct pin; connect your struct type. They output **Found** or **Not Found**.

### 23.3 Inventory Subsystem

| Group | Functions |
| --- | --- |
| Items | Is Valid Item, Get Item Definition, Get Item Count, Get Item Container, Get Item Placement, Get Item Size, Get Item Containers, Find Item Container, Is Item Equipped, Get Attachments, Can Stack, Matches Query |
| Tags and values | Get Item Tags, Has Item Tag, Get Effective Item Tags, Get Tag Value, Get Effective Tag Value, Has Tag Value, Get Tag Value Max, Get Tag Value Fraction, Get Total Tag Value, Get Socket Sources, Set Tag Value, Add To Tag Value, Remove Tag Value, Add Item Tag, Remove Item Tag |
| Fragments | Remove Item Fragment, Remove Container Fragment (getters and setters are in the function library) |
| Containers | Is Valid Container, Get Container Layout, Get Container Tag, Get Container Items, Get Container Owner Item, Get Container Owner, Get Root Container, Get Item At, Get Item In Slot, Can Place Item, Find Placement, Find Items, Count Items, Create Container, Destroy Container, Set Container Layout, Sort Container, Sort Container By ([6.6](#66-transactions-and-errors)) |
| Capacity | Get Capacity, Get Max Capacity, Get Grid Rows, Is Placement Usable, Set Capacity, Add Capacity, Get Max Stack Size, Add Stack Bonus |
| Operations | Add Item, Add Item At, Remove Item, Move Item, Move Item To, Move Item Making Room ([9.1](#91-placement-and-rotation)), Move Item To Containers, Swap Items, Split Stack, Split Stack To, Merge Stacks, Rotate Item, Equip Item, Unequip Item, Execute Batch |
| Crafting | Can Craft, Craft |

### 23.4 Function library

| Function | Description |
| --- | --- |
| Make Cell Placement / Make Index Placement | Build placements for grids, or for slots and lists. |
| Get Item Fragment / Set Item Fragment | An item's instance fragment of a struct type. |
| Get Container Fragment / Set Container Fragment | A container's instance fragment. |
| Get Definition Fragment | A definition's static fragment. |
| Get Item From Ability | The equipped item that granted an ability. |
| Roll Loot Table | Item specs from a table. Seed -1 is random. |
| == / != / To String | For item and container handles. |

### 23.5 C++

All operations live on `FInventoryRegistry` and return `EInventoryError`.

```cpp
#include "InventoryRegistry.h"
#include "InventorySubsystem.h"

FInventoryRegistry& Registry = UInventorySubsystem::Get(this)->GetRegistry();

// Several changes that succeed or fail together. Transactions nest.
const EInventoryError Error = Registry.RunTransaction([&]() -> EInventoryError
{
 const EInventoryError MoveError = Registry.MoveItem(OldLantern, Trash);
 if (MoveError != EInventoryError::None)
 {
  return MoveError;
 }
 return Registry.AddItem(FInventoryItemSpec(NewLanternDefinition), InventoryGrid);
});

// What would happen, with the real rules, without changing anything.
const EInventoryError Preview = Registry.DryRun([&]() { return Registry.MoveItem(Item, Chest); });

// Where the items in the way would go if Item went on cell (2, 0) of Grid, making room: listed by where each is, top row first.
TArray<FInventoryItemMove> Moves;
const EInventoryError Plan = Registry.DryRun([&]()
{
 return Registry.MoveItemMakingRoom(Item, Grid, FInventoryPlacement::AtCell(FIntPoint(2, 0)), /*Count*/ 0, /*bAnywhereInGrid*/ false, &Moves);
});
for (const FInventoryItemMove& ItemMove : Moves)
{
 // ItemMove.Item goes to ItemMove.Placement in ItemMove.Container.
}

// A batch built from operations, undone as a whole if one fails.
const TArray<FInventoryOperation> Operations = {
 FInventoryOperation::MakeSplit(Ammo, 10, AmmoCase),
 FInventoryOperation::MakeEquip(Rifle, Equipment, SlotTag) };
const FInventoryBatchResult Result = Registry.ExecuteBatch(Operations);

// Hear about every committed change in the world.
Registry.OnChanged.AddUObject(this, &UMyClass::HandleInventoryChanged);
// void UMyClass::HandleInventoryChanged(const FInventoryChangeSet& Changes) — Changes.Items and Changes.Containers
```

`MoveItemMakingRoom` empties Moves first and fills it only on success, and the handles in it stay valid after a dry run is undone. Other useful registry functions: `FindItem` and `FindContainer` for read-only records, `GetItemAt`, `CanPlace`, `FindPlacement`, `FindItems`, `CollectContainers`, `GetEffectiveTagValue`, `ForEachSocketAffecting`, `GetCapacity`, `GetMaxCapacity`, `GetGridRows`, `SetCapacity`, `AddCapacity`, `GetMaxStackSize`, `AddStackBonus` and `GetCarriedValue`. On a layout, `GetMaxRows` gives the most rows a grid can have, `INDEX_NONE` without a limit.

### 23.6 Events: what fires when

The inventory's events fire after a change is committed, never during one, and never for a change that was undone or only previewed with a dry run. Making room moves several items in one change, heard once, and the plan the inventory UI works out for each target is a dry run, which none of them hears. The Inventory UI Subsystem's and the widgets' events follow the player's interaction instead, as it happens, such as On Target Changed as the plan changes.

| Event | On | Fires when |
| --- | --- | --- |
| On Inventory Changed | Inventory Component | Anything changed in one of its containers, nested ones included. Once per committed change. |
| On Capacity Upgraded | Inventory Component | A capacity upgrade was applied to one of its containers, once per upgrade used up. After On Inventory Changed. |
| On Over Carry Limit Changed | Inventory Component | It went over its carry limit or back under it. |
| On Item Used | Inventory Component | Use Item used an item. |
| On Item Dropped | Inventory Component | Drop Item took an item out, into an actor of Dropped Item Class, or destroyed it without one. |
| On Container Changed | Inventory Subsystem | Any container in the world changed: its items, its capacity or its layout. |
| On Item Changed | Inventory Subsystem | Any item in the world changed: moved, its count, tags or values, or destroyed. |
| On Item Equipped / On Item Unequipped | Inventory Equipment Component | An item entered or left one of its equipment slots, after its grants were applied or removed. |
| On Item Cosmetics Applied | Inventory Equipment Component | What an equipped item's cosmetics add is there, such as its mesh: right after On Item Equipped, or later when that still had to load. |
| On Shortcuts Changed / On Shortcut Activated | Inventory Shortcut Component | A slot's item changed; a slot was activated. |
| On Held Item Changed | Inventory UI Subsystem | The held item was picked up, put down, turned or split, or a mouse drag took the hold over, which changes how it's drawn (Is Held Item Snapped). |
| On Hold Event | Inventory UI Subsystem | What just happened to the held item, for sounds and effects, after On Held Item Changed: Picked Up (part of a stack while Is Holding Part Of Stack says so), Placed, Merged, Swapped (traded places, or with Make Room, the items in its way moved aside), Refused (once for each press that can't put it down or turn it, and for the mouse wheel once for each spot), Rotated, Split, or Put Back, which an inventory screen also does as it starts to close or its items page is left. Nothing for a hold that ends because the item went away or was transferred, or as a mouse drag turns out to be a click, or that Clear Interaction drops. |
| On Item Put Down | Inventory UI Subsystem | The held item went down, and how: Placed, Merged, Swapped or Put Back. |
| On Target Changed | Inventory UI Subsystem | Where the held item is aimed changed, what putting it down there would do, or with Make Room, where the items in its way would go (Get Target Moves). |
| On Hovered Item Changed | Inventory UI Subsystem | The item the highlight is on changed: none for an empty spot, and with Always Show Highlight off, none while the pointer is over nothing. |
| On Selected Item Changed, On Item Menu Requested, On Default Action Requested, On Item Chosen | Inventory UI Subsystem | The item acted on changed; an item asked for its menu or its default action; an item was chosen for another. |
| On Dropped Outside | Inventory UI Subsystem | A mouse drag of the held item was let go outside every inventory widget with nothing aimed at, such as to drop it in the world; the item is put back after. Never for a drag ended with Escape, while the game's window wasn't the active one, or once nothing it carried was held, such as after a right-click's Put Back. |
| `OnHighlightMoved` (C++) | Inventory UI Subsystem | The highlight moved to a grid cell, slot or list entry, with whether the player moved it there, for its sounds. |
| `OnHoveredItemHighlightChanged` (C++) | Inventory UI Subsystem | Is Hovered Item Highlighted changed: the grid cell, slot or list entry with focus, an empty one included, started or stopped showing the highlight, or focus left the cells, such as for the item's menu, for the item widgets, and for inventory screens, which forget the spot they last played Hover Item or Hover Empty Spot for once the highlight goes out, so the player bringing it back there hears it again. |
| On Highlight Changed | Inventory Cell Widget | The cell started or stopped showing Highlight Style. Never for a grid cell under an item. |
| On Hovered Changed, On Selected Changed, On Highlight Changed | Inventory Item Widget | It became, or stopped being, the item the highlight is on, in its own spot; the item acted on; highlighted, as Highlight When Hovered and Highlight When Selected say. |
| On Moved Aside | Inventory Item Widget | Where a grid draws it to make room for the held item changed: true as it's drawn aside, and again for another spot; false as it's back home, or as the held item is put down and that spot becomes its own. |

Bind gameplay to the Inventory Component's events, which only fire for that actor; bind to the Inventory Subsystem's for things that watch the whole world, such as a quest tracking an item wherever it is. In C++, the registry's `OnChanged` gives the full change set of each committed transaction ([23.5](#235-c)).

---

## 24. Debugging and testing

| Tool | How |
| --- | --- |
| Gameplay Debugger | In Play In Editor, press the apostrophe key (`'`), then the number for **Inventory** (numpad by default). It shows the selected debug actor's inventory, or your own pawn's when none is selected: containers as a tree with their capacity, how far each grid can grow, and Player Access, an ASCII map of each grid's rows with locked cells as `#`, every item's state, and equipped items with their grants. Spawned pieces are marked in the world. |
| Inventory.Give | Gives items by asset name ([20.10](#2010-inventorygive)). |
| Unreal Insights | Operations appear as `Inventory_*` CPU scopes. Run with `-trace=default,counters` to graph the `Inventory/Items` and `Inventory/Containers` counters. |
| Automation tests | **Tools › Session Frontend › Automation**, filter `ModularInventory`, tick and run. They include a check that this guide has no broken links, images or tables. Command line: `UnrealEditor-Cmd.exe YourProject.uproject -ExecCmds="Automation RunTests ModularInventory; Quit" -unattended -nullrhi`. |
| Data validation | Right-click a folder › **Validate Assets** ([20.9](#209-data-validation)). |
| Message Log | **Window › Message Log › Modular Inventory** lists what the editor tools skipped and why. |
| Log | Category `LogInventory`. |

**After an engine upgrade.** A cell's compile checks read five Common UI button settings by their names, as Common UI keeps them without a getter: `bSelectable`, `bLocked`, `bIsFocusable`, `TriggeringInputAction` and `TriggeringEnhancedInputAction`. A new engine version that renames one still compiles, and the check that read it then says nothing; nothing changes in the game. Modular UI's guide lists the two it reads the same way.

---

## 25. Troubleshooting

| Symptom | Cause | Fix |
| --- | --- | --- |
| The editor asks about GameFeatureData on every start | The Asset Manager entry was never saved | Click **Yes**, or add the entry by hand ([2.2](#22-asset-manager)) |
| "Modules are missing or built with a different engine version" | The plugin wasn't compiled | Regenerate project files and build Development Editor from your IDE |
| Item definitions warn "Items aren't registered with the Asset Manager" | No `InventoryItem` entry: `Config/DefaultGame.ini` couldn't be written, or the editor ran unattended | Make the file writable and open the editor, or add the entry by hand ([2.2](#22-asset-manager)) |
| `Inventory.Give` says there's no such item | Wrong name, or no `InventoryItem` entry | Use the asset name, such as `DA_Battery`. If it lists no items at all, see the row above |
| Add Item adds nothing | No storage containers, everything is full, or a filter rejects the item | Give the component a non-equipment container; check filters; check the Out Error |
| Starting equipment isn't equipped (warning in the log) | No equipment container has that slot tag, **Equipment** isn't ticked, or the equip rules don't allow the slot | Match the slot tags between the layout, Equip Rules and Starting Equipment |
| An equipped item is invisible | No pieces, wrong Attach Component, or First Person Primitive Type hides it | Check the cosmetics' Pieces. Get Spawned Pieces shows what spawned |
| Abilities or effects aren't granted | The owner has no Ability System Component through the Ability System Interface | Add one to the actor |
| The grid widget is empty | Container Tag is empty or doesn't match the component's, the player has no Inventory Component, the container isn't a Grid, or Item Class isn't set. Compiling warns about an empty tag and an empty Item Class, and the log says which container wasn't found | Match the tags, set Item Class, or call Set Container |
| An item menu opens with nothing to pick | It has no actions, which compiling it says | Fill in Action Set or Actions in its Class Defaults, under Item Menu › Actions ([16.1](#161-actions)) |
| Transfer, Take All or Shift and a click does nothing at a chest | The screen doesn't know the chest's container | Call **Set Transfer Container** each time the screen opens ([19.2](#192-chests-backpacks-and-other-containers)) |
| A dropped item is gone for good | The Inventory Component has no Dropped Item Class | Set it to a pickup that has an Inventory Component ([8.1](#81-inventory-component)) |
| The grid shows its items but no cells, and empty cells can't be clicked | The Cell Class has nothing in its designer, so Common UI builds no button. The log says so. | Add any root widget to the cell, such as an empty Overlay |
| An empty slot shrinks to nothing | A Size Box with a collapsed child takes no space, whatever its overrides | Keep the item widget's visibility as the slot sets it (Hidden when empty); don't collapse it yourself |
| The keys, a gamepad and the pointer can't reach a grid's spots, and nothing in it lights | Cell Class is empty, so the grid has no cells, the spots the highlight moves across. Compiling the grid notes it | Set Cell Class ([13.3](#133-inventory-grid-widget)) |
| The arrow keys do nothing, or a gamepad press doesn't switch the prompts, until a click on the grid | Keyboard focus isn't on a cell: on nothing, the game viewport, or the screen itself, as after a click on a tab or an action bar button, which take no focus, or on empty space where nothing on the screen takes clicks, or as the screen opened before its cells were drawn, and neither Keep Focus nor Always Show Highlight brings it back. Slate sends keys only along the focused widget's path, and in the editor Common UI only switches prompts while the game viewport is in the focus path | Leave **Keep Focus**, under Modular UI › Navigation, on, or turn Always Show Highlight on. Run `ModularUI.Focus.Status` in the console to see where focus is ([14.6](#146-one-highlight-for-the-mouse-the-keys-and-a-gamepad)) |
| Two things look lit at once: the highlight and the cell under the pointer | Style's Normal Hovered differs from its Normal Base, so a cell under a still pointer looks lit without being the highlight; or Holding Style's, while an item is held. Compiling the cell notes both, Style's only while it has a Highlight Style, and neither for a style with Single Material ticked | Give Style and Holding Style a Normal Hovered the same as their Normal Base, and the lit look to Highlight Style ([4.2](#42-cell-widget)) |
| An empty cell with the highlight looks lit under the pointer, but not in its half of a gap, or once the pointer leaves it with Always Show Highlight on | Highlight Style is empty, so only Style's hovered look lights the cell, or Highlight Style's Normal Base isn't the lit look, as Common UI draws Normal Base there; compiling the cell notes the second, and the first while Always Show Highlight is on. Or the cell's graph lights it from On Hovered and On Unhovered, such as through a Single Material style's material, which compiling doesn't check; or the grid's Cell Class isn't the cell you styled | Give the cell a Highlight Style with the same lit look in Normal Base and Normal Hovered, and light anything a style can't show from On Highlight Changed, not On Hovered ([4.2](#42-cell-widget)) |
| Nothing is lit when the screen opens with the mouse, or as the pointer leaves the grid | Modular UI's **Always Show Highlight**, in Project Settings › Plugins › Modular UI, under Highlight, is off: while the player points, nothing is highlighted until the pointer is on a spot | Turn it on for a highlight that shows at once for every input, and stays while the pointer is over nothing ([14.6](#146-one-highlight-for-the-mouse-the-keys-and-a-gamepad)) |
| Empty cells don't light under the pointer | Pointer Highlights Empty Spots is off, or the cell has no Highlight Style | Turn Pointer Highlights Empty Spots on, in Interaction Style, and give the cell a Highlight Style |
| No sound as the highlight moves onto empty cells | The screen's Hover Empty Spot is None, the default | Set **Hover Empty Spot** in the screen's Sounds ([14.12](#1412-sounds)) |
| A cell ticks as the cursor crosses it, or twice for one move | A cell style has a Hovered sound, which Common UI plays as the cursor enters each cell, the cursor hidden on the highlight included. Compiling the cell notes it | Leave the cell styles' Hovered sounds empty; the screen's Hover Item and Hover Empty Spot play once for each move of the highlight |
| Hover Item plays again as the pointer comes back onto the item it left | Always Show Highlight is off, so the highlight went out as the pointer left the item for nothing, a locked cell, or an empty cell with Pointer Highlights Empty Spots off; or another button had the highlight meanwhile. Hover Item plays each time the player brings the highlight onto an item | It's meant to: it tells the player the highlight is back on an item. To keep the highlight on the item while the pointer is over nothing, so it doesn't play again then, turn Always Show Highlight on ([14.12](#1412-sounds)) |
| Move Held plays over itself, as a double tick in a quick sweep or a rattle while an arrow key is held | Each Move Held plays to its end, and the keys are never paced, so a held key plays it at the system's key repeat; or Move Held Interval is 0 or low | Give the sound a Sound Concurrency with Max Count 1, Resolution Rule Stop Oldest and Retrigger Time 0, so each cuts off the one before, and leave Move Held Interval at about 0.06 s for the mouse and a gamepad ([14.12](#1412-sounds)) |
| The first arrow key, Tab or gamepad direction after the mouse doesn't move the highlight | Always Show Highlight is off, and Modular UI's **First Press Shows Highlight** is on, the default: that press shows where the highlight is, as the player couldn't see it, and the next one moves | Turn First Press Shows Highlight off in Project Settings › Plugins › Modular UI, under Highlight, for a first press that moves at once, or turn Always Show Highlight on |
| An arrow key, the D-pad or the stick doesn't move the held item | No spot is left that way where the held item is drawn somewhere new and covers no locked cell, such as against an edge whose Navigation Edge is Stop, or before locked cells, or for an item longer or wider than the grid, so the grid's edge acts; or focus was off the grid's cells, such as on a quick slot, and that first press after the mouse only took focus back to the cell the held item is aimed at | Set the grid's Horizontal Navigation Edge or Vertical Navigation Edge to Leave or Wrap for presses that go on past the last spot; after a first press, press again ([14.5](#145-stepping-a-held-item)) |
| The D-pad or the arrow keys leave an item menu, or the screen, for what's under it | Its **Navigation Edge**, under Modular UI › Navigation, is Leave | Set it to Stop, or Wrap to go round, as item menus do by default |
| Move, Split, Rotate, Transfer or Item Menu show in the action bar over items they don't work on, and only play Can't Place there | **Action Availability** is By Mode, which keeps the bar still by binding them for every item | Set it to By Item, the default, to show each only where it works ([4.6](#46-the-screen)) |
| Icons are stretched or turn wrong | The Icon fills its parent | Set its alignment to Center |
| Icons are tiny, huge or squashed outside the grid | Outside grids an icon takes its texture's size | Put the item widget, or the details panel's Icon, in a Scale Box set to Scale to Fit |
| Items don't stack | No Stack Rules, the item carries containers, or the stacks' state differs | Compare their tag values, tags and fragments |
| Putting the held item on another item is refused | Interaction Style's Put On Another Item is Refuse; only part of a stack is held; in a grid, with Trade Places or Pick Up Other, the other item doesn't take the same cells; a filter refuses; or an item would end up inside itself | Set Put On Another Item; hold whole stacks; check filters ([14.2](#142-interaction-style)) |
| Items don't move aside for the held item | Put On Another Item isn't Make Room; part of a stack is held, or the item comes from another container, without Make Room Anywhere In Grid (Occupied); the items in the way have nowhere to go (No Space); the grid's Player Access doesn't let the player take items out; or a stack of the same kind is joined first | Set Put On Another Item to Make Room, and Make Room Anywhere In Grid for items that should go anywhere in the grid ([15.4](#154-items-that-move-aside)) |
| Items jump to new cells instead of gliding | The grid's Glide Speed is 0, the default | Set **Glide Speed**, such as 20, or 50 for a quick glide |
| Items glide when put down, traded or sorted | Glide Speed glides everything that moves in the grid, for any reason | Set Glide Speed to 0 for items that jump |
| The held item shows twice, in its own spot and where it would land | The item widget's Left Behind Opacity is above 0 | Set it to 0, the default, or keep it to show where Cancel puts the item back |
| Nothing shows the held item over a slot or list entry | The slot has no Held Item Widget | Add one over Item Widget, in the same Overlay ([4.5](#45-equipment-slot)) |
| A loot table gives nothing | Pool or entry conditions fail with your context tags, weights are 0, or Min Rolls is 0 | Check its Drop Rates with the same context ([20.6](#206-loot-table-drop-rates)) |
| Can't craft | Missing Ingredients, Requirements Not Met, or No Space | Read the Out Error. Each item counts toward one ingredient only |
| Visuals pop in | Assets load on demand | Tick **Preload Cosmetics** on the player; set placed pickups' meshes in the editor |
| No thumbnail icon | The asset hasn't been loaded since installing, or there's no Icon | Open or save the asset; set the Icon |
| No Footprint, Icon row or Cosmetics Create button | Several assets are being edited at once | Open a single item definition |
| No **Create Inventory Item** in the menu | The selection has no Static Meshes or Textures | Select those asset types |
| Generate Item Icons skips an item | It has a hand-made icon, its cosmetics' **Generate Icon** is off, or it has no World Mesh | See the Message Log. **Generate Icon** in the Icon Studio replaces a hand-made icon with a new texture, and turns the cosmetics' Generate Icon back on |
| An icon is stretched in the inventory, or validation says its shape doesn't match | The item's Size changed after the icon was made, or the texture is hand-made in another shape | **Generate Item Icons** for a generated icon; reshape a hand-made one |
| Generated icons are too dark or too bright | Their style's Lighting or Tone | Open **Edit Item Icon...** and, under Style, adjust Exposure, Ambient Intensity and the Lights, or Auto Levels and Brightness, while watching the preview, then click **Update Icons**. With the built-in look, click **Create Icon Style...** first |
| Changing an Icon Style doesn't change the icons | Icons are textures, and show a style as it was when they were generated | **Update Icons** under the Icon Studio's Style tab, or **Generate All Item Icons** |
| The Icon Studio's Style tab can't be edited | The icon has the built-in look: its item picks no Style, and the project has no Default Icon Style | Click **Create Icon Style...**, or set Default Icon Style under Project |
| Occlusion, Cavity, Edge Highlight or Wear change little | They follow the shape of the mesh, which is flat there: detail that's only painted into its textures isn't found | Use Contrast, Local Contrast and Sharpen, which work on the picture itself |
| A Kept Color keeps too much, or too little | Its Range is too wide or too narrow, or the color clicked was close to grey | Change its **Range**, or pick the color again where the mesh shows it most vividly |
| The In Inventory view shows a plain grid | Inventory Preview Widget is empty, or it's an abstract class, or it couldn't be loaded | Set it to your grid widget Blueprint, under Project in the Icon Studio |
| The Icon Studio's keys do nothing | The keyboard is elsewhere: the preview's keys need the preview to have it, and the list's keys a row of the list | Click the preview, or a row |
| The Icon Studio's list doesn't show an item | The search leaves it out, or the studio was opened on several items and lists only those | Clear **Search items**, or click **Opened items (N) ×** |
| A blue dot stays beside an item in the Icon Studio's list | The studio's settings for the item aren't in its icon: Generate Item Icons, Generate All Item Icons and Update Icons use the icon's own settings, not the studio's | **Generate Icon** or **Generate All** in the studio, or **Revert** to drop the changes |
| A generated icon looks blurry | Supersampling or Pixels Per Cell is low, or the mesh's textures are low resolution | Raise them in the settings ([20.8](#208-settings)) and generate again |
| A generated icon shows the mesh untextured, or with the grey default material | It was generated by an older version of the plugin, which could render before shaders and textures were ready; or the material doesn't compile | Generate it again. If it stays that way, open the mesh: if it looks the same there, fix its material |
| A generated icon is empty | The World Mesh has no visible geometry from that angle, or its materials are translucent or masked away | Turn the mesh in the Icon Studio |
| A pouch goes into the inventory instead of making room | The pouch's definition has no Inventory Capacity Upgrade, its Container Tag isn't one of the taker's containers, Apply When Taken is off, or it was dragged in by hand | Check the fragment is under **Fragments**, and that its Container Tag matches the Inventory Component's container. Pickups must take items with Take Item, Take All or Add Item |
| A pickup with an upgrade says there's no room | The container can't grow any more: a grid at its Max Rows with every cell usable, every slot unlocked, or a grid whose Grid Growth is None or To Fit Items, which has nothing to add | Set the layout's Grid Growth to With Upgrades, raise its Max Rows (0 is no limit), or place fewer upgrades |
| Some cells of a grid can't be used | They haven't been added yet, or a Starting Capacity locked them: they're past the container's capacity | Add them with capacity upgrades or Add Container Capacity, or raise the container's Starting Capacity ([6.7](#67-capacity-storage-that-grows)) |
| A grid shows whole rows the player can't use yet | A Starting Capacity smaller than its Grid Size locks them | Make Grid Size the grid it starts with, and set Grid Growth With Upgrades for the rest ([6.7](#67-capacity-storage-that-grows)) |
| A grid widget grows past the screen | It gains rows as it grows, up to Max Rows or without limit | Leave room below it for the grid at its biggest, or put it in a Scroll Box |
| A grid shows an empty row below its items | It grows To Fit Items: the free row is where the player puts items in | Use Grid Growth With Upgrades or None for a grid that's full when it's full |
| An item is turned away with Over Carry Limit | The Inventory Component's Carry Limit is Refuse, and the item would take the total past Max Carried | Raise Max Carried, use Allow Over, or set Carry Limit to None |
| Ammo doesn't stack higher after an upgrade | The Stack Size upgrade's Container Tag isn't the container the ammo is in, its Stack Items don't match the ammo, or the ammo doesn't stack at all | Check the Container Tag and Stack Items. Stack bonuses belong to one container |
| Items can't be picked up or dragged out of a container | Its layout's **Player Access** is Put Only or Read Only | Set it to Full or Take Only. Code can still move the items |
| Nothing can be put into a container through the UI | Its layout's Player Access is Take Only or Read Only | Set it to Full or Put Only |
| A list has no empty entry to put items on | Show Empty Entry is off, the list is full, or its Player Access doesn't let the player put items in | Check the list's capacity and Player Access |
| The description line never says anything | The screen has no Text Block named `DescriptionText`, or the hint texts, the actions' and the buttons' Descriptions are empty. Browsing the items, it says nothing by design | Name the Text Block `DescriptionText` and fill them in ([19.4](#194-the-description-line)) |
| The action bar flickers, or its actions swap places, as the highlight moves or a menu opens | A Common Bound Action Bar rebuilds all its buttons whenever the bound actions change. With Action Availability By Item, they change as the highlight moves from an empty spot to an item, or between kinds of items | Use a **Modular Bound Action Bar**, which keeps the buttons that stay. For a bar that changes only as the player picks up, puts down or opens a menu, set **Action Availability** to By Mode ([4.6](#46-the-screen)). Item menus bind Back and Confirm once, so they stay put while open |
| No Cancel in the action bar while an item is held | Put Back Display Name is empty, or Is Back Handler is off. Rarely, Common UI can't bind Back for the screen at all, which the log says: the screen has no owning player, or Common UI's Input Data has neither a Default Back Action that names a row of its table nor, while Enhanced Input support is on, an Enhanced Input Back Action | Give the screen a Put Back Display Name, under Inventory Screen › Actions, and leave Is Back Handler on ([4.6](#46-the-screen)). For the log's case, give Common UI's Input Data (**Project Settings › Game › Common Input Settings › Input Data**) a Default Back Action row, or an Enhanced Input Back Action with Enhanced Input support on |
| An Inventory Stat Widget shows nothing | Its Stats is empty, which compiling the widget it's placed in notes; none of its Stats applies to the item, such as a Tag Value the item doesn't have; or it's placed where nothing gives it an item, which the log says once | Add what it shows to its Stats; give the item the tag value, under its definition's Tag Values; or give the stat widget its item with Set Item or Show Item On Stat Widgets ([17.4](#174-where-it-gets-its-item)) |
| Every item shows the same number, which never changes | The designer has a Text Block named `CountText`, which nothing fills, so it shows its designer text. Compiling the widget warns about it | Delete `CountText`, and show the count with a stat widget ([17](#17-numbers-on-items)) |
| The item acted on looks the same as the highlighted one | Highlight When Selected is on, so both show Highlight | Add a `SelectedMarker` in a look of its own, and untick Highlight When Selected ([13.6](#136-inventory-item-widget)) |
| An action isn't listed in an item menu | No button is placed under its Button Name, and the menu has no Action Button Class or `ActionPanel`; compiling the menu warns | Set Action Button Class and name a panel `ActionPanel`, or place a button named as its Button Name ([16.4](#164-the-menus-buttons)) |
| A screen key does nothing, or isn't shown in the action bar | Common UI's Enhanced Input support is off, the Game Viewport Client Class isn't a Common Game Viewport Client, the input action isn't mapped in a context that's added for the player, the field is empty, or the same input action is in two of the screen's fields, as a widget binds each input action once: the log says Common UI didn't bind it | Turn on **Enable Enhanced Input Support** in Common Input Settings, set the Game Viewport Client Class, map the action in your menu context and add the context, and give each field its own input action ([2.4](#24-common-ui-input)). `ModularUI.Input.Status`, in the console, lists what takes input now, with its keys |
| Players can't rebind a screen key | The input action has no Player Mappable Key Settings, or its context isn't registered with Enhanced Input's user settings | Give it Player Mappable Key Settings with a unique Name, and register the context ([2.4](#24-common-ui-input)) |
| A hold action runs at once, or its ring never fills | The Hold trigger is on the key's mapping in the Input Mapping Context instead of on the input action, the input action has none, it's an item action's key, which presses its button without a hold of Modular UI's, or the action bar's Action Button Class fills nothing from On Action Progress | Add a **Hold** trigger with a Hold Time Threshold to the input action's own Triggers, and make the bar's Action Button Class a child of Modular Bound Action Button whose fill follows On Action Progress ([2.4](#24-common-ui-input)) |
| A rebindable menu key does nothing, or a gameplay key on the same key stops working | The menu context's priority is below the gameplay contexts', or its actions consume input, so one context's mapping drops the other's | Give the menu context the higher Priority and untick **Consume Lower Priority Enhanced Input Mappings** on its actions ([2.4](#24-common-ui-input)) |
| A picked-up item went into an equipment slot by itself | That container's **New Items** is Take | Set it to Auto, or keep Take only for slots meant to fill by themselves, such as a light source's ([8.1](#81-inventory-component)) |
| An item that should only go in its own slot lands in the grid | The grid's filter takes it | Leave it out of the grid layout's Filter ([5.1](#51-a-flashlight-that-uses-battery-charge)) |
| A page's items don't respond, or the held item is put back on a page with items | The screen didn't find a grid, list or slot widget on the page | Override **Does Page Show Items** in C++ for pages built at runtime ([19.1](#191-pages-tabs-on-an-inventory-screen)) |
| Back on the items page, nothing is highlighted | The switcher took longer to bring the page in than focus waits, or a Blueprint Get Desired Focus Target returns something other than a cell | Use a Modular Page Switcher ([19.1](#191-pages-tabs-on-an-inventory-screen)); leave Get Desired Focus Target to the screen, or return a cell from it |
| Items light up one after another as a page slides in | A Common Animated Switcher's transition moves the real widgets under the cursor | Use a Modular Page Switcher, with Block Input While Showing |
| The screen opens on the wrong page | Set Start Tab was called after the screen showed, or the Tab Id isn't one of Tab List's | Call it as the screen is pushed, such as in the push's Init Func; the log names a Tab Id it can't find |
| The Craft action isn't offered | It has no Menu Class, no recipe of its book takes the item, or Only When Craftable is on and none can be made now | Set Menu Class and Recipe Book, on the action or the menu |
| A recipe menu lists no recipes | It has no Recipe Panel or Recipe Entry Class, or When Uncraftable is Hide and none can be made now | Add `RecipePanel` inside Menu Panel and set Recipe Entry Class, as compiling the menu says |

---

## 26. Saving (not implemented yet)

The plugin doesn't save an inventory yet, and doesn't carry one into the next level either, as each world has its own registry. What saving needs is in place: records are `UPROPERTY(SaveGame)` structs, item definitions have Asset Manager IDs, and fragments are instanced structs. A container's own capacity, once it has one, is part of its record, so the upgrades found are saved with it.

To be ready, mark the properties of your fragment structs `SaveGame`.

---

## 27. Design notes

- **Records instead of objects.** Thousands of items cost no UObjects and no garbage collection, and moving an item is a record update.
- **Fragments live on records.** Instanced structs allocate their own memory, so a separate fragment registry would only add indirection.
- **Tag values for numbers.** Durability, charge and ammo are tag values rather than fragments, because loot ranges, recipes, sockets and queries can all read tag values. Fragments are for structured state.
- **Hard rules, soft visuals.** Loading every item definition for a crafting list, a loot table or a save costs almost nothing.
- **A layout says where a container starts and how it grows; its capacity says where it is now.** A grid's Grid Size is what the player starts with, Grid Growth how it grows and Max Rows how far, so the designer sets up storage the way the player sees it, for fixed, upgradable and endless inventories alike. One layout serves every stage of an upgrade path, every difficulty and every character, and the UI always shows whole rows.
- **Limits are optional rules, off by default.** A carry limit lives on the Inventory Component, as it's about what one actor carries, and is checked where every item enters a container, so no path gets around it. Stack bonuses live on containers, as an ammo case upgrades one container, and only change how high stacks there grow.
- **The Inventory Component for gameplay, the Inventory Subsystem for the rest.** The component speaks in container tags and applies an actor's rules, such as upgrades used as they're taken; the subsystem does exactly what it's told to any container or item by handle.
- **Player Access is a UI rule.** It limits what the player can do through widgets, never what code can do, so pickups, crafting and scripts can still add and remove key items.
- **Upgrades are data.** A capacity upgrade is a fragment on an item, so a pouch needs no code: the Inventory Component applies it as it's taken.
- **Equipping is a move.** Equipping works inside batches and transactions, and a worn backpack is simply an item in the Back slot.
- **One UI subsystem.** Mouse and gamepad call the same functions, so they can't drift apart. Common UI owns focus and Accept; UMG drag and drop is only used for the mouse.
- **One highlight, Modular UI's.** The inventory has no pointer or focus rule of its own: the highlight is the spot with focus, which the pointer, a click or a step puts there, as in every Modular UI menu, so the mouse, the keys and a gamepad can't disagree about what's lit or what Accept acts on. Grids only add what Modular UI can't know, which cell the pointer is on, gaps and items included, and the screen plays one sound per move of the highlight, never one per cell style.
- **Making room is one operation.** Move Item Making Room works out and applies the whole rearrangement in one transaction. The inventory UI runs it as a dry run for each target, and for real on the put-down, so what a grid draws is what happens, and cancelling has nothing to undo.
- **The screen knows its pages.** Inventory interaction depends on what's on screen: a held item has to go back when the items leave the screen, each page's highlight comes back with its items, and the tab list's keys turn a held item instead of changing pages. A Blueprint can't easily get those right from outside, so Tab List and Pages are named widgets the screen binds to. Both are optional, and a screen without them is one page. The screen doesn't assume one page holds the items: it finds the pages that do, and a C++ subclass can decide otherwise.
- **New items never equip by surprise.** By default, picked-up items go to storage, never to an equipment slot. A container meant to fill by itself, such as a light source slot, says so in its config with New Items Take, so the rule is data, not code.
- **Items don't know keys.** An item's inputs, such as fire, reload or switching a light, are abilities it grants with an input tag the game's ability system reads. The plugin never binds gameplay keys, and one ability class can serve many items.
- **Every key is rebindable, and set once.** Every key the screens and item menus bind is an Enhanced Input action, its keys mapped once in an Input Mapping Context, so a rebind reaches every screen, action bar and key widget at once. Accept and Back stay Common UI's, as Common UI and Slate's navigation own them.
- **Checks that can't disagree.** A recipe menu's counts and reasons come from the real craft, tried and undone, as placement previews do, so a recipe listed as craftable has the ingredients and the room it needs.
- **No view models.** Widgets read the registry directly through handles. Item state is cheap to look up, so view models would mostly copy it.
- **Singleplayer.** There is no replication. The registry is per world.
