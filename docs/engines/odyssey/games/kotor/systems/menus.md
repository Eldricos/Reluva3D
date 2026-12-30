# Knights of the Old Republic: the in-game menus

> **Status:** partial · **Code:** `src/engines/odyssey/game/ingame_menu.h`, `src/engines/odyssey/game/main_interface.h` · **Checked against:** `swkotor.exe` read as a file, and the 1.0 release's `top.gui`, `map.gui`, `mipc28x6.gui`, `end_m01aa`'s GIT and `swpc_tex_gui.erf` · **Confidence:** the layouts confirmed, and their names from the code; how the map is drawn, and what opens it, guessed

## Overview

The main interface's eight buttons at the top right open the game's
menus: equipment, inventory, character, abilities, messages, journal,
map and options. Each menu is a screen of its own under a row of eight
tabs, one for each, so any of them can be gone to from another. The map
shows the area's map with the leader on it and the area's map notes,
which can be gone through one by one.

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

## In Reluva

- `MainInterface::takeClicked()` gives the button pressed and let go
  on. `BTN_MAP`, and `BTN_MINIMAP` over the minimap, open the menus at
  the map *(guessed)*; the other buttons open nothing yet.
- `InGameMenu` (`game/ingame_menu.h`) draws `map.gui`, then `top.gui`
  over its top, both moved as the party screen is (by half the
  window's excess over 640 by 480) *(inferred)*. The map's tab is lit,
  and any tab under the pointer *(guessed)*.
- `LBL_Map` shows the area's map's left 440 by 256 pixels one to one,
  as the minimap does; each note's place a `whitetarget`, the note
  shown ringed by `lbl_mapcircle`, and the leader `mm_barrow` turned
  the way they face, each centred on its place at its own size
  *(guessed)*. The notes are the area's waypoints', in the GIT's
  order, the first shown at first; `BTN_UP` shows the one before and
  `BTN_DOWN` the one after, round *(guessed)*. `LBL_Area` shows the
  area's name.
- Close, or Escape, closes the menus. While they're open the area's
  creatures stand still, though its doors and placeables go on
  *(guessed)*.
- The render tool prints `map: <area>, <n> notes: <text> at <x> <y>,
  ...; shown <index>` while the map is open.
- Not yet: the other menus, the tabs going to them, Party Selection
  and Return to Spaceport, the parts of the map not yet explored, a
  click on the map, the party's other members on it, the key that
  opens the map, and `SetMapPinEnabled`.

## Sources and checks

- **Sources:** `swkotor.exe` read as a file, at the addresses above;
  the 1.0 release's files above, read with `reluva-tool odyssey gff`.
- **How it was checked:** `odyssey.unit.menus`' "map menu" case opens
  small layouts at 800 by 600 and goes round three notes by Up and
  Down, a tab doing nothing, then closes by Close and by Escape.
  `reluva-tool odyssey mainmenu ... key ms:300 click:749,20`, at 800 by
  600, clicks the map's button in the first room and draws the map:
  "Endar Spire - Command Module", the leader's arrow in the quarters,
  and the three notes, "Bridge" shown.

## Open questions

- What `blackdot` is drawn for, and how the map is drawn: its scale,
  the notes, the leader and the rest of the party.
- When Party Selection and Return to Spaceport show.
- Whether the game stands still while the menus are open.
