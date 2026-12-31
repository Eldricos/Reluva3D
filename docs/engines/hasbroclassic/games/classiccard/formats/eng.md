# Parker Brothers Classic Card Games: texts (`.eng`, `.dat`)

> **Status:** partial · **Code:** `src/engines/hasbroclassic/formats/texts.cpp` · **Checked on:** the English CD's 19 `.eng` files, `charsound.dat` and `Credits.dat` (December 2026) · **Confidence:** the layout confirmed; how it's used from the code unless marked

## Overview

What the program says, apart from the menus' own texts, in plain text
files in `Data/`: one for the choice of game, the characters, the levels,
and most of the games. The program asks for one by its name and the
language's ending, `eng` (`0x561340`), so another language's release would
have its own *(inferred)*.

Two more are read in much the same way: which voice each character has for
an expression, and the credits.

## Layout

### The texts

Lines ended as in Windows, up to one that starts with `~`. A text goes by
its line's number, so a blank line counts, and so does a line that says
what the file is (`no text for Racko`). `StartGame.eng`'s 38 are the
nine card games' names, the board games', and those of the variations,
with `>>` lines between them (`0x564d25`).

### `charsound.dat`

Lines that start with `#`, `;` or `*` are remarks. The others are three
numbers, up to the `~` (`0x55d280`):

| Number | What |
|---|---|
| 1 | The character, 1 to 10 |
| 2 | The expression, 1 to 12, as in the [animations' names](obj.md#overview) |
| 3 | The sound: its entry in [`classic.ds`](ds.md), counted from 1 |

So `1,1,86` is Garbonzo's first, `G1.wav` *(confirmed)*.

### `Credits.dat`

The credits' lines, up to the `~` (`0x55dfb4`). In a line, `\r` written
out is a line's end, and `^C251*` to `*^C` puts what's between them in a
colour of the palette, here 251 *(inferred)*.

## In Reluva

`readTextLines` gives a text's lines and `readCharacterSounds` the
characters' voices. The data viewer's Texts page shows them, and the
menus' and fonts' scripts; `reluva-tool hasbroclassic sounds` lists the
characters' voices.

## Sources and checks

- **Where the facts come from:** the files, whose remarks explain
  `charsound.dat`, and the program at the addresses given.
- **How it was checked:** each character's voices have that character's
  letters in their names (`LD1.wav`, Loddy Doe), or are among the cheers
  and boos they share. `hasbroclassic.unit.menus` reads made-up texts.

## Open questions

- Which line of each file is said where.
