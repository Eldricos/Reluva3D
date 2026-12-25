# Mixed-Up Mother Goose: drawing

> **Status:** done · **Code:** `src/engines/agi/graphics/canvas.cpp`, `src/engines/agi/graphics/screen.cpp` · **Checked on:** the English DOS release · **Confidence:** confirmed unless marked

## Overview

Everything is drawn on a canvas in memory, 160 pixels wide and 168 high,
and shown from there on the screen. The canvas has two things for each
pixel: a colour, 0-15, and a priority, 0-15. A figure is hidden by what has
a higher priority than its own, and so can walk behind a tree that is only
a part of the picture.

This page has how a picture's steps are drawn
([picture.md](../formats/picture.md) has how they're stored), how a cel is
drawn over them, and how the canvas is shown. Messages and letters, which
are drawn on the screen and not on the canvas, are in [text.md](text.md).

## How it works

### The canvas

A byte for each pixel, by rows from the top: the colour in bits 0-3, the
priority in bits 4-7 (`0x558a`).

Loading a picture with `draw.pic` first makes every pixel white, with a
priority of 4 (`0x636a`). `overlay.pic` draws over what's there (`0x6365`).

#### Priorities

| Priority | What it is |
|---|---|
| 0-2 | A mark on the ground, of which figures and scripts take notice |
| 3 | A mark for water, and the lowest priority a cel is compared with |
| 4-14 | How far to the front a thing is |
| 15 | In front of everything |

Unless a script gives it one, a figure's priority comes from the row its
feet are in (`0x55c6`): 4 in rows 0 to 47, then one more for each 12 rows,
up to 14 in the last 12.

### A picture's steps

Every picture starts with nothing chosen to draw in, and pen 0 (`0x6373`).
A step then draws in the colour, the priority or both, as the steps before
it chose (`0x522f`).

#### Lines

A line's first point is marked, then a pixel for each step of its longer
way (`0x6606`). A sum for each way says when it moves:

- The sum for the shorter way starts at half the longer way's length, and
  the other at 0.
- At each step each way's length is added to its sum. When a sum isn't less
  than the longer way's length, that length is taken off it, and the line
  moves a pixel that way.

**The sums are kept in a byte.** On a line over 128 long one can pass 255
and start again from a small number. The line then moves less than it
should, and ends short of its point. The next line of the same step starts
from where it did end. None of this game's pictures has such a line.

#### Fills

A fill colours the area around its point that is white, going across and
down but not slantwise (`0x5271`).

- In a colour: it goes over white pixels, and also gives them the priority
  if one is chosen. It does nothing if the colour is white, or the point
  isn't.
- In a priority alone: it goes over the pixels of priority 4. It does
  nothing if the priority is 4, or the point's isn't.

#### The pen

A pen of size *s* marks *s* + 1 pixels across and 2*s* + 1 down
(`0x644f`). Its middle is the point, moved so that the mark stays inside
the picture:

- *left* = (2*x* - *s*) / 2, from 0 to 160 - *s*
- *top* = *y* - *s*, from 0 to 167 - 2*s*

At the right edge *left* is a pixel too far, by the original's own sum. The
last pixel of each row is then drawn as the first of the next row down.
Some of the game's pictures show it.

A square pen marks all of that. A round one leaves out some pixels at both
ends of a row (`0x160f` in `agidata.ovl`). From the top row to the middle
one, the rest being the same upside down:

| Size | Left out at each end |
|---|---|
| 0 | 0 |
| 1 | 0, 0 |
| 2 | 1, 0, 0 |
| 3 | 1, 1, 0, 0 |
| 4 | 2, 1, 0, 0, 0 |
| 5 | 2, 1, 1, 1, 0, 0 |
| 6 | 2, 1, 1, 1, 0, 0, 0 |
| 7 | 3, 2, 1, 1, 1, 0, 0, 0 |

A pen with a texture marks only some of those pixels. The byte before the
point, with bit 0 set, is the pattern. For each pixel the shape has, along
each row from the top:

- the pattern moves right by a bit, and is combined with `B8` by exclusive
  or if the bit that fell out was 1;
- the pixel is marked if the pattern's two lowest bits are then 2.

### Cels

A cel is placed by its left edge and its lowest row. It's drawn pixel by
pixel, its see-through colour left out (`0x85` in `ibm_objs.ovl`):

1. The priority there is read from the canvas. If it's a mark, 0 to 2, the
   first priority of 3 or more straight below it is taken instead, or 0 if
   there's none down to the last row.
2. If that is higher than the cel's own, the pixel is hidden.
3. If not, the pixel gets the cel's colour and priority. A mark stays,
   though, under the colour.

#### Cels that become part of the picture

`add.to.pic` draws a cel on the canvas for good (`0x2d50`, `0x56f3`). A
priority of 0 means the one for the row of its feet.

Its last argument, the margin, puts a mark around the feet when it's 0 to
3, so that figures can't walk through the thing. It's an outline in the
priority alone: as wide as the cel, its lowest row the cel's, and as high
as the rows above that have the same priority by row, but no higher than
the cel.

A cel that would be off the picture is first moved to where it fits
(`0x585e`). None that this game adds is.

### The screen

The EGA's mode of 320 by 200 pixels and 16 colours is used, in the colours
it starts with. Each pixel of the canvas is two wide. The canvas's top is
at the row of letters given to `configure.screen`, 8 pixels to a row
(`0x7815`): in this game row 1, so 8 pixels of black are above the picture,
and 24 below it.

`show.pic` copies the whole canvas, taking away a message's window if one
is open (`0x4b80`). `show.pri.screen` shows the priorities as colours until
a key is pressed (`0x7240`).

## In Reluva

`Canvas` is the canvas: `draw` draws a picture's steps, `drawCel` a cel,
and `addToPicture` does as `add.to.pic`. `Screen` shows it. A fill goes
over the same pixels as the original's, but in an order of its own. Nor can
it run out of room: the original stops the game with "Stack blown." on a
fill with many corners.

`reluva-tool agi picture` writes a picture and its priorities as PNGs, and
`reluva-tool agi drawings` prints a checksum of every picture and view as
drawn. The viewer's Pictures page draws one step by step.

## Sources and checks

- **Where the facts come from:** `agi`, `ega_graf.ovl` and `ibm_objs.ovl`,
  at the addresses given.
- **How it was checked:** the original was run in DOSBox with a first
  script of our own, which shows a picture, then its priorities. Its
  screen was compared with Reluva's canvas pixel for pixel
  ([REVERSE_ENGINEERING.md](../REVERSE_ENGINEERING.md#comparing-with-the-original-in-dosbox)).
  All were the same but for one, of the made-up pictures:

| What was drawn | Drawings | Compared (colours and priorities) |
|---|---|---|
| All the game's pictures | 49 | 98, all the same |
| Its pictures with four cels each added at random, of every priority and margin | 96 | 192, all the same |
| Pictures of random steps, up to where the original's fill ran out of room | 73 | 146, all but one the same |
| Pictures of random lines, most of them long | 80 | 160, all the same |

- The one that differed has a short line from a line that ended short, past
  the picture's left edge.
  [picture.md](../formats/picture.md#in-reluva) says why it isn't followed.
- `agi.unit.canvas` and `agi.unit.screen`, on made-up pictures and cels.

## Open questions

- What a cel off the picture's edge does exactly. Reluva's cels are cut off
  at the edges; the original keeps them inside *(from the code)*.
