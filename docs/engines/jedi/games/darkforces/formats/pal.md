# Dark Forces: palettes (`.pal`)

> **Status:** decoded · **Code:** `src/engines/jedi/formats/palettes.cpp` · **Checked on:** all 15 in the copy at hand · **Confidence:** confirmed unless marked

## Overview

The 256 colours a level is drawn in: one for each of the 14 levels, and
`WAIT.PAL`. All are in `DARK.GOB`. A level's `PALETTE` line names its own
([lev.md](lev.md)). The cut scenes' and menus' palettes are another kind,
[pltt.md](pltt.md).

## Layout

768 bytes: 256 colours, each a byte of red, green and blue, 0 to 63, as the
VGA takes them.

## Behaviour

Colour 0 is see-through in the pictures that have any
([bm.md](bm.md), [fme.md](fme.md), [wax.md](wax.md)).

The first 32 colours keep their brightness in the dark: every colormap
gives each of them itself at every strength of light ([cmp.md](cmp.md)).

## In Reluva

`parsePalette` (`src/engines/jedi/formats/palettes.h`) reads one, and
refuses any other size. The data viewer's *Palettes* page shows them, and
`reluva-tool jedi formats <install> pal` reads them all.

## Sources and checks

- **Where the facts come from:** the files, and
  the [Unofficial Specifications](https://bitcores.neocities.org/df_specs/df_specs).
- **How it was checked:** the levels' textures and sprites look right in
  them; and `jedi.unit.pictures`.
