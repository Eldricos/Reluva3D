# Dark Forces: colormaps (`.cmp`)

> **Status:** decoded · **Code:** `src/engines/jedi/formats/palettes.cpp` · **Checked on:** all 14 in the copy at hand · **Confidence:** confirmed unless marked

## Overview

How each of a palette's colours looks in less light. Each level has one
for its palette, with the level's name: 13 in `DARK.GOB`, and
`NARSHADA.CMP` in `TEXTURES.GOB`.

## Layout

| Offset | Size | Field |
|---|---|---|
| 0 | 8,192 | 32 strengths of light, from the darkest, of 256 bytes each: the colour to draw in place of each colour |
| 8,192 | 128 | How the player's own light falls off: 0 to 31, never less than the byte before |

## Behaviour

The colour drawn is the one at 256 times the light, plus the colour. A sector's
light is 0 to 31 ([lev.md](lev.md)), less with distance
([drawing.md](../systems/drawing.md#light)). At 31 the file isn't used. The first 32
colours are themselves at every strength, in every file, so what's drawn
in them shines in the dark.

The 128 bytes at the end are used when the headlight is on, or a shot
lights the player's surroundings: one for each quarter of a unit away, the last for all
that's farther, 0 for the most light and 31 for none
([drawing.md](../systems/drawing.md#light)).

## In Reluva

`parseColormap` (`src/engines/jedi/formats/palettes.h`) reads one, and
refuses any other size. The data viewer's *Palettes* page shows the colours
at each strength, the brightest at the top, over the falling light's curve.
`reluva-tool jedi formats <install> cmp` reads them all. `SceneRenderer`
(`src/engines/jedi/world/renderer.h`) lights the levels by them.

## Sources and checks

- **Where the facts come from:** the files; `DARK.EXE` (`0x50ef8`); and
  the [Unofficial Specifications](https://bitcores.neocities.org/df_specs/df_specs).
- **How it was checked:** in the pictures of the levels
  ([drawing.md](../systems/drawing.md#sources-and-checks)); in the viewer, each colour goes evenly from
  itself to darkness; and `jedi.unit.pictures`.

## Open questions

- Whether light above 31, or the published values up to 39 at the end,
  mean anything to the program: no file has them.
