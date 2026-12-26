# Commander Keen: the screen, episodes 1 to 3

> **Status:** done · **Code:** `src/engines/keen/vorticons/page.cpp`, `scene.cpp`, `windows.cpp`, `console.cpp`, `src/engines/keen/monitor.cpp` · **Checked against:** the original running · **Confidence:** confirmed unless marked

## Overview

How the game puts its picture together: the level's tiles, the sprites over
them, tiles over those, then windows. Addresses are episode 1's; the other two
do the same.

## How it works

### The view

The EGA's memory has a picture larger than the monitor shows, by two tiles
(32 pixels) at the left and top. What's shown starts up to 15 pixels further
right and down, which is how it scrolls smoothly over whole tiles.

### Tiles that move

A tile whose [first number](../formats/vorticons-program.md#the-tiles-table) is
2 or 4 goes through that many, from itself on. All go on together: each 8 ticks
on the map, the title and the ending, and each 128 in a level. A level's tile
that starts from the second of four shows the second first (`0x13c2`).

### Sprites

Each has four copies, 2 pixels apart, so a sprite only stands at even
places across. The copy also gives its box, and by what looks like a slip an
object left of the level (below 0) gets that of the sprite before it
(`0x2a3b`). One more than 32 pixels out at the left or top, or 16 at the right,
isn't drawn (`0x02c5`).

What's to be drawn is a list that each step empties as it begins (`0x0239`), so
a picture drawn again within a step still has it.

### In front

A tile whose [second number](vorticons-tiles.md#behaviours) is −1 is drawn
again over any sprite that touches it: grass, pillars. −2 is for one with
holes, whose mask is the next tile. Episode 1 has none, 2 has them on its map
and in levels 6, 7 and 9, and 3 in eleven of its levels.

### Light

The colours are changed all at once, by the card's registers (`0x6c49`):

| Light | The 8 dark colours | The 8 bright ones |
|---|---|---|
| Usual | as they are | as they are |
| Bright | black | as they are |
| Dim | black | as the dark ones |
| Black | black | black |

A picture fades out through usual, bright, dim and black, 8 of the monitor's
pictures to each, and in through black, dim and usual. Dim is also a level with
its light off.

### The border

The edge round the picture, which the card fills with one colour, is cyan
(value 3): each table of colours ends with it. When something big happens it
flashes for 300 ticks, brown (value 14) and cyan by turns of 64 ticks of the
clock (`0x4a45`; episode 2's `0x77a9`, 3's `0x8048`) *(from the code)*. DOSBox
shows no border to compare with. It flashes for:

- in episode 1 a Vorticon's death;
- in episode 2 a weapon's spark shot;
- in episode 3 a spark or the heart of Mortimer's machine shot.

### Windows

Made of letters, 8 by 8 pixels, 40 to a line: 1 to 8 are a frame's, 9 to 12 a
turning cursor, and those from 128 on are the same letters as from 0, lit up.
A window opens by growing, two letters each way at a time, one of the monitor's
pictures to each size (`0x60be`).

### Waiting

Beside steps, some things wait for the monitor's own pictures, 70 a second:
fades, windows, the menu's cursor and the ending's words.

## In Reluva

- **Shown** 1.2 times as tall as its pixels are, as a 4:3 monitor did
  ([the pixels' shape](../../../common/graphics/ega.md#the-pixels-shape)).
- **A sprite** is one picture, put at even places.
- **The border** is shown 8 pixels wide at the sides and 6 above and below, by
  choice. *Show the Screen's Border* in the game's settings leaves it out.
- **A step** is 6 ticks, or more if the computer is slow, up to 15, as in the
  original on a fast computer.

## Sources and checks

- **Where the facts come from:** episode 1's program, at the addresses given,
  and its pictures.
- **How it was checked:** its map, menus, windows, title pages and texts, and
  the ending's, compared with the original in DOSBox pixel by pixel: the same,
  but for tiles that were at another picture when one of them was taken. So
  were what 2 and 3 have of their own.
