# Modular Inventory Weapons

Joins two plugins for Unreal Engine 5.7: with it, an item from **Modular Inventory** can be a weapon from **Modular Weapons**. The item carries the weapon's numbers, its attachments change them, and reloads take ammo out of the inventory. Equipping the item takes the weapon out. Use it in a project that has both plugins. Neither of them knows about the other, so each also works alone.

The plugin is for singleplayer games and has no replication.

## Contents

1. [Overview](#1-overview)
2. [Installation](#2-installation)
3. [Quick start](#3-quick-start)
4. [Which number comes from where](#4-which-number-comes-from-where)
5. [Taking weapons out and putting them away](#5-taking-weapons-out-and-putting-them-away)
6. [Ammo](#6-ammo)
7. [Attachments](#7-attachments)
8. [Inventory Weapon Component](#8-inventory-weapon-component)
9. [How-to guides](#9-how-to-guides)
10. [Debugging and testing](#10-debugging-and-testing)
11. [Troubleshooting](#11-troubleshooting)
12. [Design notes](#12-design-notes)
13. [Known limits](#13-known-limits)

---

## 1. Overview

### 1.1 What you get

| Part | What it does |
| --- | --- |
| **Inventory Weapon** | A fragment for an item definition. It names the weapon asset, and makes the item a weapon. |
| **Inventory Weapon Component** | The Weapon Component of Modular Weapons for an actor whose weapons are items. |

```
An item, such as DA_Handgun
├── Tag Values            its damage, capacity and rounds
├── Cosmetics             its meshes and anim layers
└── Fragments
    └── Inventory Weapon  DA_Weapon_Handgun: what it does when it's used
```

### 1.2 Modules

| Module | Type | Contents |
| --- | --- | --- |
| `ModularInventoryWeapons` | Runtime | The fragment and the component |
| `ModularInventoryWeaponsEditor` | Editor | Data validation for items that are weapons |
| `ModularInventoryWeaponsTestSuite` | Uncooked only | Automation tests |

### 1.3 Requirements

- Unreal Engine 5.7.
- The plugins **Modular Inventory** and **Modular Weapons**, both in your project's `Plugins` folder. Modular Weapons turns on Gameplay Abilities.
- On whoever uses weapons: an Ability System Component, an Inventory Component, an Inventory Equipment Component, and this plugin's component.

### 1.4 Glossary

The words of both plugins mean the same here. See the glossaries of [Modular Inventory](../ModularInventory/README.md#14-glossary) and [Modular Weapons](../ModularWeapons/README.md#14-glossary).

---

## 2. Installation

1. Copy the `ModularInventoryWeapons` folder into your project's `Plugins` folder, next to `ModularInventory` and `ModularWeapons`.
2. If your C++ code uses the plugin, add the module to your module's `.Build.cs`:
   ```csharp
   PublicDependencyModuleNames.AddRange(new string[] { "ModularInventory", "ModularInventoryWeapons", "ModularWeapons" });
   ```
3. Close the editor. Right-click your `.uproject` and choose **Generate Visual Studio project files**.
4. Build the **Development Editor** configuration in your IDE.
5. Start the editor. Under **Edit > Plugins**, check that **Modular Inventory Weapons** is enabled.

---

## 3. Quick start

This makes an item you have a handgun that loads ammo out of the inventory. You need a character with:

- an inventory that can equip items, as in the quick start of Modular Inventory
- an Ability System Component that starts abilities by input tag, with your fire, reload and aim inputs on `Input.Fire`, `Input.Reload` and `Input.Aim`. Without one of those, call **Start Action** and **Stop Action** from your inputs, as in step 5 of [Modular Weapons' quick start](../ModularWeapons/README.md#3-quick-start).

**Step 1. Add the component.** In your character Blueprint, add an **Inventory Weapon** component next to the Inventory Component and the Inventory Equipment Component. If the character has a Modular Weapon component, take that one out: this one does all it does.

**Step 2. Create the tags.** Add `Item.Stat.Damage`, `Item.Stat.Capacity`, `Item.Stat.Rounds`, `Item.Ammo.Handgun`, `Input.Fire`, `Input.Reload` and `Input.Aim`, unless you have them.

**Step 3. Create the items.** Make both with **Create Inventory Item**, as in [Modular Inventory's quick start](../ModularInventory/README.md#3-quick-start), or take two that you have:

| Item | Settings |
| --- | --- |
| `DA_Handgun` | Equip Rules with the slot it's held in, such as `Equipment.Slot.Hand`. In its cosmetics, the gun's mesh, with a socket `Muzzle` at the end of its barrel |
| `DA_HandgunAmmo` | Stack Rules with a Max Stack Size, such as 30, and the tag `Item.Ammo.Handgun` |

**Step 4. Create the weapon.** In the Content Browser, click **Add > Weapons > Gun**, and name it `DA_Weapon_Handgun`. It names the tags of step 2 where the gun needs them, and its numbers come from the item. Set the magazine's **Ammo** to `Item.Ammo.Handgun`, and in the attack's Hit Effects your damage effect.

**Step 5. Make the item a weapon.** Open `DA_Handgun`:

| Where | Value |
| --- | --- |
| Tag Values | `Item.Stat.Damage` 25, `Item.Stat.Capacity` 12 |
| Fragments, add an **Inventory Weapon** | Weapon: `DA_Weapon_Handgun` |

**Step 6. Give both to the character.** In the character's Inventory Component:

| Field | Value |
| --- | --- |
| Starting Equipment | The slot the gun is held in, such as `Equipment.Slot.Hand.Main`, with `DA_Handgun` |
| Starting Items | `DA_HandgunAmmo`, Count 30 |

**Step 7. Test.** Press Play. The gun is out. Fire a few rounds and reload. Type `ModularWeapons.List` in the console to see its rounds and what it can do.

**Next:** for weapons that wait in the inventory until the player picks one, call **Switch To Item** in place of Equip In Place ([5](#5-taking-weapons-out-and-putting-them-away)).

---

## 4. Which number comes from where

A weapon's numbers are a Value and a Stat, such as 1 times `Item.Stat.Damage`. For a weapon that is an item, the stat is:

```
Item.Stat.Damage of a handgun
├── the item has it as a tag value: that
├── otherwise the weapon asset's Stats has it: that, by its curve at the item's level
├── neither has it: 1
└── plus what attachments and sockets add
```

Put a number in one place, not in both. The item is the better place for what differs from one item to the next, such as damage. Data validation finds one that is in both places, and a stat that is in neither. A 0 in the weapon asset's Stats is fine: it's for a stat that only some of its items have, such as fire damage.

| What | Where it's kept |
| --- | --- |
| Rounds, durability, fuel | The item's own tag values, so they stay with it when it's dropped, and a save that keeps the item keeps them |
| Level | The item's `Inventory.Item.Level` |
| Tags | The weapon asset's, and the item's with those of its attachments, such as a suppressor's |
| Meshes and anim layers | The item's cosmetics. Leave the weapon asset's Look empty. A **Motion** in the weapon asset moves those meshes |
| The Animation Blueprint of its mesh, such as for a slide that stays back | The item's cosmetics: **Anim Class** of the Skeletal Mesh piece |
| Heat | The weapon. It isn't saved |

A new gun is found with the `Item.Stat.Rounds` of its definition, or else the one in the weapon asset's Stats, or else full.

**A percentage is a stat that starts at 1.** For a grip with 20% less recoil, the gun has `Item.Stat.Recoil` 1, the weapon asset's View Kick has 0.6 times that stat, and the grip's Attachment Value Modifiers have `Item.Stat.Recoil` -0.2. Several of them add up.

---

## 5. Taking weapons out and putting them away

An item's weapon is out while the item is equipped, in an equipment slot or in place.

| What you do | What happens |
| --- | --- |
| **Switch To Item** | What's in the way plays its Put Away. Then the item is equipped, and plays its Draw |
| **Put Away Item** | The item plays its Put Away. Then it's unequipped |
| Equip In Place, Equip Item, a drag onto a slot | The swap happens at once, without a Put Away. The new weapon plays its Draw |
| Unequip, a drop, a move into a chest | It's away at once, because its meshes are gone |
| Starting Equipment, and anything equipped before the character's first frame, such as in its Begin Play or by whoever spawns it | The weapon is out and ready, without a Draw |

**What's in the way** is what equipping the item would unequip: what the slot holds, and what the equip rules' Blocked Slots keep apart from it. For a weapon, a weapon that isn't an item is in the way too, such as claws.

**Two hands.** Items that can be equipped at once, such as a pistol in each hand, don't get in each other's way: each slot has a switch of its own, and both arrive. Only one thing in hand at a time is a rule of your game: let the hands block each other in the equip rules, or call Put Away Item for the other hand first.

**While a switch is on its way:**

| What happens | Result |
| --- | --- |
| Switch To Item with another item for the same slot, or one that can't be equipped next to it | The last call wins |
| Switch To Item with the item that is being put away | It comes back out |
| Put Away Item with the item it's on its way to | The hands stay empty |
| Something cuts the Put Away short, such as a stagger | The switch still goes on |
| The item it's on its way to leaves the inventory | The hands stay empty |
| Something else is equipped where it was going | That one stays, and the switch is off |
| The game is saved | The item that's being put away still counts as equipped, so that's the one in hand after loading |
| The game is paused | A call during the pause switches at once. One from before goes on after it |

Switch To Item works for any item that can be equipped in place, such as a lantern, so one call serves every quick slot. Mark the slot with **On Switch Started** and **Get Item Switching To**, which come before anything is put away. When a switch is called off, On Switch Started comes once more, with what Get Item Switching To gives by then: unset, unless another one is still on its way.

---

## 6. Ammo

A magazine names its ammo with a tag, such as `Item.Ammo.Handgun`. Every item with that tag in the user's inventory loads it, wherever it is in there. Items that are weapons themselves don't.

- A reload takes rounds from the stacks one after another, until the magazine is full or they are empty.
- An attack that shoots straight from what the user carries, such as a bow's, takes them the same way.
- **Load Weapon From Stack** loads a gun from one stack, such as when the player combines the two in the inventory screen. The gun doesn't have to be in hand.
- **On Ammo Changed** also comes when ammo is picked up or dropped, and once for a reload, however many stacks it took. Moving a stack around in the inventory changes no number, so it doesn't come then.
- **Endless Spare Ammo** is off for this component. Turn it on for an enemy whose gun is an item.
- A gun with a magazine shouldn't stack: all of a stack share the rounds of one, so shooting one empties the others. Data validation warns.

---

## 7. Attachments

An attachment is an item in one of the weapon's own equipment containers, as Modular Inventory's guide on weapon attachments shows. It can:

| Do | How |
| --- | --- |
| Change a number | Attachment Value Modifiers for the stat, such as `Item.Stat.Capacity` 10 for an extended magazine |
| Change a cue or a bonus | Its **Attachment Granted Tags**, such as `Weapon.Mod.Suppressor`. The weapon has them while the attachment is on |
| Add a mesh | A piece in its cosmetics |
| Bring a weapon of its own | An **Inventory Weapon** fragment, such as for a grenade launcher under the barrel |

A weapon on an attachment is out and away together with the one it's attached to. Give its attack another Input Tag. It has its own magazine, and the two never attack or reload at the same time.

An extended magazine that comes off a full gun leaves the extra rounds in it.

---

## 8. Inventory Weapon Component

It has the settings, nodes and events of Modular Weapons' component, except for Spare Ammo, and these.

**Switching**

| Node | What it does |
| --- | --- |
| Switch To Item | Puts away what's in the way, then equips the item in place. Without a Slot it uses the first of the Slots in its equip rules, so name one when that stands for several, such as `Equipment.Slot.Hand` for both hands. False when it can't be equipped in place there, such as an item that sits in an equipment slot |
| Put Away Item | Puts the item away, then unequips it. For the item it's on its way to, it calls that off. An attachment comes off at once, and what it's on stays out. False when it isn't equipped and nothing is on its way to it, or when it's in an equipment slot and the rest of the inventory has no room for it |
| Get Item Switching To | The item it's on its way to, until it's equipped. With a Slot, only the one for that slot, such as for one of two hands |
| **On Switch Started** (event) | Before anything is put away, and when a switch is called off. Its Item is unset for empty hands |

**Items and their weapons**

| Node | Returns |
| --- | --- |
| Get Item For Weapon | The item a weapon is. Unset for one that isn't an item |
| Get Weapon For Item | The weapon an item is. Null before it was equipped for the first time |
| Is Weapon Item | Whether an item has an Inventory Weapon fragment |

**For any weapon item, equipped or not, such as for an inventory screen**

| Node | Returns |
| --- | --- |
| Get Item Stat | A stat, with the item's level and attachments counted. 1 for a stat it doesn't have, and 0 for an item that isn't a weapon |
| Get Item Rounds, Get Item Magazine Size | The rounds in its first magazine, and how many fit |
| Get Item Spare Rounds | The rounds in the inventory to load its first magazine with, or to shoot for a weapon without one, such as a bow. -1 when they never run out |
| Is Ammo For Item | Whether an item loads another |
| Load Weapon From Stack | Loads it at once, and returns the rounds that went in |

**Not for items:** Equip Weapon and Starting Weapons are for weapons that aren't items, such as the claws of a monster that also carries a gun. The two are never out at the same time. Give someone an item through the inventory instead.

**Spare Ammo and Add Spare Ammo do nothing here.** All ammo comes out of the inventory, also for a weapon that isn't an item, unless Endless Spare Ammo is on.

---

## 9. How-to guides

### 9.1 A quick slot

```
The slot's input is pressed
└── Is the slot's item the one in hand?
    ├── yes: Put Away Item
    └── no:  Switch To Item
```

The one in hand is what **Get Item Switching To** gives, and only when that's unset, the equipped one. During a switch the old item is still equipped until its Put Away has played, so asking Is Equipped alone would call the switch off instead of going back.

### 9.2 A gun that shows its rounds in the inventory screen

Rounds and capacity are tag values, so Modular Inventory's Stat widget shows them without this plugin, when the item's definition has both. For the rounds loaded in any gun, also one that was never equipped, call **Get Item Rounds**, and for those in the inventory, **Get Item Spare Rounds**.

### 9.3 Durability

1. Give the item the tag value `Item.Stat.Durability` 100.
2. In the weapon asset's attack, add a **Weapon Value** cost: Value `Item.Stat.Durability`, Amount 1, Paid For **Each Hit**.
3. **When Empty** decides what happens at 0: it can't attack until it's repaired, or it breaks and the item is gone.

Repair it with the Inventory Subsystem's **Set Tag Value**.

### 9.4 A stack of grenades

Give the item Stack Rules, and the attack a **Use Up Item** cost. Each throw takes one from the stack. After the last one the item is gone, and the grenade in the air still explodes.

### 9.5 An enemy that carries what it uses

Give the enemy an Ability System Component, an Inventory Component, an Inventory Equipment Component and an Inventory Weapon component, and the gun as **Starting Equipment**. Turn on **Endless Spare Ammo**, or put ammo in its inventory for the player to find.

---

## 10. Debugging and testing

| Tool | What it's for |
| --- | --- |
| `ModularWeapons.List` | Logs each weapon with its rounds, and what it can do now |
| Explain Stat | Returns, as text, where a stat came from: a line for the item, one for each attachment, and one for the sockets of items next to it |
| **Validate Assets** | Right-click a folder, or save an item |

Data validation finds, for an item with an Inventory Weapon fragment:

| What it finds | Why it matters |
| --- | --- |
| No Weapon in the fragment | Equipping it takes nothing out |
| A stat the weapon multiplies a number by, that neither the item nor the asset has | It counts as 1 |
| A value both have, unless the asset's is 0 | Only the item's counts |
| A stack of more than one, and a weapon with Magazines | All of a stack share the rounds of one |
| A Look in the weapon asset, and pieces in the item's cosmetics | Both show |
| No Equip Rules, or no slot in them | The weapon never comes out |
| The fragment under Instance Fragments | It does nothing there. It belongs under Fragments |

Automation tests are under `ModularInventoryWeapons` in **Tools > Session Frontend > Automation**. The tags they use have `Test` in their names. The editor lists those among yours, and a packaged game doesn't have them.

---

## 11. Troubleshooting

| Symptom | Cause | Fix |
| --- | --- | --- |
| The weapon never comes out | The item isn't equipped, has no Inventory Weapon fragment, or that has no Weapon. Or a component is missing | Check the item's Fragments. For the player, `ModularWeapons.List` lists the weapons they have, and whether each is out. The log's `[Weapons]` lines name a missing component, ability system or Weapon |
| It comes out without its Put Away before | The game still calls Equip In Place | Call Switch To Item |
| It goes into the wrong hand | The first of its Slots stands for several, such as `Equipment.Slot.Hand` | Give Switch To Item a Slot |
| It comes back out after it was put away | It sat in an equipment slot, and the rest of the inventory had no room for it by the time its Put Away ended | Make room. The log names the item |
| Two weapons are out | Both items are equipped | Keep those that wait in a container that isn't equipment, or let their equip rules block each other's slot |
| A reload never starts | No item in the inventory has the magazine's Ammo tag, or the magazine is full | Print Get Item Spare Rounds |
| An attachment changes nothing | It isn't in one of the weapon's equipment containers, or adds to a stat the weapon doesn't use | Print what Explain Stat returns |
| The gun is empty when it's found | Its definition, or else the weapon asset's Stats, has an `Item.Stat.Rounds` of 0 | Take that tag value out, or set the rounds it should be found with |

---

## 12. Design notes

**The item keeps the numbers.** Rounds and durability are the item's tag values, so a save that keeps the items keeps them too, and a gun keeps its rounds in a chest, on the floor, and in someone else's hands.

**Switching is a plan, not a lock.** The component remembers for each slot where the last call wants to go. Whatever ends the Put Away, it goes on from there, so the hands never get stuck.

**The inventory stays in charge.** Everything goes through its own functions: what may be equipped, where, and what that unequips. This plugin only decides when.

---

## 13. Known limits

| Limit | What to do instead |
| --- | --- |
| Equipping without Switch To Item swaps at once, such as a drag in the inventory screen | Most games pause there. Otherwise let the drag call Switch To Item |
| Every weapon in an equipment slot is out | Keep a weapon that waits in a container that isn't equipment, and use Switch To Item |
| A weapon on an attachment is a new one each time it's attached, so its heat is gone. Its rounds stay on the item | Nothing to do. It's only its heat |
| A weapon that isn't an item, such as claws, is never out next to one that is | Make a kick or a shove that is always there an action of each weapon |
| A put away that was started for a switch isn't taken back when the switch is called off | Switch To Item with the old item takes it out again |
| No replication | |
