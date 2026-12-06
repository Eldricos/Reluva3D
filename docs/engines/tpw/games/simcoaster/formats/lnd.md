# SimCoaster: the park's ground (`.lnd`)

> **Status:** partial · **Code:** `src/engines/tpw/formats/lnd.cpp` · **Checked on:** the US release's five `.lnd` files and the second recording · **Confidence:** confirmed unless marked

## Overview

Each world's terrain is in `Data/levels/<world>/terrain/`:

- `base.MD2`, a model ([md2.md](md2.md)) of everything around the park:
  hills, the border wall, the entrance plaza, the road, the river's
  channel. It
  has a hole where the park's own ground goes, x from 0 to 960 and z
  from 0 to about 860, its edge at y = 0.
- `base.lnd`, that ground: masks over it, cell by cell, and the
  textures it is painted with. This page.
- `base.map`, an attribute map of the world's tiles
  ([attribute-map.md](attribute-map.md)).
- A `.tct` file naming the paths' and queues' textures by number
  (`Arabian.tct`: `PathTex`, `0 an_squ1.tga`...), the numbers the saves
  give path cells ([paths.md](../systems/paths.md#the-textures)).

There are five `.lnd` files: the four worlds' `base.lnd`, and in the
Polar Zone's `terrain/proc_tex/` a copy of its own beside the pictures
it seems to have been built from (below). The Land of Invention's and
the Intro World's grounds have the same cells, with textures and
settings of their own.

## Layout

All numbers little-endian. The file is pictures one after another, each
its width, height and bytes a pixel (4 bytes each), then its pixels row
by row.

| Offset | Size | Field |
|---|---|---|
| 0x00 | 1 | 3: a version, perhaps *(guessed)* |
| 0x01 | 10 | Settings, not worked out (below) |
| 0x0B | | The cells: a picture 384 × 344, 4 bytes a pixel |

Then three times, for three sizes:

| Size | Field |
|---|---|
| 4 | 64, 32, then 16: the textures' border, two halves (below) |
| 1 | 0, 1, then 2 |
| | Six textures, 4 bytes a pixel: A (0 in all), R, G, B |
| | Seven masks, 1 byte a pixel |

Each size's pictures are half the last's, rounded down (192, 96, 48):
the same pictures for drawing the ground smaller, as a mipmap's levels
are *(inferred)*. In all five files the cells and the 39 pictures run to
the end exactly.

### The cells

A cell for every 2.5 × 2.5 units of the hole in `base.MD2`, 384 across x
and 344 along z, the first row at the far side, z ≈ 860 *(confirmed)*:
laid so, Land of Invention's holes fall on the prebuilt park's
([tpws.md](tpws.md#the-grid)) plaza outside the gates, every one of its
132 cells, and on its lake's tiles, and run down the middle of its
river's tiles, the channel's water in `base.MD2`; none on its bare
land. Turned the other way, 679 of its bare land's cells would be holes,
and 3 of the plaza's. A cell's four bytes:

- **Byte 0**: 255 where the park has ground, 0 where it has none and
  `base.MD2` shows through: the plaza and forecourt before the gates,
  the lake, and the river's water, its banks ground. In the Land of
  Invention's and the Intro World's, 215 cells are between; in the
  Polar Zone's, 43.
- **Bytes 1 to 3**: the red, green and blue of the Polar Zone's
  `proc_tex/control.fsh`, a 384 × 344 picture (correlations 0.87, 0.99
  and 0.92 against its pixels). Byte 2 lays the middle layer and byte
  3 the top over the base *(inferred)*: where the second recording
  shows the Polar Zone's ground north of its gates, snow lies where
  byte 3 is high, ice crystals where byte 2 is, and the cobbles of its
  base between. Byte 1, a fine grey noise cut by the river, isn't
  placed.

### The textures and masks

The Polar Zone's `proc_tex/` folder holds what look like their sources,
each 128 × 128, all of them recognisable in its `base.lnd`:

| In the file | Its source |
|---|---|
| Textures 0 to 5 | `base1.fsh`, `base2.fsh`, `mid1.fsh`, `mid2.fsh`, `top1.fsh`, `top2.fsh`: two for each of three layers |
| Masks 0 to 2 | `baseblend.tga`, `midblend.TGA`, `topblend.TGA`: each layer's blend mask, mixing its two textures |
| Masks 3 to 6 | `mid1cover.tga`, `mid2cover.tga`, `top1cover.tga`, `top2cover.tga`: a cover for each of the middle's and the top's textures |

Which mask is which comes from their sizes, the same in all four
worlds' files: each cover is its texture's size, and each blend mask
the size `settings.dat` gives it *(confirmed)*. Mask 4 is
`mid2cover.tga` pixel for pixel; the others, resized, correlate with
their sources. `basecover.tga` is the same picture as `midblend.TGA`
and `topblend.TGA`, and the file has no place of its own for it.

In the file each is resized and given a border for repeating: the
picture is a size from the folder's `settings.dat` plus the level's
first number, 64 at the first size (`base1`: 148 + 64 = 212), its edges
the far sides repeated. `settings.dat` holds 28 words, a group for each
layer:

| Layer | First texture | Second texture | Blend mask | Settings |
|---|---|---|---|---|
| Base | 148 × 148 | 128 × 128 | 128 × 228 | 48 40 |
| Middle | 178 × 178 | 128 × 128 | 218 × 218 | 40 90 68 40 |
| Top | 158 × 158 | 128 × 148 | 158 × 158 | 97 30 55 50 |

The settings are the `.lnd`'s ten settings bytes, in order *(confirmed)*:
two for the base, four for each of the others, a pair for each cover
perhaps *(guessed)*. The textures' sizes differ, so their repeats
don't line up into a pattern of their own *(guessed)*.

## Behaviour

How the game paints the ground from these isn't known. Reluva's guess,
set beside the second recording:

- **The textures' scale:** a texel of the largest size is about a
  sixteenth of a cell. The Polar Zone's cobbles (`base2`, 128 texels
  a side) match the recording's best at 90 pixels a repeat, where a
  path square, 4 cells, is 46 *(confirmed)*: 128 texels to about 7.8
  cells.
- **The layers:** each layer's two textures mixed by its blend mask; the
  middle laid over the base, and the top over both, as much as
  2 × weight + cover − 1, clamped from 0 to 1, where the weight is the
  cell's byte (2 for the middle, 3 for the top) smoothed between the
  cells' middles, and the cover is the layer's two covers mixed by its
  blend mask *(guessed)*. So a layer's edges follow its covers'
  shapes: the recording's snow lies over the cobbles in soft wisps,
  and its ice in crystals, as `top1cover` and `mid1cover` are drawn. Mixed by the bytes alone, the layers
  would meet in smooth fades, which the recording doesn't show.

The settings bytes and byte 1 aren't used.

## In Reluva

`Land` (`src/engines/tpw/formats/lnd.cpp`) reads the cells and the
three sizes' textures and masks. The viewer's Worlds page draws each
world's `base.MD2` with the ground laid flat at y = 0 in its hole,
painted by the guess above (`paintGround`,
`src/engines/tpw/ui/world_view.cpp`) from the second size, eight pixels
a cell, half the game's scale, to keep the picture to 34 MB;
`reluva-tool tpw world-shot <game folder> <world folder> <out.png>`
draws the same to a PNG. `reluva-tool tpw terrain-check` reads every
`.lnd` and attribute map; the game-files test runs it
(`tpw.gamedata.terrain`).

## Sources and checks

- **Where the facts come from:** the US release's five `.lnd` files
  (November 2026): the pictures' sizes walked to each file's end; the
  cells drawn as pictures and laid over `base.MD2`'s hole; the Polar
  Zone's `proc_tex/` pictures set beside the file's, by eye, and its
  control picture against the cells by correlation.
- **How it was checked:** all five read with `reluva-tool tpw
  terrain-check`; the four worlds drawn with `world-shot`, the ground
  meeting the surroundings; Land of Invention's holes set against the
  prebuilt park's cells, and the fly-in's forecourt grey before the
  gates, as the recording's at 1:48. The painting set beside the second
  recording: the Polar Zone's ground north of its gates (6:29 into its
  thirteenth part), the textures' scale by matching the cobbles at
  sizes from 60 to 180 pixels, and the rule by eye among four tried;
  the Land of Invention's grass with its sparse brown earth (2:20 into
  its sixth part). The unit tests read a ground built in the test
  (`tpw.unit.formats`), and paint one (`tpw.unit.ui`, `paint-ground`).

## Open questions

- How the game mixes a layer by its weight and its covers: the rule
  above is fitted by eye; the settings bytes may set it.
- What byte 1 does.
- Whether the ground can be raised and lowered, and where its heights
  would be kept.
- Where the game finds the Intro World's surroundings' textures: its
  `base.MD2` names Land of Invention's (`ns_oh01.tga`...), which only
  that world's folders hold, so Reluva looks there
  ([md2.md](md2.md#finding-the-textures)).
