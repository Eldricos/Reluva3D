# Murder on the Orient Express: the releases

> **Status:** done · **Code:** `src/engines/awe/motoe/motoe.cpp` (the releases' table) · **Checked against:** the English 1.0 install and the same install with patch 1 applied, compared file by file · **Confidence:** confirmed (compared byte for byte)

## Overview

Two English releases are known: the retail 1.0 and the same install with
the publisher's patch 1 (January 2007, about 7.5 MB, `motoe_patch1.exe`).
The patch fixes a few scripts and changes one instruction in the
executable. It adds no file, removes none and leaves the item list as it
was.

## How it works

### What the patch changes

Every file of a patched install was compared with 1.0's: the sizes of
all 7,879, and the contents of each file under 3 MB that isn't a picture,
a sound, a movie or a model (1,038 of them). Four differ:

| File | 1.0 | Patched | What changed |
|---|---|---|---|
| `motoe.exe` | 684,032 | 684,032 | 32 bytes: 3 in the header, 29 in one function |
| `Locations/Athens.16/Athens.16_02.Radio.ac2` | 93,206 | 94,230 | The ham radio's script: a new first entry |
| `Locations/Baggage/Baggage_Safe.01.ac2` | 41,102 | 40,078 | The safe's hotspot |
| `Text/acts.txt` | 6,284 | 6,346 | Act 4A's end |

**The executable.** The dialogue's reset (`0x43b970`) also clears the
manager's `+0x28`, the time left for a line without a voice. Every other
instruction moves down by 3 bytes to make room. The reset runs when a
`movie` event ends (`0x409b0c`). The manager's update counts `+0x28` down
every frame, with a conversation or without one, and at zero ends the
line (`0x43d722` → `0x43c310`). So in 1.0 a subtitled movie that ended
with its line's time not run out could end a line later, after the
conversation had gone.

**The ham radio** (act 2). Its `listB` gains a first entry,
`use voltaiccell`: `sounda putbowl`, the tags of all the battery's parts
(`cellfinished`, `radiostatuette`, `radiocopperbracelet`,
`radioorangejuice`, `radiopunchbowl`), `update` and `talk gen_radio 6`.
So the battery made in the inventory can be put on the radio at once,
where 1.0 takes its parts one by one. This is the fix the patch's notes
give as "the Ham Radio battery combination".

**The baggage car's safe.** The safe's hotspot gets the condition
`!tag safe_solved`, so it goes once the safe is open, and a plain cursor
3 where 1.0 has 3 only while `action open` holds.

**Act 4A's end** (`Text/acts.txt`). The act's last column, run when it
ends, was `talk gen_misc 1, act 04b`. It is now
`(!location calais.night), talk gen_misc 1, (1), act 04b`: the line
`gen_misc 1` only when the place isn't `calais.night`, then the act
whatever the place, in the script runner's bracketed conditions.

## In Reluva

- The releases' table has both; `reluva-tool detect` names a patched
  install "Agatha Christie: Murder on the Orient Express, patch 1".
- The data changes need nothing: Reluva reads the scenes and tables.
  Hotspot conditions and bracketed conditions are read as for any scene.
- Reluva's movie subtitles aren't played through the dialogue, so the
  timer the executable's change clears isn't there to leave running:
  Reluva behaves as the patched game.

## Sources and checks

- The patched install compared with 1.0 by the size Google Drive gives
  each file and by SHA-1 of the small ones; the four files diffed:
  `objdump` on the executables, `awe ac2-dump` on the scenes.
- The game-files steps on the patched install (`RELUVA_MOTOE=<patched>
  ctest -L gamedata`), records in
  `tests/engines/awe/data/gamedata/english-patch-1/`: the same as 1.0's
  but the release's name and the scripts' count, 9,806 commands where
  1.0 has 9,798 (the radio's new entry and act 4A's end); the route
  plays to the end credits.

## Open questions

None.
