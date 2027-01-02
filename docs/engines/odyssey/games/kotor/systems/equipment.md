# Knights of the Old Republic: equipment

> **Status:** partial · **Code:** `src/engines/odyssey/game/equipment.h`, `src/engines/odyssey/game/ingame_menu.h`, `src/engines/odyssey/world/world.h` (`World::equip`), `src/engines/odyssey/game/area_play.h` · **Checked against:** `swkotor.exe` read as a file, and the 1.0 release's `equip.gui`, `baseitems.2da`, `appearance.2da`, `nwscript.nss`, `dialog.tlk`, `swpc_tex_gui.erf` and the footlocker's items' UTIs · **Confidence:** the slots, their names and pictures, and which items go in them, from the code; the screen's working, and the body armour's look, inferred and guessed

## Overview

A creature wears items in nine slots: a head, a body, hands, two
forearms, two weapons, an implant and a belt. The equipment screen,
`equip.gui`, one of the in-game menus, shows the slots, the party's
items that go in the one chosen, and puts one on. Body armour changes
how the wearer looks: the first room's clothing dresses the player.

## How it works

### The slots

The program keeps a table of the slots at 0x74e0f4, read at 0x6b052b,
0x6b3df6 and 0x6b3e25: for each, its bit, its controls' name, a
picture, its name, and its name on a droid *(from the code)*:

| Slot | Bit | Controls | Picture | Name | On a droid |
| --- | --- | --- | --- | --- | --- |
| 5 | 0x20 | `INV_WEAP_L` | `weap_l` | 31378, "Left Weapon" | 31378 |
| 4 | 0x10 | `INV_WEAP_R` | `weap_r` | 31379, "Right Weapon" | 31379 |
| 0 | 0x1 | `INV_HEAD` | `head` | 31375, "Head" | 41810, "Sensor" |
| 7 | 0x80 | `INV_ARM_L` | `forearm_l` | 31376, "Left Arm" | 41814, "Special Weapon" |
| 8 | 0x100 | `INV_ARM_R` | `forearm_r` | 31377, "Right Arm" | 41814 |
| 1 | 0x2 | `INV_BODY` | `armor` | 31380, "Body" | 41813, "Plating" |
| 3 | 0x8 | `INV_HANDS` | `hands` | 31383, "Hands" | 41811, "Utility" |
| 9 | 0x200 | `INV_IMPLANT` | `implant` | 31388, "Implant" | 41811 |
| 10 | 0x400 | `INV_BELT` | `belt` | 31382, "Belt" | 41812, "Shield" |

Each slot's number is the scripts' `INVENTORY_SLOT_` of `nwscript.nss`,
and its bit is 1 shifted by it *(confirmed)*. The first row's bit, at
the table's start, is taken by that rule *(inferred)*.

The interface's textures hold `i` and `id` before each picture's name,
such as `iarmor` and `idarmor` *(confirmed)*, which by their names are
the empty slot's on a person and on a droid *(inferred)*.

### Which items go where

An item's base item's `equipableslots`, in `baseitems.2da`, is a
hexadecimal number of the slots' bits: clothing's, row 85, is
`0x00002`, the body; the short sword's, row 4, `0x00030`, either
weapon; the medpac's, row 55, none *(confirmed)*.

### Its look

An item keeps a `BodyVariation` and a `TextureVar` only when its base
item's `modeltype` is 1, at 0x55cb12 *(from the code)*: body armour.
The footlocker's clothing has `BodyVariation` 2 and `TextureVar` 1,
and its base item's `bodyvar` column is `B` *(confirmed)*, so the
player's appearance's `modelb` and `texb` dress it, as a creature's
`BodyVariation` does *(inferred)*.

A creature's template dresses it the same way. Its `Equip_ItemList` has
a struct for each worn item, typed by its slot's bit, with the item's
resref in `EquippedRes`. Carth's, `p_carth001`, has `BodyVariation` 1
and wears `g_a_clothes01` in the body's slot, struct type 2, whose
`BodyVariation` is 2 *(confirmed)*. In a recording of the game he wears
his appearance's `modelb`, `P_CarthBB`, his jacket, not `modela`'s bare
arms *(confirmed)*: the armour's variation wins *(inferred)*.

### The screen

`equip.gui` is a 640 by 480 panel *(confirmed)*: each slot a
`BTN_INV_` button over its `LBL_INV_` label, 64 by 64, between
(157, 132) and (321, 296); `LBL_SLOTNAME` at (163, 113), 152 by 21;
`LB_ITEMS` at (316, 112), 270 by 294, of rows 246 by 52;
`LB_DESC` at (62, 112), 253 by 180; `LBL_PORTRAIT` at (57, 157);
`LBL_CANTEQUIP`, 38450, "You cannot equip this item..."; `BTN_EQUIP`,
1580, "OK"; and `BTN_BACK`, 1582, "Close". The program names it
`"equip"` at 0x6b4fd3 and binds its controls at 0x6b5485 to 0x6b55f8
*(from the code)*.

## In Reluva

- The main interface's `BTN_EQU`, or the menus' equipment tab, opens
  the equipment *(guessed)*.
- Each slot's label shows its item's icon, or the empty slot's
  picture. A slot's button chooses it: it's lit, its name shows over
  the list, and the list holds the party's items that go in it, the
  first selected; a click on a row selects it *(guessed)*.
- OK puts the selected item on, the one worn before back in the
  inventory; Close closes the menus *(guessed)*.
- The world keeps the player's items by slot, carried to the next
  module with the inventory.
- Body armour dresses the player by its `BodyVariation` and
  `TextureVar`; with none, they're A and 01 *(inferred)*. The area's
  creatures are dressed by the body armour their templates put on them,
  or else by their templates' own.
- What a script puts on the player or takes off, by `ActionEquipItem`
  or `ActionUnequipItem`, dresses them at once
  ([items.md](items.md#in-reluva)).
- `LB_DESC` lies over the slots, so it isn't drawn until when it shows
  is known; `LBL_CANTEQUIP` is hidden.
- Not yet: taking an item off, the party's other members, a droid's
  names and pictures, items' requirements, the attack and defence
  labels, and the scripts' `GetItemInSlot` and `ActionEquipItem`.
- The render tool prints `menu: equipment, slot <n>, <n> fit, <item>
  in <slot>, ...` while the equipment is open.

## Sources and checks

- **Where the facts came from:** `swkotor.exe` read as a file (the
  table at 0x74e0f4, 0x55cb12, 0x6b4fd3 to 0x6b55f8); the 1.0 release's
  `equip.gui`, `baseitems.2da`, `appearance.2da`, `nwscript.nss`,
  `dialog.tlk`, `swpc_tex_gui.erf`, `g_a_clothes01.uti`,
  `g_w_shortswrd01.uti`, `g_i_medeqpmnt01.uti` and `p_carth001.utc`; a
  recording of the Endar Spire played in the game, supplied by the
  person this work is for and not kept.
- **How it was checked:** `odyssey.unit.menus`' "equipment slots" case
  checks the table and the slots' bits; its "map menu" case opens the
  equipment, chooses the body, and asks for the clothing to be put on.
  `odyssey.unit.scripts`' "world containers and equipment" case puts
  items on and keeps them for the next module. With the footlocker's
  items taken, `click:563,20 ms:200 click:319,274` at 800 by 600 lists
  the clothing for the body, `click:400,484` puts it on, and the player
  is drawn in it.

## Open questions

- When `LB_DESC` shows, and over what: the slots, or in their place.
- How an item is taken off without another to put on.
- Whether the screen opens with a slot chosen.
