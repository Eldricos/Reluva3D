# Paganitzu: the font (`.003`)

> **Status:** decoded · **Code:** `src/engines/paganitzu/formats/font.cpp` · **Checked on:** all four releases, the same file · **Confidence:** confirmed unless marked

## Overview

The game's letters aren't pictures but drawings: each is a string for
BASIC's `DRAW` statement, which moves a pen. The file has 72 of them, and
the few signs are in the programs.

## Layout

Text, a string in quotation marks to a line.

| Lines | What they draw |
|---|---|
| 1 to 26 | A to Z |
| 27 to 36 | 0 to 9 |
| 37 to 72 | The outlines of the same letters and digits, in the same order |

An outline is drawn in black, and its letter over it. The
[story](../systems/title.md#before-the-title) has them, as it's written on a
picture.

Each starts at the letter's lower left and ends where the next begins. A
string is commands one after another:

| Command | What it does |
|---|---|
| `U`, `D`, `L`, `R` and a number | A line up, down, left or right, so many pixels on; 1 without a number |
| `E`, `F`, `G`, `H` and a number | Slantwise: up right, down right, down left, up left |
| `M`x`,`y | A line to a place, or, with a sign before x, by so much |
| `B` before one | Move, but draw nothing |
| `N` before one | Come back after it |
| `C` and a number | The colour from here on |

Small and capital letters are the same. A line of 0 draws the pixel the pen
is on. `DRAW` can also turn and scale, which the game doesn't use.

The signs are in each program, for the characters its messages use: at
`0000:4a52` in `paga1.001`, `0986:3865` in `paga1.002`, `0cee:53e9` in
`paga2.002` and `0bc7:4e41` in `paga3.002`. Where two have the same sign, it's
the same drawing. The dollar and the copyright sign, `$` and `@` in the
messages, are in `paga1.001`. It has a sign's outline as well, which is the
pixels to the left and right of the sign's, above and below.

## Behaviour

A slanted line that isn't at 45 degrees (in D and Z) goes from its left end
to its right one, whichever it was drawn from, and moves to the next row,
or column when it's steep, once it is a quarter of the way there or more.
That's how BASIC's runtime draws every line (`1068:3d07` in `paga1.002`).

## In Reluva

`Font` reads the file and writes text, and `drawString` does what `DRAW`
does, but for turning and scaling. The data viewer's messages are drawn
with it.

## Sources and checks

- **Where the facts come from:** the file and the programs; Microsoft's
  published description of `DRAW`; the runtime's code, for its lines.
- **How it was checked:** as for the
  [messages](messages.md#sources-and-checks), whose pixels are the
  original's.

- **The outlines:** four pages of the story, against the original's screen.
