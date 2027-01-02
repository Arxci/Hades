# Modular Vitals

Vitals for any actor on the Gameplay Ability System in Unreal Engine 5.7: health, stamina, mana, oxygen, or any you add. Each vital is a value from 0 to a maximum, kept there by rules that run inside the ability system, so no path gets around them. Every change says who caused it. Regeneration, statuses, tags, events, save snapshots and a widget come with it. Rules are set up with data assets in the editor and can be used from Blueprint or C++. The plugin is for singleplayer games and has no replication.

## Contents

1. [Overview](#1-overview)
2. [Installation](#2-installation)
3. [Quick start](#3-quick-start)
4. [The rules](#4-the-rules)
5. [Vital Definition](#5-vital-definition)
6. [Vitals Component](#6-vitals-component)
7. [Writing effects that change a vital](#7-writing-effects-that-change-a-vital)
8. [Adding a kind of vital](#8-adding-a-kind-of-vital)
9. [The widget](#9-the-widget)
10. [Console commands](#10-console-commands)
11. [Save data](#11-save-data)
12. [How-to guides](#12-how-to-guides)
13. [Debugging and testing](#13-debugging-and-testing)
14. [Troubleshooting](#14-troubleshooting)
15. [Design notes](#15-design-notes)
16. [Known limits](#16-known-limits)

---

## 1. Overview

### 1.1 Features

| Area | What you get |
| --- | --- |
| Vitals | Four ready-made attribute sets: health, stamina, mana and oxygen. A new kind, such as hunger, is one small class ([8](#8-adding-a-kind-of-vital)). |
| Limits | The value stays within 0 and the maximum, and the maximum at 1 or more, whatever changes it. |
| Gains and losses | Effects heal and hurt through a gain and a loss attribute, as Lyra's health does. Every change reports its instigator, causer, effect and the amount asked for. |
| Blocked losses | Tags that make a vital take no losses, such as during a cutscene, and a god mode cheat. |
| Staying empty | A vital that stays at 0 once it empties, such as for death, until it's restored. |
| New maximums | Three ways the value follows a new maximum: keep the value, keep the fraction, or add the difference. |
| Regeneration | A rate each second, a delay after the last loss, and tags that pause it. A negative rate drains. |
| Statuses | Named ranges of fill, such as Tired below 30% stamina, each with a tag, a name and a color. |
| Tags | Tags on the owner while a vital is empty, full, or in a status, for abilities and effects to check. |
| Events | Blueprint events for every change, losses, gains, emptying and statuses, and a gameplay event when a vital empties. |
| Save data | A snapshot of every vital to put in a save. |
| Widget | A widget base class that shows one vital: numbers, the status's name and a segmented meter. |
| Debugging | Console commands, data validation, compile checks for widgets, and automation tests. |

### 1.2 Modules

| Module | Type | Contents |
| --- | --- | --- |
| `ModularVitals` | Runtime | The rules, the attribute sets, the Vital Definition, the Vitals Component, the native tags and the console commands. |
| `ModularVitalsUI` | Runtime | The Modular Vital Widget. Needs Modular UI. |

```
ModularVitals
├── ModularVitals.uplugin
├── README.md
└── Source
    ├── ModularVitals
    │   ├── Public
    │   │   ├── ModularVitalDefinition.h    one vital's rules (data asset)
    │   │   ├── ModularVitalRules.h         the rules as plain functions
    │   │   ├── ModularVitalSet.h           the attribute set base class
    │   │   ├── ModularVitalSets.h          health, stamina, mana and oxygen
    │   │   ├── ModularVitalsComponent.h    the component on the actor
    │   │   ├── ModularVitalsTags.h         the native tags
    │   │   └── ModularVitalTypes.h         statuses, changes and snapshots
    │   └── Private
    │       └── Tests                       automation specs
    └── ModularVitalsUI
        └── Public/Widgets
            └── ModularVitalWidget.h        the widget base class
```

### 1.3 Requirements

- Unreal Engine 5.7.
- The plugins **Gameplay Abilities** and **Modular UI**. Modular Vitals turns them on for you. Modular UI is a separate plugin, so copy it into your project's `Plugins` folder too.
- An Ability System Component on each actor with vitals. The component finds it as the engine does: through the Ability System Interface, or else as a component on the actor.

### 1.4 Glossary

| Term | Meaning |
| --- | --- |
| Vital | Something an actor has an amount of, from 0 to a maximum, named by a tag such as `Vital.Health`. |
| Value | How much of the vital the actor has now, such as Health. |
| Maximum | The most it can have, such as Max Health. Always 1 or more. |
| Gain attribute | What effects add to for a gain, such as Healing. The amount moves into the value, then the attribute goes back to 0. |
| Loss attribute | What effects add to for a loss, such as Damage. Taken off the value the same way. |
| Vital set | An attribute set that holds vitals and runs their rules: a subclass of Modular Vital Set. |
| Vital Definition | A data asset with one vital's rules: how it starts, regenerates and empties, its tags and its statuses. |
| Default rules | What a vital follows without a definition: the set's start values, limits, Keep Value, and nothing else. |
| Status | A named range of fill, such as Tired from 0 to 30%. |
| Locked empty | A vital with Stays Empty on that reached 0. It stays 0 until Restore. |
| Change | One report of a vital's value or maximum changing: `FModularVitalChange`. |
| Blocked | Losses change nothing while the owner has one of the vital's Losses Blocked By Tags, or the god cheat. |

---

## 2. Installation

1. Copy the `ModularVitals` folder into your project's `Plugins` folder, so you have `YourProject/Plugins/ModularVitals/ModularVitals.uplugin`. Copy `ModularUI` there too.
2. If your C++ code uses the plugin, add the modules to your module's `.Build.cs`:
   ```csharp
   PublicDependencyModuleNames.AddRange(new string[] { "ModularVitals", "ModularVitalsUI" });
   ```
   `ModularVitalsUI` is only needed if your C++ uses the widget. A module that declares its own vital set ([8](#8-adding-a-kind-of-vital)) also needs `"GameplayAbilities"`, `"GameplayTags"` and `"GameplayTasks"`.
3. Close the editor. Right-click your `.uproject` and choose **Generate Visual Studio project files**.
4. Build the **Development Editor** configuration in your IDE.
5. Start the editor. Under **Edit > Plugins**, check that **Modular Vitals** is enabled.

The tags `Vital.Health`, `Vital.Stamina`, `Vital.Mana`, `Vital.Oxygen` and `ModularVitals.Cheat.God` come with the plugin. Add your own, such as status tags, in **Project Settings > Gameplay Tags**.

---

## 3. Quick start

This gives a character health that empties into death, an effect that hurts, one that heals, and a health bar. Each step only uses what earlier steps created.

**Step 1. Give the character an ability system.** Your character needs an Ability System Component. Skip this step if it has one.

**Step 2. Create the tags.** In **Project Settings > Gameplay Tags**, add `Status.Health.Empty`, `Status.Health.Full` and `GameplayEvent.Death`.

**Step 3. Create the definition.** In the Content Browser, click **Add > Miscellaneous > Data Asset** and pick **Modular Vital Definition**. Name it `DA_Vital_Health` and set:

| Setting | Value |
| --- | --- |
| Vital | `Vital.Health` |
| Max Value | `100` |
| Start Fraction | `1` |
| Stays Empty | on |
| Empty Tag | `Status.Health.Empty` |
| Full Tag | `Status.Health.Full` |
| Emptied Event | `GameplayEvent.Death` |

**Step 4. Add the component.** Open your character Blueprint. Click **Add**, search for **Modular Vitals**, and add it. In its details, add `DA_Vital_Health` to **Vitals**. As the game starts, the component adds a Modular Health Set to the ability system when it has none.

**Step 5. Create the effects.** Create two Gameplay Effects:

| Asset | Duration Policy | Modifier |
| --- | --- | --- |
| `GE_Damage_Small` | Instant | Attribute `ModularHealthSet.Damage`, Modifier Op **Add (Base)**, Magnitude `25` |
| `GE_Heal_Small` | Instant | Attribute `ModularHealthSet.Healing`, Modifier Op **Add (Base)**, Magnitude `25` |

**Step 6. Hear the death.** In the character's Event Graph, select the Vitals Component and click **+** beside **On Vital Emptied**. Connect a **Print String** that prints the event's Change › Vital.

**Step 7. Add a health bar.** Create a Widget Blueprint whose parent class is **Modular Vital Widget**. Add a **Modular Segmented Meter** named `Meter` and a **Text Block** named `ValueText`. In its Class Defaults, set **Vital** to `DA_Vital_Health`. Then put it on the screen: place it in your HUD's designer, or, without a HUD widget, make it in the character's Begin Play with **Create Widget**, and connect that to **Add to Viewport**. How the meter looks, such as its number of segments, their size and colors, and the trail behind a loss, is set on the meter: see [Segmented meters](../ModularUI/README.md#83-segmented-meters) in Modular UI's guide.

**Step 8. Test.** Press Play. Open the console with the backquote key (`` ` ``) and type `ModularVitals.Add Health -30`. The bar drops to 70%. Type `ModularVitals.Set Health 0`: Print String shows `Vital.Health`, and the bar stays empty after `ModularVitals.Add Health 50`. Type `ModularVitals.Restore Health` to fill it again.

---

## 4. The rules

### 4.1 What every vital set guarantees

| # | Rule | What happens |
| --- | --- | --- |
| R1 | Limits | After any change by any path, the value is within 0 and the maximum, and the maximum is 1 or more. Paths include an effect on the gain, loss, value or maximum, a lasting modifier, a direct write, a call and regeneration. |
| R2 | Gain and loss | When an effect adds to a vital's gain or loss attribute, the amount moves into the value, within the limits, and the attribute goes back to 0. A negative amount does nothing. |
| R3 | One report per change | Every actual change of a value or maximum is reported once, and nothing is reported when nothing changed. A change from an effect carries its instigator, causer, context, the effect's tags and the amount asked for before limits. |
| R4 | Losses blocked | While the owner has a tag in the vital's **Losses Blocked By Tags**, or the god cheat tag `ModularVitals.Cheat.God` outside shipping builds, a loss from an effect or from **Apply Loss** changes nothing and reports nothing. **Set Value** and **Empty** still work. |
| R5 | Stays empty | With **Stays Empty** on, once the value reaches 0 it stays 0: gains, regeneration and Set Value do nothing until **Restore**. |
| R6 | When the maximum changes | The value follows the vital's **When Max Changes** ([4.2](#42-when-the-maximum-changes)). One report holds the old and new value and maximum. |
| R7 | Calls without an effect | **Apply Loss** and **Apply Gain** follow R2, R4 and R5, and report the instigator and causer given, with no effect context. |

### 4.2 When the maximum changes

| When Max Changes | A higher maximum | A lower maximum | Example: 50 of 100, then a maximum of 150 |
| --- | --- | --- | --- |
| Keep Value (default) | The value stays | The value comes down only if it is above | 50 of 150 |
| Keep Fraction | The value keeps its part of the maximum | The value keeps its part of the maximum | 75 of 150 |
| Add Difference | The difference is added to the value | The value comes down only if it is above | 100 of 150 |

### 4.3 What happens when an effect hurts

```
An instant effect adds 30 to ModularHealthSet.Damage
├── Pre Gameplay Effect Execute
│   ├── losses blocked? the loss is thrown out: nothing changes and nothing is reported
│   └── otherwise every vital's value and maximum are remembered
├── the engine adds 30 to Damage
├── Post Gameplay Effect Execute
│   ├── 30 is taken off Health, within 0 and Max Health, and Damage goes back to 0
│   ├── Stays Empty locks Health if it reached 0
│   └── one change is reported: Magnitude -30, Source Effect, the instigator, causer, context and effect tags
└── the Vitals Component
    ├── puts the tags in place and works out the status
    ├── fires On Vital Changed and On Vital Lost
    └── fires On Vital Emptied and sends the Emptied Event if Health reached 0
```

---

## 5. Vital Definition

A data asset with one vital's rules. Create it with **Add > Miscellaneous > Data Asset > Modular Vital Definition**, and list it in a Vitals Component's **Vitals**.

| Group | Setting | Default | What it does |
| --- | --- | --- | --- |
| Vital | Vital | none | Which vital these rules are for, such as `Vital.Health`. An attribute set must declare it. |
| Vital | Display Name | empty | The vital's name, such as Health, for widgets of your own to show. The Modular Vital Widget doesn't show it: put the name in its designer as a text. |
| Start | Max Value | `100` | The maximum it starts with. 0 leaves the maximum the attribute set or your own effects give it. |
| Start | Start Fraction | `1` | How full it starts, from 0 to 1. Only used when Max Value is above 0. |
| Start | When Max Changes | Keep Value | What the value does when the maximum changes ([4.2](#42-when-the-maximum-changes)). |
| Regeneration | Regeneration Rate | `0` | How much it gains each second by itself. Negative drains. 0 is off. |
| Regeneration | Regeneration Delay | `0` s | Seconds after the last loss before regeneration resumes. A drain isn't a loss. |
| Regeneration | Regeneration Blocked By Tags | empty | Regeneration pauses while the owner has any of these tags. |
| Limits | Losses Blocked By Tags | empty | Losses change nothing while the owner has any of these tags. Set Value and Empty still work. |
| Limits | Stays Empty | off | Once the value reaches 0 it stays 0 until Restore. |
| Limits | Empty Tag | none | The owner has this tag while the value is 0. |
| Limits | Full Tag | none | The owner has this tag while the value is at the maximum. |
| Limits | Emptied Event | none | A gameplay event sent to the owner each time the vital empties ([6.8](#68-emptied-event)). |
| Statuses | Statuses | empty | Named ranges of fill ([5.1](#51-statuses)). |

"The owner" is the owner's ability system: tags are loose tags on it.

### 5.1 Statuses

| Field | Default | What it does |
| --- | --- | --- |
| Tag | none | Names the status, such as `Status.Stamina.Tired`. The owner has it while the status shows. |
| Min Fraction | `0` | Shows while the value is at least this part of the maximum, from 0 to 1. |
| Display Name | empty | What widgets show, such as Tired. |
| Color | white | The color widgets show it in. |

The status that shows is the one with the highest Min Fraction the fill meets. When none is met, none shows. The order of the list doesn't matter, except that of two statuses with the same Min Fraction only the first can show.

| Fill | Statuses: Rested from 0.7, Winded from 0.3, Exhausted from 0 | Shows |
| --- | --- | --- |
| 100% | all three are met | Rested |
| 50% | Winded and Exhausted are met | Winded |
| 0% | Exhausted is met | Exhausted |

### 5.2 How the settings work together

| Settings | Together |
| --- | --- |
| Stays Empty, Restore | A vital that empties stays empty, such as a dead character, until something calls Restore, such as a revive. |
| Empty Tag, an ability's Activation Blocked Tags | An ability can't start while the vital is empty, such as a sprint at 0 stamina. |
| Full Tag, an item's tag requirements | A healing item can refuse to be used at full health ([12.5](#125-refusing-a-healing-item-at-full-health)). |
| A status's Tag, Regeneration Blocked By Tags | Regeneration runs only in some statuses ([12.2](#122-regeneration-only-while-a-status-shows)). |
| Regeneration Delay, losses | Each loss restarts the delay, such as health that comes back a few seconds after the last hit. |
| Max Value, Start Fraction | The vital starts at Max Value times Start Fraction. Starting at 0 doesn't lock it, even with Stays Empty. |

### 5.3 Data validation

Right-click a folder › **Validate Assets**, or save the definition.

| Check | Level |
| --- | --- |
| Vital is empty | Error |
| No attribute set declares the vital ([8](#8-adding-a-kind-of-vital)) | Warning |
| A status has no Tag | Warning |
| Two statuses have the same Min Fraction: the later one never shows | Warning |
| Regeneration Delay is set while Regeneration Rate is 0 | Warning |

---

## 6. Vitals Component

### 6.1 Setting it up

Add a **Modular Vitals** component to the actor and list a definition for each vital in **Vitals**. A vital whose set is already on the ability system works without a definition, with the default rules.

The component starts on Begin Play with the owner's ability system. When the ability system lives on another actor, such as a player state, or is ready later, call **Initialize With Ability System** once it is ready. Without an ability system, Begin Play logs a warning that names the owner.

```
Initialize With Ability System
├── finds the vital sets already on the ability system
├── adds a set for each listed vital that has none: the most derived loaded class that declares it
├── gives each vital its definition, or the default rules
├── sets Max Value and Start Fraction once, for each definition with a Max Value above 0
└── puts the tags in place and works out each status
```

**Uninitialize From Ability System** removes every tag the component added, stops listening, and gives the sets back the default rules. Sets it added stay on the ability system. End Play calls it.

### 6.2 Queries

Each takes the vital's tag, such as `Vital.Health`.

| Function | Returns |
| --- | --- |
| Find Vitals Component (Actor) | The actor's Vitals Component, or none. |
| Has Vital | Whether the actor has the vital: a set on its ability system declares it. False until the component has started. |
| Get Value | The value now. 0 for a vital the actor doesn't have. |
| Get Max Value | The maximum now. 0 for a vital the actor doesn't have. |
| Get Fraction | The value as a part of the maximum, from 0 to 1. 0 when the maximum is 0. |
| Is Empty | Whether the value is 0. |
| Is Full | Whether the value is at the maximum. |
| Get Status | The tag of the status that shows. Empty when none does. |
| Get Definition | The vital's definition in Vitals. Empty for the default rules. |
| Get Vital Tags | Every vital the actor has. |

### 6.3 Calls

Each returns whether the value changed. Instigator and Causer may be left empty.

| Function | What it does | Reports |
| --- | --- | --- |
| Apply Loss (Vital, Amount, Instigator, Causer) | Takes Amount, a positive number, as an effect's loss would. Nothing while losses are blocked. | On Vital Changed, On Vital Lost, and On Vital Emptied when it reaches 0 |
| Apply Gain (Vital, Amount, Instigator, Causer) | Adds Amount, a positive number, as an effect's gain would. Nothing while locked empty. | On Vital Changed, On Vital Gained |
| Set Value (Vital, New Value) | Sets the value, even while losses are blocked. Nothing while locked empty. | On Vital Changed, and On Vital Emptied when it reaches 0 |
| Restore (Vital) | Clears the Stays Empty lock and fills the vital, such as to revive. | On Vital Changed |
| Empty (Vital, Instigator, Causer) | Takes the value to 0, even while losses are blocked, such as for a fall out of the world. Reported as a loss of all of it. | On Vital Changed, On Vital Lost, On Vital Emptied |
| Get Snapshot, Apply Snapshot | Save data ([11](#11-save-data)). | On Vital Changed only |

### 6.4 Events

| Event | Fires |
| --- | --- |
| On Vital Changed (Component, Change) | For any change of a value or maximum, regeneration, start values and Apply Snapshot included. |
| On Vital Lost (Component, Change) | For a loss from an effect, Apply Loss or Empty. Never for regeneration, Set Value or a new maximum. |
| On Vital Gained (Component, Change) | For a gain from an effect or Apply Gain. Never for regeneration, Set Value or Restore. |
| On Vital Emptied (Component, Change) | Once each time the value reaches 0 from above, whatever took it there, a drain included. Not for start values or Apply Snapshot. |
| On Vital Status Changed (Component, Vital, Old Status, New Status) | When another status shows. Old Status or New Status is empty where no status shows. |

For one change, in this order: the tags are put in place, On Vital Status Changed, On Vital Changed, On Vital Lost or On Vital Gained, On Vital Emptied, then the Emptied Event. Tags and the status are up to date in every event.

### 6.5 The change

`FModularVitalChange`, which every event but On Vital Status Changed carries:

| Field | What it holds |
| --- | --- |
| Vital | Which vital changed, such as `Vital.Health`. |
| Old Value, New Value | The value before and after. |
| Old Max Value, New Max Value | The maximum before and after. |
| Magnitude | The amount asked for before limits: negative for a loss, positive for a gain, 0 for anything else. A hit of 30 that took the last 10 is -30. |
| Source | Effect, Call, Regeneration or Other. |
| Instigator | Who caused it, such as an attacker. From an effect, the context's original instigator. |
| Causer | What caused it, such as a projectile or a trap. From an effect, the context's effect causer. |
| Effect Context | The effect's context, for a change from an effect. |
| Effect Tags | The effect's own tags, its Asset Tags, such as to tell fire damage from a fall. |

| What changed the vital | Source | Magnitude |
| --- | --- | --- |
| An instant or periodic effect on the gain | Effect | The amount, positive |
| An instant or periodic effect on the loss | Effect | The amount, negative |
| An instant or periodic effect on the maximum or the value | Effect | 0 |
| Apply Gain, Apply Loss | Call | Amount, positive or negative |
| Empty | Call | The value it had, negative |
| Set Value, Restore, start values, Apply Snapshot | Call | 0 |
| Regeneration, a drain included | Regeneration | 0 |
| A lasting effect on the maximum, or code that writes an attribute | Other | 0 |

When one effect changes several vitals, such as a maximum and the value it takes with it, each vital is reported once.

### 6.6 Regeneration

Each vital with a Regeneration Rate moves by that much each second, in game time, so it pauses with the game. The component ticks only while at least one listed vital has a rate other than 0.

| Regeneration skips a vital | Until |
| --- | --- |
| while it is locked empty | Restore |
| for Regeneration Delay seconds after its last loss | the delay passes. A loss is one from an effect, Apply Loss or Empty |
| while the owner has a tag in Regeneration Blocked By Tags | the tag goes |
| when it is already full, or empty for a drain | it moves away from that end |

Regeneration reports through On Vital Changed only. A drain isn't a loss: it doesn't restart the delay and doesn't fire On Vital Lost. A drain that reaches 0 fires On Vital Emptied.

### 6.7 Tags

The component keeps these loose tags on the owner's ability system:

| Tag | While |
| --- | --- |
| Empty Tag | the value is 0 |
| Full Tag | the value is at the maximum |
| The status's Tag | the status shows |

Tags are added and removed by count, so a tag two vitals share stays while either still wants it. Uninitialize removes every tag the component added.

### 6.8 Emptied Event

Each time a vital empties, the component sends its definition's **Emptied Event** to the owner, as a gameplay event. An ability with that tag as its trigger starts ([12.4](#124-starting-a-death-ability-from-emptied-event)).

| Payload field | Holds |
| --- | --- |
| Event Tag | The Emptied Event. |
| Instigator | The change's instigator. |
| Target | The owner. |
| Event Magnitude | The amount of the loss that emptied it, positive. 0 for a drain or Set Value. |
| Context Handle | The effect's context, for a change from an effect. |

---

## 7. Writing effects that change a vital

Effects change a vital through its gain and loss attributes. The value attributes are hidden from the effect's attribute picker, so an effect can't get around the rules.

| Vital | Set | Value | Maximum | Gain | Loss |
| --- | --- | --- | --- | --- | --- |
| `Vital.Health` | Modular Health Set | `Health` | `MaxHealth` | `Healing` | `Damage` |
| `Vital.Stamina` | Modular Stamina Set | `Stamina` | `MaxStamina` | `StaminaGain` | `StaminaLoss` |
| `Vital.Mana` | Modular Mana Set | `Mana` | `MaxMana` | `ManaGain` | `ManaLoss` |
| `Vital.Oxygen` | Modular Oxygen Set | `Oxygen` | `MaxOxygen` | `OxygenGain` | `OxygenLoss` |

The picker shows them with the set's name, such as `ModularHealthSet.Healing`.

| Effect | Gain and loss |
| --- | --- |
| Instant | Apply once. |
| Has Duration or Infinite, with a Period | Apply on each period. |
| Has Duration or Infinite, without a Period | Do nothing: a lasting modifier never executes, and the set ignores it. Use lasting modifiers on the maximum. |

### 7.1 An instant heal

`GE_Heal_Small`: Duration Policy **Instant**. One modifier: Attribute `ModularHealthSet.Healing`, Modifier Op **Add (Base)**, Magnitude `25`.

Apply it to the actor, such as from an item's use or a pickup. Health gains 25, up to Max Health.

### 7.2 Damage

`GE_Damage_Fire`: Duration Policy **Instant**. One modifier: Attribute `ModularHealthSet.Damage`, Modifier Op **Add (Base)**, Magnitude `30`. Give it the Asset Tag `Damage.Type.Fire` to tell fire from other damage in the change's Effect Tags.

Apply it from the attacker's ability system, such as with **Apply Gameplay Effect To Target**, so its context names the attacker. The change's Instigator is the context's original instigator, and its Causer the context's effect causer.

### 7.3 A loss over time

`GE_Poison`: Duration Policy **Has Duration**, Duration `10` seconds, Period `1` second. One modifier: Attribute `ModularHealthSet.Damage`, Modifier Op **Add (Base)**, Magnitude `3`.

Each period is one loss of 3, reported on its own. Each restarts health's Regeneration Delay.

### 7.4 An ability cost in stamina

`GE_Cost_Swing`: Duration Policy **Instant**. One modifier: Attribute `ModularStaminaSet.StaminaLoss`, Modifier Op **Add (Base)**, Magnitude `20`. Set it as the ability's **Cost Gameplay Effect Class**.

The engine's cost check only refuses a cost that would take an attribute below 0, and a loss attribute never goes below 0. So the ability starts with any stamina left, and the cost takes what is there. To refuse it at 0, put the stamina definition's Empty Tag, such as `Status.Stamina.Empty`, in the ability's **Activation Blocked Tags**. To refuse it below the cost, add a status that starts at the cost, such as Winded below 20%, and block on its tag instead.

### 7.5 A higher maximum

`GE_Upgrade_Health`: Duration Policy **Infinite**. One modifier: Attribute `ModularHealthSet.MaxHealth`, Modifier Op **Add (Base)**, Magnitude `25`. The value follows as When Max Changes says ([4.2](#42-when-the-maximum-changes)). Removing the effect lowers the maximum again.

---

## 8. Adding a kind of vital

A new kind of vital is a subclass of **Modular Vital Set** with four attributes and a tag. This is hunger, from 0, starving, to Max Hunger, fed. Replace `MYGAME_API` with your module's API macro.

`MyHungerSet.h`:

```cpp
#pragma once

#include "CoreMinimal.h"

#include "ModularVitalSet.h"

#include "MyHungerSet.generated.h"

/** Hunger, from 0, starving, to Max Hunger, fed. Effects add to Food or Starvation. */
UCLASS()
class MYGAME_API UMyHungerSet : public UModularVitalSet
{
	GENERATED_BODY()

public:
	UMyHungerSet();

	MODULAR_VITAL_ATTRIBUTE(UMyHungerSet, Hunger);
	MODULAR_VITAL_ATTRIBUTE(UMyHungerSet, MaxHunger);
	MODULAR_VITAL_ATTRIBUTE(UMyHungerSet, Food);
	MODULAR_VITAL_ATTRIBUTE(UMyHungerSet, Starvation);

	virtual void GetVitals(TArray<FModularVitalAttributes>& OutVitals) const override;

private:
	UPROPERTY(BlueprintReadOnly, Category = "Hunger", meta = (HideFromModifiers, AllowPrivateAccess = "true"))
	FGameplayAttributeData Hunger;

	UPROPERTY(BlueprintReadOnly, Category = "Hunger", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData MaxHunger;

	UPROPERTY(BlueprintReadOnly, Category = "Hunger", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData Food;

	UPROPERTY(BlueprintReadOnly, Category = "Hunger", meta = (AllowPrivateAccess = "true"))
	FGameplayAttributeData Starvation;
};
```

`MyHungerSet.cpp`:

```cpp
#include "MyHungerSet.h"

#include "NativeGameplayTags.h"

UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_Vital_Hunger, "Vital.Hunger");

UMyHungerSet::UMyHungerSet()
{
	InitHunger(100.0f);
	InitMaxHunger(100.0f);
	InitFood(0.0f);
	InitStarvation(0.0f);
}

void UMyHungerSet::GetVitals(TArray<FModularVitalAttributes>& OutVitals) const
{
	Super::GetVitals(OutVitals);
	OutVitals.Add({ FGameplayTag(TAG_Vital_Hunger), GetHungerAttribute(), GetMaxHungerAttribute(), GetFoodAttribute(), GetStarvationAttribute() });
}
```

Then:

1. Add `"ModularVitals"`, `"GameplayAbilities"`, `"GameplayTags"` and `"GameplayTasks"` to your module's `.Build.cs` ([2](#2-installation)), and build.
2. Create a Vital Definition with Vital `Vital.Hunger`. The tag exists once the code is built.
3. List it in a Vitals Component's Vitals. The component adds a `UMyHungerSet` to the ability system when it has none.
4. Write effects on `MyHungerSet.Food` and `MyHungerSet.Starvation` ([7](#7-writing-effects-that-change-a-vital)). For hunger that drops by itself, give the definition a negative Regeneration Rate.

| Part | Why |
| --- | --- |
| `UPROPERTY` written out for each attribute | The header tool doesn't expand macros, so a macro can't declare them. |
| No `UPROPERTY` other than attributes | The editor offers every property of an attribute set as an attribute. Keep other members plain C++. |
| `HideFromModifiers` on the value | Effects pick the gain or loss, so they can't get around the rules. |
| `MODULAR_VITAL_ATTRIBUTE` | Declares Get, Set, Init and the attribute getter, such as `GetHungerAttribute`. |
| `GetVitals` | Lists the vital: its tag, value, maximum, gain and loss. A vital needs a tag, a value and a maximum; an entry without all three is skipped, with an error in the log. Gain and loss are optional: `FGameplayAttribute()` for a vital no effect adds to. It's called on the class default object too, so it must not depend on an owner. |
| `Super::GetVitals` | Keeps the vitals of a parent set, when you subclass one. |

One set can hold several vitals: add an entry for each. Each vital should be declared by one set on an actor. When two are, the component uses the first and logs a warning.

---

## 9. The widget

**Modular Vital Widget**, in `ModularVitalsUI`, shows one vital of the owning player's pawn. Create a Widget Blueprint with it as the parent class. Every part is optional.

| Setting | Default | What it does |
| --- | --- | --- |
| Vital | none | Which vital to show: its definition, such as `DA_Vital_Health`. A copy placed in another widget can pick another one. |
| Preview Fraction | `1` | The fill the designer shows Vital's statuses for, from 0 to 1. Editor only. |
| Value Format | `{Percent}%` | What ValueText says. `{Value}` and `{Max}` are the numbers, rounded up, and `{Percent}` the value out of 100, rounded up, so a sliver never reads as none. |
| Tint Meter | on | Tints the Meter's lit segments with the status's Color. |

| Named widget | Type | Shows |
| --- | --- | --- |
| `ValueText` | Text Block | The numbers, as Value Format says. Empty while the pawn doesn't have the vital. |
| `StatusText` | Text Block | The status's Display Name, in its Color. |
| `Meter` | Modular Segmented Meter | The value out of the maximum. Its segments, colors and trail are [set on the meter](../ModularUI/README.md#83-segmented-meters). A change animates, with a trail behind what was lost. It is set at once when the widget first shows or the pawn changes. |

| Event | Fires |
| --- | --- |
| On Value Changed (New Value, New Max Value, Old Value) | When the value or maximum changes, and as the widget first shows, with Old Value the same as New Value. |
| On Status Changed (New Status, Status) | When another status shows, and as the widget first shows. New Status is empty, and Status has its defaults, when none shows. |

Getters: **Get Vitals Component**, **Get Value**, **Get Max Value**, **Get Fraction** and **Get Status**.

How it works:

- It finds the pawn's Vitals Component and follows the player from pawn to pawn.
- As the game runs, statuses come from the definition the pawn's component lists for the vital. In the designer, they come from Vital's own.
- When the component starts after the widget, the widget shows the vital as soon as it starts.

C++ children override `NativeOnValueChanged` and `NativeOnStatusChanged`, which run at the same moments. Call `Super` to keep the Blueprint events.

| Compile check | Level |
| --- | --- |
| Vital is empty | Warning |
| No `ValueText`, `StatusText` or `Meter`, and neither event is used: the widget shows nothing | Warning, or a note for a Blueprint made from your own C++ child class |

---

## 10. Console commands

Outside shipping builds, these act on the first local player's pawn. `<Vital>` is the vital's tag or its last part, in any case: `Health`, `health` or `Vital.Health`. Each logs what it did to `LogVitals`, or a warning that says what was missing.

| Command | What it does | Example |
| --- | --- | --- |
| `ModularVitals.List` | Logs each vital: value, maximum, status, lock and whether it has a definition. Then whether god mode is on. | `ModularVitals.List` |
| `ModularVitals.Set <Vital> <Value>` | Sets the value through Set Value, even while losses are blocked. | `ModularVitals.Set Health 50` |
| `ModularVitals.Add <Vital> <Amount>` | A gain through Apply Gain, or a loss through Apply Loss for a negative amount, so blocks and the lock apply. | `ModularVitals.Add Health -30` |
| `ModularVitals.Restore <Vital>` | Clears the Stays Empty lock and fills the vital. | `ModularVitals.Restore Health` |
| `ModularVitals.God [0\|1]` | 1 adds the god cheat tag, 0 removes it, and nothing flips it. It never stacks. While on, no vital takes a loss. | `ModularVitals.God` |

---

## 11. Save data

**Get Snapshot** returns a `FModularVitalsSnapshot`: for each vital, its tag, value, maximum and whether it is locked empty. Every field is a `SaveGame` property.

The value and maximum are base values, without what lasting effects add. Those effects are applied again after loading, and would otherwise count twice.

To save, in Blueprint:

1. Add a variable of type **Modular Vitals Snapshot** to your Save Game class.
2. Call **Get Snapshot** on the Vitals Component and store it in that variable.
3. Call **Save Game to Slot**.

To load:

1. Wait until the component has started, such as after Begin Play.
2. Apply the lasting effects again, such as upgrades that raise a maximum.
3. Call **Load Game from Slot**, then **Apply Snapshot** with the stored snapshot.

Apply Snapshot sets each vital's maximum, then its value and lock. It reports through On Vital Changed only, never as a loss, a gain or emptying. Then it puts the tags in place and works out each status again. A vital in the snapshot the actor doesn't have is skipped with a warning.

| Not in the snapshot | After loading |
| --- | --- |
| Statuses and tags | Worked out again from the values. |
| Regeneration Delay | Isn't kept: after loading into a new level, regeneration runs at once. |
| Active effects | Your save system applies them again. |

---

## 12. How-to guides

### 12.1 A sprint that drains stamina and regenerates after a delay

1. Add the tags `State.Sprinting` and `Status.Stamina.Empty`.
2. Create `DA_Vital_Stamina`: Vital `Vital.Stamina`, Max Value `100`, Regeneration Rate `20`, Regeneration Delay `1.5`, Regeneration Blocked By Tags `State.Sprinting`, Empty Tag `Status.Stamina.Empty`. List it in the Vitals Component.
3. Create `GE_Sprint_Drain`: Duration Policy **Infinite**, Period `0.1`. One modifier: `ModularStaminaSet.StaminaLoss`, **Add (Base)**, `1.5`. That's 15 each second.
4. In the sprint ability: Activation Owned Tags `State.Sprinting`, Activation Blocked Tags `Status.Stamina.Empty`. On activation, apply `GE_Sprint_Drain` to the owner and keep its handle. Wait for `Status.Stamina.Empty` to be added, then end the ability. On end, remove the effect by its handle.

While sprinting, stamina drains and doesn't regenerate. Each drain is a loss, so regeneration waits 1.5 seconds after the sprint stops, then refills 20 each second.

### 12.2 Regeneration only while a status shows

Health that regenerates up to 60%, and not at all while critical:

| Status | Tag | Min Fraction |
| --- | --- | --- |
| Fine | `Status.Health.Fine` | `0.6` |
| Hurt | `Status.Health.Hurt` | `0.3` |
| Critical | `Status.Health.Critical` | `0` |

Set Regeneration Rate `2` and Regeneration Blocked By Tags `Status.Health.Fine` and `Status.Health.Critical`. Health regenerates only while Hurt shows. It stops at 60%, as Fine then shows.

### 12.3 Invulnerability during a cutscene

1. Add the tag `State.Invulnerable`, and put it in `DA_Vital_Health`'s **Losses Blocked By Tags**.
2. When the cutscene starts, give the player's pawn the tag: call **Add Loose Gameplay Tags** with it, or apply an Infinite effect that grants it.
3. When the cutscene ends, call **Remove Loose Gameplay Tags**, or remove the effect.

Losses from effects and Apply Loss change nothing meanwhile. A scripted death still works through Empty or Set Value.

### 12.4 Starting a death ability from Emptied Event

1. In `DA_Vital_Health`, turn **Stays Empty** on and set **Emptied Event** to `GameplayEvent.Death`.
2. Create a Gameplay Ability `GA_Death`. Under **Triggers**, add an entry to **Ability Triggers**: Trigger Tag `GameplayEvent.Death`, Trigger Source **Gameplay Event**.
3. Grant `GA_Death` to the character's ability system.

When health empties, `GA_Death` starts. Its event data holds the instigator, the character as target, the amount of the last hit as Event Magnitude, and the effect's context. Health stays at 0 until **Restore**, such as from a revive or a restart.

### 12.5 Refusing a healing item at full health

1. In `DA_Vital_Health`, set **Full Tag** to `Status.Health.Full`.
2. Put `Status.Health.Full` in the healing item's own tag requirements, as tags its user must not have. Where the item's use is an ability, that's the ability's **Activation Blocked Tags**.

At full health the item can't be used. Once health drops, the tag goes and the item works.

---

## 13. Debugging and testing

| Tool | How |
| --- | --- |
| Console commands | `ModularVitals.List` shows every vital of your pawn ([10](#10-console-commands)). |
| Automation tests | **Tools › Session Frontend › Automation**, filter `ModularVitals`, tick and run. Command line: `UnrealEditor-Cmd.exe YourProject.uproject -ExecCmds="Automation RunTests ModularVitals; Quit" -unattended -nullrhi`. |
| Data validation | Right-click a folder › **Validate Assets** ([5.3](#53-data-validation)). |
| Log | Category `LogVitals`. The component's messages start with `[Vitals]`, a console command's with its name. |

The tests, under `ModularVitals.Rules`, check the rules' plain functions and the sets without a world:

| Group | Checks |
| --- | --- |
| Limits (R1) | The maximum stays 1 or more. The value stays within 0 and the maximum. |
| Gain and loss (R2) | Gains and losses move the value, within the limits. |
| Stays empty (R5) | A locked vital stays 0 for writes, gains and regeneration. |
| When the maximum changes (R6) | Each of the three ways, up and down. |
| Regeneration | The delay, when a step happens, and the step itself. |
| Statuses | The highest Min Fraction met shows, none when none is met, the first of equals, and the fill. |
| Console arguments | Matching a vital's name, and which arguments are numbers. |
| Numbers a widget shows | Rounding up. |
| Vital sets | Each set declares its vital with the right attributes, and the class for a vital is found. |

---

## 14. Troubleshooting

| Symptom | Cause | Fix |
| --- | --- | --- |
| The log says an actor "has a Vitals Component but no ability system" | The actor has no Ability System Component, or it lives on another actor | Add one, or call Initialize With Ability System once it is ready ([6.1](#61-setting-it-up)) |
| The log says "No attribute set declares" a vital | No loaded class declares that tag | Write a set for it ([8](#8-adding-a-kind-of-vital)) |
| The log says a set's Get Vitals "lists vitals it can't hold" | An entry has no tag, value or maximum | Give each entry all three ([8](#8-adding-a-kind-of-vital)) |
| Has Vital is false | The component hasn't started yet, or no set on the ability system declares the vital | Ask after Begin Play. List the vital's definition in Vitals |
| A heal does nothing | The vital is locked empty, the effect's modifier is on another attribute, or the vital is full | `ModularVitals.List` shows the lock and the value. Restore it, or point the modifier at the gain attribute |
| Damage does nothing | Losses are blocked: god mode, or a tag in Losses Blocked By Tags | `ModularVitals.List` shows god mode. `ModularVitals.God 0`, or remove the tag |
| An effect on Damage or Healing with a duration does nothing | It has no Period, so it never executes | Make it Instant, or give it a Period ([7](#7-writing-effects-that-change-a-vital)) |
| Regeneration doesn't start | Rate 0, the delay after a loss, a blocking tag, the lock, or the vital is already full | Check each with `ModularVitals.List` and the definition |
| An ability starts with too little stamina | The engine's cost check doesn't see a loss attribute | Block it with the Empty Tag or a status tag ([7.4](#74-an-ability-cost-in-stamina)) |
| On Vital Lost doesn't fire for Set Value | Set Value isn't a loss | Use Apply Loss for a loss |
| The widget shows nothing | Vital is unset, the designer has none of the named widgets, the pawn has no Vitals Component, or the component doesn't list the vital | The compile checks name the first two, and the log the last. Add the component to the pawn, or the vital's definition to its Vitals |
| The widget shows no status | The pawn's component lists no definition for the vital, or that definition has no statuses | List the definition in the component's Vitals |
| A status never shows | Another status has the same Min Fraction and comes first | Data validation warns. Give each its own Min Fraction |
| A value is lower than saved after loading | Apply Snapshot ran before the lasting effects that raise the maximum, so the value didn't fit | Apply the lasting effects again first, then Apply Snapshot ([11](#11-save-data)) |

---

## 15. Design notes

**The rules live in the attribute set.** Effects, lasting modifiers, calls and regeneration all change attributes through the ability system. The set's clamps run on every path, so no path gets around the limits or the lock.

**Gain and loss attributes, not the value.** Effects add to a gain or loss attribute, as Lyra's health adds to Healing and Damage. The set sees each amount before limits, knows who caused it, and can refuse it. The value is hidden from the effect's attribute picker.

**One report per change.** The set remembers every vital before an effect executes and reports once after it, with the effect's data. Changes made inside that execution, such as a value following its maximum, are part of the same report.

**Blocked losses say nothing.** A blocked loss changes nothing, so it reports nothing, as Lyra's damage immunity does. A widget doesn't flash for a hit that did nothing.

**Definitions are data, sets are code.** A vital's attributes need C++, as every attribute does. Its rules don't, so they live in a data asset that designers change without a build.

**Tags by count.** Two vitals can share a tag, such as `Status.Exhausted` for both stamina and oxygen. Each adds and removes one count, so the tag stays while either wants it.

**Game time.** Regeneration and its delay use game time, so they stop while the game is paused.

**Starting empty doesn't lock.** A vital that starts at 0, such as a charge that fills up, isn't locked by Stays Empty. It locks once it reaches 0 from above.

**Base values in a save.** Lasting effects belong to the save system that applies them again. Saving base values keeps them from counting twice.

**The cheat tag has its own root.** `ModularVitals.Cheat.God` isn't under `Vital`, so it never shows where only vitals are offered. Its check and its command exist only outside shipping builds.

---

## 16. Known limits

| Limit | What to do instead |
| --- | --- |
| No shields or absorption: a loss goes straight to the value | Give shields their own vital and spend it first in your damage code |
| No resistances by kind of damage | Scale the effect's magnitude before applying it, such as with a Modifier Magnitude Calculation, and tag the effect by kind |
| No protection from one-hit kills | Lower the damage in your own effect calculation before it is applied |
| No replication: one player, one machine | Use it in singleplayer games |
| Saving is a snapshot only: values, maximums and locks | Apply lasting effects again after loading. Regeneration delays start over |
| Regeneration Rate is fixed per definition: effects can't change it | Apply a periodic gain effect for a regeneration boost |
| The engine's ability cost check doesn't see loss attributes | Block the ability with a tag ([7.4](#74-an-ability-cost-in-stamina)) |
