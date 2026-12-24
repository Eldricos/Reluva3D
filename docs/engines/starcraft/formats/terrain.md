# StarCraft: terrain (`.cv5`, `.vx4`, `.vf4`, `.vr4`, `.wpe`)

> **Status:** partial · **Code:** `src/engines/starcraft/formats/tileset.cpp` · **Checked on:** English 1.05 and a US CD, all 8 sets · **Confidence:** confirmed unless marked

## Overview

The ground is made of tiles of 32 by 32 pixels, each of 16 squares of 8 by
8. `tileset\` has five files for each of five kinds of terrain: `badlands`,
`platform`, `install`, `ashworld` and `jungle`. Three have a second set
too, `ashworld-nc`, `badlands-nc` and `jungle-nc`.

## Layout

### `.cv5`: groups of tiles

52 bytes a group. A map's number for a tile is its group times 16, plus its
place there.

| Offset | Size | Field |
|---|---|---|
| 0 | 20 | What the group is; not worked out |
| 20 | 2 × 16 | The tiles' pictures: records in `.vx4` and `.vf4` |

### `.vx4`: tiles' pictures

32 bytes a tile: 2 for each square, from the top left in rows. The low bit
says the square is mirrored left to right; the rest is its number in
`.vr4`.

### `.vf4`: what squares are like

32 bytes a tile, 2 of flags for each square. Bit 0: units on the ground can
be there. The others aren't worked out.

### `.vr4`: squares' pixels

64 bytes a square, in rows, indices into the palette.

### `.wpe`: the palette

256 colours of 4 bytes: red, green, blue and 0.

## In Reluva

`Tileset` reads a set and draws its tiles. `reluva-tool starcraft terrain`
shows every tile of a set, and `map` a map's ground; with `-walk`, it
darkens where nobody can walk.

## Sources and checks

- **Where the facts come from:** comparing the files: the largest number
  in each is one less than the records of the next.
- **How it was checked:** The Hunters was drawn and looked at: the ground
  has no seams, and with `-walk` the cliffs' rims and the water are
  what's dark. `starcraft.unit.formats` (`terrain`) reads a set made in
  code.

## Open questions

- A group's first 20 bytes, and the other flags of a square: heights,
  ramps and where buildings can go are among them *(guessed)*.
- What the `-nc` sets are for.
- How the water's colours move.
