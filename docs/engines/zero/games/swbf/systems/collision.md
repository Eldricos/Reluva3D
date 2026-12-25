# Star Wars Battlefront: what stops what

> **Status:** partial · **Code:** `src/engines/zero/battle/collision_world.cpp`, `src/engines/zero/battle/battlefield.cpp` · **Checked on:** English 1.0, eight maps · **Confidence:** confirmed unless marked

## Overview

How soldiers and shots meet a map. The shapes themselves are in
[formats/collision.md](../formats/collision.md).

## How it works

A model's mesh stops everything. Its shapes stop what its class says
(0x46cf60):

| Property | Names a shape that stops |
|---|---|
| `SoldierCollision` | Soldiers |
| `OrdnanceCollision` | Shots |
| `VehicleCollision` | Vehicles |
| `VehicleCollisionOnly` | Vehicles, and nothing else |

A class with none of a kind has all its shapes stop that kind. `NONE`,
`CLEAR` or `CollisionMesh` in place of a name leaves it to the mesh.
`TerrainCollision` and `BuildingCollision` name the balls a vehicle meets the
ground and buildings with. `TargetableCollision` isn't used yet.

A soldier meets the map as two balls, one at the feet and one at the head
([soldiers.md](soldiers.md#meeting-the-ground-and-walls)). A shot is a line
from where it was to where it is (0x4d5190).

## In Reluva

`Battlefield` loads a map's ground and everything placed on it into a
`CollisionWorld`: about 140,000 faces and shapes for `nab1`. They're found
by squares of 8 metres. `ray` gives the first thing in a line's way, and
`ball` everything a ball is in. Both are asked through `Obstacles`, which a
battle answers for the map and its vehicles together.

## Sources and checks

- **Where the facts come from:** the program, at the addresses given.
- **How it was checked:** the unit test `zero.unit.collision`, and the
  step `fight` of the game-files test ([TESTING.md](../TESTING.md)).

## Open questions

- What a map's barriers do to soldiers nobody plays.
