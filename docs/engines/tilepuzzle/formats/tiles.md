# Tile Puzzle: a game's own pictures (`tiles.png`)

> **Status:** decoded · **Code:** `src/engines/tilepuzzle/render/art.h` · **Confidence:** Reluva's own

## Overview

A game with a `tiles.png` in its folder is drawn with it instead of the
engine's own pictures. The level editor [draws them](../systems/editor.md#drawing-the-games-pictures)
(F9). To do it in a paint program instead, have the engine's written out, and
change them there:

```sh
reluva-tool tilepuzzle tiles tiles.png
```

## Layout

A PNG 256 pixels wide: 16 tiles in a row, each 16 by 16 pixels, in up to 11
rows. They are in the order of `Tile` in `src/engines/tilepuzzle/render/art.h`,
which is that of the picture the command writes.

- A pixel more than half see-through shows what's under it: the floor under a
  key, say. Under the ground itself there's only black.
- A place left empty, or in a row the picture doesn't have, keeps the engine's
  own tile: a game need only draw those it changes.
- In gates, burrows, boulder makers, spears' holes, jets, traps, switches, plates, levers,
  crystals, teleporters and golems, magenta (`#AA00AA`) becomes the dark shade of their
  [link colour](../systems/rules.md#link-colours), and pink (`#FF55FF`) the
  bright one.
- The [symbols](../systems/rules.md#symbols) of the colours aren't in it: they are
  drawn over the top right corner of a tile, 7 pixels wide and high.
- A level door has three pictures: open, shut and beaten. The medal won there is
  drawn over the bottom of it.
- A gem gate has two pictures: shut and open. Its number is drawn over the lower
  half of the shut one.
- The four ice corners are one picture, turned.
- Running water is drawn over the ground, moved along the way it goes, so its
  edges have to meet.
- A beam's four pictures each go from the middle of a tile to one side. A cell
  has one for each side its light goes through.
- A lever's turn is drawn over it in the editor alone.
- A brazier has three pictures: with embers, and two alight.
- Creatures have a picture for each way they face, or for each foot.
- The pictures of secret doors, invisible walls and fake walls are only seen in
  the editor. In the game they are drawn as the wall or floor around them.
- A thin wall is between two cells, so half of its picture is drawn over each:
  the upright one over the cells on its left and right, the level one over
  those above and below.
- A spear is its tip, pointing one of four ways, and behind it a shaft, upright or
  level, for each cell. Its hole is drawn over what hasn't come out yet.
- The last places aren't used.

### The palette

The game is drawn in the EGA's 16 colours. Any other colour becomes the
nearest of them.

| Colours | |
|---|---|
| Dark | `#000000` `#0000AA` `#00AA00` `#00AAAA` `#AA0000` `#AA00AA` `#AA5500` `#AAAAAA` |
| Bright | `#555555` `#5555FF` `#55FF55` `#55FFFF` `#FF5555` `#FF55FF` `#FFFF55` `#FFFFFF` |

## In Reluva

`Art::loadSheet` reads it, and `Art::sheet` makes the engine's own. A sheet
of another width, or cut off within a row, is refused with a message.
`TileEdit` (`src/engines/tilepuzzle/editor/tile_edit.h`) writes the tiles drawn in the
editor into it, and leaves the rest of the picture as it is, colours that
aren't the game's too.

## Sources and checks

- **Where the facts come from:** the layout is this engine's own; the
  palette is the EGA's standard one.
- **How it was checked:** `tilepuzzle.unit.formats` writes the engine's sheet
  and reads it back the same, one with other colours, and one with most
  places empty. `tilepuzzle.unit.editing` draws tiles into a sheet that another
  program has changed in the meantime.
