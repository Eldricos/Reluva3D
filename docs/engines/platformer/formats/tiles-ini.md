# Platformer: the tiles and what they do (`tiles.png`, `tiles.ini`)

> **Status:** decoded · **Code:** `src/engines/platformer/formats/tileset.cpp`, `src/engines/platformer/render/view.cpp` · **Checked on:** the engine's own tiles · **Confidence:** Reluva's own

## Overview

A game's tiles are a picture, `tiles.png`, cut into squares of 16 x 16
pixels, numbered from 0 at the top left, row by row; and `tiles.ini`,
which says what each does. Without a `tiles.png` of its own a game uses
the engine's tiles and their settings, and a `tiles.ini` beside them isn't
read ([art.md](../systems/art.md)). Up to 4096 tiles.

## Layout

### tiles.png

Any PNG, its width and height multiples of 16 (what's left over is
unused). Tile 0 is always empty, whatever the picture has there. A pixel
whose alpha is under 128 is clear.

### tiles.ini

A `[tiles]` section with a line for each tile that does something, its
number then `=` and words between spaces:

| Word | What the tile does |
|---|---|
| `solid` | Solid from every side |
| `top`, `bottom`, `left`, `right` | Solid from that side only: `top` alone is a floor the player can jump up through |
| `slope=<s>` | A sloped floor, from one side of the tile to the other: `up` (rising to the right, the full tile), `down`, or half a tile, `up-low`, `up-high`, `down-high`, `down-low`. With `top` |
| `kind=pole` | A pole to climb |
| `kind=hazard` | Fatal to touch: spikes, fire. A solid one kills the player pressed against it |
| `kind=ice` | Slippery: the player slides on it |
| `kind=conveyor-left`, `kind=conveyor-right` | Carries the player, and enemies, standing on it that way. With `top` or `solid` |
| `kind=spring` | Throws the player standing on it up, or bounces the pogo stick off it as high. With `top` or `solid` |
| `kind=water` | Swum in: the player walks and sinks slowly, and jump is a stroke up. Not solid, and mostly drawn `front`. For fatal water, give its tiles `kind=hazard` instead |
| `kind=breakable` | Broken, in four pieces, by a shot meeting a solid side of it, or the pogo stick landing on its top. With `solid` or the sides it's broken from |
| `front` | Drawn in front of the player and the objects: grass tufts, bushes |
| `anim=<tile>:<ticks>` | Turns into that tile after so many ticks, 1 to 6000: a loop of frames, each naming the next |

```ini
[tiles]
1=solid
10=top
16=top slope=up
22=kind=hazard
23=kind=hazard anim=24:14
24=kind=hazard anim=23:14
96=solid kind=conveyor-left anim=97:6
101=kind=water front anim=102:30
104=solid kind=breakable
```

A tile not listed does nothing: scenery, which the player passes in front
of. A line for a tile past the picture's end, or an animation into one, is
passed over, so that a picture made smaller keeps the settings of the
tiles it still has. A tile number no picture has (0, which is always
empty, or 4096 and over), or a word not in the table, refuses the whole
file: no tile takes its settings from it, and the game logs the line, as
the editor's Check shows it.

## Behaviour

What the player does on each kind of tile is in
[physics.md](../systems/physics.md). Tiles do what they do in the front
plane only; the back plane is drawn and nothing more. A level's edges
left and right are walls; above and below they are open, and below is a
fall out of the level ([physics.md](../systems/physics.md#hazards)).

## In Reluva

`parseTileInfo` and `writeTileInfo` (`src/engines/platformer/formats/tileset.cpp`);
`Art::load` (`src/engines/platformer/render/view.cpp`) reads both files.
The editor sets each tile's settings and saves `tiles.ini`, then reads
it back as the game will; for a game using the engine's tiles it saves
them as `tiles.png` first, so that the settings go with the tiles they're
for. A `tiles.png` or `tiles.ini` it couldn't read is saved over only once
the maker says to ([editor.md](../systems/editor.md#tiles)).
`reluva-tool platformer export-art` writes the engine's own.

## Sources and checks

- **Where the facts come from:** the engine's own design.
- **How it was checked:** `platformer.unit.formats` writes and reads back
  settings, each kind by its word, and the engine's own tiles' whole tiles.ini, refuses a file
  with a bad line whole, and passes over lines for tiles past the
  picture's end; `platformer.unit.editor` sets an animation in the editor,
  saves it and reads it back, with the picture made smaller and from an
  editor opened afresh, and asks before saving over a tiles.ini it
  couldn't read; the physics tests play on them.
