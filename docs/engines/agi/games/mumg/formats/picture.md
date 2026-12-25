# Mixed-Up Mother Goose: pictures

> **Status:** decoded · **Code:** `src/engines/agi/formats/picture.cpp` · **Checked on:** the English DOS release, all 49 pictures · **Confidence:** confirmed unless marked

## Overview

A picture is a room's background, or a full-screen drawing such as the
title. It isn't stored as pixels but as the steps that draw it: lines,
fills and marks of a pen. They are resources of the volumes
([resources.md](resources.md)), listed in `picdir`.

A picture is 160 pixels wide and 168 high, each pixel two of the screen's
wide. It is drawn twice at once: in colours, which are seen, and in
priorities, which say what is in front of what and where figures can walk
*(published)*.

## Layout

One step after another, until a byte `FF`. A step is a byte from `F0` to
`FA`, then its data (`0x639a`).

| Byte | Step | Data |
|---|---|---|
| `F0` | Draw in a colour from now on | The colour, 0-15 (`0x63b9`) |
| `F1` | Draw in no colour from now on | (`0x63da`) |
| `F2` | Draw in a priority from now on | The priority, 0-15 (`0x63ec`) |
| `F3` | Draw in no priority from now on | (`0x6412`) |
| `F4` | Lines down and across by turns | A point, then a *y*, an *x*, a *y*... (`0x6537`) |
| `F5` | Lines across and down by turns | A point, then an *x*, a *y*, an *x*... (`0x6528`) |
| `F6` | Lines | The points they go through (`0x656b`) |
| `F7` | Short lines | A point, then a byte for each point after it, as below (`0x6583`) |
| `F8` | Fill | The points to fill from (`0x65d0`) |
| `F9` | Choose the pen | A byte, as below (`0x6449`) |
| `FA` | Mark with the pen | The points to mark. With a pen that has a texture, a byte that chooses it comes before each (`0x6424`) |

A point is its *x*, then its *y*, a byte each. An *x* above 159 counts as
159 (`0x65e6`), and a *y* above 167 as 167 (`0x65f9`).

A step's data has no count: it goes on until a byte of `F0` or more, which is
the next step. A byte below `F0` where a step is due, and `FB` to `FE`, are
passed over (`0x63a3`).

### A short line

| Bits | Field |
|---|---|
| 7 | The line goes left, not right |
| 4-6 | How far across, 0-7 |
| 3 | The line goes up, not down |
| 0-2 | How far down or up, 0-7 |

### The pen

| Bits | Field |
|---|---|
| 5 | It has a texture: it marks some of its pixels, not all |
| 4 | It is square, not round |
| 0-2 | Its size, 0-7 |

## In Reluva

`parsePicture` reads a picture into its steps, each with its points.
[drawing.md](../systems/drawing.md) has how they're drawn.
`reluva-tool agi picture` lists a picture's steps, and writes it as a PNG.

A short line's points are worked out as the picture is read, each from the
one before. The original works them out as it draws, from where its last
line ended (`0x658e`). That is the same point, but for a short line that
runs past the left or upper edge, and so to the far one: such a line can be
over 128 long and end short ([drawing.md](../systems/drawing.md#lines)). No
picture of this game has one.

## Sources and checks

- **Where the facts come from:** `agi`, at the addresses given, and its
  table of the steps' code (`0x15cc` in `agidata.ovl`); the files.
- **How it was checked:** all 49 pictures were read to their `FF`, which is
  each one's last byte; `agi.unit.picture`, on made-up pictures.

## Open questions

- Bits 6 and 7 of the pen's byte. No picture of this game has them set.
