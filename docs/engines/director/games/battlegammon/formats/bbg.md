# Battlegammon: saved games (`.bbg`)

> **Status:** decoded · **Code:** `src/engines/director/battlegammon/save.cpp` · **Checked on:** the one on the CD, `Battlegammon.bbg`, and those the library writes in the x86 emulator · **Confidence:** from the code unless marked

## Overview

A game and its whole history, so that undo still works once it is loaded.
The library writes it (`Notify.x32`, 0x1000227c) and reads it
(0x10001e7e). The player picks the file's name; `.bbg` is added if it
isn't there.

## Layout

All numbers are 4 bytes, little-endian.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | 123,308 |
| 4 | 4 | the board: 1 Canyon, 2 Desert (the spaceship), 3 Gothic |
| 8 | 4 | the view: 0 is 2-D, 1 is 3-D |
| 12 | 4 | the home zone: 0 left, 1 right |
| 16 | 4 | player 1's level: 0 a person, 1 to 3 the computer |
| 20 | 4 | player 1's score |
| 24 | 50 | player 1's name, ended by a zero |
| 74 | 4 | player 2's level |
| 78 | 4 | player 2's score |
| 82 | 50 | player 2's name |
| 132 | 4 | how many positions follow |
| 136 | 456 each | the positions, from the game's start |

What follows a name's zero is whatever was in memory.

### A position

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | whose turn: 1 or 2 |
| 4 | 4 | who offered a double last: 0 nobody, 1 or 2 |
| 8 | 104 | player 2's pieces, 26 numbers |
| 112 | 104 | player 1's pieces, 26 numbers |
| 216 | 4 | 1 if the turn is over, and the dice are to be thrown |
| 220 | 4 | how many times the stake was doubled |
| 224 | 16 | the dice left to play, 4 numbers: 0 for one played |
| 240 | 16 | the dice as they were thrown |
| 256 | 200 | the message shown |

Both lists number the points as player 2 goes over them. In player 2's, 0
is the bar, 1 to 24 the points and 25 the pieces borne off; in player
1's, who goes the other way, 25 is the bar and 0 the pieces borne off.

A throw of two different numbers has 0 for the last two dice. A position
is kept after each throw and each move.

There is room for 1,600 positions. At 1,599 the library shows "It's very
long Game" (0x100032df).

## In Reluva

`readSave` and `writeSave`. A file is refused if a player hasn't 15
pieces, or a number is outside what a game can have; dice may be a 7,
which the library can throw ([rules.md](../systems/rules.md#chance)). What
follows a text's zero is written as zeros.

## Sources and checks

- **Where the facts come from:** the library at the addresses given. The
  position's fields are those it copies when it keeps one (0x100032df)
  and when it takes one back (0x1000350c).
- **How it was checked:** `reluva-tool director rules` has the library and
  ours write the same games, over a thousand times, and compares all
  bytes but those after a text's zero; both then read the file and play
  on alike. The CD's file is 592 bytes, a header and one position: the
  castle in 2-D, "Player 1" with 26 points against "Computer" at level
  1, and the opening position, dice 6 and 5.

## Open questions

None.
