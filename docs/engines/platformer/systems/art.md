# Platformer: the engine's own art

> **Status:** done · **Code:** `src/engines/platformer/render/art.cpp`, `src/engines/platformer/render/view.cpp` · **Checked against:** the code only · **Confidence:** Reluva's own

## Overview

A game needn't have any pictures: the engine draws its own tiles and
sprites, in code, when it starts. A game's own `tiles.png` replaces the
tiles whole; its own `sprites.png` replaces the frames it has, one by one
([tiles-ini.md](../formats/tiles-ini.md), [sprites-ini.md](../formats/sprites-ini.md)).

## How it works

### The style

The 16 colours of the EGA, and a skin tone, in tiles of 16 x 16 pixels.
Every picture is drawn by the engine's code: textures from rules, with a
noise that is the same each time, and faces and figures from grids of
characters, one a pixel. There are no picture files in the repository.

### The tiles

96 tiles, in groups:

| Tiles | What |
|---|---|
| 1-9 | Ground, solid all round: grass, dirt, stone, brick, metal, crates |
| 10-12 | Planks, girders and clouds, stood on and jumped through from below |
| 13-15 | A pole, its top and its base |
| 16-21 | Slopes: rising and falling a whole tile, and half a tile, low and high |
| 22-25 | Spikes and lava, which move, fatal to touch |
| 26 | Ice |
| 27-31 | Doors' tiles: red, blue, green, yellow and plain |
| 32-60 | Scenery behind: caves, walls, windows, stars, trees, bushes and tall grass (drawn in front), fences, pipes, lamps, a bridge, chains, mushrooms, crystals, torches, hills; cave floors and slopes |
| 64-75 | The world map's: grass, paths, water, trees, rocks, sand, bridges, flowers, hills, fences, gates |
| 80-92 | The moon base's: floors, blocks, walls, ledges, grates, screens, windows, moon rock, slopes |

### The sprites

The hero, with messy hair, goggles, a teal jacket, blue trousers and red
boots, in each of their moves; seven enemies (a shelled beetle, a ball on
a coil, an eye on bat's wings, a horned beast, a ceiling clinger with a
sack of a body, a squat robot, a nozzle in the wall); the items, platforms, switches, holders, signs, doors,
checkpoints and the map's entrances and teleporters. Their frames are listed in
[sprites-ini.md](../formats/sprites-ini.md#the-frames).

## In Reluva

`builtinTiles()` and `builtinSprites()` (`src/engines/platformer/render/art.cpp`)
draw them; `Art` (`src/engines/platformer/render/view.cpp`) puts a game's
own over them. `reluva-tool platformer export-art` writes them out as
PNG files and their .ini files, to start a game's own art from.

## Sources and checks

- **Where the facts come from:** the engine's own design.
- **How it was checked:** `platformer.unit.formats` checks the engine's
  tiles.ini and sprites.ini read back the same, and that every object
  type's icon is a frame; screenshots of the engine test were looked at.
