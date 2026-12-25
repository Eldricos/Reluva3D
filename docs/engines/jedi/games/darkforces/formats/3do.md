# Dark Forces: models (`.3do`)

> **Status:** decoded · **Code:** `src/engines/jedi/formats/model.cpp` · **Checked on:** all 28, in `DARK.GOB` · **Confidence:** layout confirmed; what the program does with it from the code unless marked

## Overview

Things built of polygons, as text: ships, bridges, the mouse droid, the
Death Star of the map. A level's `PODS` name them ([o.md](o.md)). Jedi
Knight's models have the same ending and another layout.

## Layout

In `DARK.EXE`: `0x580c8`. Lines are read as a level's are
([lev.md](lev.md#layout)). The counts before a list are only for making
room: a list goes on until a line that isn't of it.

### Head

| Line | What |
|---|---|
| `3DO` version | 1.2 or later; 1.2, 1.20 and 1.30 are seen |
| `3DONAME` name | |
| `OBJECTS` n | How many parts |
| `VERTICES` n | In all; more than 500 is refused (`0x58311`) |
| `POLYGONS` n | In all; more than 400 is refused (`0x583bc`) |
| `PALETTE` file | Never used |
| `TEXTURES` n | Then a line for each, `TEXTURE:` file ([bm.md](bm.md)). `<NoTexture>` is none |

`_8X32.3DO` says it has eight parts and has six; the program leaves the
others empty (`0x59092`).

### Part

| Line | What |
|---|---|
| `OBJECT` "name" | |
| `TEXTURE` n | Its texture, from 0; -1 for none |
| `VERTICES` n | Then `number: x y z` each, y growing downwards |
| `TRIANGLES` n, or `QUADS` n | Then `number: a b c colour shading` each, with d after c for a quad |
| `TEXTURE VERTICES` n | Then `number: u v` each: across the texture and up it, from 0 to 1 |
| `TEXTURE TRIANGLES` n, or `TEXTURE QUADS` n | Then `number: a b c` each, with d for a quad: the places on the texture of the polygon of the same order |

The last two are needed for a part with a texture, and may be left out of
one without. Places on the texture are kept between 0 and just less than 1
(`0x58c73`).

### Shadings

| Word | What |
|---|---|
| `FLAT` | One colour, lit as one |
| `GOURAUD` | One colour, the light going evenly from corner to corner |
| `VERTEX` | The whole model is dots, one a vertex |
| `TEXTURE` | The texture, lit as one |
| `GOURTEX` | The texture, the light going evenly |
| `PLANE` | The texture as a floor or a ceiling has it: its places in the file aren't used |

## Behaviour

How each is drawn and lit is in [drawing.md](../systems/drawing.md#models).

- A polygon is seen from the side its corners go round to the right.
- A place on the texture, times the texture's size, is the pixel (`0x58c73`).
- A model with `_` in its file's name is drawn before all else in its sector
  (`0x58160`).

## In Reluva

- `parseModel` (`src/engines/jedi/formats/model.h`) reads one, and says at
  which line it can't. It refuses a vertex, a place or a texture that isn't
  there.
- The data viewer's *Models* page draws each, textured and unlit, turned as
  you like.
- `toSceneModel` (`src/engines/jedi/world/scene.h`) makes of it what's drawn.
- `reluva-tool jedi formats <install> 3do` reads them all.

## Sources and checks

- **Where the facts come from:** `DARK.EXE` at the addresses given; the
  files; and the [Unofficial Specifications](https://bitcores.neocities.org/df_specs/df_specs).
- **How it was checked:** all 28 read to their ends, and the ships and
  droid looked at in the viewer, their textures the right way up; and
  `jedi.unit.texts`, on one made in the test, whole, wrong in several ways,
  and damaged.
