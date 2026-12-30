# Knights of the Old Republic: the main interface

> **Status:** partial · **Code:** `src/engines/odyssey/game/main_interface.h` · **Checked against:** `swkotor.exe` read as a file, and the 1.0 release's `mipc28x6.gui` · **Confidence:** the layout chosen and its members' controls from the code; what shows when guessed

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
  and combat effects, the actions' arrows, and the minimap's map.
- Its buttons light under the pointer, and a click on one isn't taken
  as one on the area; they open nothing yet.
- Not yet: the minimap, from the ARE's `Map` struct and `lbl_map<area>`;
  the actions in the boxes; the menus the buttons open; the notices.

## Sources and checks

- **Sources:** `swkotor.exe` read as a file; the 1.0 release's
  `mipc28x6.gui` read by `reluva-tool odyssey gff`.
- **How it was checked:** `odyssey.unit.menus`' "main interface" case
  checks the layout for each width, and a small layout's members and
  hidden controls; `reluva-tool odyssey mainmenu ... key ms:500` draws
  the first room with it. Not yet set beside the game.

## Open questions

- Which controls show outside a fight, and when the others come.
- Where member 2 goes: at 128, past member 3, as the layout names them.
- How the layout for 800 by 600 is placed in a window of another size.
