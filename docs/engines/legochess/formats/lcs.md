# LEGO Chess: the saved games and players (`.lcs`, `.lcp`)

> **Status:** partial · **Code:** `src/engines/legochess/formats/chess.cpp` · **Checked on:** the English release, the saves of three players made in Reluva (December 2026) · **Confidence:** from the code

## Overview

What the game keeps of each player, in `profiles`: `prof1.lcp`, the
player, and `1save.lcs`, the player's saved games. Reluva has the folder
among the game's saves ([running.md](../systems/running.md)).

## Layout

### The saved games

`1save.lcs` is 190,920 bytes: ten places of 19,092, the first eight of
which the game offers.

| Offset | Size | Field |
|---|---|---|
| 0 | 40 | the game's name, ended by a zero byte |
| 0x28 | 2 | not known |
| 0x2a | 8 each | the moves, in order |
| 0x402c | 4 | how many moves |
| 0x4030 | 4 | `0xffffffff` in a place not used (0x4140d6) |
| | 80 each | the 32 pieces as they stand in the scene |

A move is the square from and the square to, counted along the ranks from
a8, what was taken (12 for nothing *(inferred)*), and five bytes not known
(0x405a70). A piece has its place, 40 to a square from the middle of the
board, and its kind: 0 a pawn, 1 a rook, 2 a knight, 3 a bishop, 4 a king,
5 a queen, 6 more for the other colour.

The program writes a place at 0x41bc10 and reads it at 0x41bd60.

### The player

`prof1.lcp` is 4,544 bytes, as the program has it in memory at 0x620ac0:

| Offset | Size | Field |
|---|---|---|
| 0 | | the name |
| 0xf2c | 4 each | the awards won, not 0 once it is: the Western story's, the Pirates story's, one not known, and the King's (0x415360) |
| 0x11ac | 19 | the settings (read at 0x427300, written at 0x4274f4), the first two of them the volumes *(inferred)* |

The rest isn't known. With all four awards set by hand, the game showed
its three certificates ([certificates.md](../systems/certificates.md)).

## In Reluva

`parseSavedGames()` reads the names and the moves; the pieces' records and
the player's file aren't read. The game reads and writes both itself.

- `reluva-tool legochess saves <file.lcs>` lists the saved games and their
  moves.

## Sources and checks

- **Where the facts come from:** the program, at the addresses above, and
  saves made in Reluva by script.
- **How it was checked:** the moves read are those that were played;
  `legochess.unit.chess`.

## Open questions

- The rest of the player's file, where the stories' and the tutorial's
  progress has to be.
- The rest of a move, and the two bytes before the first.
