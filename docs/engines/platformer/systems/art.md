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
| 61-63 | The ends of ground, solid: grass on a column one tile wide, turned down both sides (61), and the caves' floor's left and right ends (62, 63) |
| 64-75 | The world map's: grass, paths, water, trees, rocks, sand, bridges, flowers, hills, fences, gates |
| 80-94 | The moon base's: floors, blocks, walls, ledges, grates, screens, windows, moon rock, slopes, and the floor's left and right ends (93, 94), a striped post at the open side |
| 96-99 | Conveyors, carrying left (96, 97) and right (98, 99), their chevrons and rollers turning by two pictures 6 ticks each |
| 100 | A spring, on a base |
| 101-103 | Water: its top, its ripples moving (101, 102), and deeper water (103), a half see-through dither drawn in front |
| 104-105 | Breakable cracked brick and cracked rock |
| 106-107 | Hidden dirt and hidden stone: looking as dirt (2) and stone (3) do, but drawn in front and not solid, for a secret area's wall |
| 108 | A ladder, yellow rails and rungs, `kind=ladder` ([physics.md](physics.md#ladders-and-vines)) |
| 109-110 | A vine, green strands with leaves, and its end, tapering, `kind=vine` |
| 111 | A slick wall, polished light blue metal with a shine across it, solid, `kind=slick` |

In a dark level ([lvl.md](../formats/lvl.md#effects)) the lava (23-25)
lights 40 pixels round it, the torches (53, 54) 56, the lamps (47, 48)
48 and the crystals (52) 24: their tiles.ini's `light`.

The engine's tiles have tile groups, for the editor to paint with
([tiles-ini.md](../formats/tiles-ini.md#groups)):

| Group | Its tiles, by where they are |
|---|---|
| Grass | Under the pole, and inside, dirt 2, or dirt with stones 3 in one place of five; open above and both sides, 61; above and left, 4; above and right, 5; above, 1 |
| Cave Floor | Under the pole, and inside, 58; open above and left, 62; above and right, 63; above, 57 |
| Base Floor | Under the pole, and inside, 81; open above and left, 93; above and right, 94; above, 80 |
| Moon | Under the pole, and inside, 89; open above, 90 |
| Pole | Open above, its top 14; the pole above and not below, its base 15; between, 13 |
| Lava | Open above, its surface 23; below, 25; it joins 24, the surface's other picture |
| Water | Open above, its top 101; below, 103; it joins 102 |

Each ground counts every other ground, the other tiles solid all round
(stone, brick, metal, crates, ice, the breakable and hidden tiles) and
the slopes as its own beside it, so that grass meeting a cave's floor or
a crate has no edge there; under any of the pole's tiles (its letter
`P=group Pole`) a ground is its inside, the pole's foot covering it.
Every group picks as the sample game's levels are made, ends and all.

### Backdrop pictures

Four pictures for backdrop layers ([lvl.md](../formats/lvl.md#backdrops)),
drawn by the same code and written by the sample game into its folder,
there to be changed or used in a game of one's own. Each is clear where
it shows nothing, so that the sky and the layers behind it show through:

| File | Size | What |
|---|---|---|
| `mountains.png` | 320 x 112 | A range of grey peaks with snow on their tops, lit from the left, joining at its sides to repeat across |
| `hills.png` | 320 x 64 | Rounded green hills, a lighter rim and flecks on them, joining at its sides |
| `clouds.png` | 256 x 96 | White clouds, flattened below, with light cyan undersides, none crossing its top or bottom, joining at its sides, to repeat both ways |
| `planet.png` | 64 x 64 | A planet of blue seas and green land, white at its poles, its night side dithered dark, for a sky of stars |

### The sprites

The hero, with messy hair, goggles, a teal jacket, blue trousers and red
boots, in each of their moves; seven enemies (a shelled beetle, a ball on
a coil, an eye on bat's wings, a horned beast, a ceiling clinger with a
sack of a body, a squat robot, a nozzle in the wall); the items, platforms, switches, floor plates, holders, signs, doors,
checkpoints and the map's entrances and teleporters (a level's as well); the power-ups, a
bubble for swimming, a pogo stick and a blaster, drawn after the rest in the sheet so
that the frames before keep their places; then the map's wanderers, a purple
spiny beast and a knight with a red pennant, each in two steps, and its
blocker, a stone guard with folded arms, drawn after those for the same reason;
a lantern, the editor's mark for a light object, and a night sky with a
crescent moon, its mark for a darkness; and a tick mark with three dots,
its mark for a collection; and last, for a game with items to carry, a
round bomb with a fuse (and its flash, lit), a key card, a flask and a
star charm; and after them, for a game with ladders, walls to cling to
and crates, the hero climbing in two steps, seen from behind, and
clinging to a wall, and a crate of planks with a brace across in a dark
frame. The sheet is 16 frames across and as many rows as they take,
9 for the engine's own. Their frames are listed in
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

### Weather and darkness

A level's rain, snow, leaves or dust, and its dark with the lights in it
([lvl.md](../formats/lvl.md#effects)), are drawn over the rest: the
weather behind the tiles or over everything, the dark last, under the
score box. Both are drawn in whole numbers from the level's tick, and
change nothing of the world. Both cost little: the weather is so many
pieces a square of 512 pixels, only those in the view drawn, and the
dark works out each light only over the pixels it reaches, each pixel
once more to dim it.

### What's drawn

Only what's in the view, or near enough to it that its picture reaches
in, is drawn: each actor whose box comes within the art's reach of the
view, the farthest any frame, the game's or the engine's, goes from its
handle (with room for a key symbol), and each beam within 8 pixels of
it. The editor's map is drawn the same way, by the reach at its zoom.
The screens are the same as if everything were drawn.

A broken tile's four pieces are its own picture's quarters, flung out and
falling. A bomb's blast is a disc of fire as wide as its reach, rings of
orange and yellow, its middle burning out from the inside over the last
half of its 24 ticks. An item box shakes for a moment at each hit, and
broken flies apart in its own picture's quarters, as a tile does; a
bonus letter's plate has its letter drawn on it in black. A device is
drawn to its area's size: a grey cabinet with a blue panel of running
lights along its top and vents below, flashing white at a hit, and once
destroyed a dark, cracked stump with a wisp of smoke rising. A crusher
([objects.md](objects.md#scripted-events)) is drawn to its area's size,
a blue-grey steel block framed in black and a lighter edge, rivets each
8 pixels, and a band of yellow and black stripes along its bottom. A
rising liquid is drawn from its top to its area's bottom over the
players and the front tiles, water a blue shade seen through, lava a
red one nearly opaque, its top a brighter line in runs of 4 pixels a
pixel up and down, moving along every 6 ticks. A rope
([objects.md](objects.md#crates-and-ropes)) is a line two pixels thick
of brown and orange from where it hangs, at its angle, with a knot at
its end. None of these has a sprite, so none needs one in sprites.ini. A found secret area's tiles fade by an ordered dither, a
quarter of their pixels at a time. An enemy with a health bar shows it
120 pixels wide at the top of the screen, in red on dark red, shrinking
with each shot. In a level 1,024
tiles wide holding 20,000 objects, the world is drawn in 0.6 ms a frame
in place of 9.7, and the editor's whole screen in 2.4 ms in place of 18
(a release build, on one core of a 2.1 GHz Xeon).

## In Reluva

`builtinTiles()`, `builtinSprites()` and `backdropArt()` (`src/engines/platformer/render/art.cpp`)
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
  `platformer.unit.objectives` checks the boxes', letter's, device's
  and word's frames come after the frames before them, and that a box
  is drawn; their screens were looked at.
  `platformer.unit.climbing`'s `art` checks that a crate and a rope are
  drawn, the ladder, vine and slick tiles' kinds, and the new frames;
  a screen of a ladder, a vine, a slick wall, a stack of crates and a
  player on a rope was looked at, and the crate's frame made darker
  than its first, which was lost against the engine's yellow.
  `platformer.unit.autotile` checks the engine's groups against every
  tile of the sample's levels that's a group's, the ground under its
  poles' feet among them, and a pole put up on grass and taken away; the
  new ends were looked at painted in the editor. The backdrop pictures were looked at
  in the sample's levels and story.
