# Carmen Sandiego: what the game writes

> **Status:** partial · **Code:** none yet · **Checked on:** version 1.1, one played copy's files · **Confidence:** from the code unless marked

## Overview

Three files in the game's folder:

| File | Size | What |
|---|---|---|
| `DETECTIV.DAT` | 554 | the agents' roster |
| `HALLFAME.DAT` | 482 | the Hall of Fame |
| `SAVEGAME.DAT` | 6,241 in the copy seen | a saved case for each agent |

They change with play, so a release can't be recognised by them. A copy
that has never been played may have them empty, or not have them
*(guessed)*.

## Layout

All numbers are little-endian.

### The roster

A `u16`, how many agents there are, then room for 24 of 23 bytes. A record
past the count holds what was last there.

| Offset | Size | Field |
|---|---|---|
| 0 | 20 | the name, ending in 0 |
| 20 | 1 | the rank, from 0 |
| 21 | 1 | how many cases solved |
| 22 | 1 | the agent's place in `SAVEGAME.DAT`, from 1; 0 for none |

### The Hall of Fame

A `u16`, how many names, then 480 bytes: 24 names of 20 bytes *(inferred)*.

### A saved case

Place n of `SAVEGAME.DAT` is the 260 bytes at 260 (n - 1):

| Offset | Size | Field |
|---|---|---|
| 0 | 16 | the case, as it's kept in memory (DS:36e2) |
| 16 | 1 each | four places: a place's first id over 100, so 10 to 57 |
| 20 | | for each of the 48 [places](places.md), in order: a byte, how many others it's joined to, and a byte for each |

The joins take 240 bytes at most, for four to every place.

## Behaviour

The roster and the Hall of Fame are read at 0349:05e7 and written at
0349:04fa. A case is read at 0349:068b and written at 0349:07cb, in the
first place no agent has. A solved case adds one to an agent's cases
(0166:07f7), and the rank goes up when they reach the number for it: 1, 6,
15, 25, 35, 50 and 80 (0166:0975, the table at DS:03b8).

## In Reluva

Not read or written yet: phases 6 and 8 of the [plan](../PLAN.md). Reluva
will write the same formats, in the player's saves folder and never in
the game's.

## Sources and checks

- **Where the facts come from:** `CARMEN.EXE` at the addresses above.
- **How it was checked:** against one played copy's files. Its one saved
  case has 48 places with three or four joins each, every one a place that
  exists.

## Open questions

- The 16 bytes of a case, and which places the four are.
- What a new copy's files hold.
