# Star Wars Battlefront: weather, dust and light in the air

> **Status:** partial · **Code:** `src/engines/zero/formats/air.cpp`, `src/engines/zero/render/map_air.cpp` · **Checked on:** English 1.0 · **Confidence:** read from the code unless marked

## Overview

What fills a map's air: rain, snow, drifting fog, dust, rays of light,
thunderstorms, flocks of birds, and Hoth's rumbling caves.

## How it works

Most of it is set by the map's [`fx__` chunk](../formats/effects.md), an
`Effect` each, and shows only with `Enable(1)`. The rest are things placed
in the map. In numbers of two, the first is the least.

| What | Maps |
| --- | --- |
| `Precipitation` | `hot1` snow; `kam1` and `yav2` rain |
| `Wind` | `hot1`, `kam1` |
| `Lightning` | `kam1`, `yav2` |
| `FogCloud` | `end1`, `geo1`, `rhn2`, `yav2` |
| `Godray` | `end1`, `geo1`, `rhn1`, `yav1`, `yav2` |

### Rain and snow

Read at 0x57f850, moved at 0x57fae0 and drawn at 0x593130. The drops of one
cube of 5 metres are repeated in all the cubes round the eye up to `Range`,
but not in the map's regions named `rainshadow`.

| Setting | What | When not given |
| --- | --- | --- |
| `Type` | `Streaks`: lines of one pixel; else squares that face the eye | squares |
| `ParticleDensity`, `ParticleDensityRange` | How many drops a cube has, and how much more or less | 30, 0 |
| `ParticleSize` | A square's half side | 0.02 |
| `Velocity`, `VelocityRange` | Metres a second down, and what each strays any way | 10, 1 |
| `AlphaMinMax` | Each drop has its own | 0.5, 0.5 |
| `StreakLength` | How long a streak is, in thirtieths of a second of its way | 1 |
| `Rotation`, `RotationRange` | Turns a second | 0, 2 |
| `GroundEffect`, `GroundEffectsPerSec`, `GroundEffectSpread` | An effect where it lands, how many a second and how far off | none, 10, 20 |
| `CameraCrossVelocityScale`, `CameraAxialVelocityScale` | How the camera's own speed bends streaks | 1, 1 |

The way each drop strays changes a little all the time, at a rate of 0.4 a
second. `Wind` moves them all along by `Velocity` (x and z), which changes
by up to `VelocityRange`, `VelocityChangeRate` times a second (0x57e900).

### Fog clouds

Read at 0x57f520 and drawn at 0x591ad0. `ParticleDensity` clouds of
`ParticleSize` metres drift over each square of 256 metres with `Velocity`,
`Height` metres above the ground, turning by `Rotation` half turns a second,
one way or the other. With `Range`'s two distances *a* and *b* and a cloud's
distance *d*, it's 1 − ((*d*² − (*a*² + *b*²)/2) / ((*b*² − *a*²)/2))² of its
`Color`'s alpha: none at either end, and all of it between.

### Rays of light

Each thing of the class `godray` has `NumRays` rays, within `SpreadRadius`
of it, that go the sun's way turned by the map's `OffsetAngle`, up to
`MaxLength` or the ground (0x577740–0x578eb0). Each is of several beams,
`MinRaysPerGodray` to `MaxRaysPerGodray` (8 at most), the more the nearer
its `Radius` is to `RadiusForMaxRays`. A beam:

- is `MinLifeTime` to `MaxLifeTime` seconds long, two fifths of it growing
  from half its width and no light, and two fifths going;
- is 0.1 metres to half the radius wide, most of them near the ray's edge;
- has an alpha of `MinAlpha` to `MaxAlpha`, and adds its light.

Rays fade between `FadeViewDistance` and `MaxViewDistance`, by the squares of
the distances, when they're looked along (1 − cos⁴), and within their radius
of the eye. `MaxGodraysOnScreen` are drawn at once, and come in within
a second. Those within 20 metres of one that's drawn come last (0x577667);
of the rest, Reluva takes the nearest *(inferred)*. The picture is
`fx_godray`, and the settings' other defaults are at 0x576c10.

### Dust and mist

Things of the class `dusteffect`; read at 0x439a80, moved at 0x439250 and
drawn at 0x523cc0.

| Property | What | When not given |
| --- | --- | --- |
| `NumParticles` | How many | 32 |
| `MinPos`, `MaxPos` | Where each starts, about the thing | −20 −1 −20, 20 1 20 |
| `MinVel`, `MaxVel` | Metres a second | −1 −3 −3, 1 3 3 |
| `MinSize`, `MaxSize` | Metres across | 10, 15 |
| `MinLifeTime`, `MaxLifeTime` | Seconds | 2, 3 |
| `Alpha` | The most; it comes in as many seconds, and goes in the last one | 0.5 |
| `HeightScale` | What heights are multiplied by, of places and pictures | 0.2 |
| `RadiusFadeMin`, `RadiusFadeMax` | How far from the middle it thins out, and is gone | never |
| `MaxDistance` | From how far it's seen; it fades over the last 200 metres | |
| `Texture` | | `whitesmoke` |

### Thunderstorms

`Lightning`, read and run at 0x57be60–0x57ceba. Every
`TimeBetweenFlashesMinMax` seconds there's a lightning of
`NumSubFlashesMinMax` flashes, `TimeBetweenSubFlashesMinMax` seconds apart;
the first sounds as `SoundCrack`, the others as `SoundSubCrack`. A flash
fades in `FadeTime` seconds, flickering more as it does. While it lasts, the
light comes from the lightning, `HorizonAngleMinMax` degrees up, and
`SunlightFadeFactor` of the sun's is left; a third of what's taken from it
goes to the light from all sides. Between flashes the sky is drawn
`SkyDomeDarkenFactor` as bright.

With the first flash, a bolt comes down 200 metres in the way one looks, by
the map's `LightningBolt("skybolt")`, if it has one: only `kam1` does. How
far off it is, and how it bends, are Reluva's own *(guessed)*.

### What hangs on a building

A class's `AttachEffect` or `AttachODF`, and the `AttachToHardPoint` after it
(one or more), hang something on the model's bones for as long as it stands:

- an [effect](../formats/effects.md): torches, fires, steam, waterfalls,
  fireflies, 25 classes of ten maps;
- a [patch](plants.md) of leaves, or a `godray`;
- a `Light`: `Color` (0 to 255), which reaches `OmniRadius` metres. With
  `FlickerType` `Flicker` (`kas1`'s bonfire) it flickers, by a rule of
  Reluva's own *(guessed)*. What's `Static` isn't lit again *(inferred)*.

### Birds

A mission's `SetNumBirdTypes(1)` and `SetBirdType(0, size, texture)` have
flocks pass on Bespin, Kashyyyk and Naboo: a V of birds (0x436a50), every 25
seconds, across what's seen, at 10 to 15 metres a second. None is lower than
`SetBirdFlockMinHeight`. How high they fly otherwise, and how they flap, is
*(guessed)*.

### Rumbling

`rumbleeffect`, three in Hoth's caves (0x5651b0): each `MinInterval` to
`MaxInterval` seconds the view shakes by `MinShakeAmt` to `MaxShakeAmt` for
`MinShakeLen` to `MaxShakeLen` seconds, and `SoundName` is heard, wherever
one is *(inferred)*.

## In Reluva

`readAir` takes the settings; `MapAir` has them all go on and draws them:
fog, dust, rays, birds and bolts before a battle's own things, and rain
after them. `Storm` is the thunder alone. A streak is three millimetres
wide, not one pixel, so that it's as visible at any resolution.

Up to four lights shine on a thing at once: a battle's own first, then the
map's nearest to the eye *(inferred)*.

Not done:

- how the camera's speed bends streaks;
- `HeatShimmer` (`tat1`, `tat2`), `Blur`, `MotionBlur`, `ScopeBlur`,
  `ColorControl` and `WorldShadowMap`, which change the picture once it's
  drawn or need a shadow of the whole map;
- the sun's flare (`SunFlare`), and lights' cones and flares (`ConeLength`,
  `FlareIntensity`; `hot1`, `kam1`, `yav2`);
- birds that fly up from trees and circle, and the fish of `kas2`, which
  leap where something explodes in water (0x4d3023).

## Sources and checks

- `Battlefront.exe`, at the addresses given. The settings' names were found
  by their hashes, trying words after what the code does with them.
- Unit tests `air` and `storm` (`tests/engines/zero/unit/maps.cpp`).
- Seen in Reluva on `end1`, `hot1`, `kam1`, `nab1`, `rhn2`, `tat1` and
  `yav2`; not compared with the original running.

## Open questions

- Which rays the game keeps when there are more than it may draw.
- Whether the fog's colour darkens with the sky in a storm.
