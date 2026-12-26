# Star Wars Battlefront: weapons and damage

> **Status:** partial · **Code:** `src/engines/zero/battle/weapon.cpp`, `src/engines/zero/battle/battle.cpp`, `src/engines/zero/battle/shots.cpp`, `src/engines/zero/battle/classes.cpp` · **Checked on:** English 1.0, every weapon of the sides' soldiers · **Confidence:** confirmed unless marked

## Overview

What soldiers' weapons do, how what they shoot moves and ends, and what
that does to others. The settings are [classes](../formats/classes.md).

## How it works

### Triggers, rounds and heat

By 0x4e2b50, and for cannons 0x4e66c0. The defaults are at 0x4e4b80.

- A pull of the trigger waits `InitialSalvoDelay`, then lets off
  `SalvoCount` salvos, `SalvoDelay` apart, of `ShotsPerSalvo` shots. The
  next comes `ShotDelay` later, on its own unless `TriggerSingle`.
- What's left of one wait counts to the next, and a frame can hold several
  shots: a weapon shoots as fast at any frame rate.
- Each shot takes a round. An empty clip reloads for `ReloadTime`, while
  there are more: `WeaponAmmo1` and so on say how many clips a soldier has
  beyond the first.
- Without `RoundsPerClip` a weapon only gets hot, by `HeatPerShot`. At 1 it
  stops until it's below `HeatThreshold`.
- With `MaxPressedTime` it shoots when let go, stronger the longer it was
  held. The settings after a `NextCharge` apply from that strength on.

### Where shots go

What's in the middle of the camera's view is aimed at (0x485430). A shot
then goes off that by a random part of `YawSpread` and `PitchSpread`, plus
the spread for its holder's posture and movement, plus what grew by
`SpreadPerShot` (0x4e62a0). `ShotPatternPitchYaw` turns each shot of a salvo
its own way.

### Kinds of weapon

| Base | Does |
|---|---|
| `cannon` | Shoots |
| `launcher` | Shoots what follows a target kept in view for `LockTime` |
| `grenade`, `catapult` | Throws, at a share of the shot's `Velocity` from `MinStrength` to `MaxStrength`, `ShotElevate` radians higher, on top of the soldier's own speed (0x4e8f20) |
| `dispenser` | Puts down. The oldest goes when there are more than `MaxItems` |
| `melee` | Hits what's within about a metre ahead for 1000, `SwingTime`'s second number into the swing (0x4eb6b0) |
| `repair` | Mends what's right ahead |
| `shield` | Goes on and off. It takes damage before the droid does, and changes by `AddShield` a second while on and `AddShieldOff` while off |
| `remote` | Sends a flying droid off. Not there yet |

### Kinds of shot

| Base | Does |
|---|---|
| `bolt` | Flies straight, whatever its `Gravity` |
| `missile`, `bullet` | Turns to its target by `TurnRate`, and wavers (0x4dd300) |
| `shell`, `sticky` | Falls at 9.8 m/s² times `Gravity`, and bounces (0x4db2d0, 0x4de940) or sticks to what its `Stick` settings name. With an impact explosion it goes off instead |
| `mine` | Lies until an enemy is within `TriggerRadius`, its `LifeSpan` ends, or it's shot (0x47d440) |
| `powerupitem` | Lies until a soldier it does any good touches it, half a second on at the soonest (0x4f9d20) |
| `emitterordnance` | Lightning: strikes the nearest within its cone, then the nearest to that, up to `MaxTargets`, `JumpDeduction` weaker each time (0x4d8c20) |

Bouncing keeps `Rebound` of the speed into the surface, and takes as much
times 1 + `Rebound` times `Friction` off the speed along it.

### Damage

By 0x44f5a0. A shield takes it first, times `ShieldScale`. What's left is
taken times the scale for the target's `HealthType`: `PersonScale`,
`AnimalScale`, `DroidScale`, `VehicleScale` or `BuildingScale`.
`HealthScale` sets the first three, and `ArmorScale` the others
(0x4d55b0). A soldier's own side can hurt them. Only players are spared,
by those of their side nobody plays.

An explosion (0x4d2e90) hurts and throws whom it reaches with no wall
between: fully within the inner radius, down to nothing at the outer
(0x49e110).

## In Reluva

`Battle` holds the soldiers and shots on a map, and goes on in steps of
1/30 of a second at most. The same controls and seed always give the same
battle. What happens is given out as `BattleEvent`s, for what shows and
sounds. `reluva-tool zero fight <game folder> [map] [class]` puts each
class through all of it.

Shots start from a fixed place by the soldier's posture, about where the
animations hold a rifle's end, so that a battle doesn't depend on drawing.

## Sources and checks

- **Where the facts come from:** the program, at the addresses given, and
  the classes' properties.
- **How it was checked:** the unit test `zero.unit.battle`, and the step
  `fight` of the game-files test: each class fires each weapon at an enemy
  12 metres off on `nab1`.

## Open questions

- Whether a hit on the head hurts more. Reluva's doesn't.
- How the program helps players aim (`AutoAimSize`). Reluva doesn't.
- What `TriggerAll` does on the time bomb. Here it only goes by its time.
- What `NextCharge` does among a shot's settings. Reluva uses the last.
- Things on the map can't be damaged or mended yet.
