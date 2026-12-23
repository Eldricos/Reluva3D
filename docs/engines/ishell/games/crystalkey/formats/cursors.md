# The Crystal Key: pointers

> **Status:** decoded · **Code:** `src/engines/ishell/game/cursors.cpp` · **Checked on:** version 1.1 · **Confidence:** confirmed unless marked

## Overview

The mouse pointers are in two [pictures](../../../../../common/video/pict.md)
in `Scripts/`: `DefaultCursors.pic` (iShell's own) and `ETCCursors.PIC`
(the game's).

## Layout

A pointer is a row of three 16 x 16 squares: its colours, the same in
black and white, and its shape in black. Rows are one under the other. A
moving pointer has several, in order.

`DefaultCursors.k` and `ETCCursors.k` list their names and the point each
one points with:

| Picture | Pointers, from the top |
|---|---|
| `DefaultCursors.pic` | empty, arrow (4, 1), finger (7, 0), plus, query (2, 4), don't, target, cross (each 7, 7), watch (7 pictures; 8, 8), busy (4; 7, 7), hand (6; 7, 0), earth (7; 7, 7), open hand (7, 0), closed hand (7, 3) |
| `ETCCursors.PIC` | right hand (2, 2), left hand (14, 2), big arrow (7, 1), back arrow (7, 10) |

## In Reluva

`Cursors` (`src/engines/ishell/game/cursors.h`) cuts them out. A moving
pointer changes every tenth of a second *(guessed)*.

## Sources and checks

- **Where the facts come from:** the files.
- **How it was checked:** by eye.
