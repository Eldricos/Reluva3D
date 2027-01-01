# Game++: what the scripts call

> **Status:** done · **Code:** `src/engines/gamepp/tools/scripts.cpp` · **Checked on:** US retail 1.0 and 1.1, all their scripts · **Confidence:** confirmed unless marked

## Overview

The commands and operators ([scripts.md](scripts.md#libraries)) in all of
the game's scripts, and those that Reluva doesn't do.

## How it works

The 1,671 objects with scripts call 783 commands and operators. Reluva
does 767. The other 16 are the makers' own tools *(inferred)*: none has
come up in a mission, a skirmish or a menu.

| Library | Not done | What they're for |
|---|---|---|
| `0x221` RE3DObject2D | 0xf001e 0x622970 | A wide line, in the makers' map viewer |
| `0x348` Focom Landscape Resource | 0xf 0x588210, 0x10 0x588380, 0x19 0x588560, 0x1c 0x588650, 0x28 0x588890, 0x32 0x588980, 0x3c 0x589500, 0x46 0x589620 | Saving, loading and painting a landscape, in the makers' map editor |
| `0x380` System | 0x5 0x5cd260, 0x6 0x5cd270, 0x7 0x5cd280, 0x3c 0x5cda30 | Notes on the memory used, and an optimiser's setting |
| `0x3ac` RE3D | 0x50020 0x5af1b0, 0x50032 0x5af890 | A camera to look for faults with, and copying a stage, which no script gets to |
| `0x1bc` Sky, an operator | 0x11b | The program has no function for it, so its six lines do nothing |

1.1's scripts come to the same numbers: one command is gone, and one is
new, for which the program has no function.

Ten more commands are called that the program does nothing for: their
function is an empty one it shares (0x58c5e0), or there's none. Reluva
counts them as done.

"Done" is that Reluva has something for it, for the uses seen; some of
what another script asks of the same command may be missing *(inferred)*.

## In Reluva

`reluva-tool gamepp commands <game folder> <object>...` makes such a list,
with the commands' names, from the player's own scripts and `focom.exe`.
What the machine comes to and can't do is counted by
`reluva-tool gamepp run`, and passed over.

## Sources and checks

- **Where the facts come from:** the scripts; and the addresses the
  program registers ([hosting.md](hosting.md#the-script-commands-told-of)).
- **How it was checked:** `reluva-tool gamepp commands` over every folder
  of the archive. What ran in the hosted game's first 175 seconds of the
  first tutorial is all among those done.
- **Confidence:** confirmed.
