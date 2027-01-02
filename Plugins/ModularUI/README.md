# Modular UI

Common UI building blocks for any Unreal Engine 5.7 project: a layered root layout and the subsystem that pushes widgets onto its layers, screens that set the input mode and come in and go with transitions, one highlight in every menu that the mouse, the keys and a gamepad move alike, context menus with prompts, prompt dialogs, buttons, tabs and key glyphs, a message system for hints, notices, pickups and objectives, world markers, and pause requests that fade a look over the world while a menu is open. It doesn't depend on any game, and other plugins, such as Modular Inventory, build on it.

## Contents

**New here?** [Make your first screen](#21-make-your-first-screen), step by step.

1. [Overview](#1-overview)
1. [Installation](#2-installation)
2. [Layers and the root layout](#3-layers-and-the-root-layout)
3. [Screens](#4-screens)
4. [Transitions, reveals and animations](#5-transitions-reveals-and-animations)
5. [Context menus](#6-context-menus)
6. [Prompts](#7-prompts)
7. [Buttons, tabs, keys and meters](#8-buttons-tabs-keys-and-meters)
8. [Messages](#9-messages)
9. [World markers](#10-world-markers)
10. [The highlight](#11-the-highlight)
11. [Pausing](#12-pausing)
12. [Example: a layered opening](#13-example-a-layered-opening)
13. [C++ reference](#14-c-reference)
14. [Design notes](#15-design-notes)

---

## 1. Overview

| Piece | What it does |
| --- | --- |
| **Modular UI Subsystem** and **Modular Root Layout** | Each local player's layers, such as Game for the HUD, Game Menu, Menu and Modal, found by gameplay tag. Push a widget onto a layer by its tag from anywhere. Use Modular UI's own root layout, or hand it the one you have, such as CommonGame's. |
| **Modular Activatable Widget** | The base for screens, menus and popups: sets the input mode while it's active, comes in and goes with transitions and widget animations, closes with Back or a key of its own, can pause the game, keeps one highlight that comes back where it was, and has a description line saying what the player can do now, such as what the highlighted option does. |
| **Transitions** and **reveals** | A fade, a slide and a growth, each optional, played on named parts one after another, in real time. |
| **Modular Context Menu Widget** | A small menu opened beside something, placed to stay on screen, dismissed as you choose, with one entry highlighted and prompts asked inline, over the menu or in a dialog, or entries held to confirm instead. |
| **Modular Prompt Widget** | A dialog that asks the player to confirm, how many, or which of a few answers, and the **Show Modular Prompt** node that waits for the answer. |
| **Modular Button**, **Tab Button**, **Tab List**, **Page Switcher** and **Input Key Widget** | Common UI buttons with a label, an icon, a description, a look and a sound for the highlight, and a fill that shows a hold, tabs that remember where focus was on each page and can each have a key, pages that come in with a quick transition of their own, and the key a player has mapped to an input action. |
| **Modular Bound Action Bar**, **Modular Bound Action Button** and **Modular Action Widget** | The actions the player can press now, as Common UI's bound action bar shows them, without rebuilding every button each time a binding changes, so it doesn't flicker as menus open. Its buttons can take clicks or only show each key, a Modular Bound Action Button shows which actions are holds, and how far along a hold is, and a Modular Action Widget in a button can show another key as Back's, such as the right mouse button. |
| **Modular Segmented Meter** | A meter of separate segments, such as health, a battery or stamina, that leaves a trail behind what was just lost. |
| **Modular Driven Image** | An Image whose material is driven over time, in real time: a time that changes speed without jumping and can stall and surge, and parameters eased toward their values, such as smoke that grows erratic or a flickering warning light. |
| **Modular Auto Hide Box** | Keeps a part of the HUD off the screen until something asks for it, shows it for a while, and hides it again, such as a health bar that only shows as the player gets hurt. |
| **Modular Screen Edge Box** | Draws what's inside it as far as the edges of the player's screen, although the layout around it ends before them, such as a menu's dimmed background on a screen wider than the menu. |
| **Modular Line** | An Image for a thin line, such as the edge of a panel or the rule under its title, that a small screen never loses. |
| **Modular Text** | A text as large as the player wants it, for a setting that makes every text larger, in menus and on the HUD. |
| **Input actions** | Every key a Modular UI widget binds is an Enhanced Input action players can rebind, with its keys set in one place: an Input Mapping Context. A Hold trigger makes one a hold, its progress shown on its action bar button. `ModularUI.Input.Status` lists what takes input now, with its keys. |
| **Modular Key Binding List** | A keybinding menu: the actions players can rebind, under their categories, for keyboard and mouse or for gamepad, each key changed by pressing it and then the new one. |
| **Modular Message Subsystem** and **Message Feeds** | Messages sent to channels, shown by whichever feeds show those channels: hints, notices, pickups, objectives. |
| **Modular Hint** and **Modular Hint Component** | Which key does what, said as its moment comes, such as R and "Reload" once few rounds are left. A new hint is a Data Asset, without code or a new widget, and it goes once the player has used its keys. |
| **World markers** | Widgets that follow things in the world, such as interaction prompts and objective markers, kept on screen or faded at the edge. |
| **Modular UI Cursor Subsystem** and **highlight settings** | One highlight in every menu, the one thing lit, that the mouse moves by pointing and the keys and a gamepad step, with the cursor hidden on it while they do; whether it stays while the pointer is over nothing; whether Tab, the arrow keys and Space move it and press buttons; and extra keys that go Back, such as the right mouse button, which Back can show as its key. |
| **Pause subsystem** | Pauses the world while anything asks, and fades a look in over it, such as greying it out. |

Everything that animates runs in real time, so it plays while the game is paused. Timers, timelines and Delay nodes all wait for the world, so they can't animate anything a pause menu shows.

## 2. Installation

1. Copy the `ModularUI` folder into your project's `Plugins` folder, so you have `YourProject/Plugins/ModularUI/ModularUI.uplugin`.
1. If your C++ uses it, add `"ModularUI"` to your module's `PublicDependencyModuleNames`.
2. Close the editor, regenerate project files and build the **Development Editor** configuration from your IDE.

It needs **Common UI** and **Enhanced Input**, which it turns on for you. Its settings are in **Project Settings › Plugins › Modular UI**. Set **Project Settings › Engine › User Interface › Render Focus Rule** to **Never**, so Slate's focus rectangle doesn't show beside the highlight ([11](#11-the-highlight)).

Its gameplay tags are declared in C++, so they're there without any setup:

| Tag | Use |
| --- | --- |
| `UI.Layer.Game`, `UI.Layer.GameMenu`, `UI.Layer.Menu`, `UI.Layer.Modal` | Layers, bottom to top: the HUD, screens over the game such as an inventory, menus such as pause, and dialogs. |
| `UI.Message.Hint`, `UI.Message.Notice`, `UI.Message.Pickup`, `UI.Message.Objective` | Message channels, one for each usual kind of message ([9](#9-messages)). Add your own under `UI.Message`. |

### 2.1 Make your first screen

From nothing to a screen with two pages, buttons on each, a line that says what the highlighted button does, and the keys along the bottom. Words written like `Label` are names: give that part exactly this name in the designer. **Compile** each widget as you finish it, as it says most of what's missing.

**Once for each project.**

1. Do the steps under **Once per project** in [8.4](#84-input-actions), and give Common UI the keys for Accept and Back, as **Accept and Back** at the end of 8.4 says. Without them, no key works in any menu.
1. Make a root layout with a layer for menus ([3](#3-layers-and-the-root-layout)), and set the **Transition Duration** of its stacks to 0.

**Once for each game.** Every screen uses these again.

3. Two looks for words, the usual and the highlighted one: **Add › Blueprint Class**, parent **Common Text Style**. Give each a **Font** and a **Color**, as a new one has no font and is black.
4. Two looks for a button: parent **Common Button Style**. In each, give **Normal Base**, **Normal Hovered**, **Normal Pressed** and **Disabled** the same picture or color, as one left alone is a white box, and set **Normal Text Style** and **Normal Hovered Text Style** to one of the two looks for words. Make one more for tabs, which also has the three pictures and the two text styles for **Selected**: that's how the open tab looks.
5. The button: a Widget Blueprint with parent **Modular Button**, and in it a **Modular Text** named `Label`. In its Class Defaults, set **Style** and **Highlight Style** to the two looks for a button.
6. The tab: parent **Modular Tab Button**, with a `Label` too, and the look for tabs as its **Style**. With an icon as well, a tab only shows its word while it's open, unless you tick **Always Show Label**.
7. The row of tabs: parent **Modular Tab List**, and in it a Horizontal Box named `TabButtonPanel`. Set **Tab Button Class** to the tab, and **Next Tab Enhanced Input Action** and **Previous Tab Enhanced Input Action** to two input actions, made as **For each key** in [8.4](#84-input-actions) says.
8. The button of the bar along the bottom: parent **Modular Bound Action Button**, and in it a Horizontal Box with a **Modular Action Widget** named `InputActionWidget`, which shows the key, and a **Modular Text** named `Text_ActionName`, which says what it does. Give it a **Style** too.

**The screen.**

9. Make a Widget Blueprint with parent **Modular Activatable Widget**. In its Class Defaults:
   - **Input Config**: **Menu**, or no key works on it.
   - **Is Back Handler**, under **Back**: ticked, or Escape and the gamepad's Back don't close it.
   - **Is Back Action Displayed in Action Bar**, under **Back**: ticked, or the bar along the bottom doesn't say how to leave.
10. In its designer, put an Overlay, in it an Image as the background, with **Horizontal Alignment** and **Vertical Alignment** set to Fill, and over it a Vertical Box with:
    - The row of tabs, named `TabList`. In its **Tabs**, add an entry for each page, in the order of the pages, each with a **Label**.
    - A **Modular Page Switcher** named `Pages`, and in it a Vertical Box for each page.
    - On each page, its buttons, each with a **Label Text** and a **Description**.
    - A **Modular Text** named `DescriptionText`, for the line that says what the highlighted button does, with the usual look for words as its **Style**.
    - A **Modular Bound Action Bar**, with the button from step 8 as its **Action Button Class**.
11. Select each button, tick **Is Variable** at the top of its details if it isn't ticked, and add its **On Clicked** event.
12. Open the screen from anywhere with **Push Widget To Layer**, with the tag of its layer, such as `UI.Layer.Menu`, and its class.

Compile then only notes that the keys and a gamepad start on the first button, which is right here. What it can't tell you:

| If | Look at |
| --- | --- |
| no key does anything | Step 1, then `ModularUI.Input.Status` in the console ([8.4](#84-input-actions)) |
| the bar has words, and no picture of a key | The platform's **Controller Data** for this device ([8.2](#82-action-bars)) |
| Back does nothing, or the bar doesn't show it | The two settings under **Back**, step 9 |
| the line still says what the button before does | This button's **Description**, step 10 |
| two fades play as the screen opens, or clicks do nothing at first | The layer's **Transition Duration**, step 2 |
| the keys do nothing, and the mouse works | `ModularUI.Focus.Status` in the console ([11](#11-the-highlight)) |
| the game gets no keys once the screen has closed | The lowest layer: it needs a widget of the game, such as a HUD, whose **Input Config** is Game, or Game And Menu. Without one, the input stays as the screen had it ([4](#4-screens)) |

Next: how a screen opens and closes ([4](#4-screens)), a menu beside something ([6](#6-context-menus)), a question ([7](#7-prompts)) and a message ([9](#9-messages)).

## 3. Layers and the root layout

A **layer** is a Common Activatable Widget Stack or Queue in the player's root layout, named by a gameplay tag. The **Modular UI Subsystem**, one per local player, finds a layer by its tag and pushes widgets onto it, so a screen, a menu or a dialog can be opened from anywhere without knowing the layout.

| Function | Description |
| --- | --- |
| Push Widget To Layer (Layer Tag, Widget Class) | Pushes a widget onto the layer and returns it. In C++, `PushWidgetToLayer<T>` takes a function that sets the widget up before it shows. A Modular Activatable Widget pushed this way, or with Push Streamed Widget To Layer, knows its layer, so a widget pushed over it there later only covers it, rather than closing it ([4](#4-screens)). |
| Push Streamed Widget To Layer (Layer Tag, Widget Class) | Loads the class first, without a hitch, then pushes it. |
| Get Layer (Layer Tag) | The layer's stack or queue. |
| Register Layer / Unregister Layer (Layer Tag, Layer) | Adds a stack or queue of your own as a layer, such as one inside a screen. |
| Remove Widget From Layers (Widget) | Takes a widget off whichever layer has it, at once: without its close, and with what still shows of one. It only looks through the layers that Modular Root Layout or Register Layer registered, not one that **On Find Layer** finds (below). |
| Get Root Layout | The Modular Root Layout the subsystem made, if it made one. |

The **Modular UI Function Library** has the same pushes by player controller, for Blueprints that have one at hand.

**A root layout of Modular UI's own.** Make a Widget Blueprint with parent **Modular Root Layout**. Lay out a Common Activatable Widget Stack for each layer, one above the other, filling the screen, and name each in **Layers** with its tag. Set it as **Root Layout Class** in the project settings, and the subsystem makes one for each local player and keeps it on their screen, at **Root Layout Z Order**. With **Hide Root Layout With HUD**, it hides while the player's HUD is hidden, such as with the `ShowHUD` console command. Lay anything that should show over every layer in it too, such as message feeds.

**A root layout you have already**, such as CommonGame's Primary Game Layout: leave Root Layout Class empty, and bind the subsystem's **On Find Layer** in C++ to find your layout's layer by tag. Everything that opens on Modular UI layers then opens on yours:

```cpp
UModularUISubsystem::OnFindLayer().BindStatic([](const ULocalPlayer* LocalPlayer, FGameplayTag LayerTag) -> UCommonActivatableWidgetContainerBase*
{
 // Find the player's root layout and return its layer with this tag.
 return FindMyRootLayout(LocalPlayer) ? FindMyRootLayout(LocalPlayer)->GetLayerWidget(LayerTag) : nullptr;
});
```

Give your stacks a **Transition Duration** of 0 when the widgets on them have transitions of their own, as Modular Activatable Widgets do. Above 0, 0.4 seconds by default, the stack plays its own over theirs, takes every click until it's over, and lets go of a closing widget half way through, which cuts that widget's close short.

## 4. Screens

Make your screens, menus and popups Widget Blueprints whose parent is **Modular Activatable Widget**, or a C++ class based on it.

| Setting | Group | Description |
| --- | --- | --- |
| Input Config | Input | Whether input reaches the game, the UI or both while it's active: **Default** leaves it to what's under it, **Game And Menu** gives both, such as for a HUD, **Game** only the game, **Menu** only the UI, with the cursor. Common UI ignores input actions while the input mode is Game, so a widget with keys of its own, such as a HUD whose key opens an inventory, needs Game And Menu or Menu. |
| Game Mouse Capture Mode | Input | How the mouse behaves while the game gets input, shown only with Input Config Game or Game And Menu. Capture Permanently hides the cursor and keeps the mouse for play, as a HUD the player plays through needs; No Capture leaves the cursor free, for a widget the player points at, whose buttons the mouse couldn't reach otherwise. |
| Confirm Display Name | Input | What Accept does here, such as Select, shown in an action bar beside Accept's key. Accept stays Common UI's, so its key is set once, in your Common UI Input Data, and Accept itself still goes to the focused button, the highlight. Empty shows nothing. |
| Is Back Handler | Back | Common UI's own. Ticked, Back closes it, and so do the project's **Extra Back Keys** ([11](#11-the-highlight)). It's off from the start, so tick it on every screen the player leaves with Back: without it, Back does nothing there, and compiling can't tell. Context menus and prompt dialogs have it ticked already. |
| Is Back Action Displayed in Action Bar | Back | Common UI's own. Ticked, [action bars](#82-action-bars) show Back with its key while the screen takes input. It's off from the start. |
| Close Input Actions | Input | Input actions that close it as Back does, such as the key that opened it, so the same key toggles it: I for an inventory, M for a map. One on the left, right or middle mouse button never runs while a menu whose Input Config is Menu is open, as Common UI then passes only the mouse's thumb buttons on as keys, so those work. To close with the right mouse button, add it to the project's **Extra Back Keys** instead ([11](#11-the-highlight)). |
| Show Close Input Actions | Input | Close Input Actions show in action bars too, each by its Description beside its key, such as Resume beside the gamepad's Start on a pause menu. Off, the default, they work without showing, as for the key that opened the screen. Common UI's own **Display in Action Bar**, under Input too, shows every action the widget binds when ticked, whatever this says, so leave it off. The project's Extra Back Keys never show in action bars, whatever this says; **Back Icon Keys** can show one of them as Back's key ([11](#11-the-highlight)). |
| Keep Focus | Navigation | On, the default: keyboard and gamepad focus stays on it while it's on top and only the UI takes input, so the arrow keys, Tab and the gamepad always reach something on it: a press on it that nothing uses, such as on its empty space or a gap, leaves focus where it is, and focus it loses comes back where it was. Shown only with Input Config Menu or Default. It matters only while Always Show Highlight is off ([11](#11-the-highlight)): with it on, every such screen keeps its focus this way, whatever Keep Focus says. See **Focus** below. |
| Navigation Edge | Navigation | What the arrow keys, Tab, Shift+Tab and a gamepad's directions do at its edges: **Stop**, the default, keeps focus on it, so nothing under it, such as a screen under a menu, or a HUD under a screen, can be reached; **Wrap** goes round to the far side, as context menus and prompt dialogs do; **Leave** lets focus go to whatever is beside it. Use Leave on a widget placed inside another, such as a page of a screen, so the keys can reach the rest of that screen. Navigation set in the designer on the widgets inside it, and on its root, stands. |
| Pause Game | Pause | The world stops while it's open, and while a widget pushed over it covers it (**Covered, not closed** below). It starts again as the close begins, so the world comes back while it goes. |
| Open Reveal, Close Reverses Open, Close Transition | Transition | How its parts come in and go ([5](#5-transitions-reveals-and-animations)). Close Reverses Open, on by default, sends them back the way they came and plays OpenAnimation backwards unless there's a CloseAnimation; off, they all go with Close Transition, which plays only on the reveal's parts, so it does nothing for a widget without any. |
| Open Sound, Close Sound | Sound | Played as it opens, and as its close starts, however it closes. Neither plays as a widget pushed over it covers it, or as that widget goes and it shows again. |

Every key a screen binds is an input action players can rebind, whose keys are set in an Input Mapping Context, not on the screen ([8.4](#84-input-actions)). In C++, **Register Input Action** binds one of your own, holds included.

Compiling a screen checks its settings:

- It warns about a Close Input Action shown in action bars without a Description; Close Input Actions while Common UI's Enhanced Input support is off, or with Input Config set to Game; a Confirm Display Name while the project's Common UI Input Data has no Accept to show it beside; and a `TabList` or `Pages` that's another kind of widget, such as a plain Widget Switcher, as its tabs then open nothing (**Pages** below).
- It notes a Close Input Actions entry left empty; Show Close Input Actions ticked while Close Input Actions has no input action, as nothing then shows in action bars, and the project's Extra Back Keys never do; Display in Action Bar ticked while Show Close Input Actions is off; Pause Game with Input Config Game And Menu, as the world then stops while the game still takes input; and a Get Desired Focus Target on a widget whose Input Config is Game or Game And Menu while Game Mouse Capture Mode captures the mouse, so the mouse can't point at its buttons, which is right only for a HUD the player plays through.
- It notes an Input Config of Default, as such a widget opened over the game gets no key, not even Back: Default is only right for a page on another widget. It also notes a button with a Description while the designer has no Text Block named `DescriptionText` to say it in ([4.1](#41-the-description-line)).
- It notes a Menu without a Get Desired Focus Target, which starts on its first control (**Focus** below), and each Modular Activatable Widget placed inside it in the designer, such as a page, whose Navigation Edge isn't Leave, as that keeps the keys from the rest of the screen.

Name a widget animation **OpenAnimation** and it plays as it opens; name one **CloseAnimation** and it plays as it closes.

**Pages.** Name a [Modular Tab List](#8-buttons-tabs-keys-and-meters) on it **`TabList`** and the [Modular Page Switcher](#81-pages) that holds its pages **`Pages`**, and the two work together without a graph: each tab opens the page at its place. They're linked just before Event Construct, which can open a page already. One with a link of its own, made with Set Linked Switcher on Event On Initialized, keeps it.

**Closing.** Call **Close Widget**, not Deactivate Widget, so the close plays. Close Input Actions do the same, and so does Back with **Is Back Handler** ticked. The close is only a picture: as it starts, the screen is deactivated, so what's under it has the input, the focus and the pointer at once, and the player's next press counts there, however long the close takes. What still shows of the screen takes nothing and keeps its look: what was lit stays lit, and its description line and its action bar keep what they showed. A widget something hid or collapsed stays out of sight as it closes.

| Event | When | Good for |
| --- | --- | --- |
| On Close Started | Close Widget was called. The screen is still open. | What has to happen before the game goes on. |
| On Deactivated | Right after that, while the close still shows. Also when the screen closes at once, and as another widget covers it (**Covered, not closed** below). | Letting go of what the screen listens to. |
| On Closed | Nothing of the screen shows any more. Once for each close, however it closed. | What changes the screen's look, and Remove from Parent while **Is Activated** is false, as it can be opened again by then. Common UI shows the same widget again next time, so put back here what shows on it, such as a part you hid. |

**Is Closing** is true until On Closed. Opened again before that, such as by a quick second press of its key, the screen comes back in from where its close has got to, and On Closed comes first. A page of the screen that is a Modular Activatable Widget too stays for as long as the screen shows, and its On Closed comes just before the screen's. **Close Widget Now** closes it without the close, or takes away what still shows of one. In C++, `CloseWidgetThen` runs something once nothing of it shows any more, unless its level goes first.

**The highlight.** A menu has one highlight, the widget with keyboard and gamepad focus, which the mouse moves by pointing and the keys and a gamepad step ([11](#11-the-highlight)). While the player points, the button the pointer really moves onto takes focus, on a screen whose Input Config is Menu, or Default over a menu, while it takes input, so Accept and the keys act on and go on from what the player sees. Only enabled Common UI buttons that can take focus and be the highlight take it this way, never a text box or a slider. Nothing takes it as content appears or goes under a still pointer, or while a mouse button is held, such as while dragging a slider across buttons, and nothing under a menu or dialog that has the input takes it. The one exception is once a menu or dialog over the screen closes while the player points, with either Always Show Highlight setting: focus comes back where it was, then, once a frame has been drawn since, what the still pointer is on takes focus, a mouse button held or not, set directly, so without a sound, as the player pointed there last. Over a gap or nothing, focus stays where it came back. When what closed was on a Common UI stack whose Transition Duration is above 0, the input guard that stack puts up while it transitions can be under the still pointer at that moment, and then focus stays where it came back, as over a gap, until the player's first move. In C++, override `FindPointerTarget` for a widget that maps the pointer itself, such as a grid whose gaps belong to the cells beside them; it's asked for the still pointer too.

**Focus.** Slate sends a key only to the widget with focus and the widgets it's in, so while focus is on nothing, on the game viewport, or on the screen itself rather than anything on it, the arrow keys, Tab and the gamepad do nothing. A screen remembers where focus was on it, the last widget focus went to while the screen took input, and gives focus back there:

- as a dialog or menu over it closes, once the screen takes input again;
- as a widget pushed over it on its own layer goes (**Covered, not closed** below);
- with **Keep Focus**, or with Always Show Highlight on whatever Keep Focus says, whenever focus is lost: to nothing; to the game viewport or the screen itself, such as after a click on a tab or an action bar button, which take no focus; or to a widget of another screen that takes no input now, such as a cell of the screen under a menu, which Tab reached past the menu's last entry. Focus comes back at the end of the same engine frame, once its widget has been drawn, so one frame is drawn before it's back; lost while the core ticker runs, it comes back later in that same pass. A Modular Button stays the highlight through that frame (**Staying lit** below).

As a screen takes input again, such as once a dialog over it closes, Common UI gives focus to the screen's Desired Focus Target itself. A Modular Activatable Widget answers Common UI with the widget on it that had focus last, while that widget is shown and enabled and focus isn't on something on the screen already, so Common UI's own focus lands where focus was, rather than on the screen's start, and the start is never lit first. The screen gives focus there again once that widget is drawn, should it not have been yet. Common UI asks as the player changes input method too, such as picking up a gamepad, as if the screen, or the page it shows, had just opened: then the answer is what has focus already, on the page or beside it, so what's lit stays lit. Asked at any other time while focus is on something on the screen already, such as by a Blueprint that refreshes focus as it changes what it shows, and while nothing is remembered, as when the screen opens, it answers with the Blueprint's **Get Desired Focus Target**. Leave Common UI's own **Auto Restore Focus** unticked on a Modular Activatable Widget, as it is by default: it's a second memory of where focus was, beside this one.

**Staying lit.** A press on something that takes no focus, such as a tab or an entry of an action bar, takes focus off the highlighted widget, usually to the game viewport, until the screen gives it back at the end of the frame. A Modular Button keeps the highlight through that: as focus leaves the button, it asks each screen it's on, the nearest first, whether that screen takes focus back from where focus is going, and if one does, the button goes on counting itself focused. Its Highlight Style, its Lit Icon Color and its Description stay as they are, and Highlight Sound doesn't play as focus comes back. The button lets the highlight go at once, in the same focus change, when focus goes somewhere the screen doesn't take it back from, such as another button or a dialog; and otherwise once it's no longer drawn, or once the screen has finished giving focus back without focus reaching the button. On a screen that closes, what was lit stays lit for as long as the close shows, though focus is with what's under it already. In C++, `FModularHighlightHold` keeps the highlight this way for any widget that shows it from its own focus events ([14](#14-c-reference)).

A press on the screen that nothing uses, such as on its empty space, a gap or an image, doesn't lose focus at all while the screen keeps its focus, with Keep Focus or Always Show Highlight on, and focus is on something on it: focus stays where it is, so the highlight doesn't go out for a frame. A press on something on the screen that takes focus, such as a text box, a focusable List View or Scroll Box, or a user widget with Is Focusable ticked, still gives it focus. A press that closes the screen, such as a right-click that goes Back or a click off a context menu, leaves focus where it is too, until Common UI gives it to what's under the screen, so nothing else lights up in between; a screen that closes at once, with nothing to play, keeps nothing. A press on empty space reaches the screen only through something there that takes clicks, such as a full-screen background image whose Visibility is Visible; without one, it goes to the game viewport, and focus comes back as above.

On a screen whose Input Config is Menu or Default, a press of an arrow key, Tab or a gamepad direction while focus is on the screen itself goes there at once. Where focus goes back to is `GetFocusReturnTarget`, which a C++ subclass can override: the widget remembered, while it's still drawn, shown and enabled; else **Get Desired Focus Target**; else, for Input Config Menu, the screen's first control in designer order: a button, or anything else that takes focus, such as a slider, a check box or a list, looking inside the user widgets and Dynamic Entry Boxes on it too, and only at the page a widget switcher shows. Never a field to type in, such as a Text Box or a Spin Box, which would take the keys that change tabs as letters. A Menu without a Desired Focus Target starts on that first control as it opens, unless something on it has focus by then. Only a Menu starts this way: never a widget whose Input Config is Game or Game And Menu, such as a HUD, whose buttons must not take focus from play.

Focus only comes back while the screen is open and takes input, and while only the UI takes input, as with Input Config Menu, or Default over a screen whose Input Config is Menu, so focus is never taken from the game viewport during play, or from a dialog over the screen; and only while the game's window is the active one, so focus another window took, such as the editor's, stays there. While the game plays in the editor, focus lost to nothing comes back only while the cursor is over the game viewport, so a click on the editor's panels leaves focus there. A screen placed inside another, such as a page, leaves this to the open screen around it, which remembers focus for both. Focus given back doesn't move the cursor while the player points; while the keys or a gamepad step, the hidden cursor follows it there. **Focus When Drawn** gives a widget focus once it's drawn and can take it: focus given to a widget that isn't drawn yet is lost.

Whether a screen takes input, with nothing modal open over it, Modular UI tells from the bindings the screen made, as Common UI routes input to them. So every Modular Activatable Widget binds a hidden Accept that lets Accept through, unless it binds Confirm, which is Accept already, has Display in Action Bar ticked, which would show it, or the project's Common UI Input Data has no Accept. A screen without one needs another binding of its own, such as Back, for the pointer to give it focus, and for focus to come back to it. In C++, a subclass that binds Accept itself, such as to act on what the mouse is over, lets go of the hidden Accept with `SetPresenceBindingBound(false)` just before binding its own, as Common UI refuses a second binding of one action on one widget, and binds it again with `SetPresenceBindingBound(true)` just after unbinding its own; meanwhile its own Accept counts, as any binding the screen made does.

A screen that binds no hidden Accept, for one of the reasons above, has no binding for a moment when it binds one of its actions again, such as Back under another name, while that action is the only one it has bound. Modular UI takes that as the screen losing input and taking it back, as when a dialog over it closes: focus goes back where it was remembered, and, with Always Show Highlight off while the player points, what the still pointer is on takes the highlight. Any other binding of the screen avoids it.

**Covered, not closed.** A screen the Modular UI Subsystem pushed knows its layer. When another widget is pushed over it on that layer, a stack that shows only its top, the screen is put aside rather than closed: it keeps asking for the pause, keeps its description line and where focus was, plays no Close Sound, and its reveal, if still playing, jumps to its end. As the widget over it goes, it shows again as it was, with no Open Sound, Open Reveal or Open Animation, and focus goes back where it was. Taken off its layer while covered, such as with the layer cleared, it's closed: it stops asking for the pause and forgets where focus was. A widget added to a layer some other way, or on a queue, which shows one widget at a time while the rest wait, is closed whenever it's deactivated. In C++, `IsCovered` says a screen is covered now, and `IsCoveredOnLayer`, asked from `NativeOnDeactivated` before the base's, whether it's being covered rather than closed.

**Presses as menus open and close.** Players press quicker than menus come and go, so Modular UI decides which presses count:

- **As a menu opens**, Common UI gives it the input a frame or two later. Until then no key and no click reaches what's under it, so two quick presses never open two menus. A screen whose Input Config is Game And Menu leaves the game its input, so check that it isn't open yet before you open it with a key of the game.
- **The second of two quick clicks** goes straight to what's under the cursor by then, as a double-click, such as to the answer of a dialog that has just opened there. In the half second after a screen opens, or shows again, a left double-click on it presses nothing on it. After a click on a button that closed its menu, such as Cancel, the second click presses nothing on the menu under it either. A press beside a context menu closes it as the mouse button goes down, so the next click counts on what's under it. The game gets every click.
- **As the last menu closes**, a key still down does nothing in the game until it's let go and pressed again, so the key that closed a menu, held a moment too long, never makes the player duck or fire. A key pressed once the menu has closed counts, even a quick tap that's over before Common UI has given the game its input back. What the player does for as long as they hold a key, such as walking, running and aiming, can go on through a menu: add its input action to **Actions Held Through Menus** in **Project Settings › Plugins › Modular UI**, under **Input**. The key that closed the menu waits even then, and sticks go on by themselves. A game that takes its Input Mapping Context away under a menu can add it again after the menu has closed: the action goes on from there. The list is empty by default, so every key waits.

In C++, override `NativeOnOpeningDoubleClick` to use a double-click kept as a screen opens, such as to pass it on to what the screen opened for, and `KeepsPressFromContent` to keep presses from a part of the screen for a while, as a prompt's answers wait for the pointer to move ([7](#7-prompts)).

**When the keys or the gamepad do nothing on a menu**, `ModularUI.Focus.Status` and `ModularUI.Focus.Watch` show where focus is and why ([11](#11-the-highlight)).

> Widgets reuse their instances, so each opening starts the reveal afresh from hidden, unless the last close still shows, while a screen shown again after being covered comes back as it was. Leave the render opacity and render transform of revealed parts to the reveal: it adds to the values you set in the designer, but anything else animating them at the same time will fight it.

### 4.1 The description line

Console menus keep a line along the bottom of the screen that says what the player can do right now, such as "Adjust mouse and keyboard control settings." beside Key Bindings. Every Modular Activatable Widget can have one: name a Text Block **`DescriptionText`**, and optionally put it in a **`DescriptionPanel`**, which hides, without collapsing, while there's nothing to say.

The line describes actions, never things. What a thing is, such as an item's name and description, belongs in a details panel. A console inventory, for example:

| The player is | The line says | It comes from |
| --- | --- | --- |
| Browsing the items | Nothing: the details panel shows the hovered item | Default Description, left empty |
| On an option of the item's menu | What the option does: "Use the item.", "Combine items to make something new." | The menu, saying it on the screen's line ([6](#6-context-menus)) |
| Choosing the second item after Combine | What to do: "Select an item to combine with." | The screen's hint, `GetHint`, or **Show Description** from Blueprint |
| Moving an item | Where to put it, or why it can't go there | The screen's hint |
| On a button of an options menu | What it changes: "Adjust mouse and keyboard control settings." | The button's **Description** |

| Setting | Group | Description |
| --- | --- | --- |
| Default Description | Description | What it says while nothing else does, such as what the screen is for. Empty, as an inventory's is, hides Description Panel then. With Always Show Highlight off, it shows while the pointer is over nothing too. |

The line follows the highlight as **Always Show Highlight** says ([11](#11-the-highlight)). On, the default, it keeps describing the last thing highlighted until something else is, as console menus do, so the pointer crossing a gap leaves it as it was. Off, it goes back to Default Description as the highlight goes, such as when the pointer leaves the button it describes, together with the highlight's look. A widget saved with Keep Last Description off, the setting Always Show Highlight replaced, gets a warning as it compiles, and in the log as its class loads, until it's saved again.

What it says, the first that has something:

1. What's said on its behalf, the newest first: a [context menu](#6-context-menus) open over it saying what its highlighted entry does, or anything given **Show Description From**. **Show Description** does this for the widget itself, such as for a mode it's in. Each source clears only its own, with **Clear Description From** or empty text, so a menu closing never clears what a newer menu says, and as one stops, the one before it shows again.
1. What the widget asks of the player now, from C++ (`GetHint`), such as an inventory screen's hint for the item being moved. Call **Refresh Description** as it changes.
2. What's highlighted: the **Description** of the [Modular Button](#8-buttons-tabs-keys-and-meters) that's the highlight, or of a tab the pointer is on while nothing on the screen shows the highlight, or whatever a widget of your own passes to **Highlight For Description** as it shows the highlight, and **Unhighlight For Description** as it stops. In C++, `SetHighlightedDescription` describes something that isn't a widget of its own, such as a menu's entry; give it empty text for something that says nothing, such as an item under the cursor, so a button's description isn't kept for it.
3. Default Description.

A button reports itself to the nearest Modular Activatable Widget around it with a description line, so a button on a page inside a screen describes itself in the screen's line. A button without a Description leaves the line as it is, so on a screen with a line, give every button one. **On Description Changed** fires as the line changes, such as to fade it.

Which word for which line:

| Term | What it is | In Modular UI |
| --- | --- | --- |
| Description | What the highlighted option does, along the bottom of a menu | Description Text |
| Hint, on a menu | What to do now, such as "Select an area to place this item." | Description Text too, ahead of what's highlighted |
| Hint, while playing | Which key does what, as its moment comes, such as R and "Reload" | [Hints](#92-hints) |
| Details | What a thing is: an item's name, picture and description | A details panel of your own, such as Modular Inventory's item details widgets |
| Tooltip | A small box beside the cursor, while the mouse rests on something | Unreal's tooltips, such as an item widget's Mouse Tooltip Class in Modular Inventory |
| Message | Something gameplay tells the player, that comes and goes, such as "It's locked." | [Messages](#9-messages) |

## 5. Transitions, reveals and animations

A screen can move in two ways, and they play together:

| | Transitions and reveals | Widget animations |
| --- | --- | --- |
| Made in | Class Defaults, as data | The designer's Animations tab |
| Good at | Motion that depends on where and how the widget opened, such as a menu sliding out of the item it opened beside, whichever side that is; motion many widgets share, set once in a base class; parts arriving one after another | Anything else: colours, materials, glows, a pulse, a one-off flourish |
| Playing backwards | A close sends the parts back from wherever they got to, faster the less was shown | CloseAnimation, or OpenAnimation backwards with Close Reverses Open |

A close shows until the later one has ended. Use both freely: a context menu's Open Transition slides it out of its anchor while its OpenAnimation brightens its frame.

**Reveals.** Each entry of **Open Reveal** names a widget in the designer and how it comes in:

| Field | Description |
| --- | --- |
| Widget | The widget's name, such as `ItemGrid`. Everything inside it comes in with it. None is the whole screen. |
| Transition | How it comes in. Give the parts different **Delay**s so they arrive one after another. |

A name that matches no widget is skipped, with a warning in the log. A widget named twice keeps its first entry. Group widgets that move together under one panel and reveal the panel. To bring in a **Background Blur**, reveal it with a fade: with **Apply Alpha to Blur** on, its default, the blur weakens with its opacity. An entry with a Duration of 0 and a Delay pops the widget in once the delay has passed.

**Transitions.**

| Setting | Description |
| --- | --- |
| Delay | How long it waits before it starts. Coming in, the widget stays hidden meanwhile. |
| Duration | How long it takes once it starts. |
| Easing, Easing Strength | How it speeds up and slows down. Ease Out starts quick and settles. |
| Curve | Used instead of Easing. Rise past 1 before settling on it to overshoot. |
| Fade, Fade From | Fades in from this opacity. |
| Slide, Slide Distance, Slide From | Slides in from this many pixels away. **From Origin** slides out from where the widget opened, such as away from what a menu opened beside; without an origin it slides up. |
| Slide Unit | What Slide Distance counts: **Pixels**, or **Own Size**, the widget's own width or height along the slide, so 1 slides it in from exactly its size away, such as out from behind what clips it. |
| Scale, Scale From, Scale Origin | Grows from this fraction of its size, from its middle or from its corner nearest the origin. |

A new one fades in from nothing and slides 16 pixels from its origin, within 0.1 seconds, with Ease Out at a strength of 2, no Delay and no Scale. Scale grows from 0.9 once it's ticked. Some settings start with a transition of their own, such as a message feed's, and the yellow arrow beside them goes back to that one.

A transition always starts and ends exactly where it should, whatever the curve does on the way.

**Fades and stacked layers.** A fade sets a widget's Render Opacity, and the engine applies that to each thing drawn inside the widget by itself, not to the widget as one picture. So where one opaque layer is drawn on another, such as a lit background over an unlit one, or an empty slot's outline over the slot's background, the lower one shows through the upper one for as long as the fade lasts, and the upper look seems to go out before the rest does. For a look that fades cleanly, draw only one opaque layer in any one place: show one background or the other, never both, such as by hiding the unlit background from **On Highlight Changed** while a Modular Button's `Highlight` widget shows ([8](#8-buttons-tabs-keys-and-meters)). A layer that only adds to what's under it, such as a frame or a glow, fades cleanly as it is. A widget animation that sets Render Opacity fades the same way. A **Rounded Box** brush's outline keeps its full strength through a fade, unless **Use Brush Transparency** is ticked in its Outline Settings.

## 6. Context menus

A **Modular Context Menu Widget** is a small menu opened beside something, such as Use, Equip and Drop beside an item, or Set Waypoint beside a map marker. Push it onto a layer, give it an anchor, and it places itself beside it, staying on screen. Modular Inventory's item menus are context menus. The arrow keys, Tab and a gamepad stay on it while it's open, going round from its last entry to its first, as its **Navigation Edge**, under Navigation, is Wrap; Stop keeps them on it without going round.

**Layout.**

- **`MenuPanel`** (required): the menu, inside a Canvas Panel that fills the screen, with Size To Content ticked, so it can be moved beside its anchor.
- `MenuContent`, optional: everything the menu shows, its background included, inside Menu Panel, for **Slide From Behind Anchor**. Menu Panel then has no background of its own.
- `MenuClip`, optional: a widget inside Menu Panel, filling it, with Menu Content inside it, such as a Size Box around Menu Content. Slide From Behind Anchor then cuts the menu off at Menu Clip's edge instead of Menu Panel's. Only needed for something drawn past the menu's edge, such as a shadow under it, which Menu Panel would cut off too: put that in Menu Panel, beside Menu Clip.
- The root: a full-screen, hit-testable Border, so clicks off the menu reach it and nothing behind it can be hovered while it's open. It can be a dim backdrop for a modal menu.
- Entries: the buttons inside Menu Panel, placed in the designer, whose On Clicked you bind, or made with **Add Entry** in `EntryPanel` from **Entry Button Class**, which **On Entry Chosen** reports. A Modular Button shows an entry's label and icon, and the highlight with its Highlight Style.
- `DescriptionText`, optional: what the highlighted entry does, the menu's own [description line](#41-the-description-line): an entry's Description, or what `GetEntryDescription` says for it. With **Show Description On Screen**, the screen the menu opened from says it too, along its bottom, so most menus need none of their own.
- For prompts asked in the menu: `PromptPanel` with `PromptText`, `ConfirmButton`, `CancelButton`, for counts `QuantitySlider` and `QuantityText`, and for prompts with more than two answers `AnswerPanel`; optionally `PromptTitleText` and `PromptBackdrop` ([7](#7-prompts)).

**Anchor.** **Set Anchor Widget** opens it beside a widget, **Set Anchor Box** beside a box on the screen, such as a click's position, and **Set Anchor To Focus Or Cursor** beside the focused widget while the keys or a gamepad step, or at the cursor while the player points with the mouse. A menu pushed without one opens that way too. Call them as the menu is pushed, before it shows. The menu opens beside the spot the widget is laid out at just then, and while the widget still moves, such as on a screen that slides in, the menu goes along with it until it stands still, for one second at most. A menu covered by a widget pushed over it on its layer shows again where it was; otherwise it's anchored afresh each time it opens.

**The highlight.** One entry is highlighted at a time, the one with focus: the first as the menu opens, then whichever the pointer moved onto, or the keys or a gamepad stepped to ([11](#11-the-highlight)). Accept picks it, Description Text says what it does, and entries that are Modular Buttons show it with their Highlight Style ([8](#8-buttons-tabs-keys-and-meters)). **Get Highlighted Entry** returns it, and **On Entry Highlighted** (Entry, Description) fires as the entry showing it changes, for anything else to show about it. While a prompt asks in the menu, its buttons take the highlight, and both lines keep saying what the entry that asked does. With Always Show Highlight off, while the player points at nothing, or another window has the keyboard, no entry shows the highlight: Description Text and the screen's line clear, On Entry Highlighted fires with None, so clear what you show with it, and Accept does nothing until the pointer is on an entry. A press that leaves the menu open, such as on a gap between entries, or off it while Outside Click is Block, leaves focus where it is, as on any screen that keeps its focus ([4](#4-screens)). So does a press that closes the menu, such as a click off it or a right-click that goes Back: the highlighted entry stays lit until the menu has gone, as it does when a key closes it.

**Settings:**

| Setting | Group | Description |
| --- | --- | --- |
| Placement | Context Menu › Placement | **Toward Center** (beside the anchor, toward the middle of the screen), **Right**, **Left**, **As Designed** (wherever Menu Panel is laid out, such as the middle of the screen) or **At Cursor** (down and to the right of the cursor, as desktop menus open, while the player points with the mouse; while the keys or a gamepad step, as Toward Center, beside the anchor, or the focused widget without one). Each but As Designed moves in as far as it takes to stay on screen. |
| Menu Gap, Screen Padding | Context Menu › Placement | Space between the anchor, or the cursor, and the menu, and kept between the menu and the screen's edges. Hidden As Designed, which uses neither. |
| Outside Click | Context Menu › Dismissing | What a click off the menu does, with any button but the right: **Close** only closes it, **Pass Through** closes it and goes on to what's under it, where the menu knows how to reach it, and **Block** keeps it open until an entry is picked or Back. A click is on the menu anywhere inside Menu Panel's rectangle, the gaps between its entries and its empty corners included, and off it anywhere else, so keep Menu Panel no bigger than the menu looks. |
| Right Click | Context Menu › Dismissing | **Project Default**, the default, is Back while the project's **Extra Back Keys** have Right Mouse Button ([11](#11-the-highlight)), and Pass Through otherwise. **Back** goes back a step wherever the cursor is, as Escape does: out of a prompt, then out of the menu, as in games where the right mouse button means Back. **Pass Through** does as desktop menus do: off the menu, it closes it and reaches what's under it, so right-clicking something else opens its menu instead; on the menu, nothing. **Ignore** does nothing. Whichever it comes to decides for the menu: Extra Back Keys don't go Back on it as well. During a drag and drop with the mouse, a right-click does what Extra Back Keys say instead ([11](#11-the-highlight)). **Get Effective Right Click** says which it is. |
| Show Description On Screen | Modular UI › Description | What the highlighted entry does shows in the [description line](#41-the-description-line) of the screen the menu opened from too, as console menus say it along the bottom of the screen, from as it opens until it starts to close. That screen is the nearest Modular Activatable Widget with a description line around the menu's anchor widget, or the one **Set Description Screen** gives, such as for a menu anchored to the cursor. On by default. |
| Prompt Presentation | Context Menu › Prompt | Where an entry's question goes: **Inline**, **Overlay** or **Dialog** ([7](#7-prompts)). |
| Confirm Style | Context Menu › Prompt | How entries that ask to confirm do so, unless an entry says otherwise: **Prompt**, the default, asks yes or no; **Hold** has the player hold the entry's button instead, with no question ([7](#7-prompts)). A count to choose, or a list of answers, always asks. |
| Hold Description Format | Context Menu › Prompt | What Description Text says for an entry whose button has to be held, so the player knows to hold it before pressing it, such as `{Description} Hold to confirm.`. `{Description}` is what the entry does; `{Description}` alone, the default, adds nothing. |
| Open Transition | Modular UI › Transition | How the menu comes in: the whole menu fades, and Menu Panel slides and grows out of its anchor. Leave the layer's own transition at 0. |
| Slide From Behind Anchor | Modular UI › Transition | The menu slides out from behind its anchor, as a drawer from under a desk, rather than appearing over it: Menu Panel clips what's inside it, and `MenuContent` slides in from the anchor's side by its own size, with Open Transition's timing, easing and fade. Without Menu Content it slides as Open Transition says, with a warning in the log. |

The prompt's own settings, Prompt Class, Prompt Layer, Answer Button Class, Quantity Format and Confirm Starts On Cancel, are under Context Menu › Prompt too, each shown only where it's used ([7](#7-prompts)).

A new menu opens Toward Center, without a gap or padding, closes on a click off it, and leaves a right-click to the project. Show Description On Screen is on, questions ask Inline with a Prompt, and Slide From Behind Anchor is off.

Compiling a menu warns about a `MenuPanel` that isn't directly in a Canvas Panel, as it then opens where the designer has it, unless Placement is As Designed. It warns about Prompt Presentation Dialog without a Prompt Class or a Prompt Layer, as its prompts then ask Inline, and about an Open Reveal step for the whole menu, Menu Panel or Menu Content, which Open Transition already fades or moves, as the step would take Open Transition's place: reveal the parts inside Menu Content instead. It also warns about a menu with some of a question's widgets but no `PromptPanel`, or no `ConfirmButton`, such as after one was misspelled: it can't ask then, so whatever asks first happens at once, as if the player had said yes. A menu whose questions all list their answers, with an `AnswerPanel`, an Answer Button Class and no `CancelButton`, needs no Confirm Button, and only gets a warning for a button in its Prompt Panel that does nothing as it's pressed, which looks like a misspelled one: a button for something else has its **On Clicked** event in the graph. A menu with none of a question's widgets does what asks first at once, on purpose. A menu saved with Keep Entry Highlighted on, a setting Always Show Highlight replaced, gets a warning as it compiles, and in the log as its class loads, until it's saved again: the highlight no longer shows with the Selected look, so give its entry buttons a Highlight Style.

Its **Input Config** is Menu, and it's modal: whatever is under it keeps its actions to itself while it's open, even in a stack inside a screen.

**Sliding out from behind.** A menu opened beside something, such as an item, reads best coming out from under it. Lay it out as Menu Panel (no background) › Menu Content (the background and everything else), tick **Slide From Behind Anchor**, and give Open Transition a short duration, such as 0.12 seconds with Ease Out, and a slight fade. With Placement Toward Center it comes out of whichever side it opens on. Menu Panel's clipping does the work, so the menu is never drawn over its anchor, whichever layer it's on: it's cut off at Menu Panel's edge beside the anchor until it has slid out. Keep **Menu Gap** small, such as 0 to 4 pixels, so it comes out right at the anchor's edge.

**Action bars.** Give it a **Confirm Display Name**, and tick **Is Back Action Displayed in Action Bar**, as on any screen ([4](#4-screens)), and Confirm and Back show in an action bar while it's open, best a [Modular Bound Action Bar](#82-action-bars). Both are bound once and never change while the menu is open, so the bar doesn't flicker or reorder as the highlight moves over the entries. Confirm only shows what Accept does: Accept goes to the focused entry, the highlight, which the pointer moves onto the entry it points at, and Accept held down never presses an entry, as the menu keeps its repeats from them. Should focus have left the entries, Accept with Confirm bound gives the highlighted entry focus back, and the next Accept picks it.

**Which settings for which game?**

| Style | Outside Click | Right Click | Placement |
| --- | --- | --- | --- |
| Console-style, such as survival horror played with a mouse: right-click is Back | Close | Back, or Project Default with Right Mouse Button in Extra Back Keys | Toward Center |
| Desktop-style, such as a CRPG or a looter: right-click opens a menu | Pass Through | Pass Through, or Project Default without Right Mouse Button in Extra Back Keys | At Cursor |

A question in the middle of the screen, such as whether to save before quitting, is a prompt dialog and no menu, however many answers it has: it gives whoever asked one answer, and Back is one of them ([7](#7-prompts)).

**Entries made in Blueprint.** **Add Entry** takes an entry with an **Id**, **Label**, **Description**, **Icon**, **Enabled**, **Ask First** with a **Prompt** and a **Confirm Style** (**Menu Default**, **Prompt** or **Hold**), both shown once Ask First is ticked, and **Keeps Menu Open**. On Entry Chosen gives its Id, the count chosen, 0 for a yes or no, and the Name of the answer, for a prompt that lists its answers. **Clear Entries** removes them, and placed buttons stay. Add entries on **Event On Initialized**, or call Clear Entries first: Common UI shows the same menu again the next time, with the entries it has, so those added each time it opens would be there twice.

An entry placed in the designer can ask first, too: call the menu's **Show Prompt** with a request in its On Clicked, and do what it does on **On Prompt Answered**, when Confirmed is true.

From C++, override `PassPressThrough` to reach what's under the menu, `GetEntryDescription` for what Description Text says, `FindDescriptionScreen` for which screen says it too, and `GetEntriesWidget` for what an inline prompt hides. `DescribeHighlightedEntry` says something else for the highlighted entry, such as why it can't be picked, on both lines, and `NativeOnEntryHighlighted` is On Entry Highlighted for C++, with null while no entry shows the highlight. `SetEntryConfirmsByHold` makes an entry of your own confirm by being held, as Add Entry does for its entries ([7](#7-prompts)).

## 7. Prompts

A **prompt** asks the player something before an action: to confirm, how many, or which of a few answers. Its request has a **Kind** (Confirm or Quantity), a **Title**, a **Message** (`{Count}` and `{Max}` are filled in as the count changes), **Confirm Label** and **Cancel Label** for Modular Buttons, **Answers** for a question with more than two (**More than two answers** below), and for counts **Min Count**, **Max Count** and **Default Count**. An empty Title or Message takes no room. An empty label shows the button's own, whatever the question before it put there, as the same widgets show one question after another.

A context menu asks where its **Prompt Presentation** says:

| Presentation | Where the question shows |
| --- | --- |
| Inline | In `PromptPanel`, in place of the entries: the menu becomes the question and goes back to its entries after. As compact as it gets, and the player's eyes stay where they were. Lay Prompt Panel out inside Menu Panel. |
| Overlay | In `PromptPanel` wherever it's laid out, such as the middle of the screen, over the menu, whose entries stay where they are, disabled. `PromptBackdrop`, such as a dim full-screen image, shows behind the question. Clicks off it don't close the menu. |
| Dialog | In a **Prompt Class** dialog of its own, pushed onto **Prompt Layer**, so one dialog serves every menu, as a game's confirmation dialog. Pick a layer above the menu's, as a stack only shows its top: on the menu's own layer, the dialog would cover the menu. Missing one of them, it asks inline, and compiling the menu warns. |

**Confirm Starts On Cancel** starts a confirmation on Cancel Button, so the quick answer is the safe one; a count to choose starts on Quantity Slider. A Prompt Class dialog starts, and shows the count, as its own Confirm Starts On Cancel and Quantity Format say, so the menu hides its own two while Prompt Presentation is Dialog with a Prompt Class. Back, or a right-click while the menu's Right Click comes to Back, answers no and goes back to the entries, in a dialog too, whatever the dialog's own Right Click says.

A question can appear under the cursor, where the entry that asked was, so its answers take a left-click only once the pointer has moved 2 pixels since it appeared: the click that asked, or a quick second one, never answers a question the player hasn't read. The keys, a gamepad's Accept and a right-click answer at once. A prompt dialog waits the same way. When it opens straight from play, the engine shows the cursor again in the middle of the screen, maybe on an answer: that's no move of the player's, so the click still waits, and the answer the dialog starts on stays lit ([11](#11-the-highlight)).

**More than two answers.** A question can list its own **Answers**, such as Save and Quit, Quit, and Cancel. Each has a **Label**, which its button shows, and a **Name**, which tells whoever asked that it was this one. They need a place in the dialog, or in the context menu's Prompt Panel:

1. Add a panel named **`AnswerPanel`**, such as a Vertical Box, and move Confirm Button and Cancel Button into it, so a question with its own answers takes the same place.
2. Set **Answer Button Class**, the button each answer gets, such as the class of those two.

A question that lists answers gets a button for each, in their order, and Confirm Button and Cancel Button make way. One that lists none asks with those two, so nothing changes for the questions you have. Without a place for them, a question asks with those two whatever it lists, and the log says so.

One of the answers counts as Cancel: Back gives it, and with Confirm Starts On Cancel, the question starts on it. It's the last one, so list the safe one last, or name another in **Cancel Answer**. A question's only answer, such as OK, is a yes, and Back gives it too.

To ask one in a Blueprint, make a variable of the type **Modular Prompt Request**, fill in its words and its Answers in its Default Value, and plug it into Show Modular Prompt. The node's **Answer** is the Name of the one picked. **Confirmed** fires for each of them but the one that counts as Cancel, so a **Switch on Name** after it, with a pin for each Name, goes on from there. **Cancelled** fires for the one that counts as Cancel, and with None when the dialog closes without an answer, such as when the level changes. In a context menu, **On Entry Chosen** and **On Prompt Answered** say the answer too.

**Quantity Slider**, as every slider, has Requires Controller Lock ticked by default, so the keys and a gamepad take hold of it with Accept before left and right change the count; untick it on the slider for left and right to change the count at once.

**Hold to confirm instead.** A yes or no can be asked by holding the entry's button instead of with a prompt, as Destiny dismantles gear: set the menu's **Confirm Style** to **Hold** for every entry that asks to confirm, or an entry's own **Confirm Style** for one alone, and **Prompt** goes back to asking. A count to choose, or a list of answers, always asks, as a hold can't choose one. A hold suits a rare action that's hard to undo, such as discarding, done as one deliberate gesture without a question in the way; keep it short, 0.5 to 1 second, and never use it for frequent actions.

- The menu sets Common UI's **Requires Hold** on the entry's button while it confirms this way, and puts back the button's own after. Common UI then times presses of the button: the mouse held on it, Accept held while it has focus, and a gamepad's Accept, which Common UI turns into a press at the focused button. It presses the button only once the hold completes, and the entry is then chosen without a question. Letting go first does nothing.
- The hold time is the button's **Hold Data**, a Blueprint of **Common UI Hold Data** with a **Hold Time** and a **Hold Rollback Time** for each input method, or without one, the project's **Default Hold Data**, in **Project Settings › Game › Common Input Settings**. Give every input method a Hold Time, and a Hold Rollback Time of 0, so letting go drops the fill to 0 at once. A button without any hold time could never be pressed, so its entry asks with the prompt instead, and the log says so.
- The button's own key, its **Triggering Enhanced Input Action**, has to be held too, for the same time, through the Modular UI Hold Subsystem ([8.4](#84-input-actions)), on a Modular Button or an Inventory Item Action Button.
- Accept's key holds the highlighted entry, the one with focus: the entry the pointer moved onto, or the keys or a gamepad stepped to. Each hold starts from a press of its own, so Accept held down since before the menu opened never holds an entry.
- Say it's a hold before it's pressed: **Hold Description Format** adds a line, such as `{Description} Hold to confirm.`, and a Modular Button's **Hold Fill** can show an empty track across the button at rest ([8](#8-buttons-tabs-keys-and-meters)).

**Prompt dialogs.** A Widget Blueprint with parent **Modular Prompt Widget**, with `PromptPanel`, `TitleText`, `PromptText`, `ConfirmButton`, `CancelButton`, `AnswerPanel`, `QuantitySlider` and `QuantityText`. Each is optional, but without `ConfirmButton`, a question for a plain yes or no has no yes, and without `TitleText` and `PromptText`, nobody can read the question: compiling warns about both. A dialog whose questions all list their own answers needs neither `ConfirmButton` nor `CancelButton`, but an `AnswerPanel` with an **Answer Button Class**, and only gets a warning for a button that does nothing as it's pressed, which looks like a misspelled one. **On Request Changed** fires with each question, for anything else that follows from it, and **Get Request** returns it. It behaves as the same question asked inline in a context menu: the arrow keys, Tab and a gamepad go round its answers, as its **Navigation Edge** is Wrap; its answers say nothing in Description Text, as the question is on screen; and action bars show its **Confirm Display Name**, Select, beside Accept's key, and Back beside Back's key, as Common UI's **Is Back Action Displayed in Action Bar**, under Back, is ticked. A dialog Blueprint that never changed these has them. Its answers take a left-click only once the pointer has moved 2 pixels since it opened, and **Confirm Starts On Cancel**, on by default, starts a confirmation on Cancel Button; off, on Confirm Button.

**Right Click** decides what a right-click does, on the dialog or off it: **Cancel** answers no, as Back does, **Ignore** does nothing, and **Project Default**, the default, cancels while the project's Extra Back Keys have Right Mouse Button and does nothing otherwise. A context menu whose Right Click comes to Back has the questions it asks in a dialog cancel on a right-click, whatever the dialog's says. During a drag and drop with the mouse, a right-click does what Extra Back Keys say instead ([11](#11-the-highlight)). A dialog saved with the old Right Click Cancels off loads as Ignore. The project's other Extra Back Keys answer no, as Back does, on the dialog or off it. **Click Outside Cancels** makes a left-click off Prompt Panel answer no; other mouse buttons don't, unless they're Extra Back Keys. A press that leaves the dialog open, such as on its empty space, leaves focus on the answer it's on, as on any screen that keeps its focus ([4](#4-screens)), and so does one that cancels it, until the dialog has gone. A dialog covered by a widget pushed over it on its layer, such as another question, keeps waiting for its answer, and answers no if it's taken off its layer meanwhile. To ask from anywhere, use the **Show Modular Prompt** node with a Prompt Class, a layer such as `UI.Layer.Modal` and a request: it fires **Confirmed** with the count chosen, or **Cancelled**, and **Answer** says which one it was: Confirm, Cancel, or the Name of one of the question's own. Without a Prompt Class, or a layer of that tag, nothing shows, and Cancelled fires at once with None.

## 8. Buttons, tabs, keys and meters

**Modular Button** is a Common UI button with a `Label`, a [Modular Text](#810-text-size) or a Common Text, and an `Icon`, an Image: **Label Text**, **Icon Texture**, **Icon Color** and **Lit Icon Color** (while it's the highlight, or selected), and **Justification**, which moves the Horizontal Box holding Icon and Label, placed in an Overlay or a Border or as the button's root, or with **As Designed** leaves it where the designer has it. An ordinary Text Block as Label takes no text style, so its words keep their color whatever the button's styles say. **Set Label Text** and **Set Icon Texture** change the two while the game runs. Its **Description** shows in the [description line](#41-the-description-line) of the screen it's on while it's the highlight; Set Description changes it. **Modular Tab Button** adds a `SelectedFrame`, such as an underline, which only shows on the open tab, a **Selected Icon Scale**, and **Always Show Label**: unless it's ticked, a tab with an icon shows its Label only while it's open.

**The highlight.** A menu's highlight is its focused button ([11](#11-the-highlight)): a button is the highlight while it has focus and the player steps with the keys or a gamepad, or points at it, or, with Always Show Highlight on, whatever put focus on it, such as the menu opening on it. Never while another window has the keyboard. A Modular Button shows it with **Highlight Style**, a Common UI button style used instead of its **Style** while it's the highlight. For one button lit at a time:

- Give Highlight Style the lit look in Normal Base and Normal Hovered alike, and its text styles, as the pointer is often on the highlight.
- Give Style a Normal Hovered equal to its Normal Base, so a button under a still pointer doesn't look lit without being the highlight.
- Set Normal Pressed and Disabled in both too: one left alone is a white box, drawn while the button is pressed or disabled.
- Make the change easy to see, as WCAG 2.4.13 (Focus Appearance) asks: at least 3:1 contrast between the two looks, over at least a 2-pixel outline around the button or a fill of it.

Without a Highlight Style or a `Highlight` widget (below), a button shows the highlight only through Style's hovered look, while the pointer, or the cursor hidden on it while the keys or a gamepad step, is on it, so a menu opening on it with the mouse shows nothing. **Lit Icon Color** and the Description follow the highlight too, never the pointer resting on a button that isn't it, so only one button's icon is lit. **Is Highlighted** says whether the button is the highlight now. **Set Base Style** sets the look it has while it isn't, such as one for an option that's the one in use: use it rather than Set Style, whose look the highlight would replace. A style set with Set Style still becomes the look the highlight goes back to, and **Get Base Style** returns that look.

**A highlight a style can't draw.** For a glow that reaches past the button, a frame over its content, or a pulse, name a widget `Highlight` in the button's designer. It's shown while the button is the highlight and hidden otherwise: hidden, not collapsed, so nothing moves, and it never takes the pointer. In the designer it shows as you left it. **On Highlight Changed** fires as the button becomes the highlight, and as it stops being it: play a looping animation on true and stop it on false. It also fires with false as a button that is the highlight leaves the screen, so nothing is left playing on a menu that's reused. In C++, override `NativeOnHighlightChanged`. A `Highlight` widget is drawn with the button's unlit look, not in its place, so where it covers that look, hide the unlit background from On Highlight Changed if the button's menu fades ([Fades and stacked layers](#5-transitions-reveals-and-animations)). All three follow **Is Highlighted**, so they always light together:

| Part | What it does | Use it for |
| --- | --- | --- |
| **Highlight Style** | Swaps the button's own Style: its background, padding and text styles. | The lit look of the button itself. |
| `Highlight` | Shows a widget of your own, drawn where the designer has it. | A look that reaches past the button, such as a glow with a negative padding, or one drawn over or under its content. |
| **On Highlight Changed** | Nothing by itself. | Animations, such as a pulse of the `Highlight` widget. |

Each works without the others, and neither Highlight Style nor `Highlight` replaces the other: use one, or both together. Give a `Highlight` widget's images an Image Size smaller than the button, so it never sizes the button, and a cue beside color, such as an outline or a change of brightness, so players who can't tell the colors apart see it. Keep a pulse slow, at one cycle a second or slower, and never a flash: WCAG 2.3.1 (Three Flashes or Below Threshold) allows no more than three flashes in a second. A panel that draws the button over the ones beside it while it's lit, such as a Canvas Panel given a higher ZOrder from `NativeOnHighlightChanged`, keeps a look that reaches past the button from being covered by them.

**Highlight Sound** plays once each time the player makes the button the highlight: the pointer moving onto it, the keys or a gamepad stepping to it, or, with Always Show Highlight off, the pointer moving back onto it after leaving it for something that takes no highlight, such as a gap, which put its highlight out. With Always Show Highlight off, it also plays as the player's own pointer first lights a button focus is on already, such as one a menu opened on while the pointer was elsewhere. Never as the game puts the highlight there itself, such as a menu opening on it, focus coming back to it after a dialog, or a menu closing with the still pointer on it, and never as the pointer comes back onto it while it's still the highlight, as with Always Show Highlight on. Use it for the tick of a step, rather than a Hovered sound in Style or Highlight Style, which Common UI plays each time the cursor enters the button, the cursor hidden on the highlight included, so it can tick twice for one change.

**A button that can't be used now.** For something the player should see although it can't be used at the moment, such as an item menu's Use at full health, lock the button with Common UI's **Set Is Locked**, rather than disable it. A locked button can still be the highlight, so the description line can say why, and a press does nothing but fire **On Lock Clicked**. Two styles, under Modular Button › Unavailable, show it:

| Setting | Description |
| --- | --- |
| Unavailable Style | Used instead of Style while the button is locked, such as a greyed-out look. Empty, a locked button looks like any other. |
| Unavailable Highlight Style | Used instead of Highlight Style while it's locked and the highlight, such as Unavailable Style's greyed-out look with the highlight's outline, so the player sees both. Empty uses Highlight Style. |

In both, the icon takes the color of the style's text, so nothing in the button looks as if it could be used. Keep the words readable, at least 3:1 against what's behind them, and say why in words too, as grey alone is easy to miss. Answer a press, so the player knows it arrived: give both styles a **Locked Clicked Sound**, and play a short animation from On Lock Clicked, such as a shake a few pixels wide.

Compiling a Modular Button warns about a **Label Text** without a `Label`, as its words then show nowhere, in its own Blueprint and wherever it's placed; about a Highlight Style or an Unavailable Style without a Style, as the button then has no look to go back to and never shows them; about a `Label` that takes no text style, such as an ordinary Text Block; and about **Requires Hold** while neither the button's Hold Data nor the project's Default Hold Data is set, as it could never be pressed. It notes a Style whose Normal Hovered differs from its Normal Base while there's a Highlight Style, unless the Style has Single Material ticked, as Common UI then draws its one material for every state; a button with neither a Highlight Style nor a widget named `Highlight` while Always Show Highlight is on, checked where the Blueprint has a designer of its own; and a Hovered sound in Style or Highlight Style. It warns about a widget named `Highlight` in a button that's never the highlight, such as a tab, as it would never show.

**Tabs aren't the highlight.** A Modular Tab Button takes no focus, as keys change tabs, so it's never the highlight: it never takes focus from the pointer, never shows Highlight Style or a `Highlight` widget, never fires On Highlight Changed, and isn't checked for a Highlight Style as it compiles. Its Class Defaults leave out Highlight Style, Unavailable Highlight Style and Highlight Sound, which would do nothing. For a sound as the pointer comes onto a tab, set its Style's **Hovered Sound**: the open tab makes it too, unless the Style has a **Selected Hovered Sound**. Give its Style a Normal Hovered equal to its Normal Base too, and let the Selected look mark the open tab, whose icon takes Lit Icon Color. Its Description shows in the screen's line while the pointer is on it and nothing on the screen shows the highlight, so the line describes the highlight whenever there is one.

**A button's key.** A Common UI button can have a key of its own, its **Triggering Enhanced Input Action**, that presses it, such as an item action's key in an item menu. Name a [Modular Input Key Widget](#811-input-keys) `KeyWidget` in a Modular Button and the button shows that key there: only its own key, never Accept's, collapsed while it has none, and following rebinding and the device in use. While the button is disabled, the key stays, unless you untick Common UI's **Display Input Action when Not Interactable**, which is ticked from the start. Its **Show On** shows the key only on a gamepad, or only on keyboard and mouse. Where it sits is the designer's. Give it a column of its own: an outer Horizontal Box holding the Overlay with the Icon and Label row, set to Fill, then a Size Box with the key widget. The keys of a list then line up at the button's edge whatever the labels' length, never cover a label, and a button without a key keeps its whole width, as a Size Box whose child is collapsed takes no space. The Size Box's size is the key's: wrap the key widget's `KeyIcon` in a Scale Box set to Scale To Fit, Down Only, and it shrinks to fit without making the button any bigger. Common UI's own `InputActionWidget`, a Common Action Widget, or a Modular Action Widget in its place ([8.2](#82-action-bars)), shows the same key; use one or the other. Without either, the key still presses the button, unseen.

**A button that has to be held.** With Common UI's **Requires Hold** ticked, or set by a context menu for an entry held to confirm ([7](#7-prompts)), a Modular Button is only pressed once it has been held for its hold time: the button's **Hold Data**, or else the project's **Default Hold Data** in **Project Settings › Game › Common Input Settings**. The mouse held on it, Accept held while it has focus, and a gamepad's Accept all hold it, timed by Common UI; its own key holds it too, timed by the Modular UI Hold Subsystem, for the same time ([8.4](#84-input-actions)). A press repeated while it's held, such as a key repeating, carries on with the same hold. Buttons without Requires Hold behave as they always did.

| Hold setting or event | Description |
| --- | --- |
| `HoldFill` | Optional. Shows the hold: an Image, whose material's Hold Progress Parameter goes from 0 to 1 as the button is held, or a Progress Bar, whose Percent does. Collapsed while the button doesn't require a hold, so buttons that never hold look as they did, and never hit-testable. Letting go early empties it at once, and a completed hold stays full for Completed Fill Time. |
| Hold Progress Parameter | The scalar parameter of Hold Fill's material that follows the hold. `Progress` by default. |
| Completed Fill Time | How long Hold Fill stays full once a hold completes, so the player sees it finish, such as while its menu closes. 0.25 seconds by default; 0 empties it at once. |
| Hold Fill Covers Padding | Hold Fill covers the button's whole background, under the Style's **Button Padding**, while the Icon, Label and Key Widget stay padded. On by default. Off, Hold Fill stays inside Button Padding with the content. |
| On Hold Progress (Progress) | What Hold Fill shows changed, 0 to 1: a hold's progress, its drop to 0 when let go early, and its emptying after Completed Fill Time. For anything else that shows the hold, such as a rising sound. Get Hold Progress says it at any time. |

Lay Hold Fill out over the button's background and under its content, filling the button: the first child of the button's root Overlay, Horizontal and Vertical Alignment Fill, with an Image Size of 1 × 1 so it never makes the button bigger, before the Overlay or Horizontal Box holding the Icon, Label and Key Widget. Common UI draws the button Style's background across the whole button and insets everything inside it by the Style's **Button Padding**, Hold Fill included. With Hold Fill Covers Padding, the button moves Hold Fill's slot out by Button Padding each time Common UI applies the Style, so the fill reaches the background's edges and follows a Style changed by Set Style. Hold Fill's own slot Padding then counts from the button's edges: 0 reaches them, and 2 keeps the fill 2 pixels in from them. Leave the root Overlay's **Clipping** at Inherit, or it cuts off the fill at the padding. A Hold Fill anywhere but in an Overlay is left as it's laid out. Common UI resets a hold without reporting 0, as it does when a press is let go early or a hold completes, so the fill empties itself then.

**Modular Tab List** makes a Tab Button Class button in `TabButtonPanel` for each of its **Tabs**, each opening the page at the same index in the linked switcher, a [Modular Page Switcher](#81-pages) or any Common Animated Switcher that holds the pages. On a Modular Activatable Widget, name the two **`TabList`** and **`Pages`** and they're linked ([4](#4-screens)); anywhere else, call **Set Linked Switcher** on Event On Initialized. Its **Next Tab Enhanced Input Action** and **Previous Tab Enhanced Input Action**, Common UI's own fields, change tabs ([8.4](#84-input-actions)); leave the row fields beside them empty. **Tab Padding** is the space around each tab, in a `TabButtonPanel` that's a Horizontal Box or a Vertical Box. Common UI's **Auto Listen for Input** is ticked by default, so the two work as soon as the list shows. Untick it for a list whose keys only work at times, and say when with **Set Listening For Input**. Compiling warns about Tabs without a Tab Button Class, as none of them shows, and about two tabs with the same Tab Id, as only the first of them does.

| Tab field | Description |
| --- | --- |
| Tab Id | What Select Tab By ID and On Tab Selected know it as. None names it by its index. |
| Label, Icon | What its button shows. |
| Description | What its page is for, in the screen's description line while the pointer is on the tab and nothing on the screen shows the highlight. Needs a Tab Button Class that's a Modular Tab Button. |
| Focus Widget | Where focus goes as its page shows the first time, by name, in the page's own designer when it's a widget of its own. None starts where the page's own Get Desired Focus Target says, when it's a Modular Activatable Widget, or else on the page's first control, such as a button or a slider ([4](#4-screens)). A page to type on has to name its field here, as none gets focus by itself. |
| Shortcut Input Action | An input action that opens this tab directly, such as M for a map tab or C for a crafting tab. With **Shortcut Toggles Screen**, pressed on its own open tab it closes the screen, as the key that opened it there would. |

With **Focus Pages**, as a page shows again focus goes back to where it was when the player left it, such as a button, or the row a slider is in, or else to the tab's Focus Widget, the page's own start, or its first control, whichever there is first, once the page is drawn, however long the switcher takes to bring it in. A slider placed straight on the page, rather than in a row that's a user widget, starts the page afresh. A page without a control leaves focus on what's lit beside the pages. With nothing lit there, it goes to the first control beside them, or to the screen itself, so no press ever reaches a button on the page the player left. The page a screen opens on starts where the screen does ([4](#4-screens)). A list on a widget that isn't a Modular Activatable Widget only knows where focus was, and the Focus Widget. A screen that keeps its own place on a page, such as an inventory screen's highlight, says where instead, through `GetPageFocusTarget` in C++ ([14](#14-c-reference)), so the tab list and the screen give focus back to the same place. **On Tab Page Shown** fires then, for anything else that should happen, such as aiming at an item. Get Open Tab Index, Get Tab Index Of, Open Tab At Index and Get Tab Page help from Blueprint.

### 8.1 Pages

**Modular Page Switcher** holds a screen's pages, such as the pages of a tab list. Place it in place of a Common Animated Switcher or Common Activatable Widget Switcher; right-click one in the designer and **Replace With** keeps its pages. It changes page at once and brings the new page in with **Page Transition**: by default a 0.15 second fade and a 40 pixel slide from the side the page comes from, as console games turn the pages of their menus.

| Setting | Description |
| --- | --- |
| Page Transition | How each new page comes in. With Slide From set to From Origin, a later page slides in from after it along Page Order and an earlier one from before it, as if the pages lay side by side. No effect uses the Common Animated Switcher transition under Transition instead. |
| Page Order | Which way the pages lie, for a slide From Origin: side by side, or one above another. |
| Block Input While Showing | The page coming in takes no clicks or hover from the mouse until it's in, so nothing it slides under a still cursor lights up on the way. The keys and a gamepad reach it at once, on or off. Once it's in, Slate works out again what's under the cursor, so what's there looks hovered as it is. |

**Set Page Transitions Enabled** off changes pages at once, such as for the page a screen opens on, which the screen's own open brings in. **On Page Shown** fires once a page is in. It's a Common Activatable Widget Switcher, so pages that are activatable widgets are activated as they show.

Why not the Common Animated Switcher's transition? It plays the old page out before the new one comes in, both within its Transition Duration, so the player waits on the old page leaving, nothing on the new page can take focus until it's switched to partway through, and a short duration squeezes both halves into a jolt. Its pages are the real widgets, moving under the cursor and lighting up as they pass. A tab change that feels instant shows the new page at once and lets it settle in for a tenth to a fifth of a second, with Ease Out, which is what Page Transition does.

### 8.2 Action bars

**Modular Bound Action Bar** shows the actions the player can press now, each a button with its key and name, as Common UI's **Common Bound Action Bar** does: whatever the screens and menus taking input have bound to show in action bars. Use it in its place, with the same **Action Button Class**, such as a Common Bound Action Button, or a **Modular Bound Action Button** to show holds.

A Common Bound Action Bar makes every button again whenever any binding changes, even one it doesn't show, such as when a menu opens over a screen and binds its own Back: the whole bar blinks out and back. This bar only changes what changed. An action still shown keeps its button and its place, so a menu whose Back and Confirm the screen had already shown changes nothing on screen, and an action that comes or goes leaves the others where they are.

| Setting | Description |
| --- | --- |
| Action Button Class | Required: without one, the bar shows nothing, and compiling the widget it's in warns. Made for each action: a Common UI button that shows a bound action, such as a Common Bound Action Button, or a Modular Bound Action Button, which shows holds. It shows the action's key in a Common Action Widget named `InputActionWidget`: a Modular Action Widget in its place shows Back Icon Keys' key for Back (**Showing another key for Back** below). |
| Ignore Duplicate Actions | An action bound more than once, such as Back by a screen and the menu over it, shows once. On by default. |
| Clickable Buttons | A click or tap on a button does its action, as Common UI's own action bar does, which suits menus played with the mouse. On a Modular Bound Action Button, a click on Accept, which shows with a Confirm Display Name such as Select, presses what's highlighted. Off, the buttons only show each action's key and name, as console games show them: the mouse goes through them to whatever is under them, and they never light up under it. On by default. A hold action's button never takes clicks either way: only its key holds it. |
| Settle Time | How long what's bound must stay the same before the bar shows it, 0.05 seconds by default, so it skips what Common UI passes through for a frame or two as menus open and close. 0 shows each change on the next frame. While changes keep coming, each sooner than Settle Time after the last, the bar shows what's bound twice Settle Time after the first of them, so it never waits longer than that. It never delays the bar's first buttons as its screen opens, or a change of input device (both below). |
| Designer Preview Entries | The buttons drawn in the designer, one for each entry, to see the bar laid out with names and keys of real lengths: three empty entries by default. Each entry has a **Label**, shown in the button's text named `Text_ActionName`, and a **Key**, whose icon shows in the button's Common Action Widget named `InputActionWidget`, drawn as that widget draws its own Design Time Key, from the platform's controller data. An empty Label, or a Key of None, leaves that part as the Action Button Class's own designer has it, and so does a button without a widget of that name and kind. The game never uses them. It replaces Num Designer Preview Entries: a bar saved with a count of its own loads with that many empty entries. |

Its buttons never take gamepad focus, so focus stays on the menu: a gamepad presses the key a button shows. It follows the input method, showing only actions with a key for the device in use, and rebinding. Actions keep the order they were shown in; new ones go after them, earlier only for a lower Nav Bar Priority, as Common UI sorts them: an input action's comes from the Common Input Metadata in its Player Mappable Key Settings ([8.4](#84-input-actions)). **On Actions Changed** fires once the buttons are updated, such as to fade the bar in when it had nothing. It's an event of the bar's own graph, so a bar placed in a designer doesn't offer it: make a Blueprint Class with parent Modular Bound Action Bar, use the event there, and place that one. **Refresh Actions** works it out again at once.

**As its screen opens.** Common UI only routes a screen's input, and lists its actions, once the screen is activated and has been drawn. A bar that showed only what Common UI lists would fill in a frame or more after its screen appeared, and whatever is laid out around it would shift as it did. So a bar built with its screen shows the screen's own actions until Common UI lists them: those bound by the outermost activatable widget the bar is in, and by the widgets in its designer and in theirs, leaving out an activatable widget that isn't activated and everything in it, as Common UI does. The bar reads them again before each frame is laid out, so its buttons are there in the first frame the screen is drawn in when the screen is activated as it's pushed, as on a stack with a Transition Duration of 0 ([3](#3-layers-and-the-root-layout)). On a stack with a transition of its own, the screen is activated partway through the transition, and the buttons are there by the frame after. Once Common UI lists any action the screen binds, the bar shows what Common UI lists from then on: the same actions, in the places they have, so nothing changes on screen. Its limits:

- Widgets made while the game runs, such as a list's entries, aren't in a designer, so an action only they bind shows once Common UI lists it.
- A bar outside every activatable widget, such as one laid out on a root layout, shows what Common UI lists, as it always did.
- Before its screen is activated, and on a screen that binds nothing at all, the bar shows what Common UI lists.
- The bar stops waiting, and shows what Common UI lists, 1 second after the screen is activated without Common UI routing its input, such as for a screen opened under a dialog; once a screen that was activated no longer is; and 5 seconds after the bar is built on a screen that's never activated.

**As the input device changes.** The bar works out what it shows in the same call that changes the key icons, for the new device, so an action without a key on that device goes with its icon, never a moment after it, and an action with a key only on that device shows at once. What screens bind anew for the device in that frame shows before the frame is drawn, without waiting for Settle Time.

**Showing holds.** Any Common Bound Action Button gets a hold's progress through **On Action Progress**. Make the Action Button Class a Widget Blueprint with parent **Modular Bound Action Button**, and it also knows an action is a hold before it's held, so it can show an empty ring for the player to fill:

| Event or function | Description |
| --- | --- |
| On Represented Action Changed (Hold Action, Action Hold Time) | The button was given an action to show. Show an empty ring around its key for a hold, so the player knows to hold it, and hide the ring for anything else. Action Hold Time is the hold's length in seconds. |
| On Action Progress (Held Percent) | How far the hold is, 0 to 1, as the key is held: fill the ring from it. It reaches 1 as the hold completes, and drops to 0 at once as the hold ends or the key is let go early. |
| Is Hold Action, Get Action Hold Time | The same, from Blueprint, at any time. |

**Showing another key for Back.** A bar shows Back with Back's own key, such as Escape, and never shows Extra Back Keys, which go Back as well ([11](#11-the-highlight)). In a game where the right mouse button goes Back, show it as Back's key while the mouse and keyboard are in use:

1. In **Project Settings › Plugins › Modular UI**, under **Input**, add **Right Mouse Button** to **Back Icon Keys**, and to **Extra Back Keys** too, so it goes Back as well as showing.
2. Give it an icon: in the platform's controller data for the mouse and keyboard, the Common Input Base Controller Data Blueprint listed in the platform's **Controller Data** in **Project Settings › Game › Common Input Settings**, add Right Mouse Button with its icon to **Input Brush Data Map**.
3. In the Widget Blueprint of the bar's Action Button Class, replace the Common Action Widget named `InputActionWidget` with a **Modular Action Widget**, from the palette's Modular UI section, and name it `InputActionWidget`, as the one it replaces was. Do the same in any other Common UI button whose `InputActionWidget` shows Back.

A gamepad still shows Back's own key, as no gamepad key is in the list. A Modular Input Key Widget whose Input Action is Common UI's Enhanced Input Back Action, such as a Modular Button's Key Widget on a button whose own key is Back, follows Back Icon Keys as it is. If Back still shows its own key, the button's `InputActionWidget` is a Common Action Widget rather than a Modular Action Widget, or the controller data has no icon for the key.

### 8.3 Segmented meters

**Modular Segmented Meter** shows a fraction as a row of separate segments, such as health, a battery's charge, stamina or rounds. It reads at a glance, and is less like a placeholder than a plain progress bar. A loss leaves a trail, in **Trail Color**, that waits **Trail Delay** and then drains away at **Trail Drain Rate**, so the player sees how much was just lost, as fighting and survival games show damage. Each new loss while the trail shows waits again, so a run of hits reads as one. A gain covers as much of the trail as it reaches. It animates in real time, so it moves behind a paused game's menus.

| Setting | Description |
| --- | --- |
| Percent | How full it is, from 0 to 1, full by default. **Set Percent** leaves a trail behind a loss; **Set Percent Immediately** doesn't, such as as it first shows. |
| Segment Count, Segment Spacing | How many segments, and the pixels between them: 10 and 2 by default. Segments too thin to tell apart lose their gaps before their size. |
| Fill From | Which end fills first: Left To Right, the default, Right To Left, Bottom To Top or Top To Bottom. |
| Whole Segments | Segments light whole, a part-lit one counting as lit, as a ticking gauge does, so a sliver left still shows a segment. Off, the default, the last lit segment fills partway. |
| Segment Brush | What each segment draws, tinted: a small rounded box, 14 by 6, by default, or a texture of your own, such as a worn tick. A part-lit segment is cut, not squashed, so a texture keeps its shape. Its Image Size is the size each segment wants; the meter fills the space it's given. |
| Fill Color, Empty Color | The lit segments and the rest: white, and a faint white, by default. **Set Fill Color** changes it at runtime, such as to turn a low battery red. |
| Trail Color, Trail Delay, Trail Drain Rate | The trail behind a loss: dark red, after 0.35 seconds, draining 0.6 of the whole meter a second by default. A drain rate of 0 shows no trail. |

### 8.4 Input actions

Every key a Modular UI widget binds is an Enhanced Input action, so players can rebind all of them: a screen's Close Input Actions, a tab list's Next Tab, Previous Tab and tab shortcuts, keys your own widgets bind with Register Input Action, and, in plugins built on it, such as Modular Inventory, their actions. A widget field only says which action. The keys are set once, in an Input Mapping Context, never on a widget, so there's no data table row or UI action tag to keep in step. Accept and Back stay Common UI's own, as the end of this section explains.

**Once per project.**

1. Set **Project Settings › Engine › General Settings › Default Classes › Game Viewport Client Class** to `CommonGameViewportClient`, or a class based on it, and restart the editor. Common UI routes keys to the widgets that bound them from there, so without it no widget's key does anything.
1. Turn on **Project Settings › Game › Common Input Settings › Enable Enhanced Input Support**. While it's off, Modular UI binds none of the actions, as Common UI would crash on the first one, and logs a warning.
2. Make an Input Mapping Context for menus, such as `IMC_UI`, and add it for the player above the gameplay contexts, with a higher **Priority**, as your game adds those. Keep it added during play: Common UI only routes a menu action to the widget that bound it, so a menu's key does nothing while that menu isn't open, and a menu whose Input Config is Menu keeps its keys from the game.
3. Turn on **Project Settings › Engine › Enhanced Input › Enable User Settings**, and register the context with Enhanced Input's user settings (**Register Input Mapping Context**), so the keys players choose are the ones used.

**For each key.**

1. Make an Input Action, such as `IA_UI_Rotate`: **Value Type** Digital (bool), a **Description**, which action bars show as its name, such as Rotate, and **Consume Lower Priority Enhanced Input Mappings** unticked. For a key players can rebind, give it **Player Mappable Key Settings** with a unique **Name**, the **Display Name** and **Display Category** a keybinding menu shows ([8.5](#85-key-bindings)), and for its place in action bars, **Metadata** (below).
1. Map its keyboard and gamepad keys in the menu context, with no triggers on the mappings.
2. Set it in the widget field for that action.

A rebound key then works in menus at once, and every action bar and Modular Input Key Widget shows it. Why Consume Lower Priority Enhanced Input Mappings off and a higher priority: Enhanced Input drops a lower-priority context's mapping of a key that a higher-priority action consumes, so with both, a key shared by a menu action and a gameplay action, such as R for Rotate and Reload, stays mapped to both.

**One input action, many places.** Set the same input action wherever its key should work, such as an inventory key as the HUD's open key, the inventory screen's Close Input Action and a tab's Shortcut Input Action. Each widget that binds it gets it while that widget takes input, and nothing hands a key from one widget to another. A widget binds each input action once, so give each field of one widget its own.

**Holds.** A **Hold** trigger on an input action makes it a hold: it runs once its key has been held for the trigger's **Hold Time Threshold**. Put the trigger on the input action itself, under **Triggers**: a trigger on a mapping in the Input Mapping Context isn't read. **Hold And Release** is a trigger of its own, and doesn't make a hold. Common UI doesn't time holds for Enhanced Input actions, so each local player's **Modular UI Hold Subsystem** does, in real time, so holds work while a menu pauses the game:

- A hold is timed from its key's press. Letting go first cancels it, and so does the action no longer taking input meanwhile, such as when a menu opens over its screen; either way its progress drops to 0 at once.
- Each press holds once: keeping the key down after the hold completes doesn't run it again.
- Only the player's own keys hold: in split-screen, another player's press of the same key doesn't.
- The action bar button showing the action gets its progress, 0 to 1, through **On Action Progress**: 1 as the hold completes, then 0. A Modular Bound Action Button also shows which actions are holds before they're held ([8.2](#82-action-bars)).
- Only the key holds it: a click on its button in an action bar does nothing.
- Holds work for actions Modular UI binds with Register Input Action: a screen's Close Input Actions, a tab list's tab shortcuts, keys your own widgets bind that way, and plugins' actions, such as Modular Inventory's screen actions. Modular UI doesn't time a Hold trigger on a tab list's Next Tab and Previous Tab, which Common UI binds itself, or on keys that press a button, such as a Common UI button's **Triggering Enhanced Input Action**.
- A button's own key holds instead while the button requires a hold, its **Requires Hold** ticked, on a Modular Button, or on another Common UI button that uses `FModularButtonHold`: Common UI would press the button as soon as the key goes down and then refuse the press, as no hold completed, so the subsystem holds the key for the button's hold time, with the same rules, its progress shown in the button's Hold Fill ([8](#8-buttons-tabs-keys-and-meters)). The key's own Hold trigger, if any, isn't read.

If the log says Common UI times a hold of its own for an action, the engine version holds Enhanced Input actions itself, and the key has to be held for both holds, one after the other. For an action you bind in C++, bind it with `ModularUI::MakeBindArgs` and the widget's Register UI Action Binding instead, which leaves the hold to Common UI.

**Action bar order.** Action bars order input actions by the **Nav Bar Priority** in their Common Input Metadata, lower first. Make a **Common Mapping Context Metadata** data asset, add each action that shows in action bars under **Per Action Enhanced Input Metadata** with its Nav Bar Priority, and set the asset as **Metadata** in each of those actions' **Player Mappable Key Settings** ([Using CommonUI with Enhanced Input](https://dev.epicgames.com/documentation/en-us/unreal-engine/using-commonui-with-enhnaced-input-in-unreal-engine)). Leave **Is Generic Input Action** ticked in every entry: unticked, Common UI sends the action's key to Enhanced Input instead, and the widget's action never runs.

**Accept and Back.** They stay Common UI's, set once in your **Common UI Input Data**, a Blueprint Class with that parent, which you set as **Input Data** in **Project Settings › Game › Common Input Settings**. Accept presses the focused button through Slate's navigation keys, and Back is its **Default Back Action**, a data table row whose keys are fixed, or, while Enhanced Input support is on, its **Enhanced Input Back Action** when it has one. A screen's **Confirm Display Name** only says what Accept does there, beside Accept's key: the **Default Click Action**, or the **Enhanced Input Click Action** when your Common UI Input Data has one. Keys that go Back as well, such as the right mouse button, are a project setting, **Extra Back Keys**, and **Back Icon Keys** can show one of them as Back's key ([11](#11-the-highlight)).

Epic describes Common UI's Enhanced Input support as limited ([Using CommonUI with Enhanced Input](https://dev.epicgames.com/documentation/en-us/unreal-engine/using-commonui-with-enhnaced-input-in-unreal-engine)). What Modular UI relies on is binding an action and finding the keys mapped to it; holds it times itself. In C++, `ModularUI::RegisterInputAction`, in `ModularUIInput.h`, binds an action for any Common User Widget, holds included; a Modular Activatable Widget's **Register Input Action** calls it for you.

**When a key does nothing.** Run `ModularUI.Input.Status` in the console while playing. For each local player it logs whether Common UI's Enhanced Input support is on, then each action taking input now: the widget that bound it, its keys on keyboard and mouse and on gamepad, its name in action bars, whether it's a hold, and whether players can rebind it. An action missing from the list isn't bound now, or something modal is open over its widget; one listed without keys for a device isn't mapped for it in a context that's added for the player. The left, right and middle mouse buttons never run an action while a menu whose Input Config is Menu is open, as Common UI then passes only the mouse's thumb buttons on as keys: for the right mouse button going Back, use Extra Back Keys ([11](#11-the-highlight)). Modular UI also logs warnings: once when Common UI's Enhanced Input support is off, and once for each action Common UI doesn't bind, such as one a widget binds twice, each action shown in action bars without a Description, and each action Common UI times a hold of its own for.

### 8.5 Key bindings

A keybinding menu lists the actions players can rebind, and lets them change each key: press its slot, then the new key. Make four Widget Blueprints, each with a Modular UI parent:

| Parent | What it is | Named widgets |
| --- | --- | --- |
| **Modular Key Binding List** | The list, for one kind of device: a row for each action, under a heading for each category | **`RowPanel`** (required): any panel, such as a Vertical Box inside a Scroll Box. Leave it empty: the rows are made for it |
| **Modular Key Binding Header** | A heading over one category's actions, such as Menus | `CategoryText` |
| **Modular Key Binding Row** | One action: its name and its keys | `DisplayNameText`, `ResetButton` (any Common UI button), and a Modular Key Binding Slot for each key the row shows |
| **Modular Key Binding Slot** | One key, as a Modular Button | `KeyIcon` (an Image), and the Modular Button's `Label` |

The list shows what Enhanced Input's user settings know, for the player's active key profile: each input action with **Player Mappable Key Settings**, mapped in an Input Mapping Context registered with the user settings ([8.4](#84-input-actions)). A row shows the action's **Display Name**, under its **Display Category**, both from its Player Mappable Key Settings, the categories in the order their first action was registered.

| List setting | Description |
| --- | --- |
| Device | **Keyboard And Mouse** or **Gamepad**: the keys it shows and takes. Make one list for each, such as on a Keyboard tab and a Gamepad tab. |
| Row Class, Header Class | Made for each action, and over each category's actions. Without a Row Class, the list shows nothing, and compiling warns. Without a Header Class, every action is listed without headings. |
| Cancel Keys | Keys that stop the wait for a key, changing nothing, so players can't put them on actions. Escape and the gamepad's Start, Gamepad Special Right, by default. |
| Reserved Keys | Keys players can't put on actions. Pressed while waiting, they're ignored. |
| Allow Mouse Buttons | Mouse buttons can be put on actions, on a Keyboard And Mouse list. On by default. |
| Key Conflict | What happens when the key picked is another action's already: **Allow**, the default, puts it on both; **Swap** gives the other action this one's old key; **Refuse** leaves the keys as they were. |
| Conflicts Within Category | Only actions of the same category count as having the key already, so a key can be a menu action's and a gameplay action's, such as R for Rotate and Reload. On by default. |
| Save On Change | Saves the player's keys after each change, so they're used next time too. On by default. Off, call **Save Keys** yourself. |
| Num Designer Preview Rows | Rows drawn in the designer, after one heading when there's a Header Class. |

**Slots.** Place a Modular Key Binding Slot in the row's designer for each key it shows, and set each one's **Key Index**: 0 for the action's first key for the device, 1 for its second, in the order Enhanced Input keeps them. Players change the keys mapped in the Input Mapping Context and don't add more, so a slot whose Key Index is past the keys mapped for the device is hidden, keeping its place: map a second key for the device to give players a second key to change. A slot shows its key's icon from Common Input's controller data in `KeyIcon`, and the key's name in Label where there's no icon, or beside it with **Show Name With Icon**. **Waiting Text**, "Press a key" by default, shows while it waits, and **Empty Text**, "Not Bound" by default, while its key is unbound. A slot is a Modular Button, so its **Description** shows in the screen's description line while it's highlighted.

**Waiting for a key.** Pressing a slot waits for the next key or mouse button the player presses. Meanwhile nothing else sees that player's presses, so Back, the action bar and the button under the cursor don't react, and a key held since before the wait is let go as usual. One of Cancel Keys stops the wait; a key of the other device, a Reserved Key or a touch is ignored, so a gamepad button never lands on a keyboard list. **On Waiting Changed** (Waiting) fires as the wait starts and stops, such as to show "Press a key, or Esc to cancel". The list stops waiting by itself as it leaves the screen.

**Keys change at once, everywhere**: action bars, key widgets and holds use the new key straight away. **On Keys Changed** (Mapping Name) fires after each change, and **On Key Conflict** (Action Name, Key, Other Actions, Bound) when the key was another action's too, such as to say "Also used by Reload"; Bound says whether it was put on the action anyway. A row's `ResetButton` puts the action's keys for the device back as the game set them, and shows only while one differs; **Reset All To Default** does it for every action listed. The list follows keys changed anywhere else, and the gamepad in use, for its icons.

**Gamepads.** Put the list on a screen whose Get Desired Focus Target returns the list's **Get First Slot**, so focus starts on the first action's first key.

### 8.6 Driven images

**Modular Driven Image** is an Image whose material is driven over time, such as smoke that drifts calmly or erratically, a flickering warning light, radio static, or a pulsing marker. Place it as you would an Image, from the palette's Common section, and give it a material as its **Brush** (a User Interface material, Translucent or Masked): it makes a dynamic instance of it and sets its parameters each frame. It moves in real time, from the core ticker, so it keeps moving behind a paused game's menus, while it's constructed and visible; in the designer it keeps still.

| Setting | Description |
| --- | --- |
| Time Parameter | The material's scalar parameter that gets the driven time, `Time` by default. Use it in place of the material's own Time node. None gives it none. |
| Speed | How fast Time Parameter goes up, in its units per real second. 1 by default. |
| Irregularity | How irregular the pace is, from 0, steady at Speed, to 1: the pace wanders from nearly stalling to nearly twice Speed, with sudden surges that fade over about a fifth of a second. |
| Irregularity Rate | How often the pace changes while it's irregular, per second: how quickly it wanders, and how often surges come. |

| Function | Description |
| --- | --- |
| Set Speed, Set Irregularity, Set Irregularity Rate | Change them at runtime. The time carries on from where it is, so a change of speed never makes the material jump: it only changes pace. It never runs backwards. |
| Set Scalar (Parameter, Value, Ease Rate) | Eases a scalar parameter toward Value, quickly at first and slowing as it nears, never going past it. Ease Rate is per second: higher is quicker, and 0 sets it at once. The first time a parameter is set, it takes the value at once. |
| Set Color (Parameter, Color, Ease Rate) | The same for a vector parameter, such as a tint. |
| Get Scalar, Get Driven Time, Get Speed, Get Irregularity | Where a parameter is now, on its way to its value, and the time and settings now. |

Why drive time on the CPU: a material's own Time node can't change speed without a jump, as the time multiplied by a new speed lands somewhere else, and unless its Ignore Pause is ticked, it stops while the game is paused. Speed alone also looks like the same thing played faster; to look calm or erratic, also change what the material does with other parameters, such as its detail, how much it warps and how torn its edges are.

### 8.7 Auto hide boxes

**Modular Auto Hide Box** keeps what's inside it off the screen until something asks for it, shows it for a while, and hides it again, such as a health bar that only shows as the player gets hurt, an ammo counter that only shows around a fight, or the quick slots around a key press. Place it from the palette's **Modular UI** section, and put that part of the HUD inside it.

| Setting | Description |
| --- | --- |
| Show Transition | How what's inside comes in ([5](#5-transitions-reveals-and-animations)): a fade of 0.15 seconds by default. Its Delay is left out when it turns round on its way out. |
| Stay Time | Seconds that it stays once it's all in. 3 by default. |
| Hide Transition | How it goes once its time is over: a fade of 0.25 seconds by default. |

| Function | Description |
| --- | --- |
| Show | Shows it for Stay Time. While it shows already, only its time starts again. On its way out, it turns round where it is. So however often it's called, it never blinks. |
| Set Keep Shown | Keeps it shown for as long as this is on, such as while the player aims, or for a player who wants to see it all the time. Turned off, it stays for Stay Time once more. |
| Hide | Hides it before its time is over, and turns off Set Keep Shown. **At Once** leaves out the Hide Transition, such as when there's nothing left to show. |
| Is Shown | Whether it shows, or comes in, rather than being gone, or on its way out. |

- While it's gone, it draws nothing and takes no clicks, and it keeps its place, so nothing around it moves. What's inside doesn't tick then, so call Show from somewhere else, or from an event.
- Its time only runs while it's on the screen. In a HUD that hides while a menu is open, it waits, and shows what the menu changed once play carries on. In a menu, it runs while the game is paused.
- The designer always shows what's inside. The box's own Render Opacity and Render Transform there are how it looks while it shows, so leave them alone while the game runs. Compiling warns about a Render Opacity of 0, as nothing would ever show.

### 8.8 Screen edge boxes

A game often keeps its menus to one shape, such as 16:9 in the middle of a wider or a taller screen, or inside a safe zone. A background in such a menu ends where the menu does, so the game shows undimmed beside it. **Modular Screen Edge Box** draws what's inside it as far as the edges of the player's whole screen instead. With a camera that has **Constrain Aspect Ratio** ticked, the player's screen is the camera's picture, and the bars beside it stay black. Place it from the palette's **Modular UI** section where the background is, and put the background inside it.

| Setting | Description |
| --- | --- |
| Left, Top, Right, Bottom | Which of the screen's edges the content reaches, all four by default. On a side that's off, it ends where the box does: untick **Top** for the strip behind an action bar along the bottom, so the strip keeps its height. |

- The box keeps its own place and size, so nothing around it moves. The content is only as big as the box where the box reaches the edges already, such as on a 16:9 screen in a 16:9 menu.
- The content takes clicks wherever it's drawn, so a background that takes them, such as for a right-click on empty space to go Back ([11](#11-the-highlight)), takes them out to the screen's edges too.
- It's worked out as the box is drawn, so it holds while the window changes size, and while the menu slides in. With the screen split, it ends at the edges of its player's part.
- What's stretched is the content's own size, so a picture in it stretches with it. Keep a picture that shouldn't stretch, such as a frame or scratches, outside the box.
- A widget around the box whose **Clipping** cuts off what's past its bounds cuts off the content too. A Scale Box set to Scale to Fill, or to fit one way only, does so by itself; one set to Scale to Fit doesn't. A Retainer Box always does.
- The designer has no player and so no screen, so there the content is as big as the box.
- It's for what's on a player's screen. A widget in the world, such as in a Widget Component, has no edges to reach, so leave the box out there.

### 8.9 Thin lines

On a small screen, a layout is scaled down, so a line of one unit is thinner than a pixel. Slate moves each edge of an Image to the nearest pixel, and where both edges of such a line land on the same one, nothing of it is left: of four lines around a panel, one or two are missing. **Modular Line** is an Image that's always at least one pixel thick. Use it for each line that's one unit thick. Place it from the palette's **Modular UI** section, and set it up like any Image: it has no settings of its own.

- Where an Image has a pixel, it looks the same, so changing Images to lines changes nothing on a big screen.
- Place it right in the panel whose edge it draws, such as in an Overlay, aligned to that edge. It never leaves the panel, so lines along all four edges meet in the corners.
- A line that's turned, such as with **Render Transform › Angle**, is drawn as an Image.

### 8.10 Text size

Many players can't read small words. [Xbox Accessibility Guideline 101](https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/101) asks for a setting that makes texts up to twice as large, with nothing cut off. **Modular Text** is a Common Text that follows such a setting. Use it for every text, in place of a Common Text or a Text, also where this README names one. Place it from the palette's **Modular UI** section, and set it up like any Common Text: it has no settings of its own.

**Set Text Scale**, on the Modular UI Text Subsystem, shows every Modular Text on the player's screen that many times as large, such as 1.5. It takes effect at once, in menus and on the HUD, and counts until the game closes, so set it as your settings load too.

- A style and a font keep the size they're made with. The designer has no player, so it shows that size.
- Leave room for larger words: give a box around a text a least size, such as a Size Box's **Min Desired Height**, rather than a **Height Override**, and let what's below it follow, such as in the same Vertical Box. A Scale Box around a text shrinks it again.
- A longer text finds its own lines with **Auto Wrap Text**.
- Look at each widget with the largest Text Scale you offer, and in the language with the longest words.
- **On Text Scale Changed** is for a widget that arranges itself another way around large texts.
- A Common Rich Text and an Editable Text don't follow it.
- Compiling a widget can name each Text and Common Text in it, so none stays small by mistake. That's off until you add **Modular Text Rule** to your project's own rules, in **Project Settings › Editor › Widget Designer (Team) › Compiler › Default Compiler Options › Rules**, as not every game lets the player change the size of texts.

### 8.11 Input keys

**Modular Input Key Widget** shows the key the player has mapped to an Enhanced Input action in `KeyIcon`, using Common Input's controller data for the icon, and follows rebinding and the input method. For Common UI's Back, its **Enhanced Input Back Action** while Enhanced Input support is on, it shows the key **Back Icon Keys** has for the device in use instead, where the controller data has an icon for that key ([11](#11-the-highlight)). Set **Input Action**, or call Set Input Action. **Show On** limits it to **Gamepad** or **Keyboard And Mouse**; on any other device it's collapsed, as it is without a key to show. In the designer it stays as laid out, so it can be seen and placed, and draws the icon of its **Design Time Key**, under **Input Key**, when that's set: the key's icon from the platform's Common Input controller data, as in the game, so it's laid out at its real size. A gamepad key's icon is the one for the platform's default gamepad, and any other key's the one for the mouse and keyboard. With None, the default, or a key the controller data has no icon for, Key Icon stays as laid out. Set it in the class defaults of your key widget's own Blueprint for every one placed, or on one placed in another widget's designer for that one alone. The game never uses it, and in the designer nothing else decides what it draws: Input Action and Show On only matter in the game. **Show Key** shows one key you give it in place of the action's, such as one of several an action has. Use it for any key that isn't a button's own, such as a tab list's Next Tab and Previous Tab beside it or a quick slot's key. A message shows its keys in a Modular Message Key Bar ([9.1](#91-keys-in-a-message)).

## 9. Messages

Anything can tell the player something without knowing what shows it: send a **message** to a **channel**, and every **message feed** that shows that channel shows it, each in its own way. One feed stacks what was picked up in a corner, another shows a short line near the bottom of the screen, another a large title across the top.

**What belongs in a message.** Something that just happened, or that the player can do now: it comes, says one thing and goes. What's on the screen for as long as it's true belongs elsewhere: health and ammo in the HUD, what's highlighted on a menu in its [description line](#41-the-description-line), where a thing is on a [world marker](#10-world-markers), and a question in a [prompt](#7-prompts).

There's a channel for each usual kind:

| Channel | What it says | Such as |
| --- | --- | --- |
| `UI.Message.Hint` | Which key does what, as its moment comes ([9.2](#92-hints)) | R and "Reload" |
| `UI.Message.Notice` | What just happened, or why it didn't | "It's locked." |
| `UI.Message.Pickup` | What the player picked up | "Green Herb x2" |
| `UI.Message.Objective` | What the player has to do next | "Find a way out" |

A channel is only a tag, so add your own under `UI.Message` for any other kind, such as `UI.Message.LookAt` for what the player is looking at.

**Sending.** The **Modular Message Subsystem**, one per local player: **Show Message** with a message, **Show Text** with a channel and text, **Hide Message** by channel and key, and **Clear Channel**. The function library has the first three by player controller, as **Show Message**, **Show Message Text** and **Hide Message**. Show Text and Show Message Text fill the message's Body, so it shows in `MessageText`: a feed that only has a `TitleText` stays empty.

| Message field | Description |
| --- | --- |
| Channel | Which feeds show it: those whose Channels list this tag, or a parent of it. |
| Key | Tells it apart, so it can be changed or hidden later, such as what the player is looking at. A message with the key of one shown replaces it. None for a one-off. |
| Title, Body | Such as an item's name, and what it says. Their widgets collapse while empty. |
| Icon | Loaded as it shows. |
| Count | Such as how many were picked up. Repeats a feed merges add theirs up. |
| Input Keys | The keys it shows, in order, each with what it does, such as the key that picks an item up, and "Take" ([9.1](#91-keys-in-a-message)). |
| Duration | Seconds, in real time. Below 0 uses the feed's; 0 shows it until hidden or replaced. |
| Priority | Higher comes first in a queue, and stays longest in a full stack. |
| Style | A tag for entries to look different, such as a warning. |
| Payload | Anything else an entry shows, such as an item definition. |

**Showing.** A Widget Blueprint with parent **Modular Message Feed**, placed in the HUD, or in the root layout to show over menus too:

| Setting | Description |
| --- | --- |
| Channels | The channels it shows, and their children. Empty shows every channel. |
| Mode | **Stack** shows several at once, each going by itself; **Queue** one at a time, each after the last, so none is missed; **Replace**, the default, one at a time, the newest at once. |
| Default Duration | For messages that don't say: 3 seconds by default. 0 shows them until hidden. |
| Wait While Hidden | While the feed is off the screen, such as behind a menu that hides the HUD, time stands still for its messages, and a new one comes in once the feed is back. Off, the default, their time runs on, so one can go without having been seen. |
| Merge Repeats | A message the same as one showing joins it: its count adds up and it shows for its full time again. On by default. |
| Max Shown, Max Waiting | How many show at once in a stack, and how many wait in a queue: 4 and 8 by default. |
| Entry Class, `EntryPanel` | Each message is a **Modular Message Entry Widget** made in Entry Panel, such as a Vertical Box, with `TitleText`, `TitleWipe`, `MessageText`, `IconImage`, `CountText` and `KeyBar`, its own Show and Hide transitions and animations, Count Format, Hide Count Of One and Keep Icon Shape, and On Message Changed. |
| Newest First | The newest entry first in Entry Panel, at its top or left, the others moving along to make room for it. Off, the default, the newest is last. |
| Entry Move Time | How long entries take to move, easing out, as one goes and the others close up the gap it leaves, or one comes in and pushes them along. 0, the default, moves them at once. |
| Without an Entry Class | The feed shows one message at a time in its own `TitleText`, `TitleWipe`, `MessageText`, `IconImage`, `CountText` and `KeyBar`, inside `MessagePanel`, with **Show Transition**, **Hide Transition** or **Hide Reverses Show**, animations named `ShowAnimation` and `HideAnimation`, and the same Count Format, Hide Count Of One and Keep Icon Shape. These settings are under **Single Message**, which hides once Entry Class is set, as each entry then has its own. |

A new feed comes in with a 0.15 second fade that slides up 12 pixels. For a fade alone, untick **Slide** in Show Transition.

**On Message Shown** and **On Message Hidden** fire for sounds and the like. On Message Shown comes once the message is in its widgets and Show Transition and `ShowAnimation` have started. With **Wait While Hidden**, it comes once the feed is on the screen, and neither comes for a message that goes before that. Its **Merged** says that a repeat joined the message showing, for which neither plays again, such as to light its text up once more.

**Counts and icons.** **Count Format** says how a count reads, `x{Count}` by default. **Hide Count Of One** leaves Count Text out for a count of 1, so one herb reads as its name alone and two as "Herb x2"; off, every count shows, 1 included. A count of 0 never shows. **Keep Icon Shape** draws each icon as large as fits inside Icon Image's **Image Size**, in its own shape: in a 60 by 30 box, an icon twice as wide as it's tall fills it, a square one is 30 by 30 and a tall one 15 by 30. Center `IconImage` in an Overlay inside a Size Box of that size, so the row keeps its shape whatever the icon, and without one: a Size Box takes no room around a collapsed child, but an Overlay never collapses. Off, every icon is drawn at Image Size, stretched to it. An icon that isn't loaded yet leaves its place empty while it loads, and the rest of the message shows at once.

**Wiping text in.** A **Modular Wipe Box**, under Modular UI in the palette, draws its content only from its leading edge to its **Shown Width**, with a hard edge, so text appears letter by letter rather than fading in. It never changes the content's size or place. **Wipe In** runs it to all of the content at **Wipe Speed**, in pixels a second at a DPI scale of 1, in real time. Name one `TitleWipe`, in an entry or in a feed without an Entry Class, and put Title Text in it, with Count Text too for the count to come in after the name: it wipes in from nothing as each message shows, after Show Transition's Delay, as the rest of the message fades in, and not again as a repeat merges in. Anywhere else, call **Set Shown Width** with 0, then **Wipe In**. Right to left, it wipes from the right.

**Moving entries.** With **Newest First** or an **Entry Move Time**, the feed moves its entries itself, in an `EntryPanel` that's a Vertical Box or Horizontal Box. It puts each entry in a Size Box of its own after anything else the panel holds, which stays before the entries. A new entry is laid out at its full size at once, and makes room for itself over Entry Move Time, pushing the others along; an entry that has gone leaves its place to close up over Entry Move Time, the others following. Where the panel is placed decides which way the list grows:

| The list | Place the panel at | Newest First |
| --- | --- | --- |
| Grows down, the newest at the bottom, such as pickups in a top corner | The top | Off |
| The newest on top, pushing the others down | The top | On |
| Grows up, the newest at the bottom, pushing the others up, such as pickups in a bottom corner | The bottom | Off |

As the panel grows, it can move, such as one placed at the bottom of the screen, which moves up: the feed learns how from the way it's drawn as it first changes size, and from then on keeps the entries already shown where they were, moving them to their new places from there. Without either setting, entries go straight into Entry Panel as they always have, and a gap closes at once.

**A pickup list, step by step.** Items taken, each with its icon and name, stacking in a corner and closing up as each goes:

1. Make the row: a Widget Blueprint with parent **Modular Message Entry Widget**. Lay it out as a Size Box with a **Min Desired Height**, such as 40, holding an Overlay, which holds a band Image behind the row and a Horizontal Box in front of it. In the Horizontal Box: a Modular Wipe Box **`TitleWipe`** holding a Horizontal Box with Text Blocks **`TitleText`** and **`CountText`**, then a Size Box the size of the icon box, such as 60 by 30, holding an Overlay with an Image **`IconImage`** centered in it, its Image Size the same. The Overlay keeps the icon box's room for a message without an icon, whose Icon Image collapses, so its name stays in line with the others: a Size Box takes no room around a child that's collapsed.
2. Set **Count Format**, such as ` x{Count}`, and tick **Hide Count Of One** and **Keep Icon Shape**. Set **Show Transition** to a fade, such as 0.25 seconds with Linear easing and no slide, and **Hide Transition** to a fade, such as 0.3 seconds. Set the Wipe Box's **Wipe Speed**, such as 570.
3. Make the feed: a Widget Blueprint with parent **Modular Message Feed**, its root a Vertical Box named **`EntryPanel`**. Set **Channels** to `UI.Message.Pickup`, **Mode** to Stack, **Max Shown** to 4, **Merge Repeats** on, **Default Duration** to how long each shows from when it starts to fade in, such as 3.25, **Entry Class** to the row, and **Entry Move Time** to 0.2. Tick **Newest First** for the newest on top.
4. Place the feed in the HUD, in a corner, such as at the top right with padding in from the edges.
5. From gameplay, as the player takes something, send a message with Channel `UI.Message.Pickup`, **Title**, **Icon** and **Count**, and no Key: a repeat while one shows merges into it, its count adding up, and it shows for its full time again. A fifth while four show sends the oldest away early.

**Compile warnings.** A feed or an entry warns as its Blueprint compiles when a setting can't work as it's laid out: an Entry Class without `EntryPanel`; Newest First or an Entry Move Time without an Entry Class, or with an `EntryPanel` that isn't a Vertical Box or Horizontal Box; Keep Icon Shape without `IconImage`, or with its Image Size 0; Hide Count Of One without `CountText`; and a feed that would show nothing, as it has neither an Entry Class nor any of the widgets it shows a message in itself. A Modular Message Key Bar warns without a Key Class, and inside a Modular Message Key, which shows one key and never fills it.

**How long a message shows.** Its own **Duration**, or for one below 0, the feed's **Default Duration**, times the player's Message Time. It counts from when the message starts to come in, and in real time: messages go while the game is paused too, and behind a menu that hides their feed, unless it has **Wait While Hidden**. A repeat that joins a message starts its time again.

**Message Time.** For a player who wants more time to read, **Set Message Time**, on the Modular Message Subsystem, keeps every message on the screen that many times as long, such as 2 for twice as long. One that stays until it's hidden still does. It counts from the next message on, until the game closes, so set it as your settings load too. [Xbox Accessibility Guideline 116](https://learn.microsoft.com/en-us/gaming/accessibility/xbox-accessibility-guidelines/116) asks for a setting that goes up to at least ten times the normal time.

**Messages that stay.** A message with a **Key** and a **Duration** of 0, or below 0 in a feed whose Default Duration is 0, stays until **Hide Message** with its key, such as what the player is looking at. A newer message can still take its place in a Replace feed, such as a hint, or push it out of a full Stack; it comes back once there's room again, unless it was hidden meanwhile. A message without a key can't be hidden, so it stays only until another replaces it.

**Feeds made later.** A message that stays also shows in a feed made after it was sent, such as a HUD that's built again. One with a time is only for the feeds there are as it's sent. When there's none for its channel, it's lost, and the log warns, once for each channel.

**When a message goes too soon.** Run `log LogModularUI Verbose` in the console. The log then says as each message shows, for how long, and why each goes: its time was up, Hide Message was called for its key, a newer message took its place, more than Max Shown were showing, or it was cleared. Its time being up means the message had a Duration above 0, or below 0 in a feed with a Default Duration above 0. Hide Message means whatever sent it hid it, such as an interaction prompt as the player looked away. The log doesn't see animations: a **`ShowAnimation`** that ends with the message faded out takes it off the screen as it ends, whatever its Duration, even one that stays until it's hidden. Leave fading out to Hide Transition or `HideAnimation`.

**Where to place a feed.** A feed shows only while it's on screen, so place each where its messages belong:

| Place | Shows | For |
| --- | --- | --- |
| The HUD, such as on the Game layer | During play only: a HUD that hides while menus are open hides its feeds too | Hints, pickups, objectives, what the player looks at |
| The root layout, above every layer | Over everything, menus and the HUD alike | Notices, as they can come from a menu, such as "Not enough space." while an inventory is open |
| A screen | While the screen is open | Anything only that screen says |

**How many feeds.** One for each place on screen and way of showing, not one per kind of message: channels decide which feed shows what. Most games need three to five, such as hints, pickups and objectives in the HUD, and notices in the root layout, each showing its own channel. A channel two feeds show at once shows twice, so give each channel to one feed on screen at a time: notices in the root layout only, not in the HUD as well.

**A look-at banner, step by step.** What the player looks at, such as an item's icon and name over the key that takes it, while a world marker shows where it is:

1. Make a Widget Blueprint with parent **Modular Message Feed**. Set **Channels** to a tag of your own, such as `UI.Message.LookAt`, **Mode** to Replace, **Default Duration** to 0, and leave Entry Class empty.
1. Lay it out: a **`MessagePanel`**, such as a Border with a dark brush, holding an Image **`IconImage`**, a Text Block **`TitleText`** for the name, and a Modular Message Key Bar **`KeyBar`** ([9.1](#91-keys-in-a-message)) for the key and what it does, such as Take. Each collapses while the message has nothing for it.
2. Set **Show Transition**, such as a 0.15 second fade sliding up 12 pixels, and tick **Hide Reverses Show**.
3. Place it in the HUD, a quarter of the way up from the bottom, centered.
4. From the interaction code, as the player starts looking at something that should have a banner, such as an item to pick up, send a message with that channel, a **Key** unique to that thing, **Title**, **Icon** and **Input Keys**, and **Duration** 0; as they look away, **Hide Message** with the same channel and key. Sending it again with the same key updates it, such as when the thing can't be taken any more. Send nothing for things whose world marker already says enough, such as doors and boxes.

**Recipes.**

| What | Channel | Feed |
| --- | --- | --- |
| Pickups: "Green Herb x2" in a corner | `UI.Message.Pickup` | Stack, Max Shown 4, an Entry Class with Icon Image, a Title Wipe, Title Text and Count Text, Hide Count Of One, Keep Icon Shape, Merge Repeats, Entry Move Time 0.2, Default Duration 3.25 s (above) |
| A new objective, large across the top | `UI.Message.Objective` | Replace, no Entry Class, a big Title Text, a slow fade, Wait While Hidden, 6 s |
| A notice near the bottom of the screen, such as "It's locked." | `UI.Message.Notice` | Replace, no Entry Class, a strip with Message Text, Merge Repeats, 4 s |
| A hint a quarter of the way down the screen, such as R and "Reload" | `UI.Message.Hint` | Replace, no Entry Class, a strip with a Key Bar, Wait While Hidden. Each hint says how long it shows ([9.2](#92-hints)) |
| What the player looks at, a quarter of the way up from the bottom: the item's icon and name, and the key to take it | One of your own, such as `UI.Message.LookAt` | Replace, no Entry Class, Icon Image, Title Text and Key Bar, Default Duration 0. Send it with a Key as the player looks at the thing, and hide it by that key as they look away |

**From an earlier version.** The channels had other names: Banner is now `UI.Message.Hint`, Hint `UI.Message.Notice`, Toast `UI.Message.Pickup` and Heading `UI.Message.Objective`. Prompt is gone: make a tag of your own for what the player is looking at. Nothing is redirected, so set the Channels of your feeds, and the channel of what you send, again. A message's Input Action is now the first of its **Input Keys**, and a feed's Key Widget is its **Key Bar**.

### 9.1 Keys in a message

A message's **Input Keys** are the keys it shows, in order, each with an **Input Action** and its **Words**, what the key does. The key that shows is the one the player has bound to the action, for the device in use, and it follows as either changes.

| To show | Input Keys |
| --- | --- |
| One key, such as R "Reload" | One entry |
| Two keys that do different things, such as the right mouse button "Aim" and the left one "Fire" | An entry for each, with its Words |
| An action with a key for each way it goes, such as W, A, S and D "Move" | One entry: all its keys show, with the Words after the last. A stick or the mouse, mapped before any other key of the device, shows alone, as it goes every way |
| Keys pressed together, such as Left Shift + F "Kick" | An entry for each, the Words empty on all but the last: a plus sign joins them |
| A key to hold, such as F "Turn Valve (Hold)" | One entry that says so in its Words |

Of several keys that do the same thing, only the first shows. A key without an icon in the platform's Common Input controller data is left out, as is an action without a key for the device in use. Keys pressed together show only when each of them can. They count as used, for Press Animation and for a hint, once the player has used them all within a second of each other. The key bar is collapsed while there's nothing to show.

**Laying a key out.** You lay one out once, and the key bar makes one for each icon:

1. Make a Widget Blueprint with parent **Modular Message Key**. In a Horizontal Box, put a Spacer **`Gap`**, a Size Box the size of an icon holding a Modular Input Key Widget ([8.11](#811-input-keys)) **`KeyWidget`**, a Text Block **`WordsText`**, and a Text Block **`PlusSign`** saying "+". Only Key Widget is needed.
2. Put a **Modular Message Key Bar**, under Modular UI in the palette, in the feed, or in its entry. Name it **`KeyBar`**, and set its **Key Class** to that widget.

| Part or setting | What it does |
| --- | --- |
| `Gap` | Keeps a key that does something else apart from what's before it. Collapsed for the message's first key. |
| `WordsText` | What the key does, after the last icon of its action. |
| `PlusSign` | Shows between two keys pressed together. |
| `ShowAnimation` | Plays on one key after the other once the message has come in, such as a tap. |
| `PressAnimation` | Plays as the player uses the key while it shows, and stays as it ends, such as the key lit up. All the icons of an action play it, as Enhanced Input tells which action was used, and not with which key. |
| Time Between Keys, on the key bar | How long after one key's Show Animation starts the next one's does: 0.3 seconds by default. 0 plays them all at once. |

A hint stays for a moment once its keys were used, so the player sees Press Animation ([9.2](#92-hints)). For any other message that you hide as its key is used, give the feed's Hide Transition a **Delay**, such as 0.3 seconds, for the same.

### 9.2 Hints

A **hint** tells the player which key to use as its moment comes: R and "Reload" once few rounds are left. A player who knows the key never sees it, and one who doesn't use it sees it again later.

1. Add a **Modular Hint Component** to the player controller.
2. Make a feed with **Channels** `UI.Message.Hint`, **Mode** Replace and a `KeyBar` ([9.1](#91-keys-in-a-message)), and place it in the HUD. Tick **Wait While Hidden**, so a menu that hides the HUD doesn't use up a hint's time.
3. For each hint, make a Data Asset of the class **Modular Hint**, and add it to the component's **Hints**.

| Hint setting | Description |
| --- | --- |
| Keys | The keys it shows, each with what it does. A gap in the Words, such as "Use {Item}", is filled by **Set Hint Text**, such as with the name of what the key uses now. |
| Show While | Its moment: the gameplay tags the player must have, all of them, and those they mustn't, not one. With both empty, it only shows when Show Hint asks for it. |
| Show After | How long its moment has to last before it shows, so a player who knows the key never sees it. 0 by default. |
| Once | It never shows again once the player has used all its keys in its moment. On by default. Off, it shows each time its moment comes, such as a hint for low health. |
| Longest Time | How long it shows at most, times the player's Message Time: 10 seconds by default. 0 shows it until its keys are used or its moment is over. |

| Component setting | Description |
| --- | --- |
| Hints | The hints that show by themselves, the most urgent first: while several want to show, the first in the list does. A more urgent one takes the place of the one showing, which comes back after it, and any other waits until that one has gone. |
| No Hints While | No hint shows while the player has any of these gameplay tags, such as one for being dead or for a cutscene, as if every hint had them in its Must Not Have Tags. |
| Show Again After | How long a hint stays away after it went without the player using its keys, whatever took it off the screen: 60 seconds by default. |
| Times Shown Again | How often such a hint comes back at most: 3 times by default. 0 shows each only once. |
| Stay After Use | How long a hint stays once the player has used its keys, so they see them light up: 0.3 seconds by default. |

**The player's tags.** By default, they're those of the pawn, the player state and the player controller, and of their components, such as an Ability System Component. For a moment none of them tells, such as a light the player has and hasn't turned on, make a subclass of the component, in Blueprint or C++, override **Add Player Tags**, call the parent's, and add a tag of your own. In a Blueprint, the editor adds the call to the parent by itself.

**When the player knows the key.** What counts is using it, not having seen the hint: once the player has used all the hint's keys in its moment, whether it showed or not, it goes, and with Once it's done for good. Which hints are done is a Save Game property of the component, so a save system that saves those brings it back. Without one, every hint starts over with the component, such as in the next level. Show After and Show Again After stand still while the game is paused.

**From a trigger.** **Show Hint** shows one now, such as for a box in the level the player walks into, and **Hide Hint** takes it off as they leave it. The hint doesn't have to be in Hints, and Show After doesn't count. A more urgent one still goes first, and one that isn't in Hints comes after those that are. The player still needs its Show While, and one with Once stays away after they've used its keys. One that can't show now, such as while hints are off, isn't kept for later: only a feed that isn't there yet, such as before the HUD is made, is waited for.

**Off.** **Set Hints Shown** with false takes the hint showing off at once, and shows none until it's called with true, such as for a player setting. Keys the player uses meanwhile still count.

**When a hint stays away.** A hint only shows with a key for each of its Keys on the device in use. The log says when one hasn't, once for each hint and device, and why one that was asked for doesn't show. With `log LogModularUI Verbose` in the console, it also says as the player has used a hint's keys, and as one goes unused.

## 10. World markers

World markers are widgets that follow things in the world, such as an interaction prompt over a door or an objective marker.

1. Add a **Modular World Marker Manager Component** to the player controller. It holds the player's markers.
1. Place a **Modular World Marker Layer** in the HUD, filling the screen. It's under **Uncategorized** in the palette. It draws a widget for each visible marker, from a pool.
2. Make the marker widgets: Widget Blueprints with parent **Modular World Marker Widget**.
3. For each thing, make a **Modular World Marker** object, set its **Anchor** (a scene component, and a socket), **World Offset**, **Widget Class** and **Context Object**, and add it to the manager. **Set Visible**, **Set State Tag**, **Set Progress** and **Notify Event** drive its widget, **Refresh Widget** has it redraw after something about its Context Object changed, and **Set Priority** puts a marker over others, where otherwise the nearest is on top; **Unregister** removes it. A marker whose anchor is destroyed goes as if unregistered, fading out where it was last drawn.

| Marker widget setting | Description |
| --- | --- |
| Marker Scale, Anchor Alignment, Screen Offset | How big it draws, which point of it sits on the anchor, and how far it's pushed from there in pixels: at 1, its middle, and 0 by default. |
| Edge Mode | **None**, the default, slides off the screen with its anchor, **Fade** fades it out as it nears the edge (Edge Fade Start, End and Shape), **Clamp** pins it to the edge while its anchor is off screen, Edge Padding in from it, 48 pixels by default, behind the camera too. |
| Edge Fade Start, Edge Fade End | Where Fade starts and ends, as distances from the screen center: 1 is the middle of each edge. 0.6 and 0.95 by default. |
| Edge Fade Shape | How Fade measures that distance. **Ellipse**, the default, fades sooner toward the corners, as their distance is past 1; **Rectangle** fades the same distance in from every edge, corners included. |
| Fade In Time, Fade Out Time, `ShowAnimation` | How it appears and goes: within 0.15 and 0.2 seconds by default. |
| `EdgeArrow` | Points toward the anchor while pinned to the edge; with Show Edge Arrow On Screen, always, pointing down while not pinned. It turns around its own center and points the way from where the marker is placed, its anchor point moved by Screen Offset, to the anchor, so an arrow below a marker raised by Screen Offset goes around it without a jump as it pins. |

Its events, On Context Changed, On State Tag Changed, On Progress Changed, On Event Received, On Edge Clamp Changed and On Show Changed, are where a marker widget reacts, such as showing a prompt while its thing is focused. On Show Changed comes as the marker starts to appear or to go, before Fade In Time, Fade Out Time or Show Animation, for a widget that shows and hides its parts its own way.

**In C++**, each event has a `NativeOn…` function to override. A widget whose parts move on their own, such as fades it runs itself, overrides `IsTransitionPlaying` to return true while they do. A marker starting to go then waits where it is, its opacity untouched, until they're done, and only then fades by Fade Out Time or plays Show Animation in reverse; a marker whose forced clamp ends waits for them too before it moves off screen. `SetForceClamp` pins a marker whatever its Edge Mode, such as while its thing is the one the player would interact with.

## 11. The highlight

As console games on PC do, every menu has one **highlight**, the one thing lit: the widget with keyboard and gamepad focus, while the player steps with the keys or a gamepad, points at it, or Always Show Highlight is on (below). The mouse moves it by pointing, the keys and a gamepad step it, and the cursor is either where the player put it or hidden on the highlight, so two things are never lit at once. Accept acts on it, the keys and a gamepad go on from it, and the [description line](#41-the-description-line) says what it does. Modular Buttons show it with their Highlight Style, with a widget named `Highlight`, or with both, and say so with On Highlight Changed ([8](#8-buttons-tabs-keys-and-meters)).

**Pointing and stepping.** The **Modular UI Cursor Subsystem**, one per local player, keeps how the player moves the highlight now, the **navigation input**, for every menu:

| Navigation input | Starts with | The cursor and the highlight |
| --- | --- | --- |
| **Pointer**, the default | Moving the mouse 2 pixels from where the cursor rests, pressing a mouse button, or turning the wheel. Common UI moving its own cursor for a gamepad, and the press it makes there for a gamepad's Accept, never count. | The cursor shows where the player put it. The button the pointer really moves onto takes focus, and with it the highlight ([4](#4-screens)). |
| **Keys** | An arrow key or Tab, as the Navigation settings below allow, while a menu of the game takes input and the game viewport has focus, so keys pressed in play, or in the editor's panels while the game plays in the editor, never count. Any keyboard key in the game while the player steps with a gamepad. | The cursor goes onto the middle of the highlight and hides there, following it as it moves. |
| **Gamepad** | Common Input switching to a gamepad, or a gamepad direction: the D-pad, or the stick past Slate's navigation thresholds. | Common UI moves the cursor onto the highlight and hides it. As the player switches to the gamepad, it's there at once, so the very press that switches acts on the highlight. |

- Shortcut keys, such as I to open an inventory, Escape or a tab key, never start stepping, so a menu opened with one goes on with the input the player had. With Always Show Highlight on, its start shows the highlight for every input anyway. A key that stands for something on the menu, such as a slot's own key in a menu that lists the slots, can move the highlight there with **Step To**, below, which counts as stepping.
- A keyboard key after a gamepad keeps the player stepping, now with the keys: Escape pressed in play after using a gamepad opens a menu with the cursor hidden on its start, until the mouse moves.
- As play takes the mouse back, the game viewport capturing it as the menus close, Keys becomes Pointer. Gamepad stays, as Common Input decides it.
- As a menu starts taking input, or the game viewport captures or frees the mouse, the cursor rests wherever the engine places it on that frame and the next, such as back where it was before play captured it: the engine moving the cursor is never the player pointing. A menu that opens from play, which hides the cursor, gets it in the middle of the screen, where Common UI shows it again. What lies there takes neither the highlight nor a click that answers a prompt until the player has moved the cursor 2 pixels.
- During a drag and drop with the mouse, the navigation keys and the stick move neither focus nor the cursor: the drag is the mouse's. Slate passes no mouse press to any widget during a drag, and ends it as a drop as any button is let go. So while a menu of the game takes input, a press of a mouse button other than the drag's own goes to the Modular Activatable Widgets under the pointer that take input, the innermost first, until one uses it, such as one of the project's Extra Back Keys going Back, and its release is kept from Slate while the drag goes on, so the drag goes on too. A Modular Context Menu Widget or Modular Prompt Widget under the pointer answers such a press with Extra Back Keys, the default for every Modular Activatable Widget, not with its own Right Click setting. Letting go of the drag's own button drops, as always. A thumb button, which Common UI passes on as a key first, such as for a Close Input Action on it, doesn't end the drag either. A gamepad's Accept, which Common UI turns into a click, still ends it as a drop.

**Always Show Highlight**, in **Project Settings › Plugins › Modular UI**, under **Highlight**, decides what the highlight does while the player points, once for the whole game, as console-first and pointer-first games differ:

| | On, the default, as console menus do | Off, as desktop menus do |
| --- | --- | --- |
| A menu opens with the mouse | Its start is highlighted, as for every input. | Nothing is highlighted until the pointer is on something. |
| The pointer is over nothing, such as a gap between buttons | The last highlight stays, still described, and Accept acts on it. | Nothing is highlighted: the highlight's look and the description line clear together, and Accept does nothing until the pointer is on something. |
| Focus is lost to nothing, the game viewport or the menu itself | It comes back, in every menu whose Input Config is Menu or Default, whatever its Keep Focus says. | It comes back as the menu's Keep Focus says ([4](#4-screens)). |
| A press on a menu that nothing uses, such as on its empty space or a gap | Focus stays where it is, in every menu whose Input Config is Menu or Default. | Focus stays where it is while the menu's Keep Focus is on ([4](#4-screens)). |
| A menu or dialog over a menu closes | Focus comes back where it was; then, while the player points, once a frame has been drawn since, what the still pointer is on takes it, without a sound, as the player pointed there last. Over a gap or nothing, the highlight stays where focus came back. | Focus comes back where it was; then, while the player points, once a frame has been drawn since, what the still pointer is on takes it, without a sound, as the player pointed there last. Over a gap or nothing, nothing is highlighted. |

Either way, the keys and a gamepad always show the highlight, and focus comes back where it was on a menu as a menu or dialog over it closes; while the player points, the still pointer then takes it, as the table says. A widget that had Keep Last Description or Keep Entry Highlighted, the settings Always Show Highlight replaced, is warned about until it's saved again ([4.1](#41-the-description-line), [6](#6-context-menus)).

**First Press Shows Highlight**, beside it, on by default and shown only while Always Show Highlight is off: the first arrow key, Tab or gamepad direction after the mouse shows the highlight where it is, rather than moving it, when the player couldn't see it, as the pointer was over nothing. A first press where the highlight already shows, such as on the button under the pointer, moves at once, as every press after it does. Off, the first press moves at once from wherever the highlight is. With Always Show Highlight on, the highlight always shows, so a first press always moves. It was called First Press Shows Focus, and keeps its saved value.

**While another window has the keyboard**, such as another application's, or the editor's while the game plays in a window of its own, no menu shows the highlight; it shows again as the game's window is the active one again. While the game plays in the editor's own viewport, focus on the editor's panels leaves the game's widgets without focus anyway.

**Navigation.** By default Slate moves focus with Tab and the arrow keys, and Space presses the focused button like Enter. The focused widget takes those keys before any UI action bound to them, so an input action mapped to Tab, an arrow key or Space never sees them while they move focus or press buttons. **Project Settings › Plugins › Modular UI**, under **Navigation**, turns each off, for games where those keys mean something else:

| Setting | Off |
| --- | --- |
| Tab Navigation | Tab and Shift+Tab don't step the highlight, so Tab can open and close an inventory, or open an item's menu. |
| Arrow Key Navigation | The arrow keys don't step the highlight; Tab, a gamepad and the mouse still move it. |
| Space Bar Accepts | Space doesn't press the highlighted button. |

With Tab Navigation and Arrow Key Navigation both off, the keyboard can't move the highlight at all: only the mouse and a gamepad can. Turning any off adjusts the navigation setup in place, the project's own, rather than replacing it, and only for keys pressed in the game: while the game plays in the editor, the editor's panels keep the navigation they had. Every game running shares one setup, such as each player's window while the game plays in the editor with several players, and the project's comes back as the last one ends. **Keyboard Cursor**, an earlier setting on the same page, is gone: the cursor always hides on the highlight while the keys step, and its line in the project's config is ignored.

**Extra Back Keys**, under **Input** on the same page, are keys that go Back as well as Common UI's own, such as **Right Mouse Button** for a game where the right mouse button means Back, as the gamepad's Back button does. They go Back where Common UI's Back would: on the Modular Activatable Widget taking input, when its **Is Back Handler** is ticked ([4](#4-screens)), never on one under a menu or a dialog. Whatever is under the cursor, or has focus, gets the press first: a widget that uses it still does, such as a quick slot that clears on a right-click, and only a press nothing used goes Back. A quick second press goes Back too, and **Consume Pointer Input** doesn't stop them. During a drag with the mouse, pressing one goes Back on the menu under the pointer, and letting it go doesn't end the drag (**Pointing and stepping** above). A screen needs something under the cursor that takes clicks, such as a background image, for a right-click on its empty space to reach it. Context menus and prompt dialogs have a **Right Click** setting of their own, whose Project Default follows this list, and prompt dialogs answer no to the other Extra Back Keys wherever the cursor is ([6](#6-context-menus), [7](#7-prompts)). Where nothing handles Back, such as in gameplay under a HUD, the keys keep their own use, such as aiming. They're fixed: they aren't input actions players rebind, and they never show in action bars, whatever a screen's Show Close Input Actions says. Back Icon Keys shows one in Back's place.

**Back Icon Keys**, beside them, are keys shown as Back's icon instead of Back's own key, in every Modular Action Widget showing Common UI's Back, and every Modular Input Key Widget whose Input Action is Common UI's Enhanced Input Back Action: the first key in the list that belongs to the input method in use. A gamepad key belongs to a gamepad, and any other key but a touch to the mouse and keyboard; none belongs to a touch screen. With Right Mouse Button in it, Back shows the right mouse button while the mouse and keyboard are in use, and a gamepad still shows Back's own key. It changes Back's icon, not its keys, so list only keys that go Back, such as those in Extra Back Keys. A key shows only where the platform's controller data, in **Project Settings › Game › Common Input Settings**, has an icon for it in its **Input Brush Data Map**; without one, Back's own key shows. A Common Action Widget that isn't a Modular Action Widget, such as the one an action bar's button has until it's replaced, keeps showing Back's own key. Empty, the default, Back's own key shows everywhere. Icons follow the input method as it changes. **Showing another key for Back** ([8.2](#82-action-bars)) sets it up step by step.

**Which setting wins.** Where two settings speak about the same thing:

| Setting | And | What happens |
| --- | --- | --- |
| **Keep Focus**, on each screen | **Always Show Highlight**, in the project settings | With Always Show Highlight on, every screen whose Input Config is Menu or Default keeps its focus, and Keep Focus changes nothing, ticked or not. With it off, each screen's own Keep Focus decides. |
| **Navigation Edge**, on a widget placed inside a screen, such as a page | **Navigation Edge**, on the screen | The one focus is in answers first. Its Stop or Wrap decides there, and the screen is never asked. Its Leave passes the press on, and at the screen's own edge the screen's Navigation Edge decides. Navigation set in the designer on a widget inside either comes before both. |
| **Extra Back Keys**, in the project settings | **Right Click**, on a context menu or a prompt dialog | On a context menu or a prompt, its own Right Click decides what the right mouse button does, and only its Project Default follows Extra Back Keys. On every other screen, Extra Back Keys decide. During a drag with the mouse, Extra Back Keys decide on context menus and prompts too. A widget under the cursor that uses the press comes before all of them. |
| **Get Desired Focus Target**, on a screen | Where focus was on the screen | As the screen opens, Get Desired Focus Target decides. As the screen takes input again, such as once a dialog over it closes, and as the player changes input method, where focus was decides, while that widget can still take focus ([4](#4-screens)). |
| **Auto Restore Focus**, Common UI's own, on a screen | Where focus was on the screen | Leave Auto Restore Focus unticked. Modular UI keeps where focus was itself, and the two are separate memories. |
| **Settle Time**, on an action bar | The bar's first buttons, and a change of input device | Settle Time never delays either. It only waits on what's bound changing while the bar's screen is open ([8.2](#82-action-bars)). |
| **Highlight Style**, on a Modular Button | A widget named **`Highlight`**, in the same button | Neither wins: both follow Is Highlighted, so they show together. The style changes the button's own look, and the widget is one of your own, shown meanwhile. A button with only one of them shows the highlight through that one ([8](#8-buttons-tabs-keys-and-meters)). |
| **Design Time Key**, on a Modular Input Key Widget, and **Designer Preview Entries**, on an action bar | **Input Action** and **Show On**, and what's bound in the game | The first two only draw in the designer, and the game never reads them. The others only decide in the game, and the designer never reads them. |

**Project setup.**

- Set **Project Settings › Engine › User Interface › Render Focus Rule** to **Never**. Otherwise Slate draws its focus rectangle on the widget the keys or a gamepad focus, beside the Highlight Style that already shows it: two indicators. While it isn't Never, Modular UI says so in the log, once per run, as the first game starts.
- Leave Common UI's **Link Cursor to Gamepad Focus**, in **Project Settings › Game › Common UI Input Settings**, on, as it is by default: with a gamepad, Common UI then keeps the hidden cursor on the highlight, as Modular UI expects.

**From Blueprint.** The Modular UI Cursor Subsystem's functions and events are under **Modular UI › Navigation**:

| Function or event | Description |
| --- | --- |
| Get Navigation Input | Pointer, Keys or Gamepad. |
| Is Pointing, Is Stepping | Whether the player points with the mouse now, or steps with the keys or a gamepad. Is Stepping is true for a gamepad from the moment Common Input switches to it. |
| On Navigation Input Changed (Navigation Input) | The player started pointing, or stepping with the keys or a gamepad. |
| Step To (Widget) | Moves the highlight to a widget for a key of the player's that stands for it, such as a slot's own key in a menu that lists the slots, as stepping there with the arrow keys would: a player who was pointing steps with the keys from then on, until the mouse moves or presses, and a Modular Button plays its Highlight Sound. False, changing nothing, for a widget that isn't on the screen, and during a drag and drop with the mouse. Bind the key on the menu it's for, so it does nothing while that menu isn't the one taking input. |
| Consume First Press | For a widget that answers navigation itself, such as with a Custom navigation function: whether this press is the first press, which First Press Shows Highlight may answer by only showing the highlight. True once per such press, so whatever asks first answers it. Modular Activatable Widgets ask it themselves. |
| Is Player Moving Pointer | Whether the hover or pointer move being handled now comes from the player moving the mouse to somewhere new, while the player points with the mouse and keyboard in use. False outside a move, and for the moves Slate and Modular UI make where the cursor already is, as what's under a still pointer changes. Ask it in a widget's hover or mouse move events, such as On Hovered, to play a sound only as the player's own pointing lights something, as a Modular Button's Highlight Sound does. |
| Refresh Hover Under Cursor | Has Slate work out again what's under a still pointer, at the end of the frame, from what was drawn last, so what appeared, went or moved under it looks hovered, or stops looking hovered, as it was drawn. Asked while the core ticker runs, such as by a page whose transition just ended, it runs later in that same pass, so it finds what the frame before showed. It moves neither the cursor nor the highlight: the player's own moves move the highlight, and so does the still pointer as a menu or dialog over a menu closes ([4](#4-screens)). Modular Activatable Widgets call it as they open and close, and a Modular Page Switcher with Block Input While Showing as its new page takes the pointer; call it after changing what's under the cursor some other way, such as showing or hiding part of a widget. |
| Is Game Window Active | Under **Modular UI › Highlight**: whether the game's window is the active one now, so the keyboard is the player's. |
| On Game Window Active Changed (Active) | Under **Modular UI › Highlight**: the game's window became the active one again, or another window took the keyboard. |
| On Gamepad Disconnected | Under **Modular UI › Input**: the gamepad the player uses was disconnected, such as when its battery is empty: the moment to pause ([12](#12-pausing)). Once, until they use a gamepad again. |
| Is Keyboard Navigating, Begin Keyboard Navigation, End Keyboard Navigation | Deprecated: they still work, with a warning as the Blueprint compiles. Modular UI sets the navigation input itself; use Get Navigation Input. |

**Is Highlight Shown** (Widget), in the Modular UI Function Library under **Modular UI › Highlight**, says whether a widget shows the highlight now: focus is on it, or on something inside it, while the game's window is the active one, and the player steps, or the pointer is on it, or Always Show Highlight is on. For a widget of your own that shows the highlight, ask it again as On Navigation Input Changed or On Game Window Active Changed fires, and ask it outside the widget's own focus events: Slate tells a widget of a focus change, such as with On Added To Focus Path, before it records the new focus, so Is Highlight Shown still answers for the focus before. Tell the screen's description line with Highlight For Description and Unhighlight For Description ([4.1](#41-the-description-line)).

**Finding what's wrong.** Run `ModularUI.Focus.Status` in the console while playing. For each local player it logs:

- the focused widget and the user widgets on the way to it, whether the game viewport is in its path, whether the game's window is active, and Common UI's input method and input mode;
- the navigation input, whether a first press waits, where the cursor is and rests, and whether Modular UI hides it on the highlight;
- each open Modular Activatable Widget, and each one that a widget pushed over it on its layer covers: where focus is from it (on it, on it itself, on a widget under a menu that has the input, elsewhere or on nothing), its Desired Focus Target and whether that's drawn, whether it takes input, whether Keep Focus is on, whether it takes back lost focus now, as Keep Focus or Always Show Highlight has it do, and its Navigation Edge.

It then logs the highlight and navigation settings. `ModularUI.Focus.Watch 1` logs each change of focus as it happens, with its cause (the mouse, navigation, code setting it, or Slate itself) and the widgets it went from and to, each change of navigation input, the game's window becoming the active one or not, and the gamepad in use being disconnected; `ModularUI.Focus.Watch 0` stops it, and the command on its own turns it the other way. In the editor, Common UI only switches prompts between keyboard and gamepad while the game viewport is in the focus path.

## 12. Pausing

The **Modular UI Pause Subsystem** keeps the world paused while anything has asked it to. Screens with **Pause Game** ask for you, from as they open until their close starts, and while a widget pushed over them on their layer covers them ([4](#4-screens)). From anywhere else, call **Add Pause Request** and **Remove Pause Request** with any object as the requester; a requester that's destroyed stops counting. **On Pause Changed** fires as the world pauses and starts again, such as to hide the HUD.

**When the player can't play on**, the **Modular UI Cursor Subsystem** ([11](#11-the-highlight)) says so, for the game to open its pause menu: **On Gamepad Disconnected**, when the gamepad they use goes, such as with an empty battery or a pulled cable, and **On Game Window Active Changed**, when another window takes the keyboard, such as with Alt+Tab. A gamepad that only lies there while they use the mouse and keyboard, or another gamepad, doesn't count. A level can also load behind another window, and then nothing changes any more: ask **Is Game Window Active** once, a frame after the HUD opens. Modular UI opens nothing by itself: what opens, and whether it does while a menu is open already, is up to the game. Unreal still reads a gamepad while another window is in front, so a press meant for that window can close the pause menu again. To stop that, put `Slate.RequireFocusForGamepadInput=1` under `[SystemSettings]` in `Config/DefaultEngine.ini`. In C++, the HUD's widget, or any other Modular Activatable Widget, overrides `NativeOnGamepadDisconnected` and `NativeOnGameWindowActiveChanged`. While the game plays in the editor, every click on the editor's panels takes the keyboard from it, so leave the window out of it there, with `GetWorld()->IsPlayInEditor()`.

To give the world a look while it's paused, such as greyed out, set **Paused Look** in **Project Settings › Plugins › Modular UI**, under **Pause**, with its weight, priority and fade times: it fades in over the whole world as it pauses. For a post process of your own instead, add a **Post Process Component** to the player's character or pawn (Infinite Extent ticked, Enabled unticked, a high Priority) and pass it to **Set Paused Post Process** for the local controller. Don't put it on the player controller: Unreal leaves out post process components on actors hidden in game, as every controller is, so it would never show.

`ModularUI.Pause.ForceLook` shows the look without pausing, to check it reaches the screen, and `ModularUI.Pause.Status` logs who is asking for the pause. The subsystem pauses through the first local player, so it suits single player games.

## 13. Example: a layered opening

An inventory panel that opens in waves: the items first, then a frosted glass panel behind them, then the details.

Layout, inside the screen's root Canvas Panel:

```
GlassPanel (Overlay, anchored to the right edge, full height)
├─ GlassBackdrop (Overlay)
│  ├─ Background Blur (Blur Strength 15)
│  ├─ Image: black, alpha 0.35
│  └─ Image: a soft radial vignette
├─ PanelEdges (Overlay): two thin, bright Images on its left and right edges
└─ Content (Vertical Box)
   ├─ ItemsGroup: the tabs and the item grid
   ├─ ItemName
   ├─ Markers
   ├─ DescriptionBox
   └─ EquipmentStrip
```

Open Reveal, all with **Linear** or **Ease Out** easing:

| Widget | Delay | Duration | Fade | Slide |
| --- | --- | --- | --- | --- |
| `ItemsGroup` | 0 | 0.05 | On | Off |
| `PanelEdges` | 0.08 | 0.03 | On | Off |
| `GlassBackdrop` | 0.10 | 0.05 | On | Off |
| `EquipmentStrip` | 0.12 | 0.05 | On | Off |
| `ItemName` | 0.20 | 0.13 | On | From Right, 20 |
| `Markers` | 0.27 | 0.03 | On | Off |
| `DescriptionBox` | 0.33 | 0.07 | On | From Right, 60 |

Then untick **Close Reverses Open**, so everything fades out together over Close Transition's 0.2 seconds, and tick **Pause Game** with a Paused Look set, so the world greys out behind the panel as it opens and comes back as it closes. Set the layer the screen opens on to a **Transition Duration** of 0, so its own fade doesn't play over the reveal.

## 14. C++ reference

| Type | Use |
| --- | --- |
| `UModularUISubsystem` | Layers. `UModularUISubsystem::Get(LocalPlayer)`, `PushWidgetToLayer<T>(Tag, Class, Init)`, `PushStreamedWidgetToLayer(Tag, SoftClass, bSuspendInput, Init, OnPushed)`, whose Init sets the widget up before it shows, such as the page a screen opens on, and `OnFindLayer()` for a root layout of your own. A Modular Activatable Widget pushed with them learns its layer through `UModularActivatableWidget::SetPushedLayer` before it opens, so a widget pushed over it there covers it rather than closing it. |
| `UModularRootLayout` | Modular UI's root layout. |
| `UModularActivatableWidget` | Base class for screens. Override `NativeOnCloseStarted`, `NativeOnClosed`, `AddRevealParts` to add parts of your own to the reveal, `RegisterConfirmAction` to bind Confirm yourself, and `GetHint` and `GetDescriptionOf` for its description line. For the highlight, override `FindPointerTarget` (what the pointer gives focus to, the still pointer's included), `FindFirstPressTarget` (where the highlight is, for a first press and for a press while focus is on the widget itself), `IsHighlightShownOn` (whether the player saw the highlight on a widget while pointing), `GetFocusReturnTarget` (where focus comes back to), `FindFocusTarget` (where focus goes as the widget takes input: by default where focus was, while that widget can take it and focus isn't on the widget already, else what the Blueprint says, which `GetBlueprintFocusTarget` returns on its own, for a subclass with a start of its own; Common UI's `NativeGetDesiredFocusTarget` asks it, and can't be overridden), `NativeOnNavigationInputChanged`, `NativeOnGameWindowActiveChanged` and `NativeOnGamepadDisconnected`, the last three called while it's active, and `GetPageFocusTarget`, where focus goes as a page of a Modular Tab List on it shows, for a widget that keeps its own place on its pages. For presses as it opens, override `NativeOnOpeningDoubleClick` and `KeepsPressFromContent`. Ask `IsCoveredOnLayer` from `NativeOnDeactivated`. During a drag and drop with the mouse, the Modular UI Cursor Subsystem offers each press of a mouse button other than the drag's own through `HandlePressDuringDrag`: override `NativeOnPressDuringDrag` to give it a use, such as putting what's dragged back, and call the base's, which takes Extra Back Keys. A subclass that answers mouse presses itself passes its reply through `KeepFocusThroughPress`, as `NativeOnMouseButtonDown` does, so a press nothing uses keeps focus where it is, and so does a press that closed the widget, when it's called after that; one that binds Accept itself lets go of the hidden Accept with `SetPresenceBindingBound`. A widget with a Confirm Display Name binds no hidden Accept, so an override of `RegisterConfirmAction` that binds Accept only at times, such as only while something can be confirmed, keeps another action bound for the widget's whole life, such as Back, or binds Accept for its whole life. Otherwise, while nothing of the widget is bound, `IsTakingInput` is false: the pointer gives nothing on it focus, focus doesn't come back to it, presses during a drag aren't offered to it, and binding Accept again can give focus back where it was remembered, as after a dialog over it closes. A widget on it that answers navigation itself, such as a grid cell, calls `ShowHighlightForFirstPress` from its own `NativeOnNavigation`. `RegisterInputAction` binds an input action, holds included; `HasConfirmAction` and `MakeConfirmBindArgs` bind Accept with Confirm Display Name. `CloseWidgetThen(AfterClose, bPlayCloseSound)`, whose `bPlayCloseSound` false leaves Close Sound to the caller, such as for a menu another menu may replace at once, `CallWhenDrawn`, `KeepsFocus`, `ShouldKeepFocusNow`, `TakesFocusBackFrom(NewFocusPath)`, which says from a widget's own focus events whether focus is about to come back, `IsReturningFocus`, `TakeFocusBackNow`, `IsTakingInput`, `IsCovered`, `StartOnPage(Page)`, which a Modular Tab List on it calls as a page shows that says nothing of its own about focus, `GetNavigationEdge`, `SetTransitionOrigin`, `ShowDescription`, `ShowDescriptionFrom`, `ClearDescriptionFrom`, `SetHighlightedDescription`, `ClearHighlightedDescription`. |
| `UModularPageSwitcher` | Pages that change at once and come in with a transition. `SetPageTransitionsEnabled`, `OnPageShown`, and `OnPageChanging`, which fires while the page being left is still drawn. |
| `UModularContextMenuWidget` | Context menus. `ShowPrompt(Request, Callback)`, `PlaceMenu`, `HighlightEntry`, `DescribeHighlightedEntry`, `NativeOnEntryHighlighted`, `PassPressThrough`, `GetEntryDescription`, `FindDescriptionScreen`, `GetEntriesWidget`, `IsOnMenu`, `SlidesFromBehindAnchor`, `GetEffectiveRightClick`, `GetPointerPosition` (the cursor while the player points), `SetEntryConfirmsByHold(Entry, bConfirmsByHold)`. |
| `FModularPromptRequest`, `FModularPromptAnswer`, `FModularPromptView`, `FModularPromptPressWait` | A question, one of its own answers, the named widgets that show one, and the wait that keeps mouse presses from a prompt's answers until the pointer moves 2 pixels, in `ModularPromptTypes.h`. |
| `EModularConfirmStyle`, `EModularEntryConfirmStyle`, `ModularUI::ResolveConfirmStyle`, `ModularUI::ConfirmsByHold` | How an entry that asks to confirm does so, in `ModularPromptTypes.h`. |
| `UModularButton` | A button with a label, an icon, a key and a description, that shows the highlight. `SetBaseStyle`, `GetBaseStyle`, `IsHighlighted`, the named widget `Highlight`, and the event `OnHighlightChanged`. Override `NativeOnHighlightChanged` to act as the button becomes the highlight or stops being it; `CanBeHighlighted` for a button that never takes focus, such as a tab; `GetHighlightStyleToShow`, calling `RefreshHighlightStyle` as it changes, for another highlight look in a state of the button's own; and `HasHighlightWidget`, asked as the Blueprint compiles, for a button whose light is in the designer of a widget inside it. While it requires a hold: `HoldFill`, `GetHoldProgress`, and the event `OnHoldProgress`. It keeps the highlight through a focus change its screen is about to undo, and as its menu closes, with `FModularHighlightHold`. |
| `FModularHighlightHold` | Keeps a widget's highlight lit through a focus change its screen is about to undo, such as a press on a tab, and for as long as its menu's close shows, for any widget that shows the highlight from its own focus events, in this plugin or another, as Modular Button uses it: `PrepareForFocusChange` and `ClearPrepared` around the base class's `NativeOnFocusChanging`, `BeginIfPrepared` from `NativeOnRemovedFromFocusPath`, whose callback says the highlight was let go, and `End` from `NativeOnAddedToFocusPath` and `NativeDestruct`. `IsHolding`. In `ModularHighlightHold.h`. |
| `FModularButtonHold` | Hold to confirm for any Common UI button subclass, in this plugin or another, as Modular Button uses it: the fill (`SetFill`, `SetButtonPadding`, `SetRequiresHold`, `ShowProgress`, `ShowReset`, `Clear`) and the button's own key held through the Modular UI Hold Subsystem (`HoldKey`), in `ModularButtonHold.h`. |
| `UModularDrivenImage`, `FModularDrivenTime`, `ModularUI::EaseToward` | The driven image, the time it drives, and easing toward a value, in `Widgets/ModularDrivenImage.h`. |
| `UModularPromptWidget`, `UAsyncAction_ShowModularPrompt` | Prompt dialogs. `SetOnAnswered` takes a callback in C++, and `SetRightClickForQuestion` decides a right-click for the question asked now, as a context menu whose Right Click is Back does for its own. |
| `UModularMessageSubsystem`, `FModularMessage`, `UModularMessageFeed`, `UModularMessageEntryWidget` | Messages. A message's Payload and Input Keys are kept alive while it's waiting, showing, or kept to come back, so an object passed only in a message is safe to show. The subsystem's `HasFeedFor(Channel)` says whether a feed shows a channel, and `HasMessage(Channel, Key)` whether one has the message, one on its way out included. |
| `UModularMessageKeyBar`, `UModularMessageKeyWidget`, `FModularMessageKey`, `ModularUI::ArrangeMessageKeys` | Keys in a message: the bar, the widget it makes for each icon, a key and what it does, and which icons show for a message's keys, side by side, as plain data. In `Messages/`. |
| `UModularHint`, `UModularHintComponent`, `FModularHintSchedule` | Hints. `UModularHintComponent::Get(Controller)`, `ShowHint`, `HideHint`, `SetHintText`, `SetHintsShown`, and `AddPlayerTags_Implementation` to override. The schedule decides which hint shows from the player's tags and what they last used, and needs no game running, so it can be tested on its own. In `Hints/`. |
| `FModularMessageDisplay`, `FModularMessageMotion`, `ModularUI::FitInside`, `ModularUI::GetMessageListOffsets` | The named widgets a message shows in, and how it comes and goes, its title wiping in and its keys playing their Show Animation, for a widget of your own that shows messages as entries and feeds do; an icon's size inside its box in its own shape; and where a feed that moves its entries draws each, from their sizes. In `Messages/ModularMessageTypes.h`. |
| `UModularWipeBox`, `SModularWipeBox` | The wipe box, and its Slate widget for Slate UIs. `WipeIn(Delay)`, or `WipeIn(Delay, Ticker)` for one moved on by a ticker of yours, `SetShownWidth`, `ShowAll`, `IsWiping`, `SetWipeSpeed`. In `Widgets/ModularWipeBox.h`. |
| `UModularAutoHideBox`, `SModularAutoHideBox` | The auto hide box, and its Slate widget. `Show`, `SetKeepShown`, `Hide(bAtOnce)`, `IsShown`. In `Widgets/ModularAutoHideBox.h`. |
| `UModularScreenEdgeBox`, `SModularScreenEdgeBox`, `ModularUI::GetReachToScreenEdges` | The screen edge box, its Slate widget for Slate UIs, which asks its `Screen` attribute for the screen each time it's drawn, and how far a screen reaches past a box on each side. In `Widgets/ModularScreenEdgeBox.h`. |
| `UModularLine`, `SModularLine`, `ModularUI::GetLineGeometry` | The line, its Slate widget for Slate UIs, and where a line of these measures is drawn. In `Widgets/ModularLine.h`. |
| `UModularTextBlock`, `UModularUITextSubsystem` | A text as large as the player wants it, and how large that is, for each local player: `UModularUITextSubsystem::Get(LocalPlayer)`, `SetTextScale`, `GetTextScale` and `OnTextScaleChanged`. In `Widgets/ModularTextBlock.h` and `ModularUITextSubsystem.h`. |
| `UModularBoundActionBar`, `FModularBoundActionPreviewEntry` | The action bar that keeps its buttons, and one of its Designer Preview Entries. `RefreshActions`, `GetShownActions`. |
| `UModularBoundActionButton` | An action bar button that shows holds, and whose click on Accept presses what's highlighted. `IsHoldAction`, `GetActionHoldTime`, and the event `OnRepresentedActionChanged`. |
| `UModularActionWidget` | A Common Action Widget whose `GetIcon` returns the icon of the key Back Icon Keys has for the input method in use while it shows Common UI's Back, where the controller data has one, and Common UI's icon otherwise, in `Widgets/ModularActionWidget.h`. |
| `UModularSegmentedMeter`, `SModularSegmentedMeter` | The segmented meter, and its Slate widget for Slate UIs. |
| `ModularUI::RegisterInputAction`, `ModularUI::MakeBindArgs`, `ModularUI::GetHoldTime`, `ModularUI::IsKeyForInputType`, `ModularUI::FindKeyForInputType`, `ModularUI::GetBackIconKey`, `ModularUI::GetAcceptInputAction`, `ModularUI::MakeAcceptBindArgs`, `ModularUI::HasAcceptAction`, `ModularUI::IsEnhancedInputSupportEnabled`, `ModularUI::ShouldKeepDoubleClick`, `ModularUI::OpeningDoubleClickTime`, `ModularUI::ShouldMenuAwaitInput`, `ModularUI::HasActionBarSettled`, `ModularUI::ShouldActionBarAwaitScreen`, `ModularUI::ActionBarRoutingWaitTime`, `ModularUI::ActionBarActivationWaitTime` | Binding input actions, named by their Description and holding with a Hold trigger, which keys belong to an input method, the key Back shows as its icon from Back Icon Keys, Common UI's Accept, whether a double-click is kept from a widget that just opened, whether a menu that opened still waits for the input, and when an action bar shows what's bound: once it has settled, as Settle Time says, and whether it still shows its screen's own actions, with the 1 second and the 5 seconds it waits at most, in `ModularUIInput.h`. |
| `ModularUI::FindKeyToShow`, `ModularUI::FindKeysToShow`, `ModularUI::PickKeysToShow`, `ModularUI::FMappedKey`, `ModularUI::GetKeyIcon`, `ModularUI::IsBackAction`, `ModularUI::GetLastUsedTime` | What shows for an input action on the device in use: its key, or one for each way its value goes, and a key's icon. Whether an action is Common UI's Back, and when the player last used one. In `ModularUIInput.h`. |
| `UModularUIHoldSubsystem` | One per local player: times holds for input actions with a Hold trigger, from that player's own keys, and sends their progress to the binding's action bar button. It also decides which presses count as menus open and close ([4](#4-screens)), as Modular Activatable Widgets tell it of each with `NoteMenuOpened` and `NoteMenuClosed`, and knows which gamepad the player uses: `NoteDeviceDisconnected(Device)` says whether it's the one that has just gone, as the Modular UI Cursor Subsystem asks it for On Gamepad Disconnected. `UModularUIHoldSubsystem::Get(Widget)`, `StartHold(InputAction, ActionBinding, HoldSeconds, OnComplete)`, `IsMenuOpening(Menu)`. |
| `UModularKeyBindingList`, `UModularKeyBindingRow`, `UModularKeyBindingHeader`, `UModularKeyBindingSlot` | The keybinding menu. `Refresh`, `ResetAllToDefault`, `SaveKeys`, `StopWaiting`, `IsWaitingForKey`, `GetFirstSlot`, `GetDeviceMappings(MappingName)`, `ResetMapping(MappingName)`. |
| `UModularWorldMarker`, `UModularWorldMarkerManagerComponent`, `UModularWorldMarkerLayer`, `UModularWorldMarkerWidget` | World markers. `NativeOnShowChanged`, `NativeOnEdgeClampChanged`, `IsTransitionPlaying` and `SetForceClamp` on the widget. |
| `ModularUI::PinToScreenEdge`, `ModularUI::GetEdgeArrowAngle`, `ModularUI::GetEdgeFadeDistance` | Where a world marker pins inside the screen, which way its edge arrow points, and how far it is from the screen center for Fade, in `WorldMarkers/ModularWorldMarkerWidget.h`. |
| `FModularUITransition`, `FModularUITransitionPlayer` | Transition settings, and the player that plays them on a fade target and a move target. Call `Advance` each frame, such as from `FTSTicker`. `PlayIn(Transition, bFromHere)` with From Here turns round a widget that's on its way out, from however it looks, and `IsGoingOut` says whether it is. A slide's `SlideUnit` is pixels, or the move target's own size. |
| `FModularUIRevealStep`, `FModularUIReveal` | A reveal's entries, and the player that runs them. `Init` finds the named widgets in a user widget; `Add` takes widgets directly; `Finish` takes every part to where its transition ends. Playing in again, a part that's on its way out turns round. |
| `ModularUI::CallWhenDrawn`, `ModularUI::FindFocusedWidgetIn`, `ModularUI::FindUserWidgetOnPath`, `ModularUI::FindFirstFocusableWidget`, `ModularUI::FindFocusStartIndex`, `ModularUI::FindWidgetByName`, `ModularUI::FindEnclosing<T>`, `ModularUI::FindDescriptionOwner`, `ModularUI::GetFocusPlace`, `ModularUI::IsGameWindowActive`, `ModularUI::ShouldFocusReturn`, `ModularUI::DoesFocusComeBackToRemembered`, `ModularUI::FindClosingMenu`, `ModularUI::FindCursorTarget`, `ModularUI::FindMenusUnderPointer` | Focus and widget helpers, in `ModularUIFocus.h`: where a player's focus is seen from a widget, or will be once it has moved along the path of a focus change, a widget under a menu that has the input included, whether a menu should take it back, as Keep Focus does, whether a menu asked for its Desired Focus Target answers with where focus was, where focus starts on a menu without a Desired Focus Target, the menu a widget is on that has closed and still shows, where the cursor belongs on the highlight, and the Modular Activatable Widgets under the pointer that take input, the innermost first. |
| `ModularUI::ShouldShowHighlight`, `ModularUI::DoesStillPointerTakeHighlight`, `ModularUI::ShouldHoldHighlight`, `ModularUI::ShouldReleaseHeldHighlight`, `ModularUI::IsHighlightShown`, `ModularUI::FScopedNavigationProbe`, `ModularUI::IsProbingNavigation`, `ModularUI::IsWatchingFocus` | The highlight rule, whether the still pointer takes the highlight as a menu takes input back, whether a widget keeps its highlight through a focus change and when it lets it go, as `FModularHighlightHold` asks, and whether a widget shows the highlight now, as Is Highlight Shown says; a probe that, while it's alive, has Modular Activatable Widgets answer navigation with their Navigation Edge alone, leaving a waiting first press as it is, for code that asks the widgets around a widget how navigation is bounded before moving focus itself, such as a grid stepping off an item that covers several cells; and whether `ModularUI.Focus.Watch` is on. In `ModularUIFocus.h`. |
| `UModularUICursorSubsystem` | How one local player moves the highlight. `UModularUICursorSubsystem::Get(LocalPlayer)`, `GetNavigationInput`, `IsPointing`, `IsStepping`, `ConsumeFirstPress`, `IsFirstPressPending`, `GetCursorPosition`, `GetCursorRest`, `IsCursorAsPlaced`, `IsCursorHiddenOnHighlight`, `HasInputMethodJustChanged`, `IsOwnInput`, `IsPlayerMovingPointer`, `RefreshHoverUnderCursor`, `MoveHighlightToStillPointer`, which gives the highlight to what's under the still pointer, set directly, so without a sound, as Modular Activatable Widgets have it do once a menu or dialog over them closes, with either Always Show Highlight setting, `IsMovingHighlightToStillPointer`, `IsGameWindowActive`, and the events `OnNavigationInputChanged`, `OnGameWindowActiveChanged` and `OnGamepadDisconnected`, with `OnNavigationInputChangedNative`, `OnGameWindowActiveChangedNative` and `OnGamepadDisconnectedNative` for C++, in `ModularUICursorSubsystem.h`. |
| `EModularNavigationInput`, `FModularNavigationState`, `ModularUI::HasMouseMoved`, `ModularUI::MouseTakeOverDistance` | The navigation input, Pointer, Keys or Gamepad, and how input moves it from one to another, as a plain struct with nothing of Slate or Common UI in it, which the cursor subsystem feeds; and the 2 pixels the mouse moves to take over. In `ModularUINavigationState.h`. |
| `FModularUIDragPresses` | Which mouse presses and releases the Modular UI Cursor Subsystem keeps from Slate during a drag and drop with the mouse, so pressing and letting go of a button other than the drag's own doesn't end the drag as a drop. It has nothing of Slate in it, so it can be tested on its own. In `ModularUIDragPresses.h`. |
| `EModularNavigationEdge`, `ModularUI::MakeEdgeReply` | What the arrow keys, Tab and a gamepad do at a widget's edges, and the navigation reply that does it, for widgets of your own, in `ModularUIFocus.h`. |
| `UModularUIFunctionLibrary` | For Blueprints: pushes, messages and hints by player controller, `IsHighlightShown`, and widget helpers such as `SetSizeBoxSize`. |
| `UModularUINavigationSubsystem` | One per game: puts the Navigation settings in place over the project's own navigation setup while the game runs, and says in the log, once per run, when Render Focus Rule isn't Never. |
| `ModularUIGameplayTags` | The layer and message channel tags. |
| `UModularUIPauseSubsystem` | Pause requests and the paused look. `UModularUIPauseSubsystem::Get(WorldContextObject)`. |

**A widget class of your own.** Unreal shows the groups a class lists in `PrioritizeCategories` first among its settings. A class with a list of its own doesn't take over its parent's, so list the parent's groups again after yours, each written without spaces: `UCLASS(Abstract, PrioritizeCategories = ("MyMenu", "ModularUI|Input"))` for a screen whose own group is My Menu. Each class of Modular UI whose own settings Unreal would put lower has its list in its header.

Automation tests are under **ModularUI** in the Session Frontend.

**After an engine upgrade.** Modular UI reads two Common UI settings by their names, as Common UI keeps them without a getter. A new engine version that renames one still compiles, so check these first:

- `bConsumePointerInput`, a Common User Widget's Consume Pointer Input, read while the game runs. Not found, Modular UI says so in the log, once, and Extra Back Keys pressed on the empty space of a widget with it ticked don't go Back.
- `DesignTimeKey`, a Common Action Widget's Design Time Key, read in the designer only. Not found, an action bar's preview buttons keep the key their own designer has, whatever Designer Preview Entries say.

An action bar's preview also finds a button's text and key widget by the names a Common Bound Action Button gives them, `Text_ActionName` and `InputActionWidget`.

What still shows of a screen that closes is drawn on its layer, which Common UI builds as an overlay with a switcher in it. Should a new engine version build its layers another way, screens on a layer go at once, without their close, and the tests under **ModularUI.Menus** fail.

## 15. Design notes

- **Layers by tag, not by layout.** Widgets ask for a layer by its tag, so the same screen opens on Modular UI's root layout, CommonGame's, or a stack of your own, and a plugin can open dialogs without knowing your game.
- **One highlight, one rule.** A menu has one highlight, its focused widget, which the mouse moves by pointing and the keys and a gamepad by stepping, with the cursor where the player put it or hidden on the highlight, so two things are never lit at once, and Accept, the keys and the description line always agree on what's lit. Modular UI owns the rule, and widgets ask it, as Is Highlight Shown does, rather than each keeping a hover look of its own. Whether the highlight stays while the pointer is over nothing is where console-first and pointer-first games differ, so it's one choice for the whole game, Always Show Highlight, not one per widget.
- **Code-driven transitions next to widget animations.** Transitions know things an animation can't, such as which side of its anchor a menu opened on, and many widgets share them through their base class; animations are better for everything artists tweak by eye. Both play from the same open and close, and a close shows until both have ended.
- **A close is only a picture.** A fade is for the eye, and the player has decided already. So what's under a screen has the input from the press that closes it, and no press waits for a fade or gets lost in it.
- **Right-click is a choice.** Console-style games treat the right mouse button as Back; desktop games open menus with it. Context menus and prompts let each game decide, rather than one guessing for all, and their Project Default follows Extra Back Keys, so a game decides once.
- **Prompts are where the game wants them.** Inline keeps the player's eyes on the menu; an overlay or a dialog stands out for a question that matters. One request shows the same wherever it's asked.
- **A hold is a confirmation, not a second hold system.** Hold to confirm uses Common UI's own Requires Hold and Hold Data for presses of a button, and the Modular UI Hold Subsystem for its key, so every hold in a game follows the same rules: only holding does it, and letting go early does nothing.
- **Messages decouple saying from showing.** Gameplay sends to a channel; the HUD decides whether that's a line in a corner, a strip across the screen or a large title, and can change its mind without touching gameplay.
- **A hint's moment is a set of tags.** A designer says when a hint shows with the gameplay tags a game has anyway, so gameplay never has to know that hints exist. And using a key is what teaches it, so a hint counts as learned once its keys are used, not once it was seen.
- **Descriptions follow what's highlighted; messages come and go.** A menu's description line is state, kept by the menu and following the highlight, so it's right as menus open over one another and close again. A message is an event, with its own time on screen.
- **The description line says what to do; details say what things are.** The line is about the player's next action: what an option does, or what the game is waiting for. Repeating what a details panel already shows only adds noise, so a screen being browsed says nothing.
- **Action bars change only what changed.** Common UI's bar rebuilds every button whenever anything is bound or unbound; a bar that keeps the buttons of actions still shown, and waits a moment for bindings to settle, never blinks as menus open over one another. Two changes are the player's own, so they never wait: a screen opening, whose bar is full in its first frame, and the input device changing, where a key icon and its action go together.
- **The highlight doesn't blink.** Slate moves focus off a widget before anything can give it back, so a highlight read straight from focus goes out for a frame whenever a press lands on something that takes none. A widget that asks its screen whether focus is about to come back, and stays lit meanwhile, shows the player what they'd expect: nothing changed. The screen answers, as it's the one that gives focus back, so the widget and the screen can't disagree.
- **Every key is rebindable, and set once.** Every key a widget binds is an Enhanced Input action. Its keys live in an Input Mapping Context, not on the widget, so a rebind reaches every menu, action bar and key glyph at once, and no key is written down twice, as it would be in a data table row and a mapping. Accept and Back stay Common UI's, as Slate's navigation and Common UI's back handling own them.
- **Action bars follow the player's mode, or the highlighted item, never each cursor move.** An action bar that changes as the cursor moves draws the eye away from what the player is doing. Bindings change as the player's mode does, such as when a menu opens or an item is picked up, or, in a bar that shows what the highlighted item allows, as the highlight moves to another item; never with each move of the cursor in between. An action's name can follow the mode too: Common UI names a binding as it binds it, so a screen binds the action again under another name for a mode, as an inventory screen shows Back as Cancel while an item is held, and goes back to the first name as the mode ends.
- **Pages switch at once and settle in.** The new page is there the moment the player asks for it, focus goes back to it straight away, and a short transition only says which way they went.
- **Real time.** Everything that animates runs from the core ticker or as it's drawn, never on the world's time, so it plays while the game is paused.
