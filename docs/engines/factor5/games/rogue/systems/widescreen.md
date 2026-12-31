# Rogue Squadron 3D: the screen's shape and the frame rate

> **Status:** partial · **Code:** `src/engines/factor5/host/widescreen.cpp`, `src/engines/factor5/picture.cpp`, `src/engines/factor5/host/player.cpp` · **Checked against:** the retail `Rogue Squadron.EXE`, version 1.3, run in Reluva's x86 emulator with these numbers changed, and its code · **Confidence:** confirmed unless marked

## Overview

The game was made for screens of 4:3. This page says which of its
numbers depend on that, what each becomes on a wider screen, and how its
flight goes by the frame.

## How it works

### The modes

A table at `0x603520` has twelve bytes to a mode: its width, its height
and its number. A width of 0 ends it *(from the code)*.

| Number | Mode | Row |
|---|---|---|
| 0 to 4 | 320x200, 320x240, 320x400, 512x384, 640x400 | From `0x603520` |
| 5 | 640x480 | `0x60355c` |
| 6 | 800x600 | `0x603568` |
| 7 | 1024x768 | `0x603574` |
| 8 | 1280x1024 | `0x603580` |

The game's settings list the modes that DirectDraw offered (`0x4da876`,
`0x4dbc4c`) *(from the code)*. The one chosen is kept in the pilot's file
as its number, at byte `0x74`. A number that's not in the table gives
640x480 (`0x4da2b4`) *(from the code)*. It's the mode of flight alone: the
menus are always 640x480.

### What depends on 4:3

W and H are the screen's width and height, at 480 lines, and *out* is how
far each edge moves: half of W - 640.

| Address | What | At 4:3 | On a wider screen |
|---|---|---|---|
| `0x56ec42` | The view's shape (`0x56ec3c`) | 4/3 | W/H |
| `0x5c1544` | The corner of the view that the landscape is drawn for (`0x4d5543`) | -4 | -3·W/H |
| `0x5c14ec` | The sun's flare, across for down (`0x4ceb01`) | 0.75 | H/W |
| `0x5bf87c` | The crosshair, the same (`0x422ac6`) | 0.75 | H/W |
| `0x5bf85c`, `0x5bf884` | The crosshair's place: pixels across, and 2 over that | 640, 1/320 | W, 2/W |
| `0x47bc96`, `0x47bcbe` | The gauges' scale across: which of two an instruction takes (`0x47bbaa`) | `0xfc` | `0xf8`, the scale down |
| `0x47a7df`, `0x47a81a`, `0x47a8b3` | The radar's ring and face, from the middle | 166, 166, 228 | + *out* |
| `0x47a9ca`, `0x47aa11`, `0x47aa8d`, `0x47aae2`, `0x47ab59`, `0x47ac2e` | The craft's, the lives' and the weapon's gauges, from the middle | -280, -282, -256, -254, -280, -280 | - *out* |
| `0x5c0578`, `0x5c0580` | The weapon's count, from the middle, scaled by the width alone | -254, -262 | (each - *out*)·640/W |
| `0x47a95b` | The radar's map, which is in the view, 0.9 away | 0.55 | 0.55 + *out*/418.6 |
| `0x47c6ec`, `0x47c710`, `0x47c734`, `0x47c740` | The corners of the shade behind the menu in flight (`0x47c45d`) | ±256 | ±256·W/640 |

The landscape is drawn for the view alone: with only the view's shape
changed, the ground ends short of the screen's sides.

### The time of a frame

The game times each frame by the processor's counter (`0x56a010`), and
moves by that time. One of no measured time counts as 1/60 of a second
(`0x431c20`) *(from the code)*.

One flight of the first mission was flown at six rates, the player's
craft read from memory (`0x704fb8`, three floats) at each frame. It flew
straight, then banked left for a second, then was left alone:

| Frames a second | Speed before, after | Turned by | Climb at the end |
|---|---|---|---|
| 20 | 2.640, 2.641 | 117.9° | -21.8° |
| 30 | 2.632, 2.630 | 109.5° | -21.1° |
| 50 | 2.624, 2.620 | 111.6° | -21.1° |
| 70 | 2.614, 2.614 | 109.3° | -20.9° |
| 119 | 2.637, 2.637 | 110.8° | -20.9° |
| 138 | 2.625, 2.625 | 108.7° | -20.5° |

The speeds, in the game's units a second, are within 1%. The craft turns
about 110° in a second, so a key held one frame more or less at 30 is
4°, and at 20 5.5°, which is most of what differs. So flight is taken to
be the same at each *(inferred)*: it's one path, in one craft.

## In Reluva

- **`widen`** (`src/engines/factor5/host/widescreen.cpp`) puts those
  numbers in the program before it runs. It looks at every one first, and
  changes none if one isn't as in release 1.3. The three modes from
  640x480 up become as wide as the shape asked for: 854, 768 or 1120 by
  480, and the same at 600 and 768 lines.
- **`Picture`** (`src/engines/factor5/picture.cpp`) shows the frames: the
  menus in the middle of the wide window, flight over all of it. It has
  the 3D drawn by the graphics card when `drawing` is `gpu`
  ([directx.md](../../../../../common/x86/directx.md#scenes-for-the-gpu)),
  at `renderscale` times the size and with `antialiasing`. Without a card
  it's drawn in software.
- **`Player`** paces flight by `framerate`: 60 frames a second, 30, 120 or
  144. The menus keep to 60, as only flight has been checked at others.
- **`reluva-tool factor5 host`** has `-wide 16:9`. With `-gpu <folder>` it
  compares the graphics card's drawing with software's, and with
  `-gpuplay <folder>` it draws as in play, with `-scale` and `-samples`.

On the graphics card at 640 by 480, 1,577 frames of the opening, the menus
and the first mission differed from software's in 0.053% of their pixels,
and the worst in 0.47%.

## Sources and checks

- **Where the facts come from:** the program's code at the addresses
  given, and the first mission flown with each number changed: at 16:10,
  16:9 and 21:9 at 480 lines, at 21:9 at 600 and at 16:9 at 768.
  Every view was looked at wide, the cockpit's at 21:9 too, where its
  model still fills the sides.
- `factor5.unit.widescreen` checks what's changed, in memory holding those
  numbers alone, and that another program is left as it is.
  `factor5.unit.picture` checks the frames in the window, with a graphics
  card and without.
- **Confidence:** confirmed unless marked. The other missions
  and craft, and a mission's end, haven't been seen wide.

## Open questions

- **The menus at other rates:** whether their movement goes by the frame
  isn't known.
- **What's drawn only near the 4:3 view:** a craft or a building at the
  sides may appear late. None was seen to.
