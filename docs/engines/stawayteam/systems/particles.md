# Star Trek: Away Team: particle systems

> **Status:** partial · **Code:** `src/engines/stawayteam/game/particles.cpp`, `src/engines/stawayteam/ui/map_particles.cpp` · **Checked against:** the code only; Reluva's run on the US English retail install's files · **Confidence:** from the code unless marked

## Overview

Sparks, embers, smoke and the like are particle systems: a
`CGenericParticleSystemAI` among a part's AIs, 182 in the maps (mostly on
invisible `Editor/Relay` parts) and 27 in the models, such as the EM
pulse grenade's sparks over what it holds. Each makes bursts of
particles, small models leaving from a start shape in a cone, at a
speed, for an age; each particle floats on, falls and bounces, or
swirls about the emitter.

## How it works

### Envelopes

Most of a system's settings are envelopes (`CEnvelope`: the cone angles,
`CFacingAngleEnvelope`, `CTrajectoryEnvelope`, `CSpeedEnvelope`,
`CTimeEnvelope`, `CLengthEnvelope`): a value from its `Start Value`
toward its `End Value` at its `Speed` a second. There its `Ending
Behavior` says what next: `Stop at end`, `Restart from beginning`, or
`Reverse Direction`, back toward its start (`0x4aa500`). At a `Speed` of
0 its value is its `Start Value` (`0x5258c0`), as for nearly all in the
game. A system's envelopes move on with its time, while it's enabled.

### Bursts

A system that's `Enabled` makes bursts at its `Burst Frequency` a second,
give or take its `Burst Frequency Variance`, drawn afresh after each
(`0x5249a6`). It stops after `Num Bursts To Stop After` of them, if that
isn't 0 (45 make one burst). Starting, or turned on, its envelopes go
back to their starts and its first burst comes a random part of a period
off (`0x524870`). Each burst makes, for each of its `Particles` (a
`CParticleInfo`), its `Num Particles` give or take its `Num Particles
Variance` (`0x524b4e`), and plays one of its `Sounds` where it bursts
(`0x524fd2`): one by the game's random numbers (`0x7706a0`), or, with
`Choose Sound Based On Burst` (57 systems), by how big the burst was:
the count of Sounds times the particles it made over the most it could
have (each kind's count and its variance, added up) and 1.

Each particle:

- **Leaves** off the cone's axis by the `Inner Cone Angle` and a random
  part of the `Outer Cone Angle`, at any turn about the axis (`0x525040`).
  The axis points by `Face Angle` about the ground, plus the owner's
  facing with `Orient To Parent's Rotation`, and up by `Cone Trajectory`
  (`0x5250e0`; 90 is straight up). A particle's direction is made about
  the axis and then turned: up by the trajectory, then about the
  vertical by the face angle, so the axis is (cos F cos T, sin F cos T,
  sin T) on the ground's x and y and up, the first way across
  (-sin F, cos F, 0) and the second (-cos F sin T, -sin F sin T, cos T),
  F and T the angles in radians.
- **Goes** at the `Speed` envelope's value, give or take `Speed
  Variance`, for the `Age` envelope's value, give or take `Age Variance`.
- **Starts** at the emitter point, its owner's place moved by `X Offset`
  and `Y Offset` and raised by `Height` (`0x524750`), and, by its `Start
  Point Type`:
  - `CPointParticleStartPositionType`: there.
  - `CLineParticleStartPositionType`: anywhere within its `Center Length`
    either way along the second way across the axis (`0x522ee0`).
  - `CDiskParticleStartPositionType`: on a ring about the axis, from its
    `Inside Radius` out to `Inside Radius` + `Outside Radius`, the first
    way across scaled by its `YX Ratio` (the point (cos a, -sin a) on
    the two ways across, `0x522782`); with `Use Cone Angle For Start
    Pos`, on the side the particle goes: its direction's part across
    the axis made 1 long (`0x52264f`), which is (sin t, -cos t) times
    the sine of its angle off the axis at the game's turn t
    (`0x525040`), so (cos a, sin a) at Reluva's.
  - `CCylinderParticleStartPositionType`: the disk's, and up the axis by
    up to its `Height of Cylinder` (`0x523740`).

The map's ground is foreshortened by 0.71277 (`0x616fbc`, the data's Y
To X Ratio): a particle's place across the ground is worked out as if
from above and drawn so, raised by its height (`0x524e75`).

### Particles

A particle's `AI` moves it:

- **`CFloatParticleAI`**: the base particle's: straight on at its speed.
- **`CGravityParticleAI`**: falling by its `Gravity` × 20.749 pixels a
  second each second (`0x51faa0`), bouncing off the ground by its
  model's bounce as a thrown item does (`0x51fc10`): its fall's speed
  times `Bounce Factor`, none if that's no more than `Min Bounce`; its
  speed along the ground times 1 − `Bounce Friction`, none if that's
  under `Min Bounce Friction`.
- **`CSwirlParticleAI`**: turning about the emitter point at its `Angular
  Velocity` give or take its `Angular Velocity Variance`, radians a
  second, worked out unforeshortened and by the start shape's `YX Ratio`
  (`0x5208e0`).

Its picture is its `Model`'s sequence: `Animated` with `Obey Sequence
FPS`, at the sequence's rate over and over; `Animated` without it, its
frames once over its life; else its first (`0x51f1d0`).

Each particle is a `CEntityProjectile` (`0x498300`). Its info's flags:

- **`Tries To Collide`** (`+0x1c`, `0x5214ae`; 174 of the maps' 282
  infos, mostly embers, sparks and burning gibs): it moves as other
  movers do (`0x498c10`, `0x4effe0`), meeting what's Collideable on the
  ground; met, it's put back where it was, its speed along the ground
  turned off what it met, its fall's left as it was (`0x4971b0`,
  `0x4f0089`). Both are told, the move's query made to tell them
  (`0x4effe8`, `0x53ba00`): what it met (`0x4efac9`), so a
  `CollideTriggerAI` `Triggered By Anything` acts (19 of the maps' 47),
  and the particle (`0x4f00a6`, `0x494a60`), which comes to nothing: its
  AIs' hook does nothing (`0x51a7f0`), none of the 23 particle models
  has AIs, and the met's `Collide Damage` is taken only with hit points
  left (`0x494bb5`), every particle model's being 0. Without it, it's
  just put where its speed takes it.
- **`Collidable`** (`+0x1d`, `0x52158d`; 81, all of them Trying To
  Collide too): it's Collideable itself (`0x524e11`), so it stops other
  movers, by its model's `Bounds Poly`, as a part does: the move's
  query passes over what has no outline (`0x4ef8a9`, `0x4ef905`). Of
  the models the 81 name, only `Particles/Spark` (9 of them) and
  `Metal Gib 02` (3, a line) have one; the embers, `Borg Green Spark`,
  `Blue Spark` and `Green Puff` have none, an empty `Bounds Poly` taken
  as none *(inferred)*.
- **`Use Particle As Shot`** (the system's `+0x12c`, `0x52624e`): its
  particles are shot by the system's topmost owner (`0x524b52`,
  `0x4fea20`). None of the game's systems has it.

A swirl's **`Rotate Velocity`** (`+0x34`, `0x5206ac`; the EM pulse
grenade's two) reads its particle's speed and writes it back unturned
(`0x5209cc`): it does nothing.

### Messages and made entities

A `CSendMessageAction` of "Particle System On" (any case) to a part
turns its systems on and starts them again, "Particle System Off" turns
them off (`0x525410`): the maps' 41 systems that start off are force
fields' sparks, turned on as someone touches them.

A `CCreateCustomEntityAction` makes its `Entity` a part of the map at its
`New Location`: the EM pulse grenade's makes "Em Pulse" over each it
holds, an invisible entity with sparks and a `CActionAI` deleting it 15
seconds on.

## In Reluva

`ParticleSystem` (`game/particles.cpp`) is a system as above; the map
screen takes on each `CGenericParticleSystemAI` of its parts, of the
parts its models put down, and of the entities actions make
(`ui/map_particles.cpp`). One runs while its part is active and not
deleted. Its random numbers are its own (the game's come from its
shared generators, `0x770ea0`, so only their sequence differs); a
burst's sound is one of its Sounds as above. Each particle is an entity of the map (`0x524e5e`), its height its
Rendering Height (`0x493a20`), so it's drawn among the models by the
drawing order ([maps.md](maps.md#the-drawing-order)): by where it
stands, its model's and its sequence's Sorting Y, lifted by its
height.

One that Tries To Collide is tried along the map as a thrown thing is,
about the emitter point with the across-the-map part foreshortened, and
turned by its model's bounce; what stops it is told once the update's
moved them all, a collide trigger answering as to a thrown thing. A
Collidable one's outline, where the update left it, is in the way of
what moves next: an enemy that Tries To Collide, a thrown thing,
another particle, and a place found to drop something; one meeting it
tells it nothing, its particle having no AIs to answer. A particle
passes its own outline, which holds where it starts. The team's moves
collide with nothing, as above.

## Sources and checks

- **Where the facts come from:** `Star Trek.exe`, disassembled, at the
  addresses above; the maps' and models' systems for what they hold.
- **The unit tests:** envelopes moving and ending each way; bursts at
  their rate, stopping after their number and turned on again; a
  particle rising, falling at Gravity × 20.749 and bouncing, swirling at
  its distance; cylinder and line start shapes; on a map, a system
  turned on by its message, and an entity made by an action with its
  own system, deleted on time ([TESTING.md](../TESTING.md#unit-tests)).
- **Real data:** Mission 01's emitters run, a force field's sparks
  turned on, and the EM pulse grenade's Destroyed Action making its
  sparks over a held Klingon, looked at; the 41 maps of every mission
  load and run with their systems.

## Open questions

None now.
