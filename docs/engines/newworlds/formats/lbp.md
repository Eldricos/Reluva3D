# Star Trek: New Worlds: textures (`.lbp`, `.mp0`–`.mp4`, `.eb0`, `.eb1`, `.fbp`)

> **Status:** decoded · **Code:** `src/engines/newworlds/formats/texture.cpp` · **Checked on:** the 2,108 textures of the 23 retail archives that hold any · **Confidence:** confirmed unless marked

## Overview

Every picture the game has: the models' and the ground's textures, mipmap
levels (`.mp0`-`.mp4`), environment maps (`.eb0`, `.eb1`), the interface's
pictures and the fonts' images (`.fbp`). They are stored in the `.cat`
archives with chunk tag `0x16` ([cat.md](cat.md)), alone or in texture
sets.

## Layout

All values little-endian.

```text
u32 format           1 = one layer (opaque), 6 = two layers (with alpha)
u32 palette count    256
palette              count × 4 bytes: blue, green, red, 0 (a Windows RGBQUAD)
u32 colour-key flag  0 = no key, 1 = a key index follows
[u32 key index]      only if the flag is 1: pixels with this index are transparent
u32 width
u32 height
layer 1              width × height bytes: palette indices
layer 2              format 6 only: width × height bytes of alpha
```

Every texture size in the archives fits 8 + 1024 + 12 + 2 × w × h (or
w × h for format 1) with a power-of-two width and height. With the palette
read as blue, green, red, `explode.lbp` is orange and yellow fire; read as
red, green, blue it isn't.

### Formats

`reluva-tool newworlds tex-survey` over all the retail archives (2,108
textures):

| Format | Key flag | Count | Used for |
|---|---|---|---|
| 1 | 0 | 1,559 | most textures: terrain and building `.lbp`, every mipmap level `.mp0`–`.mp4`, environment maps `.eb0/.eb1`, fonts `.fbp` |
| 6 | 0 | 479 | textures with transparency or glow: effects, trees, bushes, some unit skins |
| 1 or 6 | 1 | about 70 | colour-keyed: interface pictures (`lbp/gui/...`), the sprites under `res/kurtscou/`, a few star and planet textures |

What the alpha layer means is the material's to say: in a model
description's layered materials it marks the texels that glow, elsewhere
it is transparency ([mdl.md](mdl.md#material-lists)). The alpha of the
`pad` texture, for one, is the four panels of hazard stripes the
Federation buildings' aprons show.

### Colour-keyed textures

When the flag is 1, a u32 key index comes before the width and height
(found by working back from the survey, which had read the key and width
as the width and height). The key index is the transparent colour:
`reluva-tool newworlds tex-keys` over all 69 colour-keyed textures:

- Interface pictures (`lbp/gui/...`): key 255 (191 in `pbbutt.lbp`), always
  pure magenta `#ff00ff`. In the cursors three corners are the key and the
  top left is the pointer's tip.
- Sprites in `res/kurtscou/` (`kscout*`, `ktank*`): a black index, in all
  four corners of every one.
- Star fields and planets (`lbp/txr/solsys/stars*`, `tabras*`): key 254,
  black, so space is transparent.
- Pictures that fill their whole area (sliders, effects, padded buttons)
  don't have the key in their corners: only 32 of the 69 have it in all
  four.

`res/kurtscou/ksmile_m.lbp` has key 255 = black (51 pixels) but a
background of index 2, `#fe02fe`, nearly the magenta used everywhere else;
it sits with other test sprites in a developer's folder, so it's probably
unused *(guessed)*.

### Texture sets

Container tag `0x29` holds an `.mmb` (tag `0x2a`) followed by one or more
levels (`.mp0`, `.mp1`… or `.eb0`, `.eb1`). `rb_muzzl.mmb` is `01 01 00 00`
followed by the float 0.25; the second byte may be the number of levels
(`rb_muzzl` has only `.mp0`) *(guessed)*. Mipmap levels halve in size each
level, each with its own palette: `lbp/txr/map/aln/brid01` is 256 × 256,
128 × 128 and 64 × 64 (66580, 17428, 5140 bytes). The executable names a
texture by its set's resource id (the model descriptions' material lists,
[mdl.md](mdl.md#material-lists)).

### Sprite sheets

Some textures are grids of frames: `rimpact.lbp` (256 × 256) is a 4 × 4
grid of 64 × 64 frames, and `explode.lbp` and `metrail.lbp` 4 × 8. Their
frames are given by the material that uses them (an animated sheet's
columns and rows, [mdl.md](mdl.md#material-lists)) or by the effect that
plays them ([combat.md](../systems/combat.md#weapon-effects)).

### Padded pictures

Some interface pictures (`basebut1.lbp`, `smlogos.lbp`, `kln/ops2crnr.lbp`)
have solid bars along their right and bottom edges, padding to a
power-of-two size *(inferred)*. The interface draws only the cells its
tables name ([interface.md](../systems/interface.md#the-in-game-interface)).

## In Reluva

`Texture` (`src/engines/newworlds/formats/texture.cpp`) decodes both
formats, keeping the alpha layer apart (`Texture::alpha`), as a material
may use it as glow or as transparency. The data viewer's textures page
shows every texture (**Left/Right**, **F** filters: all, failed,
colour-keyed, with alpha). Commands:

- `reluva-tool newworlds lbp-info <file> [output prefix]` decodes one,
  showing its key and colours, and writes `<out>.bmp` and `<out>_alpha.bmp`;
- `reluva-tool newworlds tex-survey <file.cat>...` groups every texture by
  its header;
- `reluva-tool newworlds tex-keys <file.cat>...` compares each colour key
  with the picture's corners.

## Sources and checks

- **Where the facts come from:** `rommisc.cat`'s textures decoded with
  `lbp-info` (October 2026): `rom_hs`, `rflare` and `rb_muzzl`, decoded at
  their header's size, look right, and their data is exactly 2 × w × h;
  then the surveys of every archive.
- **How it was checked:** `tex-survey` found no texture in the retail
  archives outside formats 1 and 6, with or without a key, and the colour keys were
  checked against the pictures' corners (`tex-keys`).

## Open questions

- Whether `.mmb`'s second byte is the number of levels.
