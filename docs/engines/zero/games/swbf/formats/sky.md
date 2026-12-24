# Star Wars Battlefront: skies (`sky_`)

> **Status:** partial · **Code:** `src/engines/zero/formats/sky.cpp` · **Checked on:** English 1.0, all 21 maps · **Confidence:** confirmed unless marked

## Overview

A map's light, fog and far distance, as [settings](worlds.md#settings-sky_-prp_-bnd_).
How they're drawn is in [drawing.md](../systems/drawing.md). An address is
where the program reads or uses the setting.

## Layout

Colours are 0 to 255, distances in metres along the view, angles in
degrees. A name in the form `#91e9c28b` isn't known, only its hash.

### `SkyInfo`

Read at 0x51db40.

| Setting | What |
|---|---|
| `AmbientColor` | Stands for both of the next, for a map that gives neither (0x61a740) |
| `TopDirectionalAmbientColor`, `BottomDirectionalAmbientColor` | The light on things, on what faces up and down |
| `NearSceneRange` | Four numbers: a least and a most for where the near scene starts to fade, and for where it's gone. The view distance option is somewhere between |
| `FarSceneRange` | The same for how far the far scene goes; with one number, the most is half as much again |
| `#91e9c28b` | The near scene's fog colour, for maps with no far scene |
| `CharacterAmbientColor`, `VehicleAmbientColor` | For soldiers and vehicles; not used yet |

**`FogColor` and `FogRange` are in the files and never read.** Bespin's
fog is pure red there, and nothing in the game is.

There's a far scene when `FarSceneRange` is more than the near scene's
start. `yav1` has none: its range is 10 to 20.

### `SunInfo`

`Color`, and `Angle` with two numbers, a and b. The sun's light goes the
way (-sin b cos a, -sin a, cos b cos a) (0x61b4c0). `ShadowColor` isn't
used yet.

### `DomeInfo`

Read at 0x51cd90.

| Setting | What |
|---|---|
| `DomeModel` | One for each model round the camera, with its `Geometry`, `Offset` and `MovementScale` |
| `TerrainEnable` | 0 on `bes1` and `kam1`: the [ground](terrain.md) isn't drawn |
| `LowResTerrain` | How the coarse ground looks, below |
| `Texture`, `Angle`, `Ambient`, `Softness`... | Not used yet |

`MovementScale` is how much of the camera's way a dome goes along with, so
that hills at 0.995 slowly pass *(inferred)*. `Offset` is how high the
camera is when it's level with the dome *(inferred)*: domes are about 6
metres round, so its -40 to 130 can't be how far up they stand.

`LowResTerrain` holds:

| Setting | What |
|---|---|
| `Texture` | A picture of the whole map |
| `DetailTexture`, `#6021b96f` | A picture laid over it, and how many times it goes in a cell |
| `FogColor`, `#cc60f1a1`, `#7e28d534` | The far scene's fog: its colour, where it starts and where it ends |
| `PatchResolution`, `#e6915cf6` | Not used |

A fourth number of `FogColor`, from 1 to 254, is how thick the fog is at
its end, of 255: the end is moved out to where it would be all fog.

## In Reluva

`readSky` reads what's marked as used. It takes the most of each range, as
for the longest view distance.

## Sources and checks

- **Where the facts come from:** the settings' names were found by hashing
  likely words; what's read, and how, is from the program's parsers.
- **How it was checked:** the unit test `zero.unit.maps`, and every map
  looked at in the data viewer.

## Open questions

- `SkyObject` (ships that pass overhead) and what's marked as not used.
- How `Offset` and `MovementScale` are applied: only their reading was
  found.
