# Knights of the Old Republic: the in-game menus

> **Status:** partial · **Code:** `src/engines/odyssey/game/ingame_menu.h`, `src/engines/odyssey/game/item_list.h`, `src/engines/odyssey/game/main_interface.h` · **Checked against:** `swkotor.exe` read as a file, and the 1.0 release's `top.gui`, `map.gui`, `inventory.gui`, `messages.gui`, `mipc28x6.gui`, `end_m01aa`'s GIT, the items' UTIs and `swpc_tex_gui.erf` · **Confidence:** the layouts confirmed, and their names from the code; how the map and the inventory are drawn, and what opens them, guessed

## Overview

The main interface's eight buttons at the top right open the game's
menus: equipment, inventory, character, abilities, messages, journal,
map and options. Each menu is a screen of its own under a row of eight
tabs, one for each, so any of them can be gone to from another. The map
shows the area's map with the leader on it and the area's map notes,
which can be gone through one by one. The messages show what the game
has told the player, an item gained, lost or a member joining, and what's
been said.

## How it works

### The row of tabs

`top.gui` is a panel 640 by 86, made for the top of a 640 by 480
screen. For each menu it has a label, `LBLH_EQU`, `LBLH_INV`,
`LBLH_CHA`, `LBLH_ABI`, `LBLH_MSG`, `LBLH_JOU`, `LBLH_MAP` and
`LBLH_OPT`, 64 by 64 from x 71 to 505, whose border is the menu's icon
(`lbl_icn_map`) and whose highlight the icon lit (`lbl_icn_map2`), and
a button over it, `BTN_EQU` to `BTN_OPT`, 52 by 40 with no picture
*(confirmed)*. The main interface's buttons have the same tags
(`mipc28x6.gui`) *(confirmed)*.

### The map

`map.gui` is a panel 640 by 480 over `lbl_map` *(confirmed)*. Its
controls:

| Tag | Box | What it is |
| --- | --- | --- |
| `LBL_Map` | 95, 118, 440 by 256 | The map, the size of the area map's pixels ([interface.md](interface.md#the-areas-map)) |
| `LBL_MapNote` | 90, 376, 460 by 33 | A note's text |
| `LBL_Area` | 65, 87, 510 by 21 | The area's name |
| `LBL_COMPASS` | 535, 113, 64 by 64 | `lbl_mapnorth` |
| `BTN_UP`, `BTN_DOWN` | 70 and 551, 382, 20 by 20 | `lbl_mapup` and `lbl_mapdown`, beside the note |
| `BTN_PRTYSLCT` | 113, 410 | "Party Selection" (32180) |
| `BTN_RETURN` | 113, 425 | "Return to Spaceport" (32179) |
| `BTN_EXIT` | 393, 410, 146 by 28 | "Close" (1582) |

*(confirmed)*. The program builds the screen from `map` at 0x69184a and
binds `LBL_Map`, `LBL_MapNote`, `LBL_Area`, `LBL_COMPASS`, `BTN_RETURN`,
`BTN_PRTYSLCT`, `BTN_EXIT`, `BTN_UP` and `BTN_DOWN` by name, 0x691869
to 0x691a10 *(from the code)*. The map's own part, set up at 0x690970,
names the pictures `blackdot`, `mm_barrow`, `lbl_mapcircle` and
`whitetarget` *(from the code)*; what each is drawn for isn't traced.
`mm_barrow` is the minimap's arrow's picture too *(confirmed)*.

An area's map is `lbl_map` and the area's name, 512 by 256 in
`swpc_tex_gui.erf` for the Endar Spire, of which the area map's pixels
are the left 440, as the ARE's map points span at most 440 *(inferred)*.

A waypoint has a map note when its `HasMapNote` is 1, shown when its
`MapNoteEnabled` is 1, with the text of its `MapNote`; three of
`end_m01aa`'s 58 have one, "Quarters", "Bridge" and "Escape Pod
Access" *(confirmed)*.

### The inventory

`inventory.gui` is a 640 by 480 panel, its controls in it *(confirmed)*:

| Control | Kind | Box | Text |
| --- | --- | --- | --- |
| `LBL_INV` | label | (76, 87), 488 by 21 | 32171, "Party Inventory" |
| `LB_ITEMS` | list | (55, 112), 269 by 294 | rows 245 by 50 from (75, 116) |
| `LBL_CREDITS` | label | (327, 112), 135 by 25 | 5766, "Credits" |
| `LBL_CREDITS_VALUE` | label | (482, 112), 85 by 25 | "9999999" |
| `LBL_PORT` | label | (328, 144), 101 by 101 | |
| `LBL_VIT`, `LBL_DEF` | labels | (510, 143) and (510, 191), 56 by 52 | |
| `LB_DESCRIPTION` | list | (325, 252), 261 by 118 | rows 237 by 42 |
| `BTN_QUESTITEMS` | button | (337, 374), 219 by 31 | 32182, "Quest Items" |
| `BTN_CHANGE1`, `BTN_CHANGE2` | buttons | (107, 410) and (140, 410), 28 by 28 | |
| `BTN_USEITEM` | button | (247, 410), 146 by 28 | 333, "Use Item" |
| `BTN_EXIT` | button | (393, 410), 146 by 28 | 1582, "Close" |

The program names the layout `"inventory"` and binds its controls at
0x6ae6e5 to 0x6ae9b3. It writes the vitality as `"%d/%d"`, the current
and the most, or as `"%d/ %d"` when that's too wide for its label, at
0x6ae03b and 0x6ae09a *(from the code)*.

### The messages

`messages.gui` is a 640 by 480 panel *(confirmed)*:

| Control | Kind | Box | Text |
| --- | --- | --- | --- |
| `LBL_MESSAGES` | label | (102, 87), 439 by 21 | 1563, "Messages" |
| `LB_MESSAGES` | list | (48, 114), 544 by 289 | rows 518 by 40 from (69, 119), `fnt_d16x16` |
| `LB_DIALOG` | list | the same box | rows 520 by 40 from (68, 118) |
| `BTN_SHOW` | button | (113, 410), 279 by 28 | 42142, "Show Feedback" |
| `BTN_EXIT` | button | (393, 410), 146 by 28 | 1582, "Close" |

Both lists have their scroll bar on the left. 42143 is "Show Dialog"
*(confirmed)*.

### Feedback

0x5f9010 writes each feedback message by its kind, 0 to 228, through a
byte table at 0x5fe93c to the jumps at 0x5fe698. Kind 50 is 1449,
"Acquired Item: <CUSTOM0>", kind 51 is 1450, "Lost Item: <CUSTOM0>", and
kind 38 is 1425, "<CUSTOM0> has joined the party." *(from the code)*.
When the program gives each isn't traced.

## In Reluva

- `MainInterface::takeClicked()` gives the button pressed and let go
  on. `BTN_MAP`, and `BTN_MINIMAP` over the minimap, open the menus at
  the map, `BTN_INV` at the inventory, `BTN_EQU` at the equipment
  ([equipment.md](equipment.md)) and `BTN_MSG` at the messages
  *(guessed)*; the other buttons open
  nothing yet. In the menus, the map's, the inventory's, the
  equipment's and the messages' tabs show theirs.
- `InGameMenu` (`game/ingame_menu.h`) draws `map.gui`, then `top.gui`
  over its top, both moved as the party screen is (by half the
  window's excess over 640 by 480) *(inferred)*. The open screen's tab
  is lit, and any tab under the pointer *(guessed)*.
- `LBL_Map` shows the area's map's left 440 by 256 pixels one to one,
  as the minimap does; each note's place a `whitetarget`, the note
  shown ringed by `lbl_mapcircle`, and the leader `mm_barrow` turned
  the way they face, each centred on its place at its own size
  *(guessed)*. The notes are the area's waypoints', in the GIT's
  order, the first shown at first; `BTN_UP` shows the one before and
  `BTN_DOWN` the one after, round *(guessed)*. `LBL_Area` shows the
  area's name.
- The inventory lists the party's items as the container screen does,
  each its icon and name, one under the other, the first selected;
  a click on a row selects it. `LB_DESCRIPTION` shows the selected
  one's `DescIdentified`, or its `Description` with none, and
  `LBL_PORT` the leader's portrait *(guessed)*. The credits, vitality
  and defence aren't kept yet, so their labels are left empty; Use
  Item, Quest Items and the party's buttons do nothing yet.
- The world tells the area of an item the party gains, from a container
  or a script's `CreateItemOnObject` on the player, of one a script
  destroys that the player held, and of a member a script's
  `AddPartyMember` adds; one chosen on the party screen or carried to
  the next module isn't announced *(guessed)*. The area writes each as
  its string, the item's or the member's name for `<CUSTOM0>`, and keeps
  them from one module to the next.
- `BTN_MSG`, on the interface or the tabs, opens the messages. They show
  what's been said first, as `BTN_SHOW`'s own words offer the feedback
  *(inferred)*; Show turns to the other list, its words turned to Show
  Dialog. The list shows as many of the newest as fit, each wrapped to
  its row's width, one under another from the top *(guessed)*. Nothing
  is said yet, so that list is empty.
- Close, or Escape, closes the menus. While they're open the area's
  creatures stand still, though its doors and placeables go on
  *(guessed)*.
- The render tool prints `menu: messages, <n> feedback: <text>, ...;
  showing feedback` or `dialog` while the messages are open.
- The render tool prints `map: <area>, <n> notes: <text> at <x> <y>,
  ...; shown <index>` while the map is open, and `menu: inventory, <n>
  items: <name>, ...; selected <index>` while the inventory is.
- The journal's tab and the interface's journal button open the journal
  ([journal.md](journal.md#the-screen)).
- Not yet: the character, abilities and options menus, the tabs
  going to them, the feedback shown over the area as it's given, the
  feedback's other kinds, items stacked,
  scrolling the lists, Party Selection
  and Return to Spaceport, the parts of the map not yet explored, a
  click on the map, the party's other members on it, the key that
  opens the map, and `SetMapPinEnabled`.

## Sources and checks

- **Sources:** `swkotor.exe` read as a file, at the addresses above;
  the 1.0 release's files above, read with `reluva-tool odyssey gff`.
- **How it was checked:** `odyssey.unit.menus`' "map menu" case opens
  small layouts at 800 by 600 and goes round three notes by Up and
  Down, a tab doing nothing, goes to the inventory by its tab and
  selects its second row, back to the map by its tab, to the messages
  and their feedback, then closes by Close and by Escape.
  `odyssey.unit.scripts`' "world containers and equipment" and "world
  items, classes and skills" cases find the items gained told, and its
  "world party" case a member chosen not.
  `reluva-tool odyssey mainmenu ... key ms:300 click:749,20`, at 800 by
  600, clicks the map's button in the first room and draws the map:
  "Endar Spire - Command Module", the leader's arrow in the quarters,
  and the three notes, "Bridge" shown. With the footlocker's items
  taken, `click:594,20` opens the inventory: its four items, the
  medpac's description and the leader's portrait; `click:687,20` opens
  the messages, and `click:332,484` shows the six "Acquired Item" lines,
  Show Dialog under them.

## Open questions

- What `blackdot` is drawn for, and how the map is drawn: its scale,
  the notes, the leader and the rest of the party.
- When Party Selection and Return to Spaceport show.
- Whether the game stands still while the menus are open.
- Whether the inventory stacks two of the same item, such as the
  footlocker's two medpacs, in one row, and where it shows how many.
