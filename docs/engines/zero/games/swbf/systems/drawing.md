# Star Wars Battlefront: drawing a map

> **Status:** partial · **Code:** `src/engines/zero/render/` · **Checked on:** English 1.0, all 21 maps · **Confidence:** confirmed unless marked

## Overview

How a map is drawn: in two scenes, a coarse one far off and the full one
over it, with Direct3D 8's vertex and pixel shaders. The facts are from the
shaders' bytecode in the game's files, and from the parts of the program
that set their constants.

## How it works

### Two scenes

1. **The sky's domes**, behind everything.
2. **The far scene:** the coarse ground and what stands far off, with the
   sky's fog. Things with a [coarse model](../formats/models.md#levels-of-detail-gmod)
   are drawn with that *(inferred)*.
3. **The near scene**, over it: the ground, things, plants and water. Its
   alpha fades out between the two ends of the
   [near scene's range](../formats/sky.md#skyinfo), so the far one shows
   through.

A map with no far scene fogs the near one instead, over the same distance.

### Light on models

- **Ambient:** a mix of the sky's two colours by the way a surface faces:
  half and half where it's upright.
- **Baked light** (vertices with bit 0x100): in place of the sky's ambient
  and the sun, which are then black (0x5fea74, 0x5feae4). Only a shine
  still has the sun's colour.
- **The sun:** its colour by the cosine between its way and the normal.
- **Up to four point lights:** each by the cosine as well, and by
  1 - (distance / radius)².

The sum is at most 1, and multiplies the picture. A vertex colour with bit
0x80 is a tint, and multiplies it too.

### Kinds of shading

| Kind | What it does |
|---|---|
| `Normal` | Just that |
| `Bump` | The second texture is a normal map: red goes along the picture's u and green along its v. The sun is worked out by the pixel. With flag 0x20 it shines, by the map's alpha |
| `Specmap` | It shines by the picture's own alpha |
| `Scroll` | The picture moves, by its two numbers a second, backwards (0x642450) |
| `Detail` | A second picture over it, its colour doubled |
| `Refraction`, `glow` | Not worked out |

A shine is the cosine between the normal and the way halfway between the
sun and the eye, to a power. The material's number is that power up to 24;
above, half of it and 12 (0x649090).

### Ground

- **The picture:** its three textures by their shares, times the baked
  light doubled, which may go up to 2. All the ground has baked light, so
  no ambient is added: where it's black, so is the ground.
- **The detail texture** (`DTLX`) goes once over a cell. Its colour is
  doubled and multiplies the rest. It fades with distance, and is gone at
  eight cells, at most 48 metres (0x626fe7).
- **The coarse ground** has no light of its own: the map's whole picture
  goes over it, half a cell aside (0x625730).

### Plants

[Plants](plants.md) are cut out by their picture's alpha at a quarter. No
light of the sky's falls on them, but their colour goes by the ground's.

### Water

The program has several kinds of water, for better and lesser graphics
cards. The plainest is the water's colour times its texture, plus a glint
of the sun. The glint shows where pictures say, one after another, each
mixed into the next. The map's [`fx__` chunk](../formats/water.md) names
them all.

The better kinds draw the scene mirrored in the water, and bent below it.

## In Reluva

`MapScene` draws a map, and `Assets` its models, through `gfx::Shading`
([the shared shaders](../../../../../DEVELOPMENT.md#draws-of-several-textures)).
The data viewer's Maps page shows it. What isn't drawn yet is in
[KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md).

## Sources and checks

- **Where the facts come from:** the `SHDR` chunks, as Direct3D's
  documented shader bytecode; the program, at the addresses given.
- **How it was checked:** each part of the shading has a cell in the
  render check, with the colour it should give. The data viewer was used to
  look at every map. Nothing has been compared with the original's picture yet.

## Open questions

- How far the detail texture of the `Detail` kind repeats: its two numbers
  aren't worked out, so it isn't drawn.
- How sharp the glint on water is.
