# Clue: Master Detective: the saved game (`CLUEGAME.CLU`)

> **Status:** decoded · **Code:** `src/engines/cluemd/game/saved_game.cpp`, `src/engines/cluemd/game/save_files.cpp` · **Checked against:** files the original wrote, and the original loading Reluva's · **Confidence:** confirmed unless marked

## Overview

*Save Game* writes 4,269 bytes under a name the player chooses,
`CLUEGAME.CLU` if they don't. It's the game's own memory as it stands, in two
pieces: its state with its ten players, then its history. Written at
042c:0093, read at 042c:0147. Nothing in it says what it is, and the original
loads whatever is long enough.

## Layout

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | [Flags](#the-flags) |
| 2 | 2 | Whose turn it is: a suspect, 0 to 9 |
| 4 | 3 | The solution's three cards: the room, the suspect, the weapon |
| 7 | 2 | What's left of the two dice, a byte each |
| 9 | 2 | Steps left to walk, the chosen ones too |
| 11 | 2 | Steps chosen this turn |
| 13 | 2 | Steps walked of those |
| 15 | 13 | The way: the place the turn began at, then one for each step chosen |
| 28 | 10 × 354 | [The players](#a-player), in the order of the suspects |
| 3,568 | 1 | How many things the history has: up to 100 |
| 3,569 | 100 × 7 | [The history](#the-history) |

Words are little-endian. Cards are numbered as their pictures are
([pictures.md](pictures.md#the-cards)), places as on the board
([program-data.md](program-data.md)).

What's unused keeps what was in memory: the way after its last step, and the
history after its last entry.

### The flags

| Bit | What it says |
|---|---|
| 0x8000 | *Comments* is ticked |
| 0x4000 | *Fast Game* is ticked |
| 0x2000 | The dice are shown |
| 0x1000 | The panel to suggest is shown |
| 0x0800 | *Next Player* is shown |
| 0x0400 | A game is being played. Without it, the players are still being chosen, and only their kinds and names count |

*Sounds* isn't saved, nor where the random numbers are.

### A player

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | Bits 13 to 15: who plays them: 0 nobody, 1 a person, 2 to 4 the computer's three. 0x0400: a computer, set once the game begins. 0x0200: takes no turns. 0x0100: *Auto Reply*. 0x0080: called to a room by another's suggestion |
| 2 | 2 | The place they're at |
| 4 | 2 | How many cards they have |
| 6 | 9 | Their cards |
| 15 | 30 or 330 | A person's notes: a character for each card from 1, a space, `?`, `X`, `Y` or `C`. What a computer player knows: 11 rows of 30 cards, one row for each suspect and the last for the solution; 0 nothing, 1 hasn't it, 2 has it |
| 345 | 9 | Their name, ended by a zero |

While the players are chosen, everybody has 0x0300 with their kind, and no
notes at all.

### The history

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | Who said it |
| 1 | 1 | The room's card |
| 2 | 1 | The suspect's card, and 0x80 for an accusation |
| 3 | 1 | The weapon's card |
| 4 | 3 | Who answered: a suspect from 1, or 0. Something else in an accusation's |

At 100 the original asks to print the history, or to start it again
(0649:000a) *(from the code)*.

## Behaviour

*Load Game* works wherever the menus do. With a game in the file, the turn
goes on where it was, with the same dice and the same way chosen (04b9:0793).
A computer player plans its way again from where it stands. Loading has four
faults, all seen in DOSBox:

- **Saved with the panel to suggest shown,** the panel is there but does
  nothing.
- **Saved with *Next Player* shown,** the panel has to be pressed twice.
- **Saved by a player who's out,** having accused wrongly, the game hangs.
- **Saved with a computer player on its way,** the steps of its new plan come
  off dice that the old one's had come off already. They show too few, and
  could go below nothing *(from the code)*.

## In Reluva

- **Read** by `readSavedGame`, which refuses a file if anything in it can't be
  so: a place, a card dealt twice, a way the board hasn't. But dice of a
  computer player that don't agree with its steps are the original's fault
  above, and put right.
- **Written** by `writeSavedGame`, the same as the original's but for what's
  unused, which is zeros.
- **Where:** in the game's folder of Reluva's saved games, each game under
  a DOS name of its own: eight letters, a dot and three.
- **Gone on with** where it was, without those faults: the suggestion is
  offered again, and one press is enough. Looking at a card, or answering by
  hand, is over and done with, as in the original.
- ***Continue Game*,** in the launcher, lists each one by its name and whose
  turn it is, and starts there without the opening.
- **By command:** `reluva-tool cluemd saved` prints what one holds, and says
  whether Reluva would write the same.
- **Different here:** [KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md).

## Sources and checks

- **Where the facts come from:** `EGACLUE.EXE`, at the addresses given, and
  eight files it wrote in DOSBox.
- **How it was checked:** two games, one of three people and one with two
  computer players, were played by the same steps in DOSBox and in Reluva, by
  the same random numbers, and saved five times: choosing the way, asked to
  suggest, called to a room, at *Next Player*, and out. Every byte in use is
  the same, but for where the turn began, once it's over. The original then
  loaded Reluva's file of the second game, and both played on: the person's
  turn, both computer players', and the person's next throw. The seven screens
  kept are the same, but for the pointer in one, and so is the file saved at
  the end.
- **By tests:** `cluemd.unit.saves`, on data made in the tests;
  `cluemd.gamedata.saves`, on the game's own.

## Open questions

- What a file may hold that this one never wrote: none is known.
