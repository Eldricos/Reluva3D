# Dark Forces: paths (`.vue`)

> **Status:** decoded · **Code:** `src/engines/jedi/formats/model.cpp` · **Checked on:** all 14, in `DARK.GOB` · **Confidence:** confirmed unless marked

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
height, which grows upwards here and downwards in the level.

## Behaviour

An object with `LOGIC: KEY` goes by the path that its `VUE:` names (`0x301c1`), and by
its `VUE_APPEND:` after that, then from the start again, for ever.

- **How fast:** a step every 9 ticks, 145 of which are a second, or 145.65 over its
  `FRAME_RATE:`. It skips those it's late for.
- **`PAUSE: TRUE`** has it wait at the start of each file, till a script sends
  `WAKEUP` to the sector it's in ([machinery.md](../systems/machinery.md#messages)).
- **Where it is:** the first step's sector is found by its place, and after that by
  the walls it goes through (`0x302ef`).

## In Reluva

- `parseVue` (`src/engines/jedi/formats/model.h`) reads one, every name's
  frames and the camera's. A file cut short between two lines can't be told:
  it has no count and no end.
- The data viewer's *Paths* page draws each from above.
- `reluva-tool jedi formats <install> vue` reads them all.
- `Flights` (`src/engines/jedi/world/flights.h`) moves a level's objects by them.

## Sources and checks

- **Where the facts come from:** `DARK.EXE` at the addresses given; the
  files; and the [Unofficial Specifications](https://bitcores.neocities.org/df_specs/df_specs).
- **How it was checked:** all 14 read, their paths smooth in the viewer; ships
  followed in the original's own code and in Reluva, their places and turns the same in
  every frame, in the Secret Base and in Nar Shaddaa; and `jedi.unit.texts` and
  `jedi.unit.machinery`.

## Open questions

- What the camera's numbers are. Only a developer's view uses them, for an object
  named `CAMERA`.
