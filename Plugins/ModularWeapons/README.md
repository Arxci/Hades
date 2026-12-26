# Modular Weapons

Weapons for any actor on the Gameplay Ability System in Unreal Engine 5.7: guns, blades, bows, grenades, flamethrowers and healing tools, for players and enemies alike. A weapon is a data asset made of parts: when it goes off, what it uses up, how it reaches a target, and what it does there. Hits come with resistances, hit zones, blocking and blasts, and work without any weapon too, such as for a trap or a fall. A crosshair, a hit marker and an ammo widget come with it. Everything is set up in the editor, and every part can have a version of your own in Blueprint or C++. The plugin is for singleplayer games and has no replication.

## Contents

1. [Overview](#1-overview)
2. [Installation](#2-installation)
3. [Quick start](#3-quick-start)
4. [Hits](#4-hits)
5. [Weapon assets](#5-weapon-assets)
6. [Actions](#6-actions)
7. [The parts of an attack](#7-the-parts-of-an-attack)
8. [Animations](#8-animations)
9. [Cues and noise](#9-cues-and-noise)
10. [Weapon Component](#10-weapon-component)
11. [Aiming, and what can be hit](#11-aiming-and-what-can-be-hit)
12. [Projectiles and explosions](#12-projectiles-and-explosions)
13. [Swings](#13-swings)
14. [Widgets](#14-widgets)
15. [How-to guides](#15-how-to-guides)
16. [Debugging and testing](#16-debugging-and-testing)
17. [Save data](#17-save-data)
18. [Troubleshooting](#18-troubleshooting)
19. [Design notes](#19-design-notes)
20. [Known limits](#20-known-limits)

---

## 1. Overview

### 1.1 Features

| Area | What you get |
| --- | --- |
| Weapons | One kind of data asset for all of them. **Add > Weapons** starts one as a gun, a shotgun, a bow, a melee weapon or a thrown weapon ([5](#5-weapon-assets)). |
| Attacks | Parts to combine: four triggers, five costs, five deliveries, spread and recoil ([7](#7-the-parts-of-an-attack)). |
| Hits | Damage, healing or any other Gameplay Effect, by who the target is, how far away they are, where it lands, and by chance ([4](#4-hits)). |
| Kinds of damage | Tags, such as `Damage.Type.Fire`. Resistances, weaknesses and perks are Gameplay Effects, without code ([4.5](#45-bonuses-and-resistances)). |
| Being hit | Hit zones, blocking, parrying and reactions, on anything from a boss to a window ([4.6](#46-the-hit-receiver)). |
| Reloading | A whole magazine at once, or one round at a time until an attack stops it ([6.3](#63-reload)). |
| Projectiles | They fly, bounce, stick, go through targets and explode: when they hit, after a time, or when someone comes near ([12](#12-projectiles-and-explosions)). |
| Swings | What passes between two sockets, along the arc of the blade, so a fast swing misses nobody at a low frame rate ([13](#13-swings)). |
| Animations | Draw, Put Away, attacks, empty guns and reloads, on the user and on the weapon. Without arms, a few numbers move the whole weapon instead. Without any animations yet, a time in seconds does the same ([8](#8-animations)). |
| Enemies | They use the same assets, aim at what their AI focuses on, and hear the player's shots ([15.10](#1510-an-enemy-with-a-gun)). |
| Widgets | A crosshair of any shape that shows where shots can land, a hit marker, and an ammo widget ([14](#14-widgets)). |
| Your own parts | A Blueprint child of a trigger, a cost, a delivery, a recoil or an action shows in every weapon asset ([7.6](#76-a-part-of-your-own)). |
| Debugging | Console commands, data validation, an explanation for every number, and automation tests ([16](#16-debugging-and-testing)). |

### 1.2 Modules

| Module | Type | Contents |
| --- | --- | --- |
| `ModularDamage` | Runtime | Hits: the hit nodes, the Hit Receiver and the Modular Damage Set. It needs none of the others. |
| `ModularWeapons` | Runtime | Weapon assets, actions and their parts, projectiles, and the Weapon Component. |
| `ModularWeaponsUI` | Runtime | The three widgets. |
| `ModularWeaponsEditor` | Editor | The entries under **Add > Weapons**. |
| `ModularWeaponsTestSuite`, `ModularWeaponsUITestSuite` | Uncooked only | Automation tests. A packaged game doesn't have them. |

```
ModularWeapons
├── ModularWeapons.uplugin
├── README.md
└── Source
    ├── ModularDamage/Public
    │   ├── ModularDamageLibrary.h             the hit nodes
    │   ├── ModularDamageSet.h                 bonuses and resistances as attributes
    │   ├── ModularHitReceiverComponent.h      hit zones, blocking, reacting
    │   └── ModularHitTypes.h                  hit effects, and a hit
    ├── ModularWeapons/Public
    │   ├── ModularWeaponDefinition.h          the weapon asset
    │   ├── ModularWeaponComponent.h           the component on the actor
    │   ├── ModularWeapon.h                    a weapon someone has
    │   ├── ModularWeaponsLibrary.h            the steps of an attack as nodes
    │   ├── Actions                            attack, reload, aim, custom ability
    │   ├── Parts                              triggers, costs, deliveries, recoil
    │   ├── Projectiles                        the projectile
    │   ├── Abilities                          the Weapon Swing task
    │   └── Animation                          the two notifies, and the parent of a weapon's Animation Blueprint
    └── ModularWeaponsUI/Public/Widgets        crosshair, hit marker, ammo
```

### 1.3 Requirements

- Unreal Engine 5.7.
- The plugin **Gameplay Abilities**. Modular Weapons turns it on for you, and needs no other.
- An Ability System Component on whoever uses a weapon, and on whoever is to be hurt or healed by effects. The plugin finds it as the engine does: through the Ability System Interface, or else as a component on the actor. It can live on a player state.
- An attribute for damage to go to, such as Modular Vitals' `ModularHealthSet.Damage`, or one of your own.

Items as weapons, with ammo from an inventory, are the job of a second plugin: **Modular Inventory Weapons** joins this one to **Modular Inventory**. Neither of the two needs it.

### 1.4 Glossary

| Term | Meaning |
| --- | --- |
| Weapon asset | The data asset that says what a weapon does, such as `DA_Weapon_Pistol`. |
| Weapon | What an actor has, made from a weapon asset. It has copies of the asset's actions, so two enemies with the same rifle never share a reload. |
| Action | One thing to do with a weapon, such as an Attack, a Reload or an Aim. |
| Attack | An action that hits something, and each time it goes off: one shot, swing or throw. |
| Trigger, Cost, Delivery | The parts of an attack: when it goes off, what it uses up, and how it reaches its targets. |
| Stat | One of a weapon's numbers by name, such as `Item.Stat.Damage`. |
| Draw, Put Away | Taking a weapon out, and putting it away again. |
| Weapon Moment | The notify in a montage where the thing itself happens, such as the hand that opens in a throw. |
| Motion | Moves a whole weapon by a few numbers, for one that no animated arms hold. |
| Focus | How steady a weapon's aim is, from 0 to 1. At 1, nothing is left of what was added to its spread. |
| Hit | What one attack does to one target. All pellets of a shot on the same target are one hit. |
| Hit effect | One thing a hit does, such as 25 damage, or a chance to set someone on fire. |
| Kind | A tag that says what a hit effect is, such as `Damage.Type.Fire`. |
| User | Who is behind a hit and gets the credit, such as the character who holds the weapon. |
| Causer | What did it, such as the projectile or the trap. |
| Hit zone | A part of a target where hits count for more or less, such as a head. |

---

## 2. Installation

1. Copy the `ModularWeapons` folder into your project's `Plugins` folder, so you have `YourProject/Plugins/ModularWeapons/ModularWeapons.uplugin`.
2. If your C++ code uses the plugin, add the modules to your module's `.Build.cs`:
   ```csharp
   PublicDependencyModuleNames.AddRange(new string[] { "ModularDamage", "ModularWeapons", "ModularWeaponsUI" });
   ```
   `ModularDamage` alone is enough for hits without weapons, and `ModularWeaponsUI` is only needed if your C++ uses the widgets.
3. Close the editor. Right-click your `.uproject` and choose **Generate Visual Studio project files**.
4. Build the **Development Editor** configuration in your IDE.
5. Start the editor. Under **Edit > Plugins**, check that **Modular Weapons** is enabled.
6. Give weapons a trace channel of their own, or they can't hit Unreal's characters: [11.2](#112-the-weapon-channel).

The tags `Weapon.Action.Attack`, `Weapon.Action.Reload`, `Weapon.Action.Aim`, `Weapon.State.Aimed` and `Hit.Amount` come with the plugin. Add your own in **Project Settings > Gameplay Tags**. **Add > Weapons** fills these in by itself when the project has them, and leaves them empty otherwise:

| Tag | Names |
| --- | --- |
| `Item.Stat.Damage` | What a weapon's hits do. Without it, the new asset has a plain number. |
| `Item.Stat.Rounds` | The rounds loaded in a gun. |
| `Item.Stat.Capacity` | How many fit. Without it, the new asset has a plain number. |
| `Item.Stat.Durability` | What a blade loses with each hit. Without it, the new asset doesn't wear down. |
| `Input.Fire`, `Input.Reload`, `Input.Aim` | The inputs of an ability system that starts abilities by input tag. |

A new weapon that goes by one of the stats needs its number, in its **Stats** or on its item. Without one, a damage or a capacity counts as 1, and a blade counts as worn out and never swings.

---

## 3. Quick start

This gives a character a pistol that shoots a cube. Each step only uses what earlier steps created, and nothing needs a mesh or an animation yet.

**Step 1. Give the character an ability system.** Your character needs an Ability System Component. Skip this step if it has one.

**Step 2. Create the tag.** In **Project Settings > Gameplay Tags**, add `Item.Stat.Rounds`.

**Step 3. Create the weapon.** In the Content Browser, click **Add > Weapons > Gun** and name it `DA_Weapon_Pistol`. It fires once for each press, holds 12 rounds, and reloads in 2 seconds. If your project has the tags `Item.Stat.Damage` and `Item.Stat.Capacity`, it goes by those: add them to **Stats**, with 20 and 12.

**Step 4. Give it to the character.** Open your character Blueprint. Click **Add**, search for **Modular Weapon**, and add it. In its details, add an entry to **Starting Weapons**: Weapon `DA_Weapon_Pistol`, and **Drawn** on.

**Step 5. Connect the input.** In the character's Event Graph, for your fire input. An ability system that starts abilities by input tag needs none of this ([10.2](#102-input)).

```
Fire is pressed
└── Start Action on the Modular Weapon component, Action: Weapon.Action.Attack
Fire is released
└── Stop Action, Action: Weapon.Action.Attack
Reload is pressed
└── Start Action, Action: Weapon.Action.Reload
```

**Step 6. Make a target.** Create an Actor Blueprint `BP_Target` with a **Cube** and a **Modular Hit Receiver** component. Select the component and click **+** beside **On Hit Received**. Connect a **Print String** that prints **Get Hit Damage** of the event's Hit. Place it in the level.

**Step 7. Test.** Press Play and shoot the cube: `20.0` shows for each hit. Open the console with the backquote key (`` ` ``). `ModularWeapons.Debug 2` draws each shot, and `ModularWeapons.List` logs the rounds that are left. After 12 shots, reload.

**Next:**

| For | See |
| --- | --- |
| Damage that takes health | [4.1](#41-one-effect-for-every-weapon): one Gameplay Effect, in the attack's Hit Effects |
| Characters as targets | [11.2](#112-the-weapon-channel) |
| Headshots | [4.6](#46-the-hit-receiver) |
| A gun in the hand | [5.3](#53-look) |
| Animations | [8](#8-animations) |
| Flash, sound and sparks | [9.1](#91-cues) |
| Rifles, grenades, mines and knives | [15](#15-how-to-guides) |

---

## 4. Hits

Everything that hurts or heals goes through a hit: a bullet, a blade, an explosion, a trap, a fall. Hits work without any weapon. They are the module `ModularDamage`, and a project can use only that.

### 4.1 One effect for every weapon

A hit has a list of **Hit Effects**. Each one names a Gameplay Effect and an amount. The effect says what the number does, and the weapon or trap says how much.

`GE_Damage`:

| Setting | Value |
| --- | --- |
| Duration Policy | Instant |
| Modifiers › Attribute | The attribute damage goes to, such as `ModularHealthSet.Damage` or your own |
| Modifier Op | Add (Base) |
| Magnitude Calculation Type | Set By Caller |
| Data Tag | `Hit.Amount` |

`GE_Heal_Hit` is the same with the attribute healing goes to, such as `ModularHealthSet.Healing`. Two effects like these are enough for a whole game.

An effect that needs no amount works too, such as a stun: leave Amount at 0, and the effect is always applied.

### 4.2 A hit effect

| Setting | Default | What it does |
| --- | --- | --- |
| Effect | none | The effect the target gets, such as `GE_Damage`. Empty only tells the target's Hit Receiver, such as water on soil. |
| Amount | `0` | How much, before anything changes it. |
| Counts As | Damage | Which bonuses and resistances change it: Damage, Healing or Neither. |
| Kinds | empty | What kind it is, such as `Damage.Type.Fire`, for resistances and reactions. The asset tags the effect has on its own count too. |
| Who | Anyone but the user | Who it works on ([4.7](#47-who)). |
| Target Requirements | empty | Tags the target must have or must not have, such as only the undead. |
| Chance | `1` | How often it works, rolled once for each target of a hit. |
| By Distance | empty | A curve that multiplies the amount by how far away the target is, in centimeters. |
| Use Hit Zones | on | The target's hit zones multiply the amount. Off, where it lands makes no difference. |

### 4.3 The hit nodes

| Node | What it does | Returns |
| --- | --- | --- |
| Apply Hit To Target | Hits one actor | Whether it landed |
| Apply Hit In Radius | Hits every actor within a radius once, nearest first | The actors it landed on |
| Preview Hit Amount | Works out what one hit effect would do, and does nothing | The amount. 0 when it doesn't work on them |

They share most of these pins. Everything below Causer is optional. In place of a Target and a Hit Result, Apply Hit In Radius takes a **Center**, a **Radius**, **Blocked By Walls** and a **Wall Channel**. Preview Hit Amount takes one hit effect, and no Level.

| Pin | What it's for |
| --- | --- |
| Hit Effects | What the hit does. Promote it to a variable, to set it in the details panel. |
| Causer | What did it, such as the trap. The node fills in Self. |
| User | Who gets the credit, and whose bonuses count. Empty uses the Causer's Instigator, or else the Causer. |
| Hit Result | Where it landed, for hit zones, cues and By Distance. Empty is fine for a trap. |
| Tags | What it came from, such as `Trap.Spikes`, for bonuses and resistances that only count for some hits. |
| Level | The level the effects are applied at. |
| Strength | Multiplies every amount. |

A spike trap is one event and one node:

```
Event ActorBeginOverlap
└── Apply Hit To Target
    ├── Target:       Other Actor
    ├── Hit Effects:  a variable with one entry: GE_Damage, Amount 20
    └── Causer:       Self
```

### 4.4 How a hit is worked out

```
Eight pellets of a shotgun hit a monster: three in the head, five in the body
├── each hit effect: does it work on the monster? Who, Target Requirements, then Chance
│   ├── each pellet:   Amount x Strength x By Distance x the hit zone's Multiplier
│   ├── each hit zone: its pellets added up x the user's Damage Dealt x the monster's Damage Taken
│   └── the hit zones added up are the effect's amount
├── Modify Hit on the monster's Hit Receiver changes the hit, or refuses it
├── each effect is applied once, with its amount as Hit.Amount and its Kinds as asset tags
└── On Hit Received fires once
```

| Case | What happens |
| --- | --- |
| None of the hit effects works on the target | The hit didn't land. Nothing is applied, and On Hit Received stays quiet. |
| An amount comes down to 0, such as fire on someone immune to it | That effect isn't applied. The others are, and the hit still landed. |
| The target's ability system refuses an effect, such as for an immunity | Its amount is 0 in On Hit Received. |
| The target has no ability system | Effects do nothing. Its Hit Receiver hears of the hit. |

What an effect gets with a hit: the user as its instigator, the causer as its effect causer, the hit result, the source object, the level, and the Kinds as asset tags. So a health system can tell who did it, with what, and what kind it was.

### 4.5 Bonuses and resistances

The **Modular Damage Set** has four multipliers that start at 1. It's optional: whoever doesn't have it deals and takes hits as they are.

| Attribute | Multiplies |
| --- | --- |
| Damage Dealt | The damage this character's hits do |
| Damage Taken | The damage this character takes |
| Healing Dealt | The healing this character's hits give |
| Healing Taken | The healing this character gets |

Effects change them, with **Multiply (Compound)**. A modifier's tag requirements say which hits it counts for:

| Requirement | Is tested against |
| --- | --- |
| Source Tags | The attacker's tags, the Kinds of the hit effect, the hit zone, and what the hit came from, such as the weapon's tags |
| Target Tags | The tags of whoever is hit |

| Rule | On the character | Attribute | Magnitude | Must have |
| --- | --- | --- | --- | --- |
| Half damage from fire | Who has the resistance | Damage Taken | 0.5 | Source Tags: `Damage.Type.Fire` |
| 20% more handgun damage | Who has the perk | Damage Dealt | 1.2 | Source Tags: `Weapon.Type.Handgun` |
| Headshots do half as much more | Who has the perk | Damage Dealt | 1.5 | Source Tags: `Hit.Zone.Head` |
| Double damage to the undead | Who has the perk | Damage Dealt | 2 | Target Tags: `Character.Type.Undead` |
| A harder difficulty | The player | Damage Taken | 1.5 | nothing |

To give a character the set:

| In | Do |
| --- | --- |
| C++ | Create a `UModularDamageSet` as a default subobject, beside the ability system. |
| Blueprint | On Begin Play, call **InitStats** on the Ability System Component, with Attributes **Modular Damage Set** and no Data Table. |

### 4.6 The Hit Receiver

A **Modular Hit Receiver** component lets an actor have hit zones, change or refuse a hit, and react to one. Whoever has an ability system can be hit without it. An actor without an ability system needs it to be hit at all, such as a window.

**Hit Zones** are parts where hits count for more or less.

| Field | Default | What it does |
| --- | --- | --- |
| Zone | none | Names it, such as `Hit.Zone.Head`, for bonuses and reactions that only count there. |
| Bones | empty | Its bones, such as `head`. Every bone under one of them is in it too, until another zone's bone takes over. |
| Components | empty | Its components, by name or component tag, such as a helmet's mesh. They come before Bones. For one made in C++, use the name the editor shows in brackets after it, such as `CharacterMesh0` for a Character's Mesh. |
| Multiplier | `1` | Multiplies the amounts of a hit that lands there. |

**Modify Hit** is asked before a hit does anything. Override it in a Blueprint child of the component:

| To | Do |
| --- | --- |
| Block | Scale Hit Damage with 0.2, and return true |
| Parry | Return false: nothing is applied, and On Hit Received stays quiet |
| Shrug off fire | Hit Has Kind with `Damage.Type.Fire`, then Scale Hit Damage with 0 |

**On Hit Received** fires once for each hit, just after its effects were applied, for a sound, a flinch, or breaking a window. These read its Hit:

| Node | Returns |
| --- | --- |
| Get Hit Damage, Get Hit Healing | The damage or the healing of the hit, added up |
| Hit Has Kind | Whether the hit is of a kind, or of a kind under it |
| Break Modular Hit | The target, the source, the place, each amount, the hit zone, and its Zone Multiplier: how many times the hit counted for being there, such as 2 for a head. It's 1 without a zone, and for a hit effect with Use Hit Zones off |

**Find Hit Receiver** and **Get Hit Zone** are there for your own nodes.

| Check | When | Level |
| --- | --- | --- |
| A zone without a tag, or without Bones and Components | Data validation | Warning |
| A name in two zones: only the first gets its hits | Data validation | Warning |
| A bone none of the actor's meshes has | Begin Play | Warning |
| A bone no hit can land on, as the Physics Asset has no body on it or under it | Begin Play | Warning |
| A second Hit Receiver on one actor | Begin Play | Warning |

### 4.7 Who

| Who | Works on |
| --- | --- |
| Anyone | Everyone, the user included, such as a blast that can hurt whoever set it off |
| Anyone but the user | Everyone else |
| Enemies | Anyone whose team isn't friendly to the user's. Someone without a team is everyone's enemy. Never the user |
| Friends | Anyone on the user's team or on one friendly to it, and the user |
| The user | Only the user, when the hit reaches them |

Teams are Unreal's Generic Team Agent interface, which takes C++. It's asked on the actor, and on its controller. Without teams, use Target Requirements instead, such as must have `Character.Type.Monster`.

One hit can do different things to different targets. A healing pistol has two hit effects: 30 healing for Friends and 10 damage for Enemies.

### 4.8 Blasts

| Question | Answer |
| --- | --- |
| Who is in it? | Everyone with an ability system or a Hit Receiver whose collision it touches. Triggers around someone don't count, unless they are all there is, or one of their hit zones |
| What distance counts? | From the middle to the nearest point of the target |
| Do hit zones count? | No, a blast lands on the whole body |
| What is a wall? | Whatever blocks **Wall Channel**, but not the target itself, nor whoever makes the blast and what they carry. Someone is safe when neither their nearest point nor their middle can be reached |
| Is whoever makes it hit? | A barrel or a grenade isn't. A character who shouts can be, and then Who decides. So can whoever threw the grenade |

### 4.9 Hits that set off hits

A barrel hit by a blast can explode, and thorns can hit back. Both work, with one rule each:

- **Whatever explodes when it's hit** does so once, such as with Do Once.
- **Whatever hits back** gives its hits a kind of their own, such as `Damage.Type.Thorns`, and asks Hit Has Kind before it hits back.

Without that, two of them answer each other forever. The plugin stops them 16 hits deep, with a warning in the log. A chain of more than 16 barrels needs a short Delay before each explosion, which also looks better.

### 4.10 For C++

`UModularDamageLibrary::ApplyHit` hits one target from every place one attack touched it. `ApplyHitsInRadius` is Apply Hit In Radius for a source that isn't a plain actor. Both take a `FModularHitSource` and give back each `FModularHit` as its target got it.

```cpp
FModularHitSource Source;
Source.User = Character;
Source.Causer = Turret;
Source.SourceObject = Turret;
Source.Tags.AddTag(TurretTag);

FModularHit Hit;
if (UModularDamageLibrary::ApplyHit(Source, HitEffects, Target, HitResults, Hit))
{
	const float Damage = Hit.GetTotal(EModularHitType::Damage);
}
```

---

## 5. Weapon assets

A weapon is a data asset that says what it does. Create one with **Add > Weapons**. A gun, a knife, a grenade and a healing pistol are the same kind of asset with other parts in it.

| Setting | Default | What it does |
| --- | --- | --- |
| Tags | empty | What the weapon is, such as `Weapon.Type.Handgun`, for bonuses, resistances and cues that only count for some weapons. |
| Stats | empty | Its numbers by name ([5.1](#51-numbers-and-stats)). |
| Magazines | empty | What it's loaded with ([5.2](#52-magazines)). |
| Draw | nothing | Plays as it's taken out ([8](#8-animations)). |
| Put Away | nothing | Plays as it's put away. |
| Look | empty | How it looks when it isn't an item ([5.3](#53-look)). |
| Actions | empty | What can be done with it, such as an Attack, a Reload and an Aim ([6](#6-actions)). |

### 5.1 Numbers and stats

Most settings that are a number are two fields: a **Value**, and a **Stat** it's multiplied by.

| Value | Stat | The number is |
| --- | --- | --- |
| `25` | none | 25, for a weapon that never changes, such as an enemy's |
| `1` | `Item.Stat.Damage` | The weapon's damage |
| `2.2` | `Item.Stat.Damage` | 2.2 times its damage, such as for a heavy attack |

A stat is looked up each time it's needed, so an attachment or an upgrade counts at once:

```
Item.Stat.Damage of a weapon
├── its item has the stat: the item's own value
├── otherwise the weapon asset's Stats has it: that number, times its curve at the weapon's level if it has one
├── neither has it: 1, and data validation warns
└── what the item's sockets and attachments add comes on top
```

Without an inventory, only the asset's Stats count. Put 0 in Stats for a stat that only some items have, such as fire damage. **Explain Stat** on the Weapon Component returns where a stat came from, a line for each part, to print.

### 5.2 Magazines

| Field | Default | What it does |
| --- | --- | --- |
| Rounds | none | Names the rounds that are loaded, such as `Item.Stat.Rounds`. The weapon's item keeps them, or the weapon itself without one. |
| Size | `1` | How many fit, such as 1 times `Item.Stat.Capacity`. |
| Ammo | none | What fills it, such as `Item.Ammo.Handgun`: items with that tag in the user's inventory, or else the Weapon Component's Spare Ammo. |

A new weapon starts with the Rounds in its Stats, or full when Stats has none. One magazine is enough for most guns. A knife has none, and a weapon that takes two kinds of rounds has two. The first one is what Get Rounds, Get Magazine Size and Get Spare Rounds tell about.

### 5.3 Look

For a weapon without an item, such as an enemy's rifle. An item has meshes of its own, so leave this empty then.

| Field | Default | What it does |
| --- | --- | --- |
| Actor | none | Attached to the user while the weapon is out. Its meshes are the weapon's, with sockets such as `Muzzle`. |
| Attach Component | none | What it attaches to: a component of the user, by name or component tag. Empty is the User Mesh. |
| Attach Socket | none | The socket on it. |
| Anim Layer | none | Linked to the User Mesh while the weapon is out: how the user stands and moves with it. |

The actor has no collision, so a gun never pushes its user or stops shots. An actor that needs it, such as a shield, turns it on in its Begin Play. It's as large as what it's attached to: a giant's club grows with the giant.

---

## 6. Actions

### 6.1 Every action

| Setting | Default | What it does |
| --- | --- | --- |
| Tag | the kind's own, such as `Weapon.Action.Reload` | Names the action. The user has this tag while it runs, for an anim layer, a camera or another ability to go by. |
| Input Tag | none | The input that starts it, such as `Input.Fire`. Empty leaves it to Start Action, such as for an enemy. |
| User Requirements | empty | Tags the user must have or must not have for it to start, such as not while exhausted. An attack that goes on while it's held also ends without them, and starts again once they are back. What the user only has from the action itself, such as its Tag, doesn't count. |
| Stops Abilities | empty | Abilities and other weapon actions of the user with one of these tags stop when it starts, such as `Weapon.Action.Aim` for a reload that lowers the sights. |

A Custom Ability only has the first two, as its ability's own tags do the job of the others.

Two actions of one kind need a tag each, such as `Weapon.Action.Attack` and `Weapon.Action.Attack.Heavy`. What goes by `Weapon.Action.Attack` counts for both.

Each action is a gameplay ability on the user, with its Input Tag among the ability's dynamic source tags. An ability system that starts abilities by input tag starts them without any further code ([10.2](#102-input)).

### 6.2 Attack

| Setting | Default | What it does |
| --- | --- | --- |
| Trigger | none | When it goes off ([7.1](#71-triggers)). |
| Costs | empty | What each attack uses up ([7.2](#72-costs)). Empty is free. |
| Reload When Empty | off | Starts the weapon's Reload when it's pressed without enough rounds, or runs dry while held, if there are any to load. The Empty Animation plays first. |
| Delivery | none | How it reaches its targets ([7.3](#73-deliveries)). |
| Hit Effects | empty | What it does to whoever it hits ([4.2](#42-a-hit-effect)). **Amount Stat** and **Chance Stat** multiply Amount and Chance by a stat of the weapon. |
| Spread | none | How far its shots stray ([7.4](#74-spread)). |
| Recoil | none | How it moves the user's aim ([7.5](#75-recoil)). |
| Animation | nothing | What plays for each attack ([8](#8-animations)). |
| Empty Animation | nothing | What plays when a cost can't be paid, such as an empty gun's trigger, and the gun dipping for a moment. Without a User Montage, make its Time as long as its Motion: the Time says when it has ended. |
| Cues | none | What it looks and sounds like ([9](#9-cues-and-noise)). |
| Noise | Loudness `1` | What an AI hears of it ([9.2](#92-noise)). |

```
The fire input is pressed
├── may it start? The weapon is out, User Requirements are met, nothing else has its turn (6.6)
├── the user gets Weapon.Action.Attack, and what Stops Abilities names stops
├── the Trigger decides when it goes off, and how often
├── each time
│   ├── has Time Between Attacks passed?
│   ├── can every cost be paid? If not: On Empty, the Empty cue and the Empty Animation, then the reload with Reload When Empty
│   ├── the Animation starts. With a Weapon Moment in it, the rest waits for that
│   ├── the costs are paid
│   ├── On Attack is told, and the Use cue plays
│   ├── the Delivery finds what it hits
│   │   └── each target: the Hit Effects, then On Hit. After all of them, the Hit cue where each was hit
│   └── the noise and the recoil
└── it ends once the Trigger is done and the Animation has ended
```

**A press of an empty weapon** can do three things. Each works alone, and they work together:

| With | A press |
| --- | --- |
| Cues › Empty | Clicks. |
| Empty Animation | Plays it, once for each press. Nothing else goes off before it has ended, so its Time also limits how fast an empty gun clicks. The next press counts from then on, or up to **Early Press Time** before that. |
| Reload When Empty, and rounds to load | Reloads, once the Empty Animation has ended. |

A reload by its own input doesn't wait for the Empty Animation.

### 6.3 Reload

Fills one of the weapon's magazines. It can start while rounds are missing and the user has some to load.

| Setting | Default | What it does |
| --- | --- | --- |
| Magazine | none | Which magazine, by its Rounds. Empty is the first one. |
| Style | All At Once | **All At Once** puts in all that fit at one moment, such as a magazine. **One At A Time** loads until it's full, such as a shotgun's shells. |
| Animation | nothing | What plays. The rounds go in at the Weapon Moment. |
| Attack Stops It | off | A press of an attack cuts it short when there's a round to fire. What went in already stays. |

**One At A Time** needs sections named `Start`, `Loop` and `End` in its montages:

```
Start      once
└── Loop   once for each round. The round goes in at the Weapon Moment, or at the end of the Loop without one
    └── End   once, also when it's full or the ammo runs out
```

Without a User Montage, the Animation's Time is for the whole reload, or for each round. A plain animation on the weapon, one that is no montage, plays once for each round, from its first frame.

### 6.4 Aim

Runs for as long as its input is held. It gives the user its tag, `Weapon.Action.Aim`, and once the weapon is up, `Weapon.State.Aimed` too.

| Setting | Default | What it does |
| --- | --- | --- |
| Raise Time | `0` s | How long it takes until the weapon is up, such as 0.3 times a stat for an attachment that slows it down. |
| Raised Pose | nothing | Where the weapon is while it's up, for one that no animated arms hold ([8.5](#85-motion)). It gets there in Raise Time, and back as long after the aim. |

Whatever changes while aiming goes by the tags:

| What changes | Where |
| --- | --- |
| Less spread | The attack's Spread › Multipliers |
| Spread that only goes away while aiming | The attack's Spread › Recovers While ([7.4](#74-spread)) |
| Less recoil | The Recoil's Multipliers |
| Whether it can fire at all | The attack's User Requirements, with `Weapon.State.Aimed` ([15.12](#1512-a-gun-that-only-fires-while-aiming)) |
| The camera's zoom, the anim layer, the walking speed | In your game |

With **Toggle Aim** on the Weapon Component, one press aims and the next one stops. Set it from the player's settings: holding a button is hard for some players.

### 6.5 Custom Ability

An ability of your own that the user has while the weapon is out, for what the other actions can't do, or for one that exists already.

| Setting | What it does |
| --- | --- |
| Tag, Input Tag | As for every action |
| Ability | The ability |

The ability's own tags decide what stops it and what it stops. In it, these nodes do the steps of an attack. Cues and costs are up to the ability.

| Node | What it does |
| --- | --- |
| Get Weapon From Ability | The weapon it came with |
| Weapon Trace | Finds what the user aims at, as a Trace does. It knows no Hit Effects, so a friend stops a ray too |
| Weapon Swing | Finds what a blade passes, as a Swing does |
| Launch Weapon Projectile | Launches a projectile, as a Projectile does |
| Apply Weapon Hits | Does something to everyone in a list of hits, with the weapon's level and tags |

### 6.6 What runs together

One attack or reload runs at a time, for a weapon and what's attached to it together. Aim runs along with both.

| Pressed | While an attack runs | While a reload runs |
| --- | --- | --- |
| An attack | The same one: its Trigger decides. Another one: once nothing more goes off before the next press | With Attack Stops It and a round to fire, at once. Otherwise it doesn't start |
| A reload | Once Time Between Attacks has passed, or a burst is over. It cuts short what still plays | Nothing |

An automatic attack, a charge and Aim go on by themselves while their input is still held:

| What stopped them | They go on |
| --- | --- |
| A stagger, or another ability of the game | Once that ability has ended |
| A reload | Once it has ended |
| Putting the weapon away | Once it's out again |
| User Requirements the user no longer meets, such as after the aim. Only an attack goes by them once it runs | Once they are met again. A burst goes on to its end first, and a charge begins anew |
| Cancel Action, or a menu that takes the input away | With a new press |

### 6.7 Stopping them from an ability

A stagger, a knockdown or a cutscene is an ability of the game's own. Give it:

| In the ability | Tag | Why |
| --- | --- | --- |
| Cancel Abilities With Tag | `Weapon.Action` | Ends whatever they do with a weapon |
| Block Abilities With Tag | `Weapon.Action` | Nothing new starts before it ends, such as fire that is still held |

Use `Weapon.Action.Attack` for attacks alone. A Custom Ability goes by its own ability's tags.

### 6.8 An action of your own

Make a Blueprint child of **Modular Weapon Action**, such as for looking the weapon over. It then shows in every weapon asset's Actions.

| Override | When |
| --- | --- |
| Can Start | Whether it can start now, on top of User Requirements |
| On Started | It starts |
| On Pressed, On Released | Its input is pressed again, or let go, while it runs |
| On Tick | Each frame while it runs |
| On Weapon Moment, On Animation Ended | From what Play Weapon Animation plays |
| On Ended | It ended. **Interrupted**, something cut it short |

Call **Play Weapon Animation** to play something, and **Finish** when it's done. Without Finish it runs until something stops it.

---

## 7. The parts of an attack

### 7.1 Triggers

| Trigger | Goes off | Settings |
| --- | --- | --- |
| Press | Once for each press, such as a pistol or a knife | **Early Press Time** (`0.15` s): a press this long before the next attack is possible still counts, also one before the weapon is out, or before the user meets User Requirements |
| Hold | For as long as it's held, such as an automatic rifle or a flamethrower | |
| Burst | Several times for each press. Letting go doesn't cut a burst short | **Attacks Per Burst** (`3`), **Time Between Bursts** (`0.4` s), **Repeat While Held** (off) |
| Charge | When it's let go, such as a bow. The further it charged, the stronger the attack | **Charge Time** (`1` s), **Min Charge** (`0`), **Strength At No Charge** (`0.2`), **Attack At Full Charge** (off) |

All of them have:

| Setting | Default | What it does |
| --- | --- | --- |
| Time Between Attacks | `0.2` s | From one attack to the next, such as 0.075 for 800 rounds a minute. |
| Attack Speed | `1` | How fast it attacks, such as 1 times `Item.Stat.FireRate`. 2 halves Time Between Attacks and Time Between Bursts, and plays the attack's Animation twice as fast. |

The rate doesn't depend on the frame rate: a rifle fires 800 rounds a minute at 20 frames a second and at 200.

### 7.2 Costs

An attack goes off only when all its costs can be paid, and then pays them all.

| Cost | Uses up | Settings |
| --- | --- | --- |
| Ammo | Rounds, from a magazine or straight from what the user carries, such as arrows | **Rounds** (`1`), **From** (Magazine, or Spare Ammo), **Magazine** for the first, **Ammo** for the second |
| Heat | Nothing, but each attack warms the weapon up. At 1 it overheats, and can't attack until it's cool again | **Heat Per Attack** (`0.1`), **Cooling Per Second** (`0.5`), **Cooling Delay** (`0.5` s), **Cool Enough** (`0`) |
| Weapon Value | A number the weapon keeps, such as durability or fuel | **Value**, **Amount** (`1`), **Paid For** (Each Attack or Each Hit), **When Empty** (Can't Attack or Breaks) |
| Effect | Something of the user's, such as stamina, with an instant Gameplay Effect | **Effect**, **Paid From** |
| Use Up Item | The weapon itself, such as a grenade. A stack of items loses one. Without an inventory there is only one, so the weapon is gone after it | |

**A Weapon Value** starts at the number it has in the weapon's Stats, or on its item. With neither it's 0, so the attack never goes off.

**Paid From** is the attribute that must hold what the effect takes. It's needed when the effect works through another attribute, such as one that adds to Modular Vitals' `ModularStaminaSet.StaminaLoss`: set it to `ModularStaminaSet.Stamina`. Empty looks at the attributes the effect changes itself.

### 7.3 Deliveries

| Delivery | Reaches | Settings |
| --- | --- | --- |
| Trace | What the user aims at, at once, such as a bullet, pellets or a beam | **Rays** (`1`), **Range** (`5000`), **Radius** (`0`), **Max Targets** (`1`), **Muzzle Socket** (`Muzzle`) |
| Projectile | What something that flies runs into, such as an arrow, a rocket or a grenade | **Projectile**, **Count** (`1`), **Speed** (`0`), **Upward Angle** (`0`) and more: [12.2](#122-launching-one-from-a-weapon) |
| Swing | What a blade passes, such as a sword, claws or a fist | **Start Socket** (`BladeStart`), **End Socket** (`BladeEnd`), **Radius** (`5`), **Max Targets** (`0`): [13](#13-swings) |
| Area | Everyone in front of the user or around them, at once, such as a flamethrower or a ground slam | **Range** (`500`), **Angle** (`30`), **Blocked By Walls** (on), **Wall Channel** (Visibility), **Muzzle Socket** (none) |
| Self | The user, such as an injection. Set Who of its Hit Effects to The user or Anyone | |

Each ray of a Trace gives the whole Amount of the Hit Effects: 8 rays with an Amount of 12 do up to 96. All pellets on one target count as one hit.

A ray always goes through someone none of the Hit Effects is for, such as a friend when Who is Enemies. **Max Targets** is how many it can hit after each other, such as 2 for a bullet that goes through the first one. A wall stops it either way.

### 7.4 Spread

All zeros hits the middle every time.

| Setting | Default | What it does |
| --- | --- | --- |
| Angle | `0` | The most a shot strays from the middle, in degrees, for the first shot. |
| Added Per Attack | `0` | What each attack adds, in degrees. |
| Max Added | `0` | The most that can be added. |
| Recovery Per Second | `0` | How much of what was added goes away each second. |
| Recovery Delay | `0` s | Seconds after an attack before it starts to go away. |
| Recovers While | always | Tags the user must have or must not have for it to go away, such as `Weapon.Action.Aim`, so a weapon only settles while it's aimed. |
| Growth Per Second | `0` | Added each second while Recovers While doesn't let it go away, up to Max Added. 0 leaves it as it is until then. |
| Recovery Multipliers | empty | Change how fast it goes away while the user has a tag, such as 1.5 while crouching. Several multiply each other. |
| Multipliers | empty | Change the whole spread while the user has a tag, such as 0.3 with `Weapon.Action.Aim`. Several multiply each other. |

On the Weapon Component, **Get Spread** gives it for a crosshair, and **Get Focus** gives how steady the aim is: 1 once nothing is left of what was added.

An aim that settles while the player stands still takes four of these settings: [15.15](#1515-an-aim-that-settles).

### 7.5 Recoil

**View Kick** turns the player's view, and brings part of it back. An AI's aim doesn't move.

| Setting | Default | What it does |
| --- | --- | --- |
| Up | `0.5` | How far each attack turns the view up, in degrees, such as 0.6 times `Item.Stat.Recoil`. |
| Sideways | `0.1` | The most it turns to the left or right, by chance. |
| Kick Time | `0.05` s | How long the kick takes. |
| Recovery | `0.5` | How much of it comes back by itself, from 0 to 1. What the player corrected already doesn't come back twice. |
| Recovery Delay | `0` s | How long the view stays where the kick took it before that. |
| Recovery Time | `0.3` s | How long that takes. |
| Multipliers | empty | Change the kick while the user has a tag, such as 0.7 while crouching. |

Shaking the camera is the Use cue's job, so a player can turn that down without changing how the weapon aims.

### 7.6 A part of your own

Make a Blueprint child of one of these. It then shows in that list in every weapon asset. Each weapon has its own copies of its parts, so a part can keep things in variables.

| Child of | Override | Call |
| --- | --- | --- |
| Modular Weapon Trigger | On Pressed, On Released, On Tick, Get Charge | **Attack Once**, and **Finish** when nothing more goes off until the next press |
| Modular Weapon Cost | Can Pay, Pay, On Hit | |
| Modular Weapon Delivery | Deliver, On Tick, Stop | **Report Hits** with what it hit |
| Modular Weapon Recoil | Kick, On Tick | |

**Get Number** gives a number with its stat counted. **Get Weapon**, **Get User** and **Get Weapon Component** are there in all of them.

---

## 8. Animations

Draw, Put Away, an attack and a reload each have one Animation, and an attack has an Empty Animation too:

| Field | Default | What it does |
| --- | --- | --- |
| User Montage | none | Plays on the User Mesh, such as the first-person arms. It all takes as long as this does. |
| Weapon Animation | none | Plays on the weapon's own skeletal mesh at the same time, such as its slide moving back. A montage needs an Anim Class on that mesh, and a plain animation is for a mesh without one. |
| Speed | `1` | How fast it plays, such as 1 times `Item.Stat.ReloadSpeed`. 2 is twice as fast. |
| Time | `0` s | How long it takes without a User Montage. Good for trying a weapon before it has any animations. |
| Motion | nothing | Moves the whole weapon along with it, by a few numbers ([8.5](#85-motion)). |

Use one of them, several or all:

| Your game has | Use |
| --- | --- |
| Animated arms | User Montage for the arms, which carry the weapon along. Weapon Animation for what moves on the weapon, such as its slide |
| No arms, such as a first-person game that only shows the gun | Motion for the whole weapon, and Weapon Animation for what moves on it ([15.16](#1516-a-gun-without-arms)) |
| No animations yet | Time |

To add arms to a game that began without them, pick the User Montages, and clear the Motions and the Aim's Raised Pose. Then hang the weapon on a socket of the hand, with the **Attach Socket** of its Look, or of the item's mesh when it's an item, as a montage only moves what hangs on a bone. The rest of the weapon asset stays as it is.

### 8.1 Weapon Moment

Put a **Weapon Moment** notify in the User Montage where the thing itself happens:

| In | Happens there | Without the notify |
| --- | --- | --- |
| An attack | It goes off, such as a throw as the hand opens | At once |
| A reload, All At Once | The rounds go in | At the end |
| A reload, One At A Time | One round goes in, for each notify in the `Loop` section | At the end of each `Loop` |
| Draw | The weapon can be used, while the rest still plays | At the end |
| Put Away | The next weapon comes out | At the end |

A reload that is cut short before a round's moment in the table doesn't put that round in.

### 8.2 The meshes

The **User Mesh** needs an Anim Class whose graph has the montage's slot, and the skeleton the montage was made for. Otherwise the log says so, and Time counts instead.

A mesh whose **Visibility Based Anim Tick Option** is Only Tick Pose when Rendered stands still while nobody sees it, and so does its montage: an enemy around the corner never finishes a reload. The log says so once. Set it to **Only Tick Montages when Not Rendered** to keep its montages going and still save the rest.

### 8.3 Two weapons at once

Unreal plays one montage at a time in a slot group. With a pistol in each hand, the second shot's montage takes the place of the first one's, and the first shot still goes off on time. To see both, put the montages for the left and the right hand in slots of two different groups.

### 8.4 Time

Everything about weapons goes by the actor's own time, as its animations do: slow motion, a pause, and the actor's **Custom Time Dilation**. The rate of fire stays the same with a **Tick Interval** on the Weapon Component, such as for enemies far away.

### 8.5 Motion

Moves a weapon as a whole, without any animation. A Motion has a list of **Poses**, and the time back to the weapon's own place:

| Setting | Default | What it does |
| --- | --- | --- |
| Move | `0, 0, 0` | How far the weapon is from its own place, in centimeters: X to the front, Y to the right and Z up, as seen from what it's attached to, such as the camera. |
| Turn | `0, 0, 0` | How far it's turned around its own origin, in degrees: Y tips it up, Z turns it to the right, and X rolls it to the right. |
| Time | `0` s | When it's there, in seconds from the start. |
| Return Time | `0.2` s | How long it takes back to its own place once what it's for is over. |

A shot that jumps back and settles has two poses: at `0.05` s with a Move of `-4, 0, 1` and a Turn of `0, 5, 0`, and at `0.25` s with all zeros.

| Question | Answer |
| --- | --- |
| How does it get from pose to pose? | Smoothly, and never further than the poses say. Two in a row that are the same hold it there. |
| Where does it start? | Wherever the weapon is, so a quick next shot doesn't make it jump. With a pose at 0 seconds it's there at once, such as below the view for a Draw. |
| What happens after the last pose? | It stays there until what it's for is over, such as a reload, and then goes back within Return Time. |
| And for an animation that takes no time, such as a shot with a Time of 0? | It still goes through all of its poses, and then back. |
| What if something cuts it short? | It goes back from where it is. |
| Does Speed count? | Yes, for the times of the poses and for Return Time. |
| One round at a time? | It plays once for each round. With a User Montage, that's from its first Loop on. |
| And while aiming? | The Aim's **Raised Pose** comes on top. |

What's attached to the weapon moves along when it hangs on the same component and socket as the weapon's first mesh, or on the weapon itself.

### 8.6 The weapon's own Animation Blueprint

Some parts of a weapon have to stay where they are for longer than an animation, such as the slide of a pistol that is empty. That's a job for an Animation Blueprint on the weapon's mesh. Make one for its skeleton with the parent class **Modular Weapon Anim Instance**. Its graph can go by these:

| Variable or node | What it is |
| --- | --- |
| Rounds | The rounds in the first magazine |
| Is Empty | The first magazine is empty. A weapon without a magazine never is |
| Is Aiming | Whoever has the weapon aims |
| Get Weapon | The weapon itself, for everything else |

A mesh with an Anim Class only plays montages as its **Weapon Animation**, and only when its Anim Graph has the slot they play in. [15.17](#1517-a-slide-that-stays-back) has all of it for a pistol.

---

## 9. Cues and noise

### 9.1 Cues

What an attack looks and sounds like are Gameplay Cues. All of them are optional.

| Cue | Plays | At |
| --- | --- | --- |
| Use | Once for each attack, such as a shot's flash and sound | The muzzle |
| Charge | From when it starts to charge until it goes off or is called off | The muzzle |
| Loop | From the first attack until the user stops, such as a flamethrower's flame | The muzzle |
| Trail | Once for each ray of a Trace, such as a tracer | Where the ray ended |
| Hit | Wherever something was hit, a wall included. Not on someone none of the Hit Effects is for. A projectile plays its own Impact Cue instead ([12.5](#125-nodes-and-events)) | Where it hit |
| Empty | When the attack couldn't be paid for, once for each press | The muzzle |

What a cue gets in its parameters:

| Parameter | Holds |
| --- | --- |
| Location, Normal | The place, and the way the muzzle points or the surface faces |
| Target Attach Component | The weapon's mesh with the socket. For Hit, the component that was hit |
| Aggregated Source Tags | The weapon's tags, so one cue can play a quiet shot for a weapon with a suppressor |
| Physical Material | The surface, for Hit and Trail |
| Effect Context | The hit result, for Hit and Trail. For Trail its Trace Start is the muzzle |
| Instigator, Source Object | The user, and the weapon |

| Kind of cue | For |
| --- | --- |
| Burst or static | Use, Trail, Hit, Empty |
| Looping, or an actor | Charge, Loop. Turn on **Unique Instance Per Source Object** when two weapons can play the same one at once |

### 9.2 Noise

An AI with Unreal's hearing sense hears each attack.

| Setting | Default | What it does |
| --- | --- | --- |
| Loudness | `1` | How loud it is, such as 1 times `Item.Stat.Noise` for a suppressor that lowers it. 0 makes no noise. |
| Range | `0` | The furthest it's heard at a Loudness of 1, in centimeters. 0 leaves it to how far each AI hears. |

The noise is tagged with the action's tag, such as `Weapon.Action.Attack`, so an AI can tell a shot from a footstep.

---

## 10. Weapon Component

### 10.1 Setting it up

Add a **Modular Weapon** component to whoever uses weapons: the player, an enemy, a turret.

| Setting | Default | What it does |
| --- | --- | --- |
| Starting Weapons | empty | The weapons the actor starts with: the asset, its **Level**, and **Drawn** for one that starts out. |
| User Mesh | none | The mesh that plays the user's montages, by name or component tag, such as a first-person character's arms. Empty is the character's mesh. |
| Toggle Aim | off | One press aims and the next one stops, instead of holding. |
| Endless Spare Ammo | on | Spare ammo never runs out, as for most enemies. Magazines still empty. Off, rounds come out of the user's inventory, or else Spare Ammo. |
| Spare Ammo | empty | The rounds the actor has besides those loaded, by a magazine's Ammo. For a game without an inventory. |

The component starts on Begin Play with the owner's ability system. When that is on another actor, such as a player state, or comes later, call **Initialize With Ability System** once it's ready. **Uninitialize From Ability System** takes every weapon away and stops. End Play calls it.

When a player goes on in another body with the same ability system, such as after a death that leaves the old one lying around, call Uninitialize From Ability System on the old body first. Otherwise each press uses the weapons of both. The log says so.

### 10.2 Input

| Who presses | What to do |
| --- | --- |
| An ability system that starts abilities by input tag | Nothing: the actions have their Input Tag |
| One that only starts abilities of its own class by input tag, such as Lyra's | Change its C++ so it starts other abilities by input tag too. In Lyra that's each place where its ability system component casts an ability to `ULyraGameplayAbility` |
| Input of your own | Call **Start Action** when it's pressed, and **Stop Action** when it's released |
| An AI | The same. It aims at what its AI controller focuses on, so call **Set Focus** |

### 10.3 Having weapons

| Node | What it does |
| --- | --- |
| Equip Weapon | Gives the actor a weapon. **Drawn**, it's taken out in place of what is out |
| Unequip Weapon | Takes it away at once, without its Put Away. What it kept is gone with it |
| Switch To Weapon | Puts away what is out, then takes this one out. Called again meanwhile, the last call wins |
| Put Away Weapon | Puts it away, and keeps it. Without a weapon, everything that is out |
| Get Weapons, Get Drawn Weapon | Every weapon the actor has, and the one that is out |

| While switching from A to B | What happens |
| --- | --- |
| Switch To Weapon with C | A goes on being put away, and C comes out |
| Switch To Weapon with A | A comes back out |
| A stagger cuts A's Put Away short | B still comes out |

### 10.4 Using them

**Weapon** can be left empty in all of these.

| Node | What it does |
| --- | --- |
| Start Action | Starts an action, as pressing its input does. Returns whether it started, or waits to. False for an attack while the user doesn't meet its User Requirements, although it still goes off when they do within its Early Press Time |
| Stop Action | Lets go of it, as releasing its input does: an automatic weapon stops firing, and a charged shot goes off |
| Cancel Action | Ends it without what it was for, such as a drawn bow that's lowered again. Takes every action with a tag under it along |
| Can Start Action | Whether Start Action would start it now, for an AI that chooses between attacking and reloading. False for an empty gun, and while the user doesn't meet its User Requirements |

### 10.5 Numbers

**Weapon** can be left empty for the one that is out. With empty hands they return 0.

| Node | Returns |
| --- | --- |
| Get Stat | A stat of the weapon. 1 for one it doesn't have |
| Explain Stat | What made up Get Stat, a line for each part |
| Get Rounds, Get Magazine Size | The rounds in its first magazine, and how many fit |
| Get Spare Rounds | The rounds left to load, or to shoot for a weapon without a magazine. -1 when they never run out |
| Get Spread | How far its shots stray now, in degrees |
| Get Focus | How steady its aim is now, from 0 to 1: 1 once nothing is left of what was added to its spread. Always 1 for a weapon whose spread never grows |
| Get Charge, Get Heat | How far it's charged, and how hot it is, from 0 to 1 |
| Add Spare Ammo | Adds to Spare Ammo, such as from a pickup |

### 10.6 Events

| Event | Fires |
| --- | --- |
| On Weapon Equipped, On Weapon Unequipped | The actor got a weapon, or no longer has it |
| On Weapon Drawn, On Weapon Put Away | A weapon comes out, and is away. They come as a pair. What's attached to it goes along without events of its own |
| On Action Started, On Action Ended | Any action, with its tag. Interrupted says whether something cut it short |
| On Attack | An attack went off, whether it hits or not: once for each shot, swing or throw |
| On Hit | It landed on someone, once for each target, such as for a hit marker. A projectile's hits come here too, even once the weapon is away |
| On Ammo Changed | The rounds in a weapon, or those left for it, changed |
| On Empty | An attack couldn't go off because a cost couldn't be paid. Once for each press |

### 10.7 With an inventory of your own

Modular Inventory Weapons joins the plugin to Modular Inventory. For another inventory, turn **Endless Spare Ammo** off, and:

| It's made in | Do |
| --- | --- |
| Blueprint | Keep **Spare Ammo** up to date: call Add Spare Ammo when ammo is picked up. On Ammo Changed tells when a reload took some |
| C++ | Make a child of `UModularWeaponComponent`. Override `CountSpareAmmo`, the rounds the user has besides those loaded, and `TakeSpareAmmo`, which takes some and returns how many there were. Broadcast On Ammo Changed when ammo is picked up or dropped |

---

## 11. Aiming, and what can be hit

### 11.1 Where the user aims

| Who | From | Toward |
| --- | --- | --- |
| A player | Their camera, moved forward to the character when it's behind them | Where the camera looks |
| An AI | Its eyes | What its AI controller focuses on |
| Anything else | Override **Get Aim** on the Weapon Component | Such as a turret's barrel, or a cursor |

A Trace checks twice: from there to what it's on, and then from the muzzle to that point. So it hits what the crosshair is on, and never goes through a wall the weapon is behind.

### 11.2 The Weapon Channel

What blocks the project's **Weapon Channel** can be hit by a Trace and a Swing. Its default is Visibility, which Unreal's characters ignore, so give weapons a channel of their own:

1. **Project Settings > Engine > Collision > Trace Channels**, click **New Trace Channel**. Name it `Weapon`, with Default Response **Block**.
2. Open **Preset** below it. Set `Weapon` to **Ignore** in `Pawn`, `Spectator`, `Trigger`, `OverlapAll`, `OverlapAllDynamic`, `OverlapOnlyPawn`, `InvisibleWall`, `InvisibleWallDynamic` and `UI`.
3. **Project Settings > Plugins > Modular Weapons**: set Weapon Channel to `Weapon`.

| On a character | Response to `Weapon` | Why |
| --- | --- | --- |
| Mesh | Block | A shot lands on a bone, so hit zones work. Its Physics Asset needs a body there |
| Capsule | Ignore | Or every shot stops at the capsule, and there are no headshots |

A character whose mesh has no collision, such as a first-person player, needs a capsule that blocks the channel, or nothing can hit them.

---

## 12. Projectiles and explosions

### 12.1 Making one

Make a Blueprint child of **Modular Projectile**. Give it a mesh with the Collision Preset **NoCollision**, as its own **Collision** sphere is there for that, and set it up:

| Setting | Default | What it does |
| --- | --- | --- |
| When It Hits | Disappear | See below. |
| Max Targets | `1` | How many targets it can hit before that, such as 2 for an arrow that goes through the first one. A wall stops it either way. |
| Explosion | none | How it explodes, and what sets it off ([12.4](#124-explosions)). |
| Own Hit Effects | empty | What it does when no weapon launched it ([12.6](#126-without-a-weapon)). |
| Impact Cue | none | Plays where it hits something, such as an arrow's thud or a grenade's clink. |
| Explosion Cue | none | Plays where it explodes. |
| Collision | | The sphere it hits with. Set its Sphere Radius. |
| Movement | | Unreal's Projectile Movement: Initial Speed, Projectile Gravity Scale, Bounciness, Friction, and Rotation Follows Velocity for what points where it flies, such as an arrow. |
| Initial Life Span | `0` s | Unreal's own setting: after how many seconds it's gone. At 0, one that still flies after 60 seconds is gone all the same, such as a rocket that left the level. |

| When It Hits | What happens | Such as |
| --- | --- | --- |
| Disappear | It's gone, without its explosion | A bullet, a dart |
| Explode | It explodes there | A rocket |
| Stick | It stays in what it hit, on the bone it hit, and moves along with it. When that is gone, one with an explosion goes off, and any other is gone too | An arrow, a sticky charge |
| Bounce | It bounces off, as Movement's Bounciness and Friction say, until it lies still. Then it moves along with what it lies on, such as an elevator | A grenade |

**Once it sticks or lies still,** nothing that moves bumps into it, such as a character, a car or a door. Traces find it as before, on the channels its Collision blocks. Attacks go through it, unless it has a Hit Receiver ([15.5](#155-a-mine)).

### 12.2 Launching one from a weapon

Set the attack's Delivery to **Projectile**:

| Setting | Default | What it does |
| --- | --- | --- |
| Projectile | none | Your Blueprint, such as `BP_Projectile_Grenade`. |
| Count | `1` | How many each attack sends. |
| Speed | `0` | How fast it starts, in centimeters a second. 0 keeps Movement's Initial Speed. |
| Charge Changes Speed | off | An attack that isn't fully charged also starts it slower, such as the arrow of a half-drawn bow. |
| Upward Angle | `0`° | Starts it this far above where the user aims, such as 10 for a throw. |
| Explosion Radius | `0` | How far its explosion reaches, such as 500 times `Item.Stat.BlastRadius`. 0 keeps the projectile's own. |
| Muzzle Socket | `Muzzle` | The socket on the weapon's mesh it's seen to leave from. |

```
A bow is let go
├── the arrow starts at the muzzle, where the player sees it
│   └── with a wall in between, it starts in front of that wall instead
├── it flies toward what the user aims at, or 100 meters out when that's nothing
├── the attack's Spread lets it stray, and Upward Angle raises it
├── it takes a copy of the Hit Effects along, with their stats counted
└── what changes on the weapon from then on doesn't change it
```

Its hits come to the Weapon Component's **On Hit**, and to costs that are Paid For Each Hit, also when the weapon was put away or used up meanwhile, such as the last grenade. Who goes by the team its user had at the launch, so it still spares their friends when they died meanwhile.

### 12.3 What it meets

| It meets | Without an explosion | With one |
| --- | --- | --- |
| A target | The Hit Effects, once for each target. After Max Targets, When It Hits | Nothing yet, as the explosion does the Hit Effects. After Max Targets, When It Hits |
| Someone none of its Hit Effects is for, such as a friend when Who is Enemies | It goes through them | It goes through them |
| A wall | When It Hits | When It Hits |
| Its user, its Owner, and what they carry | It goes through | It goes through |

**At a character** it meets their capsule first. It then looks along its flight for the body behind it, so hit zones count, and an arrow sticks in the arm and not in the air. Their mesh has to block the Weapon Channel for that ([11.2](#112-the-weapon-channel)). Where nothing of the body is behind the capsule, it hits them there, without a hit zone.

**By Distance** counts from where it was launched to where it hits, in a straight line.

### 12.4 Explosions

| Setting | Default | What it does |
| --- | --- | --- |
| Radius | `0` | How far it reaches. 0 doesn't explode, unless a weapon's Explosion Radius gives it one. |
| After Seconds | `0` | Explodes this many seconds after it was launched, such as a grenade. 0 never does. |
| When Near | `0` | Explodes when a character or another pawn its Hit Effects work on comes this near, such as a mine. Without Hit Effects, any of them sets it off. Its user never does. 0 never explodes this way. |
| Arming Time | `1` s | Seconds after it was launched before When Near counts, so whoever places a mine can step away. |
| Blocked By Walls | on | Leaves out whoever is behind something that blocks Wall Channel. |
| Wall Channel | Visibility | What counts as a wall. |
| Loudness | `1` | How loud the blast is to an AI. 0 makes no noise. |

It's a blast as in [4.8](#48-blasts): everyone in reach gets one hit, and a curve in the Hit Effects' **By Distance** makes it weaker further away. It can hurt its user when Who is Anyone. At a wall or a door it starts on the side the projectile is on, so with Blocked By Walls it never reaches through, however thin that is.

```
It explodes, whatever set it off, and only once
├── the Hit Effects, and On Hit for each target
├── the Explosion Cue, and the noise
├── On Exploded
└── it's destroyed
```

### 12.5 Nodes and events

| Node | What it does |
| --- | --- |
| Explode | Explodes now, such as from a detonator, or when it's shot |
| Launch | Sends it off, or sends it another way ([12.7](#127-launching-one-again)) |
| Get Hit Source, Get Hit Effects | Who launched it and with what, and what it does to whoever it hits |

| Event | Fires |
| --- | --- |
| On Impact | It hit something, a wall included. Without an explosion its Hit Effects are applied by now. With one, they come when it explodes. A bounce counts only above 50 centimeters a second into the surface, so a grenade that rolls doesn't rattle |
| On Exploded | It exploded, after its Hit Effects. It's destroyed right after. To let a trail fade, detach it here or in On Impact |

| Cue | Raw Magnitude holds |
| --- | --- |
| Impact Cue | How fast it went into the surface, in centimeters a second, such as for a soft or a loud clink |
| Explosion Cue | How far the explosion reaches, in centimeters, such as for its size |

### 12.6 Without a weapon

A dart from a trap, or a fireball from an ability, needs no weapon: spawn the projectile, and it flies ahead at Movement's Initial Speed with its **Own Hit Effects**. The credit goes to its Instigator, or else to its Owner. For another direction or other Hit Effects, call **Launch** on it.

**One that is held before it's thrown** is attached to the hand, with Movement's **Auto Activate** off. **Launch** detaches it and sends it off. After Seconds already counts while it's held, and starts again with the launch.

### 12.7 Launching one again

**Launch** can send one that flies, sticks or lies still another way, such as a parried arrow, an axe that comes back, or a grenade that's kicked. It works in the middle of a hit too, such as in On Impact.

| What | With the new launch |
| --- | --- |
| Whoever it's in or right at | It goes through them on its way out. Once it's clear of them, it can hit them again |
| Its user | Whoever its Source names. The credit is theirs, and Who goes by their team |
| The attack it came from | With the same user and the same weapon, On Hit and costs that are Paid For Each Hit still hear of its hits. Otherwise they don't |
| Max Targets, By Distance, After Seconds, Arming Time, and the Initial Life Span | Start again |

---

## 13. Swings

A **Swing** hits what passes between two sockets as they move: a sword, a club, claws or a fist.

| Setting | Default | What it does |
| --- | --- | --- |
| Start Socket | `BladeStart` | One end: a socket on the weapon's mesh, or a bone or socket of the user, such as for claws. |
| End Socket | `BladeEnd` | The other end. The same as Start Socket is a single point, such as a fist. |
| Radius | `5` | How far it reaches around the line between the two sockets, in centimeters: half its thickness. |
| Max Targets | `0` | How many targets one swing can hit. 0 is everyone it passes. With a stat that makes a higher number smaller, it's still at least 1. |

### 13.1 When it can hit

| The attack's Animation has | The blade can hit |
| --- | --- |
| A User Montage with a **Weapon Swing** notify | From the notify's start to its end |
| A User Montage without that notify | For as long as the montage plays |
| No User Montage | For its Time |

- Two Weapon Swings in one montage are two swings, and each can hit everyone once. Two that overlap count as one.
- With a **Weapon Moment** in the montage too, nothing before it hits.
- **Cut short, it hits nobody more,** such as by a stagger, by Cancel Action, by another montage in the same slot, or because the weapon is put away. Letting go of the input doesn't cut it short.
- **The next attack cuts it short too.** It can start once Time Between Attacks is over, so give that at least as long as the swing takes.

### 13.2 What it hits

| It meets | What happens |
| --- | --- |
| A target | The Hit Effects, once in each swing, where the blade first touches them. Hit zones count, and By Distance counts from the user's eyes |
| Several at once | The nearest to the user comes first |
| A target behind a wall | Nothing. A wall between the user's eyes and that place protects them, until the blade reaches around it. Another target in between doesn't protect |
| A wall | The Hit cue, once in each swing. The swing goes on |
| Someone none of the Hit Effects is for | Nothing, not even a cue |
| The user, and what's attached to them | Nothing |

Between two frames, the blade follows the arc and not a straight line, so a fast swing hits the same at 20 frames a second as at 144. A single point, such as a fist, goes around as far as its socket turns.

Something without eyes, such as a trap, sees from its blade: a wall protects a target when it's between them and the Start Socket as the blade gets there.

**Nobody has to see it.** Unreal doesn't move the bones of a mesh that isn't on the screen. While a swing can hit, the mesh with its sockets moves them all the same, such as for an enemy behind the player, and gets its own setting back after.

### 13.3 In an ability of your own

The task **Weapon Swing** checks between two sockets until it or the ability ends. When you end it with **End Task**, the blade's way until then still counts. When the ability ends or is canceled, nothing more does. Its **On Hit** fires once for each target, and for each wall. It knows no Hit Effects, so it tells of friends too. Give its result to **Apply Weapon Hits** to do something to them.

---

## 14. Widgets

All three are in `ModularWeaponsUI`. Create a Widget Blueprint with one of them as the parent class, and add it to your HUD. They follow the owning player from pawn to pawn, and never take a click from what's behind them.

### 14.1 Modular Crosshair Widget

Shows where the weapon's shots can land, and opens as they stray further. Put it in the middle of the screen. Make it from a dot and four lines, or from one image whose material draws any other shape, such as a ring.

| Named widget | What it is |
| --- | --- |
| `Dot` | The middle. Any widget, such as an Image |
| `TopLine`, `BottomLine`, `LeftLine`, `RightLine` | The four lines. Center all of them in the layout: the widget moves them apart |
| `Reticle` | An Image whose material draws the crosshair, explained below |

Every part is optional. Give them a dark outline, so they can be read against bright and dark places. For the outline of a **Rounded Box**, turn on **Use Brush Transparency** in its Outline Settings. Without it, Unreal doesn't fade the outline along, and it stays on the screen.

| Setting | Default | What it does |
| --- | --- | --- |
| Show While | empty | Tags the pawn and its weapon must have or must not have for it to show while a weapon is out. Must have `Weapon.Action.Aim` shows it only while aiming. Empty shows it whenever a weapon is out. |
| Gap | `6` | How far each line is from the middle with no spread, in pixels on a screen 1080 high. |
| Reticle Material | none | What the Reticle shows here, such as another material for each kind of weapon. With none, it's the one the image has in the designer. |
| Focus Time | `0` s | How long the material's `Focus` takes from 0 to 1, such as 0.1 to let the crosshair snap together. It's back at 0 at once, such as with the next shot. |
| View Angle | `0`° | 0 goes by the player's camera, so the crosshair always shows where shots can land. Another number shows the spread as a camera with that Field of View would, so the crosshair stays as it is while the camera zooms in. |
| Fade Time | `0.1` s | How long it takes to show or to go away. |
| Fade Easing | Linear | How it speeds up and slows down as it fades in, such as Ease Out for a quick start. It fades out the same way backwards. |
| Preview Spread | `1.5`° | The spread that the designer shows the lines for. A Reticle shows its material there as it is. Editor only. |

| Node or event | What it does |
| --- | --- |
| Set Crosshair Color, Set Crosshair Size | Tints it, and scales it. How far the lines are apart still shows where shots can land |
| Set Show Dot | Whether the crosshair has a dot: the widget named `Dot`, and one that a Reticle draws. Off wins over Set Always Show Dot |
| Set Always Show Dot | Keeps the widget named `Dot` shown all the time, even with empty hands. A dot that a Reticle draws comes and goes with it |
| Is Crosshair Shown | Whether it shows now, or fades in |
| On Crosshair Shown Changed (event) | It starts to show or to fade out, such as for an animation of its own |

**A material that draws it.** Name an Image `Reticle`, and give it a material with the Material Domain **User Interface**. The widget tells it what to draw with three **Scalar Parameters**, all the time. Add those you need, with exactly these names:

| Parameter | What it is |
| --- | --- |
| `Spread` | How far from the middle shots can land, as a part of the image's width: 0 is the middle, and 0.5 is the image's edge |
| `Focus` | 1 while the weapon is as accurate as it gets, and 0 otherwise. In between for Focus Time |
| `Dot` | 1 with a dot, and 0 without one, as Set Show Dot says |

- **Draw it in white.** The image is multiplied by the color of Set Crosshair Color, and it fades by itself.
- **Make the image large enough.** Nothing is drawn beyond its edge, so its Image Size has to be wider than the widest spread.

A ring as wide as the spread is one **Custom** node with the Output Type CMOT Float 1, into **Opacity**, and white in **Final Color**. With Substrate on, the pin is called **Opacity Override**. Its inputs are `UV`, from a TexCoord, and `Spread`, from the Scalar Parameter:

```
return 1 - smoothstep(0.002, 0.004, abs(length(UV - 0.5) - Spread));
```

**One for each kind of weapon.** Place the same crosshair once for each. In its **Show While**, add the tag of its weapon, such as `Weapon.Type.Shotgun`, and give it a **Reticle Material** of its own.

**For the player's settings.** Accessibility guidelines ask for a choice of crosshair colors and designs, and a dot that is always there helps some players against motion sickness:

| The player picks | Do |
| --- | --- |
| A crosshair while aiming, and nothing otherwise | Show While: must have `Weapon.Action.Aim` |
| A crosshair while aiming, and a dot all the time | The same, and **Set Always Show Dot** |
| A crosshair without a dot | **Set Show Dot**, off |
| No crosshair | Set the widget's own Visibility to Collapsed |

### 14.2 Modular Hit Marker Widget

| Name an animation | It plays when |
| --- | --- |
| `HitAnimation` | A hit of the player's weapons does damage or healing |
| `ZoneAnimation` | The same in a hit zone whose Multiplier is above 1, such as a head, in place of the other one |

Make the marker invisible in the designer, and let the animation show it: at its end, everything goes back to how the designer has it. One shot that hits several targets plays it once, and a head among them wins.

**On Hit Landed** fires for each target, such as for a sound, or for the number with **Get Hit Damage**.

### 14.3 Modular Weapon Ammo Widget

Shows the rounds of the weapon that is out, and hides for one that uses no ammo, such as a knife.

| Part | Default | What it is |
| --- | --- | --- |
| `AmmoText` | | A Text Block with that name |
| Ammo Format | `{Rounds} / {Spare}` | What it says. `{Size}` is how many fit. For a weapon without a magazine, such as a bow, it's `{Spare}` alone |
| Endless Text | `∞` | What `{Spare}` says when rounds never run out |
| On Ammo Shown (event) | | The numbers changed, or another weapon came out: Weapon, Rounds, Magazine Size, and Spare, which is -1 when they never run out |

### 14.4 Compile checks

Each of the three warns when its Blueprint would show nothing, such as an ammo widget without `AmmoText` that doesn't use On Ammo Shown either. For a Blueprint made from your own C++ child, it's only a note. The crosshair also warns about a Reticle Material without an Image named `Reticle`.

---

## 15. How-to guides

The weapons start from **Add > Weapons**, and the steps name only what's different from there. `GE_Damage` and `GE_Heal_Hit` are the effects of [4.1](#41-one-effect-for-every-weapon).

The amounts here are plain numbers. With the tag `Item.Stat.Damage` in your project, the Hit Effect of a new weapon has that as its **Amount Stat**. Clear it for a plain number, or keep it and put the damage into the weapon's **Stats**.

### 15.1 An automatic rifle

1. **Add > Weapons > Gun**.
2. Attack › **Trigger**: pick **Hold**, with Time Between Attacks `0.1`, which is 600 rounds a minute.
3. **Spread**: Angle `0.5`, Added Per Attack `0.3`, Max Added `3`, Recovery Per Second `6`. The first shot is exact, and held fire strays.
4. If each shot has a montage, leave the Weapon Moment out of it, so every shot goes off at once ([20](#20-known-limits)).

For bursts, pick **Burst** instead.

### 15.2 A healing pistol

One shot, two things to do. In the Attack's **Hit Effects**:

| Effect | Amount | Counts As | Who | Use Hit Zones |
| --- | --- | --- | --- | --- |
| `GE_Heal_Hit` | 30 | Healing | Friends | off |
| `GE_Damage` | 10 | Damage | Enemies | on |

Who goes by teams, which take C++ ([4.7](#47-who)). Without them, use each one's Target Requirements, such as must have `Character.Type.Survivor`.

To heal the user with the same tool, add a second Attack:

| Setting | Value |
| --- | --- |
| Tag | `Weapon.Action.Attack.Self` |
| Input Tag | One of its own |
| Trigger | Press |
| Costs | The same Ammo cost as the first, if it takes a round too |
| Delivery | Self |
| Hit Effects | `GE_Heal_Hit`, Amount 30, Counts As Healing, Who **The user** |

### 15.3 A flamethrower

1. **Add > Weapons > Gun**. Remove its Aim. It starts with 12 rounds, and ten attacks a second use one each: raise the magazine's **Size**, such as to 100. For a tank that never runs empty, remove the Ammo cost, the magazine and the Reload.
2. **Trigger**: Hold, with Time Between Attacks `0.1`.
3. **Delivery**: Area, with Range `600`, Angle `15`, and Muzzle Socket `Muzzle`, so the flame reaches out from the nozzle.
4. **Hit Effects**: `GE_Damage` with a small Amount, such as 3, and the Kind `Damage.Type.Fire`. A second one can set fire to them ([15.9](#159-fire-that-keeps-burning)).
5. **Cues › Loop**: the flame. It starts with the first attack and ends when the input is let go.
6. Remove the Recoil.

### 15.4 A grenade

The projectile, a Blueprint child of **Modular Projectile** named `BP_Projectile_Grenade`:

| Setting | Value |
| --- | --- |
| A Static Mesh component | The grenade, with the Collision Preset NoCollision |
| When It Hits | Bounce |
| Explosion › Radius | `500` |
| Explosion › After Seconds | `3` |
| Movement › Bounciness, Friction | `0.3`, `0.4` |
| Impact Cue, Explosion Cue | A clink, and the blast |

The weapon, with **Add > Weapons > Thrown Weapon**:

1. **Delivery › Projectile**: `BP_Projectile_Grenade`.
2. **Hit Effects**: `GE_Damage`, Amount `100`, and Who **Anyone** if it can hurt whoever threw it. In **By Distance**, a curve from 1 at 0 to 0.2 at 500 makes it weaker further away.
3. **Animation › User Montage**: the throw, with a **Weapon Moment** where the hand opens.

A smoke grenade has no Hit Effects. Its Blueprint makes the smoke in **On Exploded**, and it still needs a Radius to explode at all.

### 15.5 A mine

As the grenade, with these differences:

| Setting | Value |
| --- | --- |
| When It Hits | Stick, so it stays where it's put |
| Explosion › After Seconds | `0` |
| Explosion › When Near | `150` |
| Explosion › Arming Time | `1`, so whoever sets it can step away |
| The delivery's Speed | A small one, such as `300`, so it lands near the feet |

- **Whom it's for:** When Near goes by its Hit Effects. With Who **Enemies**, a friend can walk past.
- **To let it be shot,** add a **Modular Hit Receiver** to the projectile's Blueprint, and call **Explode** from its On Hit Received. Shots reach it when weapons have a channel of their own ([11.2](#112-the-weapon-channel)), and other projectiles when their Collision has the same **Object Type** as its own, as it has from the start. Without a Hit Receiver, every attack goes through it.
- **For a remote detonator,** set When Near to 0. In the projectile's Begin Play, add it to a list its user keeps (Get Hit Source › User). The detonator calls **Explode** on each.

### 15.6 A bow

1. **Add > Weapons > Bow**.
2. **Costs › Ammo › Ammo**: what it shoots, such as `Item.Ammo.Arrow`.
3. **Delivery › Projectile**: a child of Modular Projectile with When It Hits **Stick**, and in Movement **Rotation Follows Velocity** on and a Projectile Gravity Scale such as `0.5`. Point its mesh along the X axis.
4. In that Blueprint's Class Defaults, set **Initial Life Span**, such as 30 seconds. Otherwise arrows stay for as long as what they stick in.
5. On the Weapon Component, turn **Endless Spare Ammo** off, and give the archer arrows in **Spare Ammo**.

**Get Charge** is how far it's drawn, such as for the anim layer. To let the player lower it without a shot, call **Cancel Action**.

### 15.7 A knife or a sword

1. On the weapon's mesh, add the sockets `BladeStart` and `BladeEnd`: at the handle's end of the blade, and at its tip. A static mesh can have sockets too.
2. **Add > Weapons > Melee Weapon**. For claws or a fist, put bones of the user in Start Socket and End Socket instead.
3. With the tag `Item.Stat.Durability` in your project, it loses 1 of that with each hit. Put the number it starts with into **Stats**, such as 100, or remove its Weapon Value cost.
4. To see it in the hand, set its **Look** to an Actor Blueprint with the mesh ([5.3](#53-look)). A weapon that's an item has the mesh in its item instead.
5. **Animation › User Montage**: the swing. Add a **Weapon Swing** notify over the frames in which the blade cuts.
6. Set **Trigger › Time Between Attacks** to how long the swing takes, or more. With less, a quick next press cuts the swing short before it hits.

**A heavy attack** is a second Attack with a montage of its own:

| Setting | Value |
| --- | --- |
| Tag | `Weapon.Action.Attack.Heavy` |
| Input Tag | One of its own |
| Trigger | Press, with a Time Between Attacks at least as long as its swing |
| Delivery | Swing, with the same sockets |
| Hit Effects | `GE_Damage`, Amount 2.2 with the Amount Stat `Item.Stat.Damage` |

One swing hits everyone at most once. Two Weapon Swings in one montage are two swings, unless they overlap.

### 15.8 Send a projectile back

In a Blueprint child of the Modular Hit Receiver, override **Modify Hit**:

```
Modify Hit
└── do they parry, and is the hit's Source › Causer a Modular Projectile?
    ├── yes: Launch on it
    │        ├── Source:       its Get Hit Source, with User set to this component's owner
    │        ├── Hit Effects:  its Get Hit Effects
    │        └── Velocity:     its own speed, toward whoever shot it
    │        and return false, so it does nothing to them
    └── no:  return the parent's answer
```

It belongs to them from then on: it can hit whoever shot it, the credit is theirs, and the first weapon hears no more of it. A projectile with an explosion doesn't run Modify Hit when it touches them, as only its blast is a hit. Call Launch on that one from the **Event Hit** of whoever parries, or of their shield.

### 15.9 Fire that keeps burning

`GE_Burning`:

| Setting | Value |
| --- | --- |
| Duration Policy | Has Duration, such as 5 seconds |
| Period | `1` |
| Modifier | As in `GE_Damage`: the attribute damage goes to, Add (Base), Set By Caller with `Hit.Amount` |
| Stacking | Aggregate by Target, Stack Limit Count `1`, and a duration that refreshes, so one fire burns at a time |

In the weapon's Hit Effects, or a trap's: Effect `GE_Burning`, Amount `4`, Kinds `Damage.Type.Fire`, Chance `0.3`, and Use Hit Zones off. That's 4 damage each second. The target's resistances count once, as the fire starts.

### 15.10 An enemy with a gun

1. The enemy needs an Ability System Component, and a **Modular Weapon** component with the gun in **Starting Weapons**, **Drawn** on. Leave **Endless Spare Ammo** on: they still reload, and never run dry.
2. In the weapon asset, set **Look**: an Actor Blueprint with the gun's mesh, and the hand's socket in Attach Socket.
3. Turn on **Reload When Empty** in its Attack.
4. In the AI, such as a Behavior Tree task: **Set Focus** to the player, then **Start Action** with `Weapon.Action.Attack`, wait for how long they should fire, and **Stop Action**.

| To | Do |
| --- | --- |
| Let them miss more than the player does | In the attack's Spread › Multipliers, add a tag your enemies have, such as `Character.Type.Monster` with 3 |
| Choose between firing and reloading | Ask **Can Start Action** |
| Let them hear the player | Give their AI Perception the **Hearing** sense. Each attack is a noise ([9.2](#92-noise)) |
| Let them reload around the corner | Their mesh's Visibility Based Anim Tick Option: Only Tick Montages when Not Rendered ([8.2](#82-the-meshes)) |

### 15.11 A weapon that gets better

| What gets better | Do |
| --- | --- |
| This weapon, by its level | In **Stats**, give the stat a curve, and the weapon a **Level** in Starting Weapons or Equip Weapon |
| This one copy, by its attachments and upgrades | Give them stats, with Modular Inventory and Modular Inventory Weapons |
| Everything the player does | An endless effect on **Damage Dealt** ([4.5](#45-bonuses-and-resistances)). Your game saves which perks they have |
| The whole game, such as for a new game plus | An effect on the enemies' **Damage Taken**, or on the player's |

### 15.12 A gun that only fires while aiming

1. In the Attack, **User Requirements**: must have `Weapon.State.Aimed`. The user has that tag once the weapon is up.
2. In the Aim, **Raise Time**: how long that takes, such as `0.3`. With 0, it's up at once.
3. In the crosshair, **Show While**: must have `Weapon.Action.Aim` ([14.1](#141-modular-crosshair-widget)).

A press without aiming does nothing. One that comes a moment before the weapon is up waits for it, up to the trigger's **Early Press Time**.

### 15.13 A barrel that explodes

An Actor Blueprint with a mesh and a **Modular Hit Receiver**:

```
On Hit Received
└── Do Once
    ├── Apply Hit In Radius
    │   ├── Center:       Get Actor Location
    │   ├── Radius:       400
    │   ├── Hit Effects:  GE_Damage, Amount 80
    │   ├── Causer:       Self
    │   └── User:         the hit's Source › User, so whoever shot the barrel gets the credit
    └── Destroy Actor
```

### 15.14 A fall that hurts

In the character, from **On Landed**: **Apply Hit To Target** with Self as both Target and Causer, and the damage for that height as **Strength** times an Amount of 1. Set Who of its Hit Effect to **The user** or **Anyone**, as the default leaves out whoever is behind a hit.

### 15.15 An aim that settles

The spread starts wide, closes while the player aims and stands still, and opens again when they walk or shoot.

1. Give the character a tag while they move, such as `Character.State.Moving`. The plugin has none of its own for that.
2. In the Attack, **Spread**:

| Setting | Value |
| --- | --- |
| Angle | `0`, so a settled weapon hits the middle |
| Added Per Attack, Max Added | `1` each, so a shot opens it all the way |
| Recovery Per Second | `1.5`, so it closes in two thirds of a second |
| Recovery Delay | `0.4` |
| Recovers While | Must have `Weapon.Action.Aim`, must not have `Character.State.Moving` |
| Growth Per Second | `4`, so it opens in a quarter of a second |
| Recovery Multipliers | Your tag for crouching, with `1.5` |

The crosshair shows it without any further steps, as it goes by the spread. To show the moment it's settled, draw it with a material that goes by `Focus` ([14.1](#141-modular-crosshair-widget)). To reward a steady shot, ask **Get Focus** in **On Attack**: it still tells how steady the aim was for that shot.

### 15.16 A gun without arms

For a first-person game that only shows the gun. Attach it to the camera, or to something that moves with the view, and give each of its animations a **Motion** ([8.5](#85-motion)). These numbers are a start for a pistol:

| In | Time of the animation | Pose at | Move | Turn |
| --- | --- | --- | --- | --- |
| Draw | `0.4` | 0 s, and 0.4 s with all zeros | `0, 0, -25` | `0, -30, 0` |
| Put Away | `0.3` | 0.3 s | `0, 0, -25` | `0, -30, 0` |
| Attack › Animation | `0` | 0.05 s, and 0.25 s with all zeros | `-4, 0, 1` | `0, 5, 0` |
| Attack › Empty Animation | `0.5` | 0.15 s, and 0.4 s with all zeros | `0, 0, 0` | `0, -2, 0` |
| Reload | `2` | 0.4 s | `0, 0, -20` | `0, -35, 0` |

In the Aim, a **Raise Time** of `0.25` and a **Raised Pose** with a Move such as `5, -10, 4` bring it closer to the eye.

What moves on the gun itself, such as its slide, is its **Weapon Animation**, beside the Motion.

### 15.17 A slide that stays back

For a pistol whose slide stays back while it's empty:

1. **Add > Animation > Animation Blueprint**. Pick the weapon's skeleton, and **Modular Weapon Anim Instance** as its parent class.
2. In its Anim Graph, connect **Local Space Ref Pose**, then **Slot 'DefaultSlot'**, then **Transform (Modify) Bone**, then the **Output Pose**. Unreal adds the nodes in between by itself.
3. Select Transform (Modify) Bone:

| Setting | Value |
| --- | --- |
| Bone to Modify | The slide |
| Translation Mode, Translation Space | Replace Existing, Parent Bone Space |
| Translation | Where the slide is when it's back |
| Rotation Mode, Scale Mode | Ignore |
| Alpha Input Type | Bool Value. Connect **Is Empty** to its pin |

4. Set the Animation Blueprint as the **Anim Class** of the weapon's mesh.
5. Make a montage of each of its Weapon Animations, and pick those in the weapon asset, as a mesh with an Anim Class plays nothing else. Set the Blend Time of a montage's **Blend In** and **Blend Out** to 0 for a slide that is back at once.

---

## 16. Debugging and testing

### 16.1 Console commands

For the local player's pawn, in every build but shipping. Type them into the console, opened with the backquote key (`` ` ``).

| Command | What it does |
| --- | --- |
| `ModularWeapons.Debug 2` | Draws each shot, swing, area, flight and explosion for this many seconds: red where it reaches someone, white otherwise. 0 ends it. |
| `ModularWeapons.List` | Logs each weapon: whether it's out, its level, its rounds, and which of its actions run or can start. |
| `ModularWeapons.EndlessAmmo` | No attack uses up rounds. 1 turns it on, 0 off, and nothing flips it. |
| `ModularDamage.Log 1` | Logs how each hit is worked out, a line for each step. 0 ends it. |

### 16.2 Data validation

Right-click a folder › **Validate Assets**, or save the asset. What it finds are warnings, but for the notes about a projectile's Explosion.

| Where | What it finds |
| --- | --- |
| Weapon asset | Stats, Magazines or Actions with an empty entry, or with two of the same name |
| Weapon asset | A magazine without Rounds or with a Size of 0, no Actions, a Look without an Actor |
| Every action | An empty Tag, a montage that loops forever where it has to end, a Speed of 0 |
| Every number | A Value of 0 times a stat, which is always 0 |
| Attack | No Trigger, no Delivery, no Hit Effects, an empty cost |
| Attack | A Hit Effect that never works: a Chance of 0, one only for the user on a Trace or a Swing, one not for the user on Self |
| Attack | Spread settings that do nothing without another one, or spread that never goes away |
| Attack | An Empty Animation without a cost that could stop the attack |
| Attack | A Charge, Loop, Trail, Hit or Empty cue that this attack never plays |
| Attack | Reload When Empty without a Reload that fills that magazine |
| Trigger | Time Between Attacks 0 on Hold or Burst, an Attack Speed or Charge Time of 0 |
| Costs | One that takes nothing, or one that can never be paid |
| Trace, Swing | A Weapon Channel that Unreal's characters let through |
| Projectile delivery | No Projectile, a Count of 0, no speed at all, Charge Changes Speed without a Charge trigger, an Explosion Radius for a projectile that nothing sets off |
| Swing | An empty socket, no time to swing in, a Weapon Moment that comes after the swing, a Time Between Attacks that is over before the swing |
| A projectile's Blueprint | A mesh with collision of its own, or one that disappears at the first thing it touches, before its Explosion |
| A projectile's Blueprint, as a note | An Explosion with something to set it off and no Radius, or with a Radius and nothing to set it off |
| Reload | One At A Time with a montage that has no Start, Loop or End section |
| Weapon Component | A stat its weapons use that's in none of their Stats, a value or magazine that can never be filled, two weapons that start out and share an Input Tag |
| Hit Receiver | A zone without a tag, or without Bones and Components, and a name in two zones |

The widgets are checked as they compile ([14.4](#144-compile-checks)).

### 16.3 Other tools

| Tool | How |
| --- | --- |
| Where a number comes from | **Explain Stat** on the Weapon Component returns a line for each part of it, to print |
| Log | Categories `LogModularWeapons`, with messages that start with `[Weapons]`, and `LogModularDamage` with `[Damage]`. Each message says what to do, and comes once for each asset |
| Automation tests | **Tools › Session Frontend › Automation**, filter `ModularWeapons` or `ModularDamage`, tick and run. Command line: `UnrealEditor-Cmd.exe YourProject.uproject -ExecCmds="Automation RunTests ModularDamage+ModularWeapons; Quit" -unattended -nullrhi` |

The tests build a small world of their own for each check, so they need none of your assets. The tags they use have `Test` in their names. The editor lists those among yours, and a packaged game doesn't have them.

| Group | Checks |
| --- | --- |
| `ModularDamage` | Hits: who they work on, bonuses and resistances, hit zones, blasts, blocking and parrying, and hits that set off hits |
| `ModularWeapons` | Weapons: their numbers, triggers, costs, reloads, switching, aiming, projectiles, explosions, swings, animations, cues, validation and the console commands |
| `ModularWeapons.UI` | The three widgets |

---

## 17. Save data

An item that is a weapon keeps its own numbers, and your inventory saves them. For weapons that aren't items:

| Node | What it does |
| --- | --- |
| Get Snapshot | Every weapon with its level, what it keeps, such as its rounds, and whether it's out, and the spare ammo |
| Apply Snapshot | Gives them back, in place of those the actor has. No Draw plays |

```
Saving
└── your SaveGame object's variable of type Modular Weapons Snapshot = Get Snapshot
Loading, once the character has its ability system
└── Apply Snapshot with that variable
```

Heat, a charge and projectiles in flight aren't saved.

---

## 18. Troubleshooting

**Weapons**

| Symptom | Cause | Fix |
| --- | --- | --- |
| Nothing happens when fire is pressed | The ability system doesn't start abilities by input tag, or only its own class | [10.2](#102-input). `ModularWeapons.List` says whether the attack can start |
| The weapon can't be used after it's drawn | Its Draw never reaches its Weapon Moment or its end | Data validation finds a montage that loops. The User Mesh needs an Anim Class ([8.2](#82-the-meshes)) |
| A shot does nothing to a character | Their mesh doesn't block the Weapon Channel, or their capsule stops the shot first | [11.2](#112-the-weapon-channel). `ModularWeapons.Debug 5` shows where each ray ends |
| Shots come from the head and not from the gun | The weapon's mesh has no socket named as Muzzle Socket says | Add the socket. The log names it |
| A number is wrong | The stat comes from somewhere else than expected | Print what **Explain Stat** returns |
| A weapon keeps its rounds at 0 | Its magazine has no Rounds name | Data validation names the magazine |
| An enemy never finishes a reload around the corner | Its mesh stands still while nobody sees it | [8.2](#82-the-meshes) |
| Held fire starts again during a stagger | The stagger only cancels | Add `Weapon.Action` to its Block Abilities With Tag ([6.7](#67-stopping-them-from-an-ability)) |
| With two flamethrowers, one flame stops the other | They share one looping cue | Turn on Unique Instance Per Source Object in the cue |
| Each press fires twice | Two bodies use the same ability system, such as the one a player left behind | [10.1](#101-setting-it-up) |
| The gun never fires while aiming | User Requirements ask for `Weapon.State.Aimed`, and the weapon has no Aim, or one with a long Raise Time | [15.12](#1512-a-gun-that-only-fires-while-aiming) |
| The spread never closes | The user doesn't have the tags that Recovers While asks for, or has one it can't be with | Unreal's console command `showdebug abilitysystem` lists the tags they have |
| A Motion does nothing, and the log says it moves nothing | The weapon has no mesh of its own on its user that can move | Give it one, such as in its **Look** ([5.3](#53-look)) |
| A crosshair drawn by a material is cut off | Its image is narrower than the widest spread | Give the image a larger Image Size |

**Projectiles and swings**

| Symptom | Cause | Fix |
| --- | --- | --- |
| A projectile goes through someone | None of its Hit Effects is for them, such as with Who Enemies and a friend | Change Who, or leave it: that's what it's for |
| A grenade never explodes | Its Explosion has a Radius of 0 | Set the Radius, or Explosion Radius on the weapon's delivery |
| A grenade is gone at the first thing it touches | Its When It Hits is Disappear | Set it to Bounce |
| A rocket hits someone and does nothing before its blast | With an explosion, only that does the Hit Effects | Give the weapon more damage near the middle with By Distance |
| An arrow flies sideways | Rotation Follows Velocity is off, or its mesh points along another axis | Turn it on in Movement, and point the mesh along X |
| A mine doesn't go off | When Near only counts characters and other pawns that its Hit Effects work on, once Arming Time is over | Check their Who and Target Requirements |
| A swing hits nobody when the player presses fast | Time Between Attacks is over before the blade hits, so each press starts the swing again | Set it to how long the swing takes, or more |
| A swing hits nobody, and the log is quiet | Its Weapon Swing notify is in a section of the montage that doesn't play | Move the notify, or link the section. `ModularWeapons.Debug 5` draws the blade while it can hit |
| A swing hits nobody, and the log names a socket | No mesh of the weapon or its user has it | Add it, or correct Start Socket and End Socket |

**Hits**

| Symptom | Cause | Fix |
| --- | --- | --- |
| `Hit.Amount` isn't offered as a Data Tag | The project has tags of its own under `SetByCaller`, so Unreal's picker only offers those | **Project Settings > Gameplay Tags > Category Remapping**: add an entry with Base Category `SetByCaller`, and Remap Categories `SetByCaller` and `Hit` |
| A hit does nothing | See what it says with `ModularDamage.Log 1` | The line under the hit names the setting: Who, Target Requirements, Chance, an amount of 0, or no ability system |
| The log says the hit is applied, and health stays | The effect's attribute isn't the one that hurts, or the target's own rules block it | Check the effect's Attribute, and god mode |
| The log says an effect can't take the amount | Its modifier has a fixed magnitude | Make it Set By Caller, with the Data Tag `Hit.Amount` |
| A resistance does nothing | The kind is under the effect's Target Tags, or the target has no Modular Damage Set | Put the kind in Source Tags. The log's line shows what the resistances multiplied by |
| A headshot counts like any other hit | The trace has no bone, as it hit the capsule, or the bone has no body in the Physics Asset | Let the capsule ignore the channel, or give the bone a body. The log names the component and the bone that was hit |
| Every hit is refused | A Modify Hit override returns false | Return true, or the parent's answer |
| Someone is hit through a wall | The wall doesn't block Wall Channel | Let it block that channel, or pick another one |
| Someone next to a blast isn't hit | They have neither an ability system nor a Hit Receiver, or something small stands in the way of both checks | Add a Hit Receiver. Let small props ignore Wall Channel |
| On Hit Received doesn't fire for the hit that kills | The effect destroyed the target at once, so nothing is left to tell | Destroy it a moment later, such as with a Life Span, or react to the death |

---

## 19. Design notes

**A weapon is made of parts, not of classes.** A healing pistol isn't a class of its own beside a pistol. It's the same asset with other Hit Effects. A new weapon needs no code, and a new kind of part works in every weapon at once.

**One path for every hit.** Bullets, blades, blasts and traps are worked out by the same code, so a resistance or a parry never has to know what kind of attack it was.

**One effect, many weapons.** The amount travels with the hit, so a new weapon needs no new effect. Unreal calls this Set By Caller.

**Multipliers are attributes.** Bonuses and resistances are Gameplay Effects like any other: they stack, end, and come from perks, armor or a difficulty setting, without code.

**Effects do the hurting.** The plugin doesn't know what health is. It hands an amount to an effect, and the effect changes whatever attribute the game has.

**A refused hit is silent, a blocked one isn't.** A parry returns false, and nothing is told. A block scales the damage down, and the reaction still plays.

**Actions are abilities.** Each one runs as a gameplay ability on its user, so a stagger, a cutscene or an input system you have already works with it.

**Numbers come from stats, not from the asset alone.** The same weapon asset serves a rusty pistol and a tuned one, as each looks its numbers up in what it is.

**Time decides, not frames.** The rate of fire, a fuse and the arc of a blade come out the same at 20 frames a second and at 144.

**With arms or without them.** When something happens and how it looks are two things. So a game can start with a gun that has no animations, move it by a few numbers, and get arms years later, with the same weapon asset.

**It says what's wrong.** A setting that does nothing gets a warning in data validation, and what only shows in the game gets one line in the log that says what to do.

---

## 20. Known limits

| Limit | What to do |
| --- | --- |
| No replication: the plugin is for singleplayer | |
| One attack or reload at a time for each weapon and what's attached to it | |
| With the same weapon in each hand, one press uses both | Give each hand a weapon asset with inputs of its own, or call Start Action with the Weapon |
| No chains of melee attacks where the next press picks the next swing | An action or a Custom Ability of your own ([6.8](#68-an-action-of-your-own)) |
| No fire modes to switch between, and no kinds of ammo to choose for one magazine | Two Attacks with inputs of their own, or two weapon assets |
| Max Targets counts targets. How thick a wall is makes no difference, and a wall stops every shot | |
| No aim assist, and no beam that locks on to someone | Override **Get Aim** on the Weapon Component |
| Teams take C++: Unreal's Generic Team Agent interface has no Blueprint version | Use Target Requirements with a tag, such as `Character.Type.Monster` |
| A blast reaches someone fully or not at all, however much of them is behind a wall | Use By Distance for a softer edge |
| Damage over time is an effect of its own: `Hit.Amount` sets how much each period does, and resistances count once, when it lands | For one that ends when the target leaves a place, such as a fire on the floor, let that place give them a tag, and let the effect require it |
| With a Weapon Moment, an attack only starts once the last one went off. At a low frame rate that slows a fast automatic weapon down | Leave the notify out for automatic fire, so each shot goes off at once |
| Each cost is checked by itself. Two that take from the same thing, such as two Effect costs for stamina, can both pass when there's only enough for one | Put both into one cost |
| Starting Weapons load their montages, meshes and cues in the frame their actor appears. Weapons given later load in the background | For enemies that appear in the middle of a fight, keep their weapon assets loaded, such as with a reference in the level or the spawner |
| A projectile that was only placed, without speed and gravity, doesn't move along with what it's on, such as an elevator | Give it gravity, so it comes to rest there, or attach it yourself |
| What a grenade spawns as it explodes, such as smaller ones, has no team when its thrower is dead by then | Use Target Requirements in their Hit Effects |
| A projectile leaves out its user and what's attached to them, but not what they are attached to, such as the car they shoot from | In the projectile's Begin Play, set its Owner to the car |
| The same goes for a Trace and a Swing, such as a rider's sword that meets their own horse | Set Who to Enemies and give the horse its rider's team, or leave it out by a tag in Target Requirements |
| A swing reaches whatever its blade passes between two frames, also when its user is teleported in the middle of it | Cancel the attack as you teleport them |
| A swing's arc gets coarser with a **Tick Interval** or Unreal's update rate optimization on the mesh | Leave both off for whoever fights up close |
| A blade that turns by more than half a turn from one frame to the next goes the short way around | At 20 frames a second, that's more than ten turns a second. For something that fast, such as a rotor, use an Area delivery |
| A blade that points along the axis it turns around goes straight from one frame to the next, such as the upright edge of a shield. At 20 frames a second, a fast one reaches up to 15 centimeters less far | Give it a larger Radius |
| A blade that breaks in the middle of a swing still finishes it | |
| A Motion moves what hangs on the same component and socket as the weapon's first mesh. A part on another socket stays where it is | Attach it to the weapon's mesh |
| A Motion doesn't move the arms that hold a weapon | Use a User Montage for a weapon with arms |
| A Reticle draws nothing beyond its image | Make the image wider than the widest spread |
| With a View Angle of its own, the crosshair is less exact while the player's camera shows another angle | Leave it at 0 for one that is always exact |
