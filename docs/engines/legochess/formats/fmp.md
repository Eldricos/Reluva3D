# LEGO Chess: the faces' looks (`.fmp`)

> **Status:** partial · **Code:** `src/engines/legochess/formats/model.cpp` · **Checked on:** the English release, all but the two of an older layout (December 2026) · **Confidence:** from the code

## Overview

One beside each `.msh` ([msh.md](msh.md)), of the same name: how each of
its faces is drawn. A face's texture is a number, which a `.loc` in the
same folder turns into a picture ([loc.md](loc.md)).

## Layout

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | where the list below is, always 12 |
| 4 | 4 | where the materials are, 0 for none |
| 8 | 4 | 0 |
| 12 | 4 | where the surfaces are |
| 16 | 4 | where the faces' surfaces are: a number for each face of the `.msh` |
| 20 | 4 | how many surfaces |

### A surface

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | its texture, `0xffffffff` for none |
| 4 | 4 | flags |
| 8 | 24 | where each corner is on the texture: two floats, 0 to 1 |

| Flag | What it does |
|---|---|
| bits 0 to 8 | the material, if `0x4000` is set |
| `0x200` | nothing was found that reads it *(seen, not traced)* |
| `0x400` | drawn after the rest, the farthest first (0x44cf52, 0x450c80) |
| `0x800` | part of the drawing group; DirectX's plug-in does nothing more with it |
| `0x1000` | the page's key colour is left out |
| `0x2000` | drawn without its texture |
| `0x4000` | the light is multiplied by a material's colour |
| `0x8000` | blended by the page's alpha |

Bits 11 to 15 also choose one of a texture's 32 drawing groups, the first
16 of which are drawn before the others (0x455410). What the top four do is
read from the DirectX plug-in (`KLIB_DirectX_PlugIn.dll`, 0x10003070),
which sets Direct3D's states by them.

### A material

48 bytes, to the end of the file: a colour as three floats, 0 to 1, and
packed with an alpha; then twice three zeros and a packed colour. The
light is multiplied by the first, and the alpha is taken from the packed
one (0x457b50). 263 files have materials, of five different values.

## In Reluva

`FaceMap` reads a file, for the number of faces its model has. The viewer
draws textures, key colours, alpha, order and materials' colours; not a
material's own alpha.

- `reluva-tool legochess model <game folder> <model>` counts a model's
  faces by texture and flags.

## Sources and checks

- **Where the facts come from:** the program's drawing and its DirectX
  plug-in, at the addresses above.
- **How it was checked:** every face of every model has a surface that's
  there, and every texture number of the game (3,305) is in exactly one
  `.loc` of its folder; `legochess.unit.models`.

## Open questions

- What `0x200` and `0x800` were for.
- What Software and Glide do otherwise.
