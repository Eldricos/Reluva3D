# Dark Forces: the cut scenes' sets of pictures (`ANIM`)

> **Status:** decoded · **Code:** `src/engines/jedi/formats/delta.cpp` · **Checked on:** all 127 in the copy at hand · **Confidence:** confirmed unless marked

## Overview

Several pictures in one file: a cut scene's moving part, or the parts of a
menu or a briefing, such as each button up and down. They're in the
`.lfd` archives ([lfd.md](lfd.md)).

## Layout

| Offset | Size | Field |
|---|---|---|
| 0 | 2 | How many pictures |
| 2 | | The pictures |

Each picture is its size (4 bytes) and then a whole `DELT` of that size
([delt.md](delt.md)).

## In Reluva

`parseAnimation` (`src/engines/jedi/formats/delta.h`) reads one. The data
viewer's *Screens* page shows them, a picture at a time, and
`reluva-tool jedi formats <install> anim` reads them all.

## Sources and checks

- **Where the facts come from:** the files, and
  the [Unofficial Specifications](https://bitcores.neocities.org/df_specs/df_specs).
- **How it was checked:** every picture in every file read to its end, and
  some looked at in the viewer; and `jedi.unit.pictures`, on a set made in
  the test: whole, cut short at each byte, and damaged.
