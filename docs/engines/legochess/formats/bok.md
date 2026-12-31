# LEGO Chess: the opening book (`RCBOOK.BOK`)

> **Status:** decoded · **Code:** `src/engines/legochess/formats/chess.cpp` · **Checked on:** the English release, its one file (December 2026) · **Confidence:** inferred

## Overview

The moves the computer knows to start a game with: 29,481 of them, as a
tree up to 20 moves deep. The program names the file (0x47b430); its
reading of it hasn't been traced, so what the fields mean is told by their
values.

## Layout

One move after another, 10 bytes each:

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | the square from, counted along the ranks from a8 |
| 1 | 1 | the square to |
| 2 | 2 | a score, −10000 to 10000 |
| 4 | 2 | how many moves come after it, at any depth |
| 6 | 2 | the first answer to it, by its number, `0xffff` for none |
| 8 | 2 | the next move that could be made instead, `0xffff` for none |

The first move is the first of white's. Castling is the king's move, and
taking in passing the pawn's.

## In Reluva

`OpeningBook` reads it. The viewer's last page walks it on a board.

- `reluva-tool legochess book <RCBOOK.BOK>` lists the moves it has at the
  start, or after the moves given (`e2e4 e7e5`).

## Sources and checks

- **Where the facts come from:** the file.
- **How it was checked:** the whole tree walked on a board: every move is
  by a piece of the side to move, 1,777 are castlings and 20 take in
  passing; every count of moves is right, and each move is reached once;
  `legochess.unit.chess`.

## Open questions

- Whose side the score is on, and how the computer chooses by it.
