# StarCraft: dialogs and menus (`rez\*.bin`)

> **Status:** partial · **Code:** `src/engines/starcraft/formats/dialog.cpp` · **Checked on:** English 1.05 with Brood War, all 59 files · **Confidence:** confirmed unless marked

## Overview

Each menu, dialog and panel of the screen has a file in `rez\`: its parts,
where they are, and their texts.

## Layout

The dialog is the first part. The rest are a list, each with the next one's
place. Places are from the file's start.

### A part

86 bytes.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | Where the next part is; 0 for none |
| 4 | 4 × 2 | Left, top, right and bottom, the last two inside it; from the dialog's corner, and the dialog's own from the screen's |
| 12 | 2 × 2 | Width and height; a few differ from what the four before them make |
| 16 | 4 | 0; the running game keeps the part's picture there *(from the code)* |
| 20 | 4 | Where its text is; 0 for none |
| 24 | 4 | Flags; 0x8 is that it's shown *(inferred)* |
| 28 | 4 | 0 |
| 32 | 2 | The number the program knows it by; -2 is OK and -3 Cancel in many |
| 34 | 2 | Its kind |
| 36 | 18 | 0; the running game's |
| 54 | | By kind, below |

A dialog has its width and height again at 54, and where its first part is
at 66. A button of kind 14 has at 54 the area the mouse counts in, as four
numbers of 2 bytes; at 66 where its first movie is; and at 70 the area its
text is drawn in *(inferred)*.

A text ends with 0. A button's starts with the letter that is its key, which
isn't shown. Bytes below 32 change the colour, as in a [`.tbl`](tbl.md).

### The kinds

From the lists of what handles each (0x4e7668) and what draws it (0x4e76a8),
and what the files use them for. *(from the code)*

| Kind | What |
|---|---|
| 0 | The dialog itself; always the first, and only it |
| 1 | The button Enter presses |
| 2 | A button |
| 3 | One of several choices |
| 4 | A box to tick |
| 5 | A picture; its text is a `.pcx`'s name |
| 6 | A slider |
| 7 | Handled as a slider and drawn otherwise; in no file |
| 8 | A box to type in |
| 9 | A text, from the left |
| 10 | A text, in the middle |
| 11 | A text, from the right |
| 12 | A list |
| 13 | A list that drops down |
| 14 | A button with moving pictures |

### A movie on a button

30 bytes.

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | Where the next is; 0 for none |
| 4 | 2 | Flags; 0x8 is that it plays while the mouse is on the button *(inferred)*, by the files' names |
| 10 | 4 | Where its file's name is |
| 18 | 2 | x, from the button's corner |
| 20 | 2 | y |

## In Reluva

`Dialog` reads one. Only `reluva-tool` and the tests use it: the game reads
its own. `reluva-tool starcraft describe` prints the parts.

## Sources and checks

- **Where the facts come from:** the files, and the code that handles and
  draws each kind.
- **How it was checked:** every file was read, and every part, text and
  movie is where its place says. `starcraft.unit.formats` (`dialogs`) reads
  one made in code.

## Open questions

- The other flags, and the rest of a movie's fields.
