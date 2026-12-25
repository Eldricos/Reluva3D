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

112 tiles, in groups:

| Tiles | What |
|---|---|
| 1-9 | Ground, solid all round: grass, dirt, stone, brick, metal, crates |
| 10-12 | Planks, girders and clouds, stood on and jumped through from below |
| 13-15 | A pole, its top and its base |
| 16-21 | Slopes: rising and falling a whole tile, and half a tile, low and high |
| 22-25 | Spikes and lava, which move, fatal to touch |
| 26 | Ice |
| 27-31 | Doors' tiles: red, blue, green, yellow and plain |
| 32-60 | Scenery: caves, walls, windows, stars, trees, bushes and tall grass (drawn in front), fences, pipes, lamps, chains, mushrooms, crystals, torches, hills; and a bridge's planks (49), stood on and jumped through, and the caves' floor, rock and slopes (57-60), solid |
| 64-75 | The world map's: grass, paths, water, trees, rocks, sand, bridges, flowers, hills, fences, gates |
| 80-92 | The moon base's: floors, blocks, walls, ledges, grates, screens, windows, moon rock, slopes |
| 96-99 | Conveyors, carrying left (96, 97) and right (98, 99), their chevrons and rollers turning by two pictures 6 ticks each |
| 100 | A spring, on a base |
| 101-103 | Water: its top, its ripples moving (101, 102), and deeper water (103), a half see-through dither drawn in front |
| 104-105 | Breakable cracked brick and cracked rock |
| 106-107 | Hidden dirt and hidden stone: looking as dirt (2) and stone (3) do, but drawn in front and not solid, for a secret area's wall |

### The sprites

The hero, with messy hair, goggles, a teal jacket, blue trousers and red
boots, in each of their moves; seven enemies (a shelled beetle, a ball on
a coil, an eye on bat's wings, a horned beast, a ceiling clinger with a
sack of a body, a squat robot, a nozzle in the wall); the items, platforms, switches, floor plates, holders, signs, doors,
checkpoints and the map's entrances and teleporters. Their frames are listed in
[sprites-ini.md](../formats/sprites-ini.md#the-frames).

### Key colours

The four key colours have a shape each, so that they're told apart
without their colour: red a disc, blue a square, green a triangle on its
base and yellow a diamond. Each key gem is cut in its shape, and so is
the gem in a full holder; an empty holder shows the outline of the gem it
takes; each tile of a door has its symbol, 7 pixels square, on a dark
plate in its middle. The plain door has none.

Over a game's own art, which may have only colour, the symbol is drawn in
the middle of each key gem and holder of the game's sprites.png, and of
each tile of a closed door when the game has its own tiles.png, unless
the player turns Options' Key Symbols off
([front-end.md](front-end.md#options)). A game whose sprites.png has
`holder.empty` but not the colours' own empty holders has its one for
every colour.

### What's drawn

Only what's in the view, or near enough to it that its picture reaches
in, is drawn: each actor whose box comes within the art's reach of the
view, the farthest any frame, the game's or the engine's, goes from its
handle (with room for a key symbol), and each beam within 8 pixels of
it. The editor's map is drawn the same way, by the reach at its zoom.
The screens are the same as if everything were drawn.

A broken tile's four pieces are its own picture's quarters, flung out and
falling. A found secret area's tiles fade by an ordered dither, a
quarter of their pixels at a time. An enemy with a health bar shows it
120 pixels wide at the top of the screen, in red on dark red, shrinking
with each shot. In a level 1,024
tiles wide holding 20,000 objects, the world is drawn in 0.6 ms a frame
in place of 9.7, and the editor's whole screen in 2.4 ms in place of 18
(a release build, on one core of a 2.1 GHz Xeon).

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
  `platformer.unit.gameplay`'s *key symbols* checks that the colours'
  gems, holders and door plates differ in shape and brightness, that
  nothing is drawn over the engine's own art, and that a game's own gems,
  holders and doors alike but for colour differ, in grey, with Key
  Symbols on and are the same with it off; *drawn near the view* checks
  that a sprite whose box is outside the view but whose picture reaches
  in is drawn, and a beam longer than the view. The engine test's
  screens didn't change when drawing went by the view.
