# Mixed-Up Mother Goose: views

> **Status:** decoded · **Code:** `src/engines/agi/formats/view.cpp` · **Checked on:** the English DOS release, all 100 views · **Confidence:** confirmed unless marked

## Overview

A view is a figure or a thing that is drawn over a picture: a child, a
goose, a door. Its drawings are cels. Cels shown one after another make a
loop: walking to the right, say. The game's views have 380 loops and 1,519
cels. They are resources of the volumes ([resources.md](resources.md)),
listed in `viewdir`.

## Layout

All numbers are little-endian.

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | Not known; 1 in every view here |
| 1 | 1 | Not known; 1 in every view here |
| 2 | 1 | The number of loops (`0x3ae5`) |
| 3 | 2 | Where its description is, from the view's start; 0 when it has none, as in every view here (`0x5de3`) |
| 5 | 2 each | Where each loop is, from the view's start (`0x3c19`) |

Several loops can be at the same place, and so share their cels.

A description is text that ends in a 0 byte *(from the code)*.

### A loop

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | The number of cels |
| 1 | 2 each | Where each cel is, from the loop's start (`0x3d68`) |

### A cel

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | Its width, in a picture's pixels (each two of the screen's wide) |
| 1 | 1 | Its height |
| 2 | bits 0-3 | The colour that isn't drawn |
| 2 | bits 4-6 | The loop it is stored for |
| 2 | bit 7 | Other loops that share it show it mirrored |
| 3 | | Its rows, from the top |

A row is runs of pixels, a byte each: the colour in bits 4-7, and how many
in bits 0-3. A 0 byte ends the row, and what is left of it isn't drawn
(`0x85` in `ibm_objs.ovl`).

## Behaviour

When a loop shows a cel that has bit 7 set and is stored for another loop,
the interpreter turns the cel's rows round where they are in memory, and
sets bits 4-6 to the loop it now faces for (`0x57a1`) *(from the code)*. So
a figure that walks left and right needs only one set of drawings.

## In Reluva

`parseView` reads a view into its loops and cels. Each loop has its cels as
it shows them, already mirrored. `reluva-tool agi view` lists a view's cels,
and writes each as a PNG in the EGA's colours. Nothing draws them on a
picture yet: that is phase 3 of [the plan](../PLAN.md#phases).

## Sources and checks

- **Where the facts come from:** `agi` and `ibm_objs.ovl`, at the addresses
  given; the files.
- **How it was checked:** all 100 views were read to their last cel, no row
  wider than its cel. In 95 of them that is the view's end; the other five
  have 1 to 5 bytes of zeros after it. Four views' cels were looked at as
  pictures, the mirrored ones facing the other way. `agi.unit.view`, on
  made-up views.

## Open questions

- The first two bytes. The interpreter doesn't look at them where it takes
  up a view (`0x3ae5`).
