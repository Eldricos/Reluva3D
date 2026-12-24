# Star Trek: Starfleet Academy: saved games (`saveg<nn>.sav`, `savegame.sav`)

> **Status:** decoded · **Code:** `src/engines/stacademy/game/saves.h` · **Checked on:** some 45 saves made by English 1.00, whole and altered · **Confidence:** confirmed unless marked

## Overview

A saved game is the variables of the game's scripts, no more: it's made
between missions, not in one. `savegame\savegame.sav` lists them.

## Layout

### A saved game

Little-endian. How many variables there are (u32: 54 or 69 in those seen),
then each:

| Size | Field |
|---|---|
| 4 | Its number |
| 2 | Its type; bit 0x0800 aside: 0xc001 a whole number, 0xa001 one with a fraction, 0x9001 a text |
| 4, or a text | Its value |
| a text | Its name, as `currentNode` |
| a text | The script it belongs to |

A text is its length with the closing zero (u32), then that many bytes. What
bit 0x0800 says isn't known.

### The list

Text, a line for each slot: its number, `:`, and the name given to it,
`-------empty-------` for none. Slot 99 is the one the game makes by itself as
a new game starts.

## In Reluva

`readSave` and `writeSave`; `reluva-tool stacademy save` lists the variables,
or changes some.

`savedMissions` lists for **Continue Game** the slots from 0 to 98 that have
a name and whose file reads whole, to its last byte.

## Sources and checks

- `sfa.exe`: the writer (`0x410730`).
- Every save at hand read to its end with nothing over.
- Saves with variables changed by `reluva-tool stacademy save`, loaded by the
  game: [missions.md](../systems/missions.md#in-reluva).
