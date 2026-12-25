# Dark Forces: the cut scenes' palettes (`PLTT`)

> **Status:** decoded · **Code:** `src/engines/jedi/formats/palettes.cpp` · **Checked on:** all 83 in the copy at hand · **Confidence:** confirmed unless marked

## Overview

The colours of the pictures in an `.lfd` archive ([lfd.md](lfd.md)): a whole
palette in 75 of the 83, a part of one in the rest. An archive may have
several, one for each scene in it.

## Layout

| Offset | Size | Field |
|---|---|---|
| 0 | 1 | The first colour it gives |
| 1 | 1 | The last |
| 2 | 3 each | The colours: red, green and blue, 0 to 255 |
| End | 1 | 0 |

The values go up to 255, where a `.pal`'s go up to 63 ([pal.md](pal.md)).

## In Reluva

`parsePartialPalette` (`src/engines/jedi/formats/palettes.h`) reads one, and
refuses one of any size but the one its colours need. The data viewer's
*Palettes* page shows them, and its *Screens* page draws an archive's
pictures in them. `reluva-tool jedi formats <install> pltt` reads them all.

## Sources and checks

- **Where the facts come from:** the files, and
  the [Unofficial Specifications](https://bitcores.neocities.org/df_specs/df_specs).
- **How it was checked:** the pictures of the same archives look right in
  them; and `jedi.unit.pictures`.
