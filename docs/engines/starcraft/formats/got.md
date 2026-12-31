# StarCraft: kinds of custom game (`.got`)

> **Status:** partial · **Code:** `src/engines/starcraft/formats/trigger.cpp` · **Checked on:** English 1.05 with Brood War, the 26 whose names are known · **Confidence:** inferred unless marked

## Overview

`Templates\` has a file for each kind of game that can be made with others,
and for each of its choices: *Greed* to 2,500, 5,000, 7,500 or 10,000
resources, for example. `triggers\` has a [`.trg`](trigger.md) for many.

## Layout

97 bytes. The game refuses another size, version, or a kind or choice too
large (0x448b80). *(from the code)*

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | Version: 3 *(from the code)* |
| 1 | 32 | The kind's name *(confirmed)* |
| 33 | 32 | What its choices are of, such as *Minutes*; may be empty *(confirmed)* |
| 65 | 2 | The kind, below 32; those there are below *(confirmed)* |
| 67 | 2 | Which choice, from 1, below 8 *(confirmed)* |
| 69 | 4 | The choice's number *(confirmed)* |
| 73 | 1 | How it's won: 0 as the map or the league says, 1 the last one left, 3 resources, 4 the flag, 5 the last town hall, 6 kills, 7 the only opponent |
| 81 | 1 | Teams; 0 for none |
| 83 | 1 | Disconnects allowed, on the ladder |
| 84 | 4 | Resources or minutes to play to |

The other bytes from 73 on are settings that aren't worked out.

### The kinds

2 melee, 3 free for all, 4 one on one, 5 capture the flag, 6 greed,
7 slaughter, 8 sudden death, 9 ladder, 10 use map settings, 11 team melee,
12 team free for all, 13 team capture the flag, 14 PGL. *(confirmed)*

## In Reluva

`GameKind` reads the fields with a meaning; `reluva-tool starcraft describe`
prints them.

## Sources and checks

- **Where the facts come from:** the files, and the code that loads one.
- **How it was checked:** every file was read, and its names and numbers
  agree with its own name. `starcraft.unit.formats` (`game-kinds`) reads one
  made in code.

## Open questions

- The rest of the settings: starting units and resources, probably.
