# Knights of the Old Republic: the main interface

> **Status:** partial · **Code:** `src/engines/odyssey/game/main_interface.h`, `src/engines/odyssey/game/area_map.h` · **Checked against:** `swkotor.exe` read as a file, and the 1.0 release's `mipc28x6.gui`, `m01aa.are` and `lbl_mapm01aa` · **Confidence:** the layout chosen, its members' controls and the map's sums from the code; what shows when, and how the minimap is drawn, guessed

## Overview

While an area is played, the main interface is drawn over it: the
party's portraits with their vitality and Force bars, the buttons to the
menus, the four action boxes, the minimap, and notices that come and go.

## How it works

The layout is chosen by the window's width at 0x688cef *(from the
code)*:

| Width | Layout |
| --- | --- |
| 1024 | `mipc210x7` |
| 1280 | `mipc212x9` |
| 1600 | `mipc216x12` |
| any other | `mipc28x6`, made for 800 by 600 |

Its controls are drawn where the layout gives them, from the window's
top left, as each layout is its window's size *(inferred)*.

The constructor builds its parts in groups: six actions' (0x6881e0, 0x71c
bytes apart), three party members' (0x686110, numbered 1 to 3, 0xea8
bytes apart), and nine of another kind (0x683190) *(from the code)*.
A member's controls are bound by name with their number: `LBL_CHAR`,
`PB_VIT`, `PB_FORCE`, `LBL_LEVELUP`, `LBL_LVLUPBG`, `LBL_BACK`,
`LBL_DEBILATATED`, `LBL_DISABLED`, `LBL_CMBTEFCTINC`, `LBL_CMBTEFCTRED`
and `BTN_CHAR` *(from the code)*. The layout names the disabled one
`LBL_DISABLE<n>`, so that one is never bound *(inferred)*.

In `mipc28x6`, member 1 is the big portrait at the bottom left, 57 by 57,
member 3 the small one beside it at 80, and member 2 the one at 128
*(from the code)*.

A panel draws only the controls whose flags, at +0x44, have bit 0x2 set,
by 0x40b6b0 *(from the code)*; the party selection screen sets and
clears that bit to show a member's portrait or their dark shape
([party.md](party.md)) *(from the code)*. Which of the interface's
controls show outside a fight hasn't been traced.

### The area's map

An area's map picture is `lbl_map<area>`, by 0x509984's `"lbl_map%s"`
with the area's resref *(from the code)*: `lbl_mapm01aa` for the Endar
Spire's first, 512 by 256. The ARE's `Map` struct places it, read at
0x509a14 *(from the code)*:

| Field | Meaning |
| --- | --- |
| `MapResX` | The explored grid's columns, at most 88 (0x578884), its rows 256/440 as many (0x57889d) *(from the code)* |
| `NorthAxis` | 0 to 3: how the area's axes turn to the map's |
| `MapZoom` | Read and kept; its use isn't traced |
| `WorldPt1X`, `WorldPt1Y`, `WorldPt2X`, `WorldPt2Y` | Two points of the area |
| `MapPt1X`, `MapPt1Y`, `MapPt2X`, `MapPt2Y` | Where they fall on the map: as floats, fractions of 440 and of 256, rounded to pixels after adding a half (0x509abb); as integers, the pixels (0x509b97) *(from the code)* |

So the map is 440 by 256 of its pixels, and those are its picture's,
from the top left: `lbl_mapm01aa`'s drawing ends near x 435 of 512
*(inferred)*.

A place (x, y) is turned by `NorthAxis` into (a, b), by 0x578a20 *(from
the code)*:

| `NorthAxis` | (a, b) |
| --- | --- |
| 0 | (x, y) |
| 1 | (−x, −y) |
| 2 | (y, −x) |
| 3 | (−y, x) |

The two world points turned so give each axis's world units a pixel
and its value at pixel 0, kept at +0x18 to +0x24 (0x5789b0). A place's
pixel is (a − offset) / scale on each axis, a half added and the
fraction dropped, and it's on the map from 0 to 440 across and 0 to 256
down, by 0x578a10 *(from the code)*. With `m01aa.are`'s `NorthAxis` of
3, the area's +y runs to the map's right, and the start room is at its
top left *(from the code)*.

## In Reluva

- The interface is drawn over the area, but not while the party
  selection screen is up *(guessed)*. Member 1 is the leader, by
  portraits.2da's `baseresref` of the player's portrait, then the
  followers in the order they joined *(guessed)*. A member's place shows
  only with someone in it, their bars full *(guessed)*.
- Hidden until the parts that show them are written, as none of them
  would show standing in the first room *(guessed)*: the combat
  messages and backgrounds, the target's name, health and actions, the
  action queue and its clear buttons, the notices of experience,
  journal, credits, items and alignment, a member's level-up, disabled
  and combat effects, the actions' arrows, and `LBL_MAP`, the 512 square
  behind the minimap.
- The minimap shows the area's map one to one in `LBL_MAPVIEW`, the
  leader's pixel at its centre and black past the map's edge, under its
  frame *(guessed)*. `LBL_ARROW` stays at its place, turned the way the
  leader faces on the map, the map itself not turned *(guessed)*. An
  area with no `Map` struct, or the leader off the map, shows neither.
- Its buttons light under the pointer, and a click on one isn't taken
  as one on the area. The map's button, and the minimap, open the map,
  the inventory's button the inventory ([menus.md](menus.md)), and the
  equipment's the equipment ([equipment.md](equipment.md)); the others
  open nothing yet.
- Not yet: the parts of the map not yet explored, by the grid
  `MapResX` gives; the minimap's zoom; the actions in the boxes; the menus the buttons open; the notices.

## Sources and checks

- **Sources:** `swkotor.exe` read as a file; the 1.0 release's
  `mipc28x6.gui` read by `reluva-tool odyssey gff`.
- **How it was checked:** `odyssey.unit.menus`' "main interface" case
  checks the layout for each width, and a small layout's members and
  hidden controls; `odyssey.unit.areas`' "area map" case puts
  `m01aa.are`'s points and the start room where the sums above do, for
  each north axis; `reluva-tool odyssey mainmenu ... key ms:500` draws
  the first room with it. Not yet set beside the game.

## Open questions

- Which controls show outside a fight, and when the others come.
- Where member 2 goes: at 128, past member 3, as the layout names them.
- How the layout for 800 by 600 is placed in a window of another size.
- How the minimap is drawn: its zoom, whether it turns with the camera,
  and how the explored grid hides the rest.
