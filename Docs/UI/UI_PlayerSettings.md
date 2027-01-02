# Player settings guide

The one place that says which settings the player gets, what they are called, and how the settings menu works.

**Where this file lives:** `Docs/UI/UI_PlayerSettings.md`, next to `UI_StyleSheet.md`. The style sheet says how things look. This file says what the player can change, and in which words.

**How to use it with Claude:** start a request with "Read `Docs/UI/UI_PlayerSettings.md` and `Docs/UI/UI_StyleSheet.md` first and stay inside them", then fill in the briefing in section 10. When a setting is added or changed, this file is updated in the same piece of work, and a line is added to the change log at the bottom.

A number in brackets, such as [3] or [P3], is a source in section 12. **My pick** marks a choice that no source decides. All sizes are pixels on a 1920 x 1080 screen.

**The short version**

1. Few settings. No two of them do the same job.
2. The name is the thing. The choices say when or how much. Off is always called Off.
3. The HUD follows one pattern: Off, then the moment it shows, then Always. Only Crosshair and Hints have no Always.
4. A change works at once, is saved by itself, and can be taken back.
5. The player sees the result while changing it.
6. One simple sentence explains every setting.
7. The default is the designed look.

---

## 1. Status

| Area | Status |
|---|---|
| Settings that work today | Twelve, and Hold or Toggle for Aim, Run and Crouch. Until there is a menu, console commands change them (section 7). |
| Saving | Works. Every change is saved by itself, one second after the last one. In the editor the file is `Saved/SaveGames/PlayerSettings.sav`, beside the `.uproject`, and what you set in one test is still set in the next. `Hades.ResetSettings` brings every default back. |
| The settings menu | The next job, with a picture first. Started: the Controls screen, `W_KeyBindings` in `Content/_/UI/Screens`, with tabs and the list of keys. Its parts are in `Content/_/UI/Options`. This guide was written without looking inside them. |
| Everything marked New or Later in section 7 | A proposal. You decide which ones the game gets. |

## 2. What the menu has

### Must have

| What | Why | Source |
|---|---|---|
| It opens from the title screen and from the pause screen | Someone who can't read, hear or control the game yet would be stuck in its first scene | [4], [6] |
| One row of pages, no menus inside menus | Requiem's mouse sensitivity is so well hidden that PC Gamer wrote an article about where it is | [P1] |
| It works with only a keyboard, only a mouse, or only a gamepad | Some players can use only one of them | [5], [6] |
| One sentence that explains every setting | Without it, players have to guess or try | [4], [8] |
| A change works at once and is saved without asking | A player who has to confirm can forget it, and loses everything | [14], [20] |
| Every page can be reset | It makes trying things safe | [9], [21] |
| The defaults fit most players | Most people never change them | [16] |
| Readable text, and one clear highlight | The menu is where a player fixes text that is too small | [1], [2], [7] |
| As few settings as possible | Every extra one makes the others harder to find | [18] |
| Off never hides what the player needs to act | Hints already work this way: the interact prompt stays | checked in the code |

### What lifts it to S+

| What | Why | Source |
|---|---|---|
| The player sees the result while changing a setting | Nobody has to go back and forth between the menu and the game | [8] |
| All choices can be seen, not only the current one | Nobody has to step through them to know them | [17] |
| A setting that isn't at its default is marked, and one key resets just that one | The player takes one thing back without losing the rest | [9], my pick |
| A setting that can't be used right now stays in place and says why | Nothing disappears, so nobody has to search for it | [20] |
| Every part of the HUD can be switched on its own, always in the same way | Horizon Forbidden West added it with a patch. In the Resident Evil 2 remake one switch takes the ammo count, the crosshair and the item prompts together | [P2] |
| The first start asks for the few things that matter | They are right before the first scene | [4], [6], [12] |
| The same thing has the same name and the same place everywhere | Players notice when it hasn't | [6], [15], [P3] |
| Every slider shows its number | Players of DayZ asked for one | [P4] |
| No setting has a price: no locked achievements, no teasing names | | my pick |

## 3. The pages

| Page | What is on it |
|---|---|
| Controls | Keys and buttons, sensitivity, invert look, hold or toggle, button icons. Later vibration |
| Display | Brightness, field of view, motion blur, camera shake, blood, screen effects, resolution, window mode, graphics |
| Audio | Volumes |
| Interface | Text, HUD, crosshair. Later language and subtitles |

What players need most comes first [21]. This order is **my pick**. No page is called General, Advanced or Other: such a name fits everything and says nothing [21]. There is no Accessibility page at first: open item 5.

Within a page:

- Rows that belong together stand in a group with a heading, such as Crosshair.
- A setting stands right above the ones that depend on it: Crosshair, then its dot, color and size.
- Rows keep their place. No setting hides or moves another.

**The first start** shows one short page before the title screen: Text Size, Brightness and the volumes. Later also Language, Subtitles and Sound Captions. Under it: "You can change this at any time in Settings. Controls and camera are there, too." Only what the game has by then is on it [4], [6], [12].

## 4. A row

```
 HUD                                                  ┌────────────────────────────┐
 ──────────────────────────────────────────────       │  the real crosshair,       │
 Ammo Counter               ‹  When Used      ›       │  half on dark,             │
 Quick Slots                ‹  When Used      ›       │  half on bright            │
 Hints                      ‹  On             ›       └────────────────────────────┘
 Message Time               ‹  Normal         ›

 CROSSHAIR                                            Center Dot
 ──────────────────────────────────────────────       Shows the dot while you aim,
 Crosshair                  ‹  While Aiming   ›       as soon as your shot is most
 Center Dot                 ‹  While Aiming   ›       accurate.
 Crosshair Color            ‹  ■ White        ›
 Crosshair Size             ●─────────────  100%      Off    While Aiming    Always
```

In this picture the row Center Dot is lit.

| Kind of row | For | How it works |
|---|---|---|
| Choice | On and off, and up to 5 named choices | An arrow on each side, the current choice in between. The panel on the right lists all choices, with the current one bright. Only Language may have more than 5: they all stand in that list |
| Slider | An amount | A bar and its number. One press is one step |
| Color | A color | A choice row with a small square of the color next to its name |
| Key | A key or button | Built: `ModularKeyBindingList`, with its own reset for each key |
| Action | Something that happens once, such as Reset This Page | A row with only a name. The name says what happens |

There is no sixth kind. A setting that fits none of them is a question to ask, not a new control to make.

| Part of a row | Look, from the style sheet |
|---|---|
| Name | `TS_Label`, on the left |
| Current choice or number | `TS_Button`, on the right, always at the same place |
| Lit row | White with black text over its whole width, so the name and its value read as one: `T_UI_RowHighlight`, `TS_Button_Inverse`. Exactly one row is lit |
| Row that can't be used right now | `TS_Button_Disabled`. It keeps its place and can still be lit, and its description says why |
| Setting that isn't at its default | A small square, 6 x 6, `E4E4E4`, to the left of the name. Black on the lit row |
| Group heading | `TS_Caption` in capitals, with a line of `3D3D3D` under it |
| Description | `TS_Description`, on the right, under the preview. Always at the same place |
| Keys at the bottom | The same footer as on the inventory screen |

## 5. Words

| Rule | Yes | No |
|---|---|---|
| The name is the thing itself, in one to three words | Crosshair Color | Color of the Aiming Reticle |
| The name says what On does, never the opposite [17], [P8] | Hints: On | Disable Hints: Off |
| A choice says when or how much | While Aiming | Mode 2 |
| While is for as long as something lasts. When is for a moment | While Aiming, When Used | During Aim |
| A choice that isn't clear without its description gets another name [17] | While Aiming | While Focused, Dynamic |
| Off is always called Off, and on is always called On | Off | None, Never, Disabled, No |
| Left is less, right is more | Off, When Used, Always | Always, Off, When Used |
| Every word of a name or a choice starts with a capital letter. A description is a normal sentence with a period | Center Dot | CENTER DOT, center dot |
| Amounts are percent. Real units keep their sign. How many times as long something takes is a number with an x, and once is Normal | 100%, 80°, 2x | 1.0, Medium-High |
| A description says what the player will see. It starts with a verb: Shows, Hides, Keeps, Makes, Changes | Keeps the quick slots on screen. | Enables or disables persistent quick slot visibility. |
| It is one sentence. A second one says whom it helps, or what still works. It is never an order [21], and it doesn't describe how sick someone feels [14] | Less can help with motion sickness. | Lower it if shaking makes you feel sick. |
| When the choices need explaining, each has its own sentence. The panel shows the one of the current choice | Center Dot, in section 7 | One long text about all three |
| At most 110 characters, in words a 13-year-old knows [8] | | |

### Word list

One word for one thing: in the menu, in hints, in messages and in this file.

| Use | Not |
|---|---|
| Crosshair | reticle, cursor, aim marker |
| Center Dot | dot display, persistent dot |
| Aim | aim down sights, ADS |
| Accurate, for how well a weapon is aimed | focused, closed, tight, steady, converged |
| Ammo Counter | bullet count, magazine display |
| Quick Slots | hotbar, shortcuts, d-pad menu |
| Hints | tutorials, tooltips |
| Message, for all that comes and goes by itself: a hint, a notice, a pickup, an objective | notification, popup, toast, banner |
| Subtitles, for what people say. Sound Captions, for sounds | closed captions |
| Blood | gore, splatter, damage indicator |
| Size | scale |
| Hold, Toggle | press and hold, switch mode |
| Reset | restore, revert, defaults |
| Settings [22] | options, preferences |

**Why While Aiming:** it is clear without its description, and it is the same choice as the one of Crosshair, right above it. The dot comes a moment after the lines, once they have closed. Its description says so, and the preview shows it. It was called While Focused before. Capcom's manuals use that word [19], but no menu we found does, and in other games focus is a skill, such as slow motion (from memory).

In a sentence, it would be: "Stand still while you aim: your shot gets more accurate."

"Closed" stays the word in the style sheet, and "focus" the one in the code. The player reads neither.

## 6. How it behaves

| When the player | What happens |
|---|---|
| changes a setting | It works at once, in the preview and in the game. There is no Apply button |
| changes the resolution or the window mode | The one exception. The game asks "Keep this resolution?" and goes back by itself after 20 seconds [10] |
| leaves the menu | Everything is saved already. There is no question |
| resets one setting | One key on the lit row. The same key again brings the old value back. My pick |
| resets a page | It asks first: "Reset all Interface settings?" with Reset and Cancel. Cancel is lit. It takes a press, never a hold [9] |
| lights a row that can't be used | The description says why and what to do: "Turn on Subtitles to change this." |
| goes down from the last row | The first row is lit, and the other way around [6] |
| reaches the first or last choice in a row | It stops there. My pick |
| holds left or right on a slider | It keeps moving, and gets faster after a moment |
| switches pages and comes back | The same row is lit as before |
| goes back | One step: from the menu to the pause screen, from there to the game |
| uses the mouse | Pointing at a row lights it. The arrows and the bar can be clicked. The wheel scrolls and never changes a value |
| picks up another device | The keys at the bottom change to that device at once |
| opens the menu during the game | The game is paused |

What the preview shows [8]:

| Setting | Preview |
|---|---|
| Crosshair, Center Dot, Crosshair Color, Crosshair Size | The handgun's crosshair, half on dark, half on bright. It opens and closes again and again, so the player sees what each choice does |
| Ammo Counter, Quick Slots | That part of the HUD, coming and going, or staying |
| Hints, Message Time | A hint, coming and going. It stays as long as Message Time says |
| Text Size, Subtitles, Sound Captions, Subtitle Background | A line of text at its real size, half on dark, half on bright |
| Brightness | A test picture of its own. The paused game can't show it: it is gray and dark |
| Field of View | The paused game behind the menu, without its gray look. The panel moves aside while the setting is changed. Not tried yet |
| Camera Shake, Blood, Screen Effects, Motion Blur | None. While the game is paused, nothing shakes or pulses, and the blood and the red light are hidden. Only the blur at the edges stays while health is low, and Screen Effects changes that |

## 7. The settings

**Bold** choices are the default. Descriptions are the final texts for the menu.

**To try a setting today,** type what its row says under Type this into the game's console, such as `Hades.AmmoCounter Always`. The words have no spaces there, and a percent is a number: 1 is 100%. So `Hades.ScreenEffects 50` isn't 50%: it's far too much, and becomes 1, which is 100%. A command alone, such as `Hades.ScreenEffects`, writes into the log what the setting is now. `Hades.ResetSettings` brings every default back.

**One pattern for the HUD:** Off, then the moment it shows, then Always. Every part of the HUD that a player can switch follows it, also those added later. Two have no Always: Crosshair, because it belongs to aiming, and Hints, because a hint is only right at its moment. Always is for players who need longer to read [10].

### Interface

| Setting | Choices | Description in the menu | Type this | Status |
|---|---|---|---|---|
| Text Size | **100%** to 200% in steps of 25% | Makes all text larger, in menus and on the HUD. | `Hades.TextSize 1.5` for 150%, from 1 to 2 | Built |
| Ammo Counter | Off, **When Used**, Always | Off: Hides the ammo counter. Your inventory still shows the rounds. When Used: Shows the ammo counter when you aim, shoot or reload. Always: Keeps the ammo counter on screen while you hold a gun. | `Hades.AmmoCounter`, then `Off`, `WhenUsed` or `Always` | Built |
| Quick Slots | Off, **When Used**, Always | Off: Hides the quick slots. Their keys still work. When Used: Shows the quick slots for a moment when you use one or find a weapon. Always: Keeps the quick slots on screen. | `Hades.QuickSlots`, then `Off`, `WhenUsed` or `Always` | Built |
| Hints | Off, **On** | Shows tips, such as which key heals you. | `Hades.Hints`, then `Off` or `On` | Built |
| Message Time | **Normal**, 2x, 3x, 5x, 10x | Keeps messages on screen longer, so there is more time to read them. | `Hades.MessageTime 3` for 3x, from 1 to 10 | Built |
| Crosshair | Off, **While Aiming** | Shows the crosshair while you aim a weapon. | `Hades.Crosshair`, then `Off` or `WhileAiming` | Built |
| Center Dot | Off, **While Aiming**, Always | Off: Hides the dot. While Aiming: Shows the dot while you aim, as soon as your shot is most accurate. Always: Keeps the dot on screen, even without a gun. It can help with motion sickness. | `Hades.CenterDot`, then `Off`, `WhileAiming` or `Always` | Built |
| Crosshair Color | **White**, Yellow, Green, Cyan, Pink | Changes the color of the crosshair and the center dot. | `Hades.Crosshair.Color`, then `White`, `Yellow`, `Green`, `Cyan` or `Pink` | Built. The colors are in section 8 |
| Crosshair Size | **100%** to 200% in steps of 25% | Makes the crosshair and the center dot larger. | `Hades.Crosshair.Size 1.5` for 150%, from 1 to 2 | Built |
| Language | Every language in its own words: English, Deutsch | Changes the language of the game. | | Later, with the first translation |
| Subtitles | Off, **On** | Shows what people say as text. | | Later, with the first voice |
| Subtitle Background | 0% to 100% in steps of 25%, **75%** | Makes the dark band behind subtitles weaker or stronger. | | Later, with Subtitles |
| Sound Captions | **Off**, On | Shows important sounds as text, such as footsteps behind you. | | Later, with the first sound a player has to hear |

The groups on the page: Text (Text Size, later Language and the three for subtitles and sounds), HUD (Ammo Counter, Quick Slots, Hints, Message Time), Crosshair (the last four that are built). In a survey of disabled players, larger text was wished for most [P6], so it comes first.

The crosshair's color and size are settings because some players can't see a thin or a white one well [2], [14].

**Text Size** makes every text larger from its own size, so a caption stays smaller than a name. Pictures and key icons keep their size, and so does everything that isn't a text. It gets into the menu together with Inspect or after it: with larger text the inventory cuts most item descriptions, and Inspect is where the player reads the whole one.

**Message Time** is for players who read slowly, or who can't look at the message at once. It counts for hints, notices, pickups and objectives. How they come in and go keeps its speed. Guideline 116 asks for at least ten times the normal time [10]. The steps are my pick.

**Hints** at Off hides hints and nothing else: no notice, no pickup, no objective and no world marker.

| Crosshair | Center Dot | The player sees |
|---|---|---|
| While Aiming | Off | Lines while aiming, never a dot |
| While Aiming | While Aiming | Lines while aiming, and the dot once they have closed |
| While Aiming | Always | Lines while aiming, and the dot all the time |
| Off | Off, or While Aiming | Nothing. While Aiming then has another description: "Shows no dot, because Crosshair is off." |
| Off | Always | Only the dot, all the time |

Crosshair Color and Crosshair Size can be used in all five cases, because they change the dot, too.

### The other pages

| Page | Setting | Choices | Description in the menu | Type this | Status |
|---|---|---|---|---|---|
| Controls | Keys and buttons | | | | The list is built: `ModularKeyBindingList` |
| Controls | Mouse Sensitivity | 10% to 200% in steps of 10%, **100%** | Changes how fast the view turns with the mouse. | | New |
| Controls | Gamepad Sensitivity | 10% to 200% in steps of 10%, **100%** | Changes how fast the view turns with the stick. | | New |
| Controls | Aim Sensitivity | 10% to 200% in steps of 10%, **100%** | Changes how fast the view turns while you aim. | | New |
| Controls | Invert Look | **Off**, Up and Down, Left and Right, Both | Turns the view the opposite way from the mouse or the stick. | | New |
| Controls | Aim | **Hold**, Toggle | Hold: Aims while you hold the button. Toggle: Starts aiming with one press and stops with the next. | `Hades.Aim`, then `Hold` or `Toggle` | Built |
| Controls | Run | **Hold**, Toggle | Hold: Runs while you hold the button. Toggle: Starts running with one press and stops with the next. | `Hades.Run`, then `Hold` or `Toggle` | Built |
| Controls | Crouch | Hold, **Toggle** | Hold: Crouches while you hold the button. Toggle: Crouches with one press and stands up with the next. | `Hades.Crouch`, then `Hold` or `Toggle` | Built |
| Controls | Button Icons | **Automatic**, Xbox, PlayStation, Switch | Changes which gamepad's buttons the game shows. | | New. The icons are drawn |
| Controls | Vibration | 0% to 100% in steps of 25%, **100%** | Changes how strongly the gamepad vibrates. | | Later, with the first vibration |
| Display | Brightness | A slider with **100%** in its middle. Its ends are found on a screen | Makes the picture darker or brighter. | | New |
| Display | Field of View | 70° to 100° in steps of 5°, **80°** | Changes how much you see to the sides. The right width can help with motion sickness. | | New |
| Display | Motion Blur | **Off**, On | Blurs the picture while you turn. Off can help with motion sickness. | | New. The project has motion blur on (checked): open item 4 |
| Display | Camera Shake | 0% to 100% in steps of 25%, **100%** | Changes how strongly the camera shakes. Less can help with motion sickness. | `Hades.CameraShake 0.5` for 50%, from 0 to 1 | Built |
| Display | Blood | Off, **On** | Shows blood at the edges when you're hurt, or gray stains when it's off. | `Hades.Blood`, then `Off` or `On` | Built |
| Display | Screen Effects | 0% to 100% in steps of 25%, **100%** | Changes how strong the blood, the red light and the blur are when you're hurt. | `Hades.ScreenEffects 0.5` for 50%, from 0 to 1 | Built |
| Display | Resolution, Window Mode, Graphics | Graphics: Low, Medium, High, Highest | | | New. Every PC game has them (from memory) |
| Audio | Main Volume | 0% to 100% in steps of 5%, **100%** | Changes how loud everything is. | | New |
| Audio | Music Volume | 0% to 100% in steps of 5%, **100%** | Changes how loud the music is. | | New |
| Audio | Sound Volume | 0% to 100% in steps of 5%, **100%** | Changes how loud the sounds are. | | New. Voice Volume comes with the first voice |

- **Aiming ends a run.** A run with a held button goes on by itself once the aim is over. A run that was started with Toggle does not: the player presses again.
- **Crouch starts as Toggle**, as in the Resident Evil 4 remake [P7]: a player sneaks for minutes, but runs for seconds.
- **Three sensitivities, not one:** mouse and stick need their own [5], and every shot in this game is aimed. The word is Sensitivity, because that is what players search for [P1].
- **Volumes are apart** so that a player can turn down the music and still hear the sounds [23].
- **Steps of 25% for effects:** nobody can tell 60 from 70, and Off is four presses away instead of ten. My pick.
- **Blood and Screen Effects do two jobs.** Blood is for players who don't want to look at blood. Screen Effects is for players who find it all too strong. Neither takes away the sign that the player is hurt: gray stains are as strong as the blood, and at 0% a thin trace is left.
- **Not here yet, because there are no enemies yet:** Aim Assist for gamepads, and Difficulty, which is chosen when a game starts and can be changed later [14], [24].

### Left out on purpose

| Setting | Why not |
|---|---|
| Crosshair length, thickness and gap | The gap shows how accurate the gun is. A player who changes it gets a crosshair that lies |
| A red crosshair | Red means that something is bad (style sheet, section 5). A clear red also has only 2.8 to 1 on a bright wall, and about 2 for players who can't see red well (calculated from the measured lines) |
| Crosshair Size below 100% | Parts of it can't be seen on a bright wall. At 75% the shotgun's arcs have 1.7 to 2.3 to 1, and the dot falls below 4.5 in cyan and pink (4.2 and 3.7). At 50% the arcs have 1.0 to 1.4 (measured) |
| Color Blind Mode | Nothing that a player needs is told by color alone (style sheet, section 5) [3]. A filter over the whole screen isn't enough for the Color Alternatives tag either [12] |
| HUD Opacity | The dark band is what makes the ammo counter and the messages readable |
| HUD Size | Text Size already makes the words and numbers on the HUD larger |
| Button Holds, for now | Only Organize and Discard in the inventory ask for a held button (seen in your project). It is cheaper to do without: open item 6. It comes with the first door or lever that must be held, as Off, On |
| An Accessibility page, for now | Open item 5 |

## 8. Numbers

| Thing | Value | Source |
|---|---|---|
| Text height, from the top of an h to the bottom of a p | At least 18 on a PC, 26 on a TV | [1] |
| The font size for that | Oswald 18, Libre Franklin 20. On a TV: Oswald 26, Libre Franklin 29 | measured in the font files |
| Text Size | Up to 200%, with nothing cut off or missing | [1] |
| Contrast | At least 4.5 to 1 for text, the crosshair and every picture a player needs. 3 to 1 for the lines and frames of a menu | [2], [13] |
| Row | 40 high. Everything that can be clicked is at least 24 x 24 | style sheet, [13] |
| Choices in one row | 5 at most, but for Language | [20] |
| Slider | At most 20 steps from end to end | my pick |
| Slider for a camera effect | Goes down to 0 | [12] |
| Subtitles | 32 high by default, up to 46 or more. Two lines of 40 characters at a time. They name who speaks | [12] |
| Flashing | At most three times a second | [11], [13] |

### Crosshair colors

Each color is the color of the lines and of the dot. Only white has a brighter dot, `F8F8F8`. The soft shadow stays black. The numbers are the contrast between a line and the pixel right beside it, at 1080p.

| Color | Hex | On a dark wall | On a bright wall | On pure white |
|---|---|---|---|---|
| White | `E4E4E4` | 15.6 | 7.7 | 5.8 |
| Yellow | `FFE04A` | 15.1 | 7.5 | 5.6 |
| Green | `5CFF70` | 15.1 | 7.5 | 5.6 |
| Cyan | `6EE4FF` | 13.4 | 6.6 | 5.0 |
| Pink | `FFADE6` | 11.7 | 5.8 | 4.3 |

Measured on the finished shader on 2026-12-24 with the WCAG formula. Dark wall `1E1A16`, bright wall `CFC9BC`. The five colors are **my pick**.

**What stays below 4.5 to 1 on the bright wall:** the very ends of the handgun's lines (2.8 for pink to 3.8 for white) and the shotgun's arcs (2.5 to 3.3, and their ends 1.6 to 2.1). At Crosshair Size 200%, or on a 4K screen, the arcs have 5.0 to 6.3, and their ends 2.2 to 3.0. On a middle gray wall (`808080`), only the ends of the arcs stay below it (3.2 to 3.9).

Color-blind players can't tell all five apart: yellow and green look alike to some, and so do cyan and pink. That is no problem. Only one is on screen at a time, and the menu writes its name beside it.

### Accessibility tags to aim for

Store pages show these tags, so players see them before they buy. The requirements are from the Accessible Games Initiative [12].

| Tag | Needs | Where the game stands |
|---|---|---|
| Color Alternatives | Nothing important is told by color alone | It is a rule of the style sheet |
| Camera Comfort | Look speed can be lowered. Shake, bob, blur and sway can be turned off | Missing: the sensitivities and Motion Blur. On the day the arms sway and bob, Camera Shake turns that down, too |
| Playable without Button Holds | A press or a toggle for every held button | Missing: Organize and Discard in the inventory |
| Large & Clear Subtitles | The subtitle row of the table above, and a background up to solid black | Once people speak |
| Large Text | Text 38 high, as a setting | Almost: at 200% the smallest text is 36 high. A last step of 225% would do it |
| Clear Text | Text 26 high by default | No. It would mean larger text on every screen |
| Narrated Menus | Everything in the menus is read aloud | No. Every menu and message would need it |

## 9. Adding a setting

A setting is ready when every answer is yes.

1. Would a real player change it? If you can't name who, it isn't a setting.
2. Is it the only setting that does this job?
3. Do the name, the choices and the description follow section 5, with the words of the word list?
4. Is Off there, if it can be off? Do the choices go from less to more?
5. Is the default the designed look, and the best one for most players?
6. Does it work at once, and does the preview show it?
7. At both ends, such as 100% and 200%, can the player still read and do everything?
8. If another setting switches it off, does its description say so?
9. Is it saved, and does an older save still load?
10. Does it fit one of the five kinds of rows in section 4?
11. Is it in section 7, with its console command, and in the change log?

In code, a setting is one value in `UHadesPlayerSettings` with a getter, a setter and a console command. The setter tells everyone through On Changed, the one event for all settings, and saves by itself. The default stands there and nowhere else.

## 10. Briefing for a request

Copy this into a new chat and fill it in.

```
Read Docs/UI/UI_PlayerSettings.md and Docs/UI/UI_StyleSheet.md first and stay inside them.

What the player should be able to change:
Who needs it, and why:
Page and group it belongs to:
Choices and default (or leave it to you):
Does it already work in the game, or does it need code:
What I want back (names and texts, a picture to approve, or the build steps):
```

## 11. Open items

| No. | To decide | Recommendation |
|---|---|---|
| 1 | Which New settings come first | Those that every player needs: Brightness, the volumes, the three sensitivities, Invert Look, Field of View, Motion Blur, Resolution, Window Mode and Graphics |
| 2 | What the menu looks like | A mockup page first, like the one for the crosshairs. It starts from the tabs and the key list that are there already |
| 3 | The project's folder says Options, this guide says Settings [22] | Settings in everything the player reads. The folder can keep its name |
| 4 | Is Motion Blur off or on at first? Section 9 wants the default to be the designed look and the best one for most players. Here the two pull apart | Off. It makes some players sick [25], and PC Gamer's readers voted it the worst effect in games [P5]. It is your look, so you decide |
| 5 | A page that gathers what helps with seeing, hearing, reading, moving and motion sickness | Not at first. It would show 18 rows a second time, and with at most 12 on a page everything is found quickly. If testers miss it, build one press that sets several rows, such as Motion Sickness, as in the Resident Evil 4 remake [P7] |
| 6 | Discard asks for a held button | Let it ask a question instead: a held button isn't a good way to confirm what can't be undone [9]. `EModularEntryConfirmStyle::Prompt` can do it. Organize can be a normal press |
| 7 | On a bright wall, the ends of the lines and the shotgun's arcs stay below 4.5 to 1 (section 8) | Leave it. A darker shadow looks like an outline, which you turned down, and Crosshair Size helps whoever needs more |

## 12. Sources

"Read" means the page was opened and read between 2026-12-22 and 2026-12-26. "Search result" means only the text shown in a web search was seen.

The Xbox guidelines have moved to docs.xbox.com. The pages below are Microsoft's archive of them, so a number can be newer there.

| No. | Source | What it is used for | |
|---|---|---|---|
| [1] | [Xbox guideline 101, text](https://learn.microsoft.com/en-us/xbox/accessibility/xbox-accessibility-guidelines/101) | Text height, 200% | Read |
| [2] | [Xbox guideline 102, contrast](https://learn.microsoft.com/en-us/xbox/accessibility/xbox-accessibility-guidelines/102) | 4.5 to 1, targeting icons, color choices for players | Read |
| [3] | [Xbox guideline 103, more than color](https://learn.microsoft.com/en-us/xbox/accessibility/xbox-accessibility-guidelines/103) | Nothing is told by color alone | Read |
| [4] | [Xbox guideline 104, subtitles](https://learn.microsoft.com/en-us/xbox/accessibility/xbox-accessibility-guidelines/104) | Subtitles before the first scene, descriptions that don't leave players to guess | Read |
| [5] | [Xbox guideline 107, input](https://learn.microsoft.com/en-us/xbox/accessibility/xbox-accessibility-guidelines/107) | Every device, holds and toggles | Read |
| [6] | [Xbox guideline 112, moving through menus](https://learn.microsoft.com/en-us/xbox/accessibility/xbox-accessibility-guidelines/112) | First start, same places everywhere, from the last row to the first | Read |
| [7] | [Xbox guideline 113, highlight](https://learn.microsoft.com/en-us/xbox/accessibility/xbox-accessibility-guidelines/113) | One clear highlight | Read |
| [8] | [Xbox guideline 114, context](https://learn.microsoft.com/en-us/xbox/accessibility/xbox-accessibility-guidelines/114) | Previews, simple words, the name and its value lit as one | Read |
| [9] | [Xbox guideline 115, mistakes](https://learn.microsoft.com/en-us/xbox/accessibility/xbox-accessibility-guidelines/115) | Reset, undo, no holds to confirm | Read |
| [10] | [Xbox guideline 116, time limits](https://learn.microsoft.com/en-us/xbox/accessibility/xbox-accessibility-guidelines/116) | At least 20 seconds, and messages that stay up to ten times as long | Read |
| [11] | [Xbox guideline 118, flashing](https://learn.microsoft.com/en-us/xbox/accessibility/xbox-accessibility-guidelines/118) | Three flashes a second | Read |
| [12] | [Accessible Games Initiative, tags](https://learn.microsoft.com/en-us/gaming/accessibility/accessibility-feature-tags) | What each tag needs | Read |
| [13] | W3C, WCAG 2.2: [text](https://www.w3.org/WAI/WCAG22/Understanding/contrast-minimum.html), [graphics](https://www.w3.org/WAI/WCAG22/Understanding/non-text-contrast.html), [flashes](https://www.w3.org/WAI/WCAG22/Understanding/three-flashes-or-below-threshold.html), [size of what is clicked](https://www.w3.org/WAI/WCAG22/Understanding/target-size-minimum.html) | 3 to 1, three flashes, 24 x 24 | Read |
| [14] | Game Accessibility Guidelines: [crosshairs](https://gameaccessibilityguidelines.com/provide-a-choice-of-cursor-crosshair-colours-designs/), [saving](https://gameaccessibilityguidelines.com/ensure-that-all-settings-are-saved-remembered/), [words about sickness](https://gameaccessibilityguidelines.com/avoid-vr-simulation-sickness-triggers/), [field of view](https://gameaccessibilityguidelines.com/if-the-game-uses-field-of-view-3d-engine-only-allow-a-means-for-it-to-be-adjusted/), [aim assist](https://gameaccessibilityguidelines.com/include-assist-modes-such-as-auto-aim-and-assisted-steering/), [difficulty](https://gameaccessibilityguidelines.com/allow-difficulty-level-to-be-altered-during-gameplay-either-through-settings-or-adaptive-difficulty/) | Crosshair Color, Crosshair Size, saving everything, Field of View, the words of a description, what comes with the first enemies | Read |
| [15] | [Nielsen Norman Group, ten rules](https://www.nngroup.com/articles/ten-usability-heuristics/) | Same word for the same thing | Read |
| [16] | [Nielsen Norman Group, defaults](https://www.nngroup.com/articles/the-power-of-defaults/) | Defaults | Read |
| [17] | Nielsen Norman Group: [choices](https://www.nngroup.com/articles/checkboxes-vs-radio-buttons/), [names](https://www.nngroup.com/articles/checkboxes-design-guidelines/) | Clear and different choices, a real "off", names without "not" | Read |
| [18] | [Apple, settings](https://developer.apple.com/design/human-interface-guidelines/settings) | As few settings as possible | Read |
| [19] | [Capcom, manual of Resident Evil Requiem](https://manual.capcom.com/requiem/en/ps5/page/2/2/) | The word focus | Search result |
| [20] | [Microsoft, app settings](https://learn.microsoft.com/en-us/windows/apps/design/app-settings/guidelines-for-app-settings) | Changes work at once, a row that can't be used says why, at most 5 choices | Read |
| [21] | [Microsoft, property windows](https://learn.microsoft.com/en-us/windows/win32/uxguide/win-property-win) | Names and order of the pages, a question before a reset, texts that aren't orders | Read |
| [22] | [Android, settings](https://developer.android.com/design/ui/mobile/guides/patterns/settings) | The word Settings | Read |
| [23] | [Xbox guideline 105, sound](https://learn.microsoft.com/en-us/xbox/accessibility/xbox-accessibility-guidelines/105) | Volumes apart from each other | Read |
| [24] | [Xbox guideline 108, difficulty](https://learn.microsoft.com/en-us/xbox/accessibility/xbox-accessibility-guidelines/108) | Several levels of difficulty | Read |
| [25] | [Xbox guideline 117, motion](https://learn.microsoft.com/en-us/xbox/accessibility/xbox-accessibility-guidelines/117) | Shake, blur and field of view | Read |
| [P1] | [PC Gamer on Requiem](https://www.pcgamer.com/games/resident-evil/psa-you-can-adjust-your-mouse-sensitivity-in-resident-evil-requiem-but-the-settings-not-in-an-obvious-place) | A setting that is hard to find, and the word players search for | Search result |
| [P2] | [GameSpot on Horizon Forbidden West](https://www.gamespot.com/articles/horizon-forbidden-west-patch-1-07-is-now-live/1100-6501372/), [GameRevolution on the Resident Evil 2 remake](https://www.gamerevolution.com/guides/485635-resident-evil-2-turn-off-hud-item-prompts), [Destructoid on the Silent Hill 2 remake](https://www.destructoid.com/silent-hill-2-no-ui-mode-should-be-the-standard-way-to-play-the-game/) | HUD parts one by one, playing without a HUD | Search result |
| [P3] | [EA forum on Battlefield 6](https://forums.ea.com/discussions/battlefield-6-beta-technical-issues-en/minor-a-couple-game-menu-option-observations/12448166) | Names that aren't written the same way | Search result |
| [P4] | [Bohemia on DayZ](https://feedback.bistudio.com/T86648) | A slider without a number | Search result |
| [P5] | [PC Gamer's readers on motion blur](https://www.pcgamer.com/hardware/motion-blur-is-the-worst-effect-in-games-confirmed/) | Motion Blur | Search result |
| [P6] | [ESA survey](https://www.theesa.com/annual-esa-study-reveals-video-games-universal-appeal-across-generations/) | What disabled players need most | Search result |
| [P7] | The Resident Evil 4 remake: [keys](https://www.gamepressure.com/resident-evil-4-1/keybinds/z510974), [accessibility](https://caniplaythat.com/2023/03/23/resident-evil-4-remakes-approach-to-accessibility-options/) | Crouch starts as Toggle, presets | Search result |
| [P8] | [Sea of Thieves forum](https://www.seaofthieves.com/community/forums/post/2018343) | Settings that begin with Disable | Search result |

## Change log

| Date | Change |
|---|---|
| 2026-12-23 | First version. |
| 2026-12-23 | Section 1 said the menu wasn't started. Its tabs and its key list are. New open item 5: Options or Settings. |
| 2026-12-23 | Section 8: four of the five crosshair colors stay below 4.5 to 1 on a bright wall. New open item 6. |
| 2026-12-24 | The settings as they were built, and saved: Crosshair without Always, Center Dot with While Aiming in place of While Focused, Crosshair Size from 100%, Off, When Used and Always for Ammo Counter and Quick Slots, Crouch as Toggle at first, a console command for each. Every row was checked again. New texts for 10 of them, one Look Speed became three sensitivities, and rows for what had none: Brightness, the volumes, Invert Look, Resolution, Window Mode and Graphics. Gone for now: Button Holds and the Accessibility page. Section 8: new contrast numbers. Section 11: old items 1, 2 and 6 are solved. Section 12: sources that couldn't be found again were replaced, so the numbers with a P changed. |
| 2026-12-26 | New setting: Message Time, in sections 6 and 7, and the sentence that explains why it is there. Section 5: how to write how many times as long, and the word Message. Section 7: what Hints hides. |
| 2026-12-27 | New setting: Blood, in sections 1, 3, 5, 6 and 7, and the sentence that says why it isn't the same as Screen Effects. New texts for Screen Effects and for Quick Slots at When Used, because both do a little more now. |
| 2026-12-30 | Text Size works, with a console command: sections 1, 7 and 11. New in section 7: what keeps its size, and that it waits for Inspect before it gets into the menu. |
| 2027-01-02 | Round 7 of the UI review. Section 7: what to type for each setting, as the commands take other words and numbers than the menu will, and why Crosshair and Hints have no Always. Section 6: what the pause leaves of the low-health look. |
