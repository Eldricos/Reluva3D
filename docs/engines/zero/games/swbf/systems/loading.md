# Star Wars Battlefront: the loading screen

> **Status:** done · **Code:** `src/engines/zero/swbf/loading.cpp` · **Checked on:** English 1.0 · **Confidence:** confirmed unless marked

## Overview

While a map loads, a frame closes on a place in a picture of the galaxy,
and what's there grows to fill the screen: the planet, its land, then the
map. The program draws it, not a script, by the settings in the `load`
chunk of `Load/load.lvl`. The pictures are in `Load/<map>.lvl`, by the
map's four letters (`nab1.lvl`).

## How it works

### The settings

The chunk's laid out as
[settings](../formats/worlds.md#settings-sky_-prp_-bnd_). In `LoadDisplay`:

| Setting | Meaning |
|---|---|
| 0xb32f0201 | Seconds the frame takes, and the next picture takes to grow: 3.5 and 1 |
| `AmbientColor`, `SunColor`, 0xe1907cf6 | The planet's light: its colours, 0 to 255, and which way it goes |
| `ZoomSelectorTextures` | The frame's lines across, lines down and corners |
| `RotatingDisk`, 0x9d5b100a | The disk, and the three pictures the ring's made of |
| `YTrackingSound`, `XTrackingSound`, `ZoomSound`, `TransitionSound` | The sounds, in the order they're heard |

A `World` is a map's, by its four letters:

| Setting | Meaning |
|---|---|
| `PlanetInfo` | The key of the planet's name, and its model |
| `PlanetLevel` | A picture's number, its texture, then where the next one is in it: left, top, width and height, in its own pixels |

The logo, the scan lines, the title bars, the moving side pictures and the
backdrops of the planets are loaded, but this release never draws them.

### What it does

It moves at most 20 times a second (0x50bb40):

1. **For half the first time**, the frame's top and bottom go to those of
   the place, by a growing share of what's left each time. Then its sides
   do.
2. **For the second time**, the frame grows back to the whole screen. In
   it are that part of the picture, and over it the next one, fading in.
3. **At the last picture**, the frame, the planet's name and its model fade
   away. A map that has loaded sooner waits for this, some 13.5 seconds in
   all.

At the bottom right, 150 pixels from both edges and tilted by 55°, is the word
*Loading*, over two disks turning opposite ways, a ring of 30 marks that
light in turn, 12 a second, each fading to 95% with the next, and the
planet, turning.

Going back to the menus, the program shows `load_simple_backdrop` with the
same corner instead.

## In Reluva

`readLoading` reads the settings, `LoadingZoom` moves the frame and
`LoadingScreen` draws it. Reluva's menus are back at once, so it doesn't
show the plainer screen.

## Sources and checks

- **Where the facts come from:** the program's code, and the settings.
- **How it was checked:** looked at in Reluva for `bes2`. Not beside the
  original's.

## Open questions

- What the settings without a name are called.
