# Knights of the Old Republic: items and containers

> **Status:** partial · **Code:** `src/engines/odyssey/game/container_screen.h`, `src/engines/odyssey/world/world.h` · **Checked against:** `swkotor.exe` read as a file, and the 1.0 release's `footlker001.utp`, its items' UTIs, `baseitems.2da`, `container.gui` and `swpc_tex_gui.erf` · **Confidence:** the icons' names from the code; the screen's drawing and what's run when guessed

## Overview

An item is a UTI blueprint, its kind a row of `baseitems.2da`. A
placeable with an inventory, as the footlocker in the Endar Spire's
first room is, holds items; used, it opens the container screen,
`container.gui`, which lists them, and Get Items takes them into the
party's.

## How it works

### An item

A UTI gives its `LocalizedName`, its `BaseItem` (a row of
`baseitems.2da`), its `ModelVariation`, its `TextureVar` and its
`BodyVariation`, with `StackSize`, `Cost` and its `PropertiesList`
*(confirmed)*.

Its icon is named by 0x5b2bc0, called from 0x5553d0 *(from the code)*:

- `"i%s_%03d"`, the string the base item's record keeps at +0x3c and a
  variation; or `"i%s_%c_%03d"`, with `m` between, when the record's
  +0x74 is set.
- The variation is the item's at +0x266 when the record's +0x18 is set,
  else its at +0x264.

The string is the row's `itemclass`, +0x74 its `genderspecific` and
+0x18 its `modeltype`; +0x264 is the item's `ModelVariation` and +0x266
its `TextureVar` *(inferred: the names that follow are the game's
icons)*. So the footlocker's items are:

| Item | `BaseItem` | `itemclass` | `modeltype` | Variation | Icon |
| --- | --- | --- | --- | --- | --- |
| `g_i_medeqpmnt01`, Medpac | 55 | `I_MedEqpmnt` | 0 | `ModelVariation` 2 | `ii_medeqpmnt_002` |
| `g_a_clothes01`, Clothing | 85 | `a_cloths` | 1 | `TextureVar` 1 | `ia_cloths_001` |
| `g_w_shortswrd01`, Short Sword | 4 | `w_Shortswrd` | 0 | `ModelVariation` 1 | `iw_shortswrd_001` |

Each icon is a TPC in `swpc_tex_gui.erf` *(confirmed)*, its name in
lower case but for `iw_Shortswrd_003`.

### A container

A placeable's UTP gives `HasInventory`, `Useable` and its `ItemList`,
each entry an `InventoryRes`, the item's resref, with `Repos_PosX` and
`Repos_Posy` *(confirmed)*. `footlker001`, tagged `end_locker01` and
named "Footlocker" (31240), holds two medpacs, the clothing and the
short sword, in that order, and names `k_pend_chest02` as its
`OnInvDisturbed` *(confirmed)*.

Its walkmesh, `plc_footlker.pwk`, is a flat 0.6 by 1.2 metres on the
floor, with its first two points beside it at x −0.71
([bwm.md](../formats/bwm.md#the-five-points)) *(confirmed)*: where a
creature stands to use it *(guessed)*.

### The container screen

`container.gui`'s panel is 305 by 327 at (164, 68), within 640 by 480
*(confirmed)*. Its controls *(confirmed)*:

| Tag | Kind | Place | String |
| --- | --- | --- | --- |
| `LBL_MESSAGE` | label | (13, 5), 279 by 48 | 392, "Items Available to Place in Container" |
| `LB_ITEMS` | list box | (10, 55), 285 by 185; its rows 257 by 39 from (32, 61), in `dialogfont16x16`, its scroll bar on the left | |
| `BTN_OK` | button | (10, 243), 285 by 22 | 38542, "Get Items" |
| `BTN_GIVEITEMS` | button | (10, 268) | 47884, "Switch To" |
| `BTN_CANCEL` | button | (10, 293) | 1582, "Close" |

The program names the layout `"container"` at 0x6b144a, in the
screen's set-up from 0x6b1376 *(from the code)*; what it does there
isn't traced.

## In Reluva

- The party's items are listed in the inventory the same way
  ([menus.md](menus.md#the-inventory)), and put on in the equipment
  ([equipment.md](equipment.md)).
- Used, a container's lid lifts, and it shuts with the screen
  ([placeables.md](placeables.md)).

- The world keeps each placeable's `HasInventory`, `Useable` and
  items, and the party's items, which go on to the next module with
  the party ([party.md](party.md#in-reluva)).
- A click on a useable placeable, by the ray meeting its walkmesh's
  faces, runs the player to the nearer of its two use points, and they
  use it there, as a door is opened
  ([doors.md](doors.md#in-reluva)) *(guessed)*. The render tool's
  `use:<tag>` does the same for the placeable tagged.
- Used, one with an inventory runs its `OnOpen` and opens the screen
  over the area, whose creatures stand still behind it; any other runs
  its `OnUsed` *(guessed)*.
- The screen's label shows the container's name, in place of the
  layout's string *(guessed)*. Each row is the proto item's box, one
  under the other by its height, with the item's icon in a square at
  its left and its name beside it in the row's font and colour; the
  one clicked shows its highlight *(guessed)*. The scroll bar shows
  only when there are more than fit.
- Get Items takes them all into the party's, then runs the container's
  `OnInvDisturbed` once, as the container with the player disturbing
  it, and closes; Close or Escape closes. Either way `OnClosed` runs
  *(guessed)*. Switch To does nothing yet.
- The render tool prints `container: <name>, <n> items, <name> (<icon>), ...`
  while the screen is open, and `inventory: <resrefs>`.
- Scripts see each item as an object where it's held: carried by a
  placeable, a creature or the party, the party's being the player's,
  or worn by a creature or the player in a slot. A creature's worn
  items come from its template's `Equip_ItemList`, each struct's type
  its slot's bit: 2 the body, 16 the right weapon, by the items the
  Endar Spire's creatures wear *(inferred)*. Two alike held the same way
  are one object *(guessed)*, and one moved some other way, as taken
  from a container, is gone to the scripts.
- `CreateItemOnObject` adds an item to what its target carries, unless
  its UTI can't be read *(guessed)*; a stack is one item.
  `GetItemInSlot`, `GetItemPossessedBy` (worn first, the tag's case
  ignored *(guessed)*), `GetItemPossessor`, `GetFirstItemInInventory`
  and `GetNextItemInInventory` (what's carried, in its order
  *(guessed)*) find them, and `DestroyObject` takes one away.
  `ActionEquipItem` and `ActionUnequipItem`, when their turn comes,
  move it between its holder's carried and worn, in any slot asked
  *(guessed)*; the player's are put on at once
  ([equipment.md](equipment.md#in-reluva)).
- The Endar Spire's `OnEnter`, `k_pend_area01`, fills the footlocker by
  the player's class and skills: for a soldier, a blaster rifle and an
  adrenal stamina; for a scout or a scoundrel, others; and one more for
  stealth. So the soldier's footlocker holds six items.
- Not yet: taking one item, putting items in, Switch To, stacks, and
  the placeable's lock and trap.

## Sources and checks

- **Sources:** `swkotor.exe` read as a file, at the addresses above;
  the game's files: `footlker001.utp`, the three UTIs, `baseitems.2da`,
  `placeables.2da`, `plc_footlker.pwk`, `container.gui`, `dialog.tlk`
  and `swpc_tex_gui.erf`'s names.
- **How it was checked:** `odyssey.unit.menus`' "container" case names
  the footlocker's three icons and a gendered one, and plays a small
  layout's screen: three rows of four shown, Get Items, Close and
  Escape. `odyssey.unit.scripts`' "world containers and equipment"
  case reads a footlocker's items from its UTP and takes them once into the party's,
  kept for the next module; its "world items, classes and skills" case
  has a scoundrel make a belt by script, find it by its tag and equip
  it. Drawn with the render tool, a soldier's footlocker lists two
  medpacs, clothing, a short sword, a blaster rifle and an adrenal
  stamina. `reluva-tool odyssey mainmenu ... key
  use:end_locker01 ms:3000`, at 800 by 600, runs the player to the
  footlocker and draws its screen with the four items and their icons;
  then `click:396,382` takes them, and the footlocker used again lists
  none. Not yet set beside the game.

## Open questions

- How the program draws a list box's rows, and the screen's own
  background: the layout has no fill.
- When the program runs `OnOpen`, `OnInvDisturbed` and `OnClosed`, and
  for which items.
- What Switch To does: whose inventory it moves to.
