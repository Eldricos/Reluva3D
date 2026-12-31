# Parker Brothers Classic Card Games: the players (`Player_Card9.dat`)

> **Status:** partial · **Code:** `src/engines/hasbroclassic/formats/saves.cpp` · **Checked on:** files the program wrote in Reluva, with one player and with two (December 2026) · **Confidence:** from the code unless marked

## Overview

Everyone who has signed in, with their character, their settings and how
they've done in each game. The program writes it in its own folder
(0x563839, and each player at 0x55dbff).

## Layout

The file is one gzip stream, as [a saved game's](sav.md#layout) is.
Unpacked:

| Offset | Size | Field |
|---|---|---|
| 0x00 | 2 | The number of the player who signed in last |
| 0x02 | 2 | How many players there are |
| 0x04 | 0x689 each | The players |

A player:

| Offset | Size | Field |
|---|---|---|
| 0x00 | 16 | Their name, ended by a 0 if it's shorter |
| 0x10 | 2 | Their character |
| 0x12 | 8 | Their settings *(inferred)* |
| 0x1a | 3 × 2 | The characters they last played against *(inferred)* |
| 0x20 | 1 | Not known |
| 0x21 | 10 × 0xa4 | A record for each of ten games, of which the card games are nine |

A game's record is the level and the variation it was last set to, 2 bytes
each *(inferred)*, and ten rows of four 32-bit floats, a row for each kind
of count and a float for each variation:

| Row | Count |
|---|---|
| 0 | Games played (0x563d05) |
| 1 | Games won (0x563d3a) |
| 2 | The hardest level beaten, from 0; -1 for none (0x563d6f) |
| 3 to 9 | Not known; 0 in every file seen |

What counts as a game is in
[scores.md](../systems/scores.md#high-scores).

In memory a player takes three bytes more (0x68c), and the fields from
0x12 to 0x20 are at the end.

## Behaviour

Names are compared whatever their case (0x560f5a): there can't be both a
Tom and a tom.

## In Reluva

`readPlayers` reads the names, and `readResults` the first three rows. A saved game is offered only if its
player is among them, and `findPlayer` gives the number the program is to
sign in ([running.md](../systems/running.md#continue-game)). The program
writes the file.

## Sources and checks

- **Where the facts come from:** the code at the addresses given, and the
  files.
- **How it was checked:** the file's size comes to its count of players;
  the name is the one typed, and the character and the three opponents are
  those in the same player's saved games.
  `hasbroclassic.unit.saves` reads made-up ones.

## Open questions

- The byte at 0x20, and the tenth game.
- What rows 3 to 9 count.
