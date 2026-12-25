# Dark Forces: paths (`.vue`)

> **Status:** decoded · **Code:** `src/engines/jedi/formats/model.cpp` · **Checked on:** all 14, in `DARK.GOB` · **Confidence:** layout confirmed; what the program does with it from the code unless marked

## Overview

How a model moves, a frame at a time, as text: ships landing and leaving,
and what they carry. A level's `.o` gives an object its path
([o.md](o.md#sequences)). The form is that of 3D Studio's own files of the
name *(published)*.

## Layout

In `DARK.EXE`: `0x30500` to `0x309b8`. Every line is looked at, and only
these are used:

| Line | What |
|---|---|
| `transform "name"` and 12 numbers | Where the thing of that name is in the next frame |
| `camera` and 8 numbers | The camera of 3D Studio's own view |

Others (`VERSION`, `frame`, `top`, `left`, `right`) are passed over. The
frames of several things are mixed, a line of each in turn, and a name of
`*` in the `.o` takes them all.

### Transform

The first nine numbers are three rows of three, which turn the model and
make it larger or smaller; the last three are its place: x, z, and its
height, which grows upwards here and downwards in the level *(published)*.

## In Reluva

- `parseVue` (`src/engines/jedi/formats/model.h`) reads one, every name's
  frames and the camera's. A file cut short between two lines can't be told:
  it has no count and no end.
- The data viewer's *Paths* page draws each from above.
- `reluva-tool jedi formats <install> vue` reads them all. Nothing moves by
  them yet.

## Sources and checks

- **Where the facts come from:** `DARK.EXE` at the addresses given; the
  files; and the [Unofficial Specifications](https://bitcores.neocities.org/df_specs/df_specs).
- **How it was checked:** all 14 read, their paths smooth in the viewer; and
  `jedi.unit.texts`.

## Open questions

- How many frames a second, and what the camera's numbers are, which only
  a developer's part of the program may use.
