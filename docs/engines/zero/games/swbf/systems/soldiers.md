# Star Wars Battlefront: soldiers

> **Status:** partial · **Code:** `src/engines/zero/battle/soldier.cpp` · **Checked on:** English 1.0, all 60 classes of the sides' files · **Confidence:** confirmed unless marked

## Overview

How soldiers and droidekas move, and what they're hit as. What they carry
is in [weapons.md](weapons.md).

## How it works

A soldier is always in one state (0x482d30), and moves by it (0x48f710):

| State | Forwards | Sideways | Turning | Left by |
|---|---|---|---|---|
| Standing | 1 | 1 | 1 | |
| Crouching | 0.7 | 0.6 | 1 | |
| Prone | 0.3 | 0.2 | 0.5 | |
| Jumping, falling | 0.2 | 0.2 | 0.5 | Ground, after 0.3 s |
| Thrown | 0 | 0 | 0.5 | The same |
| Flying | 2 | 2 | 1 | Ground, no fuel, or the button again |
| Landing hard | 0 | 0 | 0.1 | 0.5 s and slower than 4 m/s, or 2.5 s |
| Landing | 0 | 0 | 0.1 | Slower than 0.6 m/s, or 1 s |
| Rolling | 0.07 | 1.7 | 0.6 | 0.75 of its animation |
| Dead | 0 | 0 | 0 | |

The numbers are shares of the class's `MaxSpeed` and `MaxStrafeSpeed`.

### Moving

By 0x486d60. `Acceleraton`, so spelt, is 70 when not given.

- **Speeding up:** 1.2 times it a second on the ground, 0.2 of that in the
  air, 0.3 flying, and 0.01 where the ground's normal has y below 0.75.
- **Slowing down:** 0.6 of it, on such ground and when flying. Landing it's
  0.2 or 0.4 of that.
- **Falling:** 18 m/s², or 13.5 when thrown. A slope pulls with 0.4 of the
  acceleration.

### Jumping, crouching and rolling

- A jump is at 8 m/s, with a quarter of `MaxSpeed`
  forwards on top (0x4862e0). It takes half a second on the feet first.
- Jumping while moving sideways, by more than 0.9 and more than forwards,
  is a roll.
- The posture button goes between standing and crouching with a tap, and
  down flat when held. When it counts as held isn't known: Reluva takes
  0.35 s *(inferred)*.
- Jumping gets up from a crouch or from the ground, where there's room.

### Jet packs

The jump button in the air starts one (0x486ab0) with more fuel than
`JetFuelMinBorder` (0.1). It throws the soldier up and the way they're
going at `JetJump`. While it's on (0x490f4b), one with `JetType` `hover`
holds the soldier up, uses `JetFuelCost` a second, and climbs or sinks by
where they look, by `JetPush`. Any other only adds `JetPush` upwards. The
tank fills by `JetFuelRechargeRate` a second.

### Meeting the ground and walls

By 0x4840d0 and 0x484d60. Two balls of radius 0.57 stand for a soldier,
who is 1.9 metres tall, 1.6 crouching and 0.55 prone (0x489060). Where a
contact's normal has y above 0.6 it's ground; anything steeper is a wall
and only pushes sideways. Hitting something faster than
`CollisionThreshold` (10 m/s) hurts, by `CollisionScale` times the square
of what's over it. Below y = −500 a soldier dies.

A soldier thrown faster than 6 m/s along the ground lands hard. Between 3
and 6 it's so 70% of the time (0x490e57).

### What's hit

Shots meet a head, a ball of radius 0.17, and a body 0.35 wide (0x489060).
The program's body is a cylinder, or a box when prone. Reluva's has round
ends.

### Droidekas

A `walkerdroid` walks and turns, without going sideways. The posture button
*(inferred)* folds it into a ball, in which it rolls at `BallMoveSpeed` and
can't shoot. The same button unfolds it.

## In Reluva

`Soldier` holds one, and `Controls` what it's told. It takes steps of 1/60
of a second at most. Going down a slope or a step of up to 0.35 metres the
feet stay on the ground: this is Reluva's own.

## Sources and checks

- **Where the facts come from:** the program, at the addresses given, and
  the classes' properties.
- **How it was checked:** the unit test `zero.unit.battle`, and the step
  `fight` of the game-files test. Nothing has been compared with the
  original as it runs.

## Open questions

- How long the posture button is held to go prone.
- A droideka's exact turning, and how its ball bounces and hurts others.
- `BallRollingFriction`, `BallSlippage` and `BallMaxLean` aren't used.
