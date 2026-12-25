# Star Wars Battlefront: effects (`fx__`)

> **Status:** partial · **Code:** `src/engines/zero/formats/effects.cpp`, `src/engines/zero/render/particles.cpp` · **Checked on:** English 1.0, all 207 `fx__` chunks · **Confidence:** confirmed unless marked

## Overview

Smoke, sparks, explosions, trails and the like: 189 of the files' `fx__`
chunks. The other 18 say how a [map's water](water.md) looks. When an effect
is shown is in [battle-drawing.md](../systems/battle-drawing.md).

## Layout

An `fx__` chunk holds [settings](worlds.md#settings-sky_-prp_-bnd_), and in
its `NAME` only its name's hash. A name in the form `#a7fc4de1` isn't
known, only its hash.

### Emitters

Read at 0x504c80 to 0x5061f4. A `ParticleEmitter` has the effect's next one
among its own settings, and so on. All start together.

| Setting | What |
|---|---|
| `MaxParticles` | How many it gives off in all, between two numbers; −1 for no end |
| `StartDelay`, `BurstDelay` | Seconds before the first burst, and between bursts. With no end and no `BurstDelay` that's 0.1 to 0.2 (0x505de1) |
| `BurstCount` | Particles a burst, at most 127 (0x5018d8) |
| `MaxLodDist` | Further from the camera it gives off none. From 0.8 of it on, particles fade out (0x503946) |
| `Size`, `Red`, `Green`, `Blue`, `Alpha`, or `Hue`, `Saturation`, `Value` | Multiply its particles' |
| `#a7fc4de1` | A moving emitter's bursts come from where it is, not from all along its way |
| `Spawner`, `Transformer`, `Geometry` | How particles start, change and look |

Where a setting has two numbers it's by chance between them. Those of a
`Spawner` marked with a star below have three: the first says which of
several it's for, and is always 0. Colours go up to 255, turns are in
degrees.

### How particles start

| Setting in `Spawner` | What |
|---|---|
| `Spread` | A direction, by chance on each axis (0x503530) |
| `Circle` | The same, made as long as 1 (0x503770) |
| `Offset` | Where it's from |
| `PositionScale`, `VelocityScale` | How far along the direction a particle starts, and how fast it goes |
| `InheritVelocityFactor` | How much of the emitter's own speed is added |
| `Size`\*, `Red`\* and the rest, `StartRotation`\*, `RotationVelocity`\* | How it is at first |
| `FadeInTime` | How long it takes to show |

### How particles change

`Transformer` has the particles' `LifeTime`, and up to three lists of
stages: for `Position` (its speed), `Size` and `Color`. A stage has a
`LifeTime` of its own, one change, and in `Next` the stage after it.

| Change | What it does over the stage |
|---|---|
| `Accelerate` | Adds this much a second |
| `Move` | Adds this much in all |
| `Reach` | Goes to this |
| `Scale` | Goes to this many times what it was |

### How particles look

`Geometry` has a `BlendMode` (`NORMAL`, `ADDITIVE` or `BLUR`), a `Texture`
and a `Type`:

| `Type` | Drawn as (0x502d20) |
|---|---|
| `PARTICLE`, and any other | A square facing the camera |
| `ANIMATED` | The same, showing the 16 parts of its texture in turn, `#413495b0` seconds each |
| `BILLBOARD` | A square lying level |
| `STREAK` | One ribbon through all the emitter's particles |
| `SPARK` | A line, as long as the way it goes in `SparkLength` seconds |
| `GEOMETRY` | The model named in `Model` |
| `EMITTER` | Nothing: the `ParticleEmitter` in this `Geometry` goes along with it |

### Shields and lightning

Two effects aren't particles. `Shield`, a droideka's, has a `Texture`, a
`Color`, a `Radius`, a `Height`, the seconds it takes to show and go,
`TurnOnTime` and `TurnOffTime` (0x57df20), and `ScrollRate`, how often a
second its texture goes down over it (0x58b2d5). With `Type` `fambaa` it's
the dome over the Gungans' field, whose texture waves about it (0x58aa42).
Reluva draws that without the waves, and has it fade in where the program
draws the droideka's growing. `LightningBolt`, an arc
caster's, has a `Texture`, a `Color`, a `Width` and a `FadeTime`.

## In Reluva

`readEffect` reads a chunk, `EffectBook` keeps those asked for, and
`Particles` lets them go on. It takes only the time and a seed, so that the
same effect always goes the same way.

## Sources and checks

- **Where the facts come from:** the program, at the addresses given. Most
  settings' names were found by hashing likely words.
- **How it was checked:** the unit test `zero.unit.effects`. The step `open`
  of the game-files test reads all 189 and lets each go on for ten seconds:
  75 have no end, and all others are over by themselves. Some were looked at
  in the data viewer. None has been compared with the original's picture.

## Open questions

- Two rare ways to start particles, `#c091789a` and `#d8760e19`, in place
  of `Spread`. Reluva gives those particles no direction.
- What `BLUR` looks like. Reluva leaves those particles out.
- `Shield`'s `#01e4aaf7`, another colour, and `#b28af6f4`, and the lightning's
  branches: `MaxBranches`, `ChildColor`, `ChildWidth`.
