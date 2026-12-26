# Dark Forces: the agents (`DARKPILO.CFG`)

> **Status:** partial · **Code:** `src/engines/jedi/formats/agents.cpp` · **Checked on:** five files the original wrote · **Confidence:** confirmed unless marked

## Overview

The players' agents, 14 at most: a name, how far each has come, and what
they had at the start of each mission. The game keeps the file beside
`DARK.EXE`, and has no other saved games. How the menus use it is in
[menus.md](../systems/menus.md).

## Layout

14,943 bytes. In `DARK.EXE`: `0x1872c`, which opens it, and `0x18421`, which
makes an empty record.

### Header

| Offset | Size | Field |
|---|---|---|
| 0 | 3 | `PCF` |
| 3 | 1 | 18: the version |
| 4 | 1 | 14: how many records follow |

### Record

1,067 bytes each. An empty name is a free place.

| Offset | Size | Field |
|---|---|---|
| `0x000` | 32 | The name, ended by a 0. 18 letters can be typed |
| `0x020` | 4 | The mission chosen in the menu, from 1; 0 for nobody |
| `0x024` | 4 | The furthest mission reached; 0 for nobody |
| `0x028` | 1 | The difficulty chosen in the last briefing: 0 easy, 1 medium, 2 hard |
| `0x029` | 14 | The difficulty each mission was last finished at |
| `0x037` | 14 × 32 | What the agent carries as each mission starts: below |
| `0x1f7` | 14 × 40 | How much of each supply they have then, as numbers of 4 bytes: below |
| `0x427` | 4 | 0 |

An empty record is zeros, but for the first mission's things: bytes 0, 2 and
6 of what's carried are 255, 30 is 1 and 31 is 3; the supplies 0, 7 and 8 are
100, and 9 is `0x20000`.

What's carried, a byte each, 255 for one they have *(from the code)*:

| Byte | What |
|---|---|
| 0 to 8 | The pistol, the rifle, detonators, the repeater, the mortar, the fusion cutter, mines, the concussion rifle, the assault cannon |
| 9 to 11 | The red, the yellow and the blue key |
| 12 to 14 | Goggles, cleats, mask |
| 15 to 20 | The plans, the phrik metal, the Nava card, the data tapes, one not known, the Dark Trooper weapon |
| 21 to 29 | The nine code cards |
| 30 | The weapon in hand, from 0 for the fists |
| 31 | Lives |

The supplies, in order: energy, power, plasma, detonators, shells, mines, missiles,
shields, health, and the battery, `0x20000` when full *(from the code)*. The most of each
is in [fighting.md](../systems/fighting.md#items).

## Behaviour

- **A new agent** gets a name, 1 as both missions, and 1 as every
  mission's difficulty. The rest of the record stays as it was, also when
  it's what a removed agent left.
- **Removing one** clears the first letter of the name and both missions,
  and makes every difficulty 1.
- **A file with another header** is replaced by an empty one, as is one
  that isn't there *(from the code)*.
- **A mission finished** writes its difficulty, and what the agent has then
  as what they start the next with *(from the code)*.

## In Reluva

- `parseAgents` and `encodeAgents` (`src/engines/jedi/formats/agents.h`) read
  and write it. An `Agent` keeps all the bytes of its record, so what Reluva
  doesn't use goes back as it came.
- `PlayerFiles` (`src/engines/jedi/game/player_files.h`) reads it from
  Reluva's folder for the game, or until there's one, from the install,
  whose file it never writes.

## Sources and checks

- **Where the facts come from:** `DARK.EXE` at the addresses given, and files
  written by the original before and after each thing done in its menus,
  compared byte by byte.
- **How it was checked:** three agents made in Reluva, one of them removed
  again, opened in the original, which showed them as Reluva does; one more
  made there opened in Reluva. Between the two files only the new agent's
  bytes differed. And `jedi.unit.player_files`, on agents made in the test:
  whole, cut short at each byte, and damaged.
