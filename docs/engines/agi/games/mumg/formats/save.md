# Mixed-Up Mother Goose: saved games (`MGSG.1`)

> **Status:** decoded · **Code:** `src/engines/agi/formats/save.cpp` · **Checked on:** the English DOS release, saved games of its own and of Reluva's · **Confidence:** confirmed unless marked

## Overview

A saved game is the interpreter's memory, written out nearly as it is, and
what was loaded and drawn, so that it can be loaded and drawn again. The
file's name is what the game calls itself, then `SG.` and a number:
`MGSG.1` ([logic.md](logic.md#behaviour)).

## Layout

All numbers are little-endian. A name of 31 bytes, the child's here, filled
up with zeros; then five parts, each with its size in 2 bytes before it
(`0x2751`).

| Part | Size here | What it is |
|---|---|---|
| 1 | 1,505 | The state: the interpreter's data from address 2 to `0x5e2` |
| 2 | 3,913 | The figures on the screen, 91 of 43 bytes |
| 3 | 5 | The list of items, as in [`object`](objects.md) without its first 3 bytes, and not scrambled |
| 4 | 220 | What the scripts loaded and drew: as many events of 2 bytes as `script.size` allows |
| 5 | 16 | Where scripts start |

### The state

By address in the interpreter's data; an offset in the part is 2 less.

| Address | Size | Field |
|---|---|---|
| `0x2` | 7 | What the game calls itself (`set.game.id`, `0xe7e`) |
| `0x9` | 256 | The variables |
| `0x109` | 32 | The flags, 8 to a byte, the first the highest bit (`0x7436`) |
| `0x129` | 4 | Time since the game was started, in 20ths of a second (`0x7e26`) |
| `0x12d` | 2 | The horizon (`set.horizon`, `0x7da1`) |
| `0x131` | 4 × 2 | The block's left, top, right and bottom (`block`, `0x7a73`) |
| `0x139` | 2 | 1 when the player moves the first figure, 0 when the scripts do |
| `0x13b` | 2 | The picture last drawn (`0x4ad5`) |
| `0x13d` | 2 | 1 when the block is there |
| `0x141` | 2 | How many events there's room for (`script.size`, `0x708f`) |
| `0x143` | 2 | How many of them are used |
| `0x145` | 39 × 4 | The keys that work controllers: the key, then the controller's number (`set.key`, `0x4c3b`) |
| `0x20d` | 24 × 40 | The strings, each ending in a 0 byte |
| `0x5cd` | 3 × 2 | The text's colour, its background's, and both together (`0x76fa`) *(from the code)* |
| `0x5d3` | 2 | 1 when the player can type (`0x386d`) *(from the code)* |
| `0x5d5` | 2 | The row the player types in (`configure.screen`, `0x7815`) *(from the code)* |
| `0x5d7` | 1 | The cursor (`set.cursor.char`, `0x38b2`) *(from the code)* |
| `0x5d9` | 2 | 1 when the status line is shown (`0x3545`) *(from the code)* |
| `0x5db` | 2 | The status line's row (`0x7815`) *(from the code)* |
| `0x5dd` | 2 × 2 | The first row the picture is in, and the row 21 after it (`0x7815`) *(from the code)* |
| `0x5e1` | 2 | How many events were used at the last `push.script`, which this game doesn't have (`0x70b8`) *(from the code)* |

A key is a character in its low byte. With 0 there, the byte above is the
key's own code: `3b00` is F1.

### A figure

| Offset | Size | Field |
|---|---|---|
| `0x00` | 2 × 1 | Cycles from one step to the next, and how many are left |
| `0x02` | 1 | Its number |
| `0x03` | 2 | *x*: its left edge |
| `0x05` | 2 | *y*: its lowest row |
| `0x07` | 1 | Its view |
| `0x0a` | 2 × 1 | Its loop, and how many the view has |
| `0x0e` | 2 × 1 | Its cel, and how many the loop has |
| `0x16` | 2 × 2 | *x* and *y* before it last moved |
| `0x1a` | 2 × 2 | Its cel's width and height |
| `0x1e` | 1 | How far it moves in a step |
| `0x1f` | 2 × 1 | Cycles from one cel to the next, and how many are left |
| `0x21` | 1 | Its direction: 0 when it stands still, 1 for up, and on clockwise to 8 |
| `0x22` | 1 | How it moves: 1 `wander`, 2 `follow.ego`, 3 `move.obj`, 0 none of these |
| `0x23` | 1 | How its cels follow each other: 1 `end.of.loop`, 2 `reverse.loop`, 0 round and round |
| `0x24` | 1 | Its priority |
| `0x25` | 2 | Its flags, as below |
| `0x27` | 4 × 1 | What `move.obj` or `follow.ego` was given |

At `0x08`, `0x0c`, `0x10`, `0x12` and `0x14` are places in memory, which
mean nothing once the game is loaded.

### A figure's flags

Each of these is set by one command, and most are cleared by its opposite.

| Bit | Set by |
|---|---|
| `0x0001` | `draw` |
| `0x0002` | `ignore.blocks` |
| `0x0004` | `set.priority` |
| `0x0008` | `ignore.horizon` |
| `0x0010` | `start.update` |
| `0x0020` | `start.cycling` |
| `0x0040` | `animate.obj` |
| `0x0200` | `ignore.objs` |
| `0x2000` | `fix.loop` |

These are the interpreter's own, for moving and drawing
([figures.md](../systems/figures.md)) *(from the code)*:

| Bit | What it says |
|---|---|
| `0x0080` | A block stopped it (`0x6d9`) |
| `0x0400` | It was put somewhere, and doesn't move with its next step (`0x150a`) |
| `0x1000` | Its cel stays for one more change (`0x48b1`) |
| `0x4000` | Its last step left it where it was (`0x488`) |

### An event

A byte for its kind, and one for the number of what was loaded or drawn
(`0x6fd6`, and in `0x6741` as they're done again).

| Kind | What was done |
|---|---|
| 0 | A script was loaded |
| 1 | A view was loaded |
| 2 | A picture was loaded |
| 3 | A sound was loaded |
| 4 | A picture was drawn |
| 5 | A cel was added to the picture (`add.to.pic`). Its number is 0; the next 6 bytes are the view, loop, cel, *x*, *y*, and the priority with the margin in bits 4-7 (`0x2d50`) |
| 6 | A picture was discarded |
| 7 | A view was discarded |
| 8 | A picture was drawn over another |

### Where scripts start

For each script in memory, its number and how far into its code it starts, 2
bytes each: `set.scan.start` can move it from 0. `FFFF` ends them, with 2
bytes after it that mean nothing (`0x1364`). The original's list begins with
script 0 twice, as the head of its list of scripts counts as one.

## In Reluva

`parseSave` reads a saved game into what it stands for, and `writeSave`
writes one. How the game saves and loads is in
[saving.md](../systems/saving.md). `reluva-tool agi save` prints what's in
one.

What means nothing to the original when it loads a game is written as 0: the
places in memory, how many loops and cels a figure's view has, what is left
over after a string's end and after the events used. Script 0 is in the last
part once.

## Sources and checks

- **Where the facts come from:** `agi`, at the addresses given: saving
  (`0x2751`), loading (`0x2510`), and the code of the commands named.
- **How it was checked:** the saved game that came with this copy was read
  to its last byte. The child's name in it is also its string 6; its picture
  is its room's number and the last its events draw; the figures drawn have
  views its events load.
- It was then written again by `writeSave`: as long, and the same but for
  what means nothing. The original loads what Reluva writes
  ([saving.md](../systems/saving.md#sources-and-checks)).
- `agi.unit.save`, on a made-up save.

## Open questions

- The state's `0x12f` and `0x13f`. No command here reads or sets them. In
  the save that came with this copy the second is 15, and Reluva writes that.
