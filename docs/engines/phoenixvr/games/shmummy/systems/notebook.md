# The Mystery of the Mummy: the notebook

> **Status:** partial · **Code:** `src/engines/phoenixvr/game/notebook.cpp`, `src/engines/phoenixvr/game/panels.cpp`, `src/engines/phoenixvr/game/game.cpp` · **Checked against:** game.exe's code; level 1's first message noted and read in Reluva · **Confidence:** confirmed unless marked

## Overview

Holmes's notebook keeps the messages he has had
([messages.md](messages.md)), with the day and time of each, so the
player can read them again. It is panel 9, `Notes_Menu.vr`, opened from
the general menu ([menus.md](menus.md)).

## How it works

### What goes in

`Display_Message(n)` notes message *n* when it shows one whose text
isn't empty: the check is the text's length, +8 of the list's entry
(0x412907). This comes before the options' "Show Notes" is looked at,
so a message is noted with the messages off too. 0x42c850 keeps:

- **the message's number**, from 0 (*n* − 1), and
- **the time**, from `GetLocalTime` when it's noted,

in entries of 20 bytes at +0x4bc, one for each number: one already in
is passed over. There is no limit. The text isn't kept: a page takes
it from the level's list when it's drawn. Each level's end empties
the notebook (0x42cb60, at 0x40b786), as its notes are that level's
messages, and so does a new game. A saved game keeps its entries, the
time before the number (0x42d200, 0x42d310).

### The page

Over the black `Notes_Menu.vr` the panel puts two screen sprites, by
their middles at (320, 240) (0x42c6c0):

- **the paper**, `data\Notes_Paper.tga`, 368 x 480, its arrows and its
  way back painted on it, so the arrows show with their buttons hidden;
- **the page**, a picture of 200 x 400 made for each page
  (`notespage<n>`, 0x405710), so from (220, 40) to (420, 440).

The page has the panel's first slot and the paper the next (0x42c711,
0x42cdec), so the page is drawn over the paper, the lower slot last
([sprites.md](sprites.md#drawing)).

A page (0x42cc20) is written in the game's font, `data\Courier8_14.tga`
(0x42cbe0): 25 cells across and 28 lines (+0x138, 400 / 14). Its
entries are the newest first, each starting on the line after the one
before, black (0x000000), as `[month/day/year hour:minute] text`
(`[%d/%d/%d %d:%d] %s`, 0x47f140), so `[12/15/2026 9:5] ...`, with no
zeros put before. They wrap by words as the messages do
([messages.md](messages.md#the-frame-and-the-text)). An entry is on the
page only if it ends before the last line (0x42cd28: its first line,
plus the lines it took, must be below 28); one that doesn't is drawn as
far as the page goes and again at the top of the next.

### Its buttons

| Button | Middle | Each way | What it does |
|---|---|---|---|
| `arrow2` | (165, 30) | 12 x 20 | the page before (0x42d160), shown when there is one |
| `arrow` | (165, 452) | 12 x 20 | the page after (0x42d190), shown while the page ends short of the last entry |
| `b_back3` | (476, 455) | 19 x 17 | closes it (0x4292d0) |

The page shown (+0x140) stays from one opening to the next. Where each
page starts is kept once it's reached (+0x4a4, 0x42cec0), and isn't
worked out again when entries come in after.

`Notes_Menu.tst` has one hot spot, low on the right, whose `[test]:0`
is `Display(0)`: it closes the notebook too.

## In Reluva

`src/engines/phoenixvr/game/notebook.cpp`: `Notebook` keeps the entries,
the page shown and where the pages start; `drawNotebookPage` writes a
page and says where the next starts; `notebookLine` is an entry's line.
`src/engines/phoenixvr/game/panels.cpp` draws the paper and the page
over the warp, and `src/engines/phoenixvr/game/game.cpp` notes the
messages and turns the pages. The time is the computer's, as the
original's is. A saved game keeps the entries
([save.md](../formats/save.md)).

## Sources and checks

- **Where the facts come from:** `game.exe`'s code, read with objdump,
  at the addresses given ([research/game-exe.md](../research/game-exe.md#the-notebook-the-letters-and-the-menus));
  the paper's picture; the scripts.
- **How it was checked:** in Reluva, level 1: the hall's first message
  read in the notebook from the general menu, on the paper, with the
  day and the time, in black. The unit tests (`phoenixvr.unit.notebook`,
  `phoenixvr.unit.game`): an entry once, its line, a page's break, the
  newest first, the pages' starts kept; a message noted with the
  messages off, one without text not. `game.exe` run in Reluva's x86
  emulator ([research/running.md](../research/running.md)): a new game's
  notebook, its one entry, both arrow buttons hidden and the arrows
  painted on the paper showing, its top and bottom the same as Reluva's
  at every pixel, in 5-6-5.

## Open questions

None.
