# Carmen Sandiego: what the game writes

> **Status:** partial · **Code:** `src/engines/carmen/formats/agents.cpp`, `src/engines/carmen/game/agency.cpp` · **Checked on:** version 1.1, one played copy's files, and those the original wrote for made-up agents · **Confidence:** from the code unless marked

## Overview

Three files in the game's folder:

| File | Size | What |
|---|---|---|
| `DETECTIV.DAT` | 554 | the agents' roster |
| `HALLFAME.DAT` | 482 | the Hall of Fame |
| `SAVEGAME.DAT` | 6,241 in the copy seen | a saved case for each agent |

They change with play, so a release can't be recognised by them. A game with
none of them has nobody on its roster *(confirmed)*.

## Layout

All numbers are little-endian.

### The roster

*(confirmed)* A `u16`, how many agents there are, then room for 24 of 23
bytes, in order of their names, capitals or not. A record past the count
holds what was last there.

| Offset | Size | Field |
|---|---|---|
| 0 | 20 | the name, ending in 0 |
| 20 | 1 | the rank, from 0 to 6 |
| 21 | 1 | how many cases solved |
| 22 | 1 | the agent's place in `SAVEGAME.DAT`, from 1; 0 for none |

### The Hall of Fame

*(confirmed)* A `u16`, how many names, then 24 names of 20 bytes, in the
order they came.

### A saved case

Place n of `SAVEGAME.DAT` is the 260 bytes at 260 (n - 1):

| Offset | Size | Field |
|---|---|---|
| 0 | 16 | the case, as it's kept in memory (DS:36e2) |
| 16 | 1 each | four places: a place's first id over 100, so 10 to 57 |
| 20 | | for each of the 48 [places](places.md), in order: a byte, how many others it's joined to, and a byte for each |

The joins take 240 bytes at most, for four to every place.

The case's 16 bytes *(confirmed)*, as [a case](../systems/case.md) goes in
the original's memory:

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | the hours left |
| 1 | 1 | the thief, from 1 to 16 |
| 2 | 1 | how many moves the thief makes |
| 3 | 1 | how many they've made |
| 4 | 1 | whom there's a warrant for, from 1; 0 for nobody |
| 5 | 1 | which of the place's treasures was stolen, from 1 |
| 6 | 2 | the year of the last trip |
| 8 | 1 | nothing |
| 9 | 5 | the evidence entered: sex, hair, eyes, artist and author, each from 1, or 0 |
| 14 | 2 | which of the four traits have been told, a bit for each |

The four places are where the agent is, where the theft was, where the thief
is, and where they were before that.

## Behaviour

The roster and the Hall of Fame are read at 0349:05e7 and both written at
0349:04fa, each time an agent is hired or struck off *(confirmed)*. A case
is read at 0349:068b and written at 0349:07cb, in the first place no agent
has. A solved case adds one to an agent's cases (0166:07f7), and the rank
goes up when they reach the number for it: 1, 6, 15, 25, 35, 50 and 80
(0166:0975, [the table](program.md#the-ranks) at DS:03b8).

## In Reluva

`Agency` reads the roster and the Hall of Fame, from the player's saves
folder and never the game's, and writes the roster there. So a file can be
copied from the original to Reluva or back.

- **Past the count** it writes zeros, where the original leaves who was
  there.
- **It's written whole** under another name first, `DETECTIV.DAT.new`, and
  then takes the old one's place.
- **The Hall of Fame** is only written when it changes, which comes with
  phase 8 of the [plan](../PLAN.md), as saved cases do.
- **A damaged file,** of another size, or with a count, a name or a rank
  there can't be, isn't read: the game doesn't start, and says which it is.

## Sources and checks

- **Where the facts come from:** `CARMEN.EXE` at the addresses above.
- **How it was checked:** the roster Reluva writes for a new agent is the
  same as the original's, byte for byte. Rosters and Halls of Fame made up
  by this page were read by the original as they were meant. The rest is
  against one played copy's files: its one saved case has 48 places with
  three or four joins each, every one a place that exists.
- **The bytes of a case** were read in the memory of the original as it was
  played, not in a file it wrote.
