# Battlegammon: saved games (`.bbg`)

> **Status:** partial · **Code:** `src/engines/director/battlegammon/rules.cpp` · **Checked on:** the one on the CD, `Battlegammon.bbg` · **Confidence:** from the code unless marked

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
| 4 | 4 | not known |
| 8 | 104 | player 2's pieces, 26 numbers |
| 112 | 104 | player 1's pieces, 26 numbers |
| 216 | 4 | not known |
| 220 | 4 | how many times the stake was doubled |
| 224 | 16 | the dice, 4 numbers *(inferred)* |
| 240 | 16 | the dice again *(inferred)* |
| 256 | 200 | the message shown |

Both lists number the points as player 2 goes over them. In player 2's, 0
is the bar, 1 to 24 the points and 25 the pieces borne off; in player
1's, who goes the other way, 25 is the bar and 0 the pieces borne off.

There is room for 1,600 positions. At 1,599 the library shows "It's very
long Game" (0x100032df).

## In Reluva

A saved game is opened at its last position: the board, the view, the
players and where the pieces are. The rest of a position and the ones
before it aren't used yet, and none is written. A file is refused if a
player hasn't 15 pieces.

## Sources and checks

- **Where the facts come from:** the library at the addresses given. The
  position's fields are those it copies when it keeps one (0x100032df)
  and when it takes one back (0x1000350c).
- **How it was checked:** the CD's file is 592 bytes, a header and one
  position. Its fields are what they should be: the castle in 2-D,
  "Player 1" with 26 points against "Computer" at level 1, and
  backgammon's opening position for both, dice 6 and 5.

## Open questions

- The two fields not known.
- Why the dice are kept twice.
