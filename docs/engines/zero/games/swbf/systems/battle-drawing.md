# Star Wars Battlefront: drawing a battle

> **Status:** partial · **Code:** `src/engines/zero/render/battle_scene.cpp`, `src/engines/zero/render/battle_sprites.cpp`, `src/engines/zero/render/vehicle_scene.cpp`, `src/engines/zero/battle/soldier_camera.cpp` · **Checked on:** English 1.0, the classes of both sides on `nab1`, vehicles on `hot1i`, `bes1a`, `end1a` and `geo1r` · **Confidence:** confirmed unless marked

## Overview

Where a soldier is seen from, and what's drawn of soldiers, weapons and
shots over a [map](drawing.md). Their poses are in
[animation.md](animation.md).

## How it works

### The cameras

A class has a camera for each posture, and for each zoomed in, after a
`CAMERASECTION`: `STAND`, `STANDZOOM` and so on. By 0x449aa0:

- `TrackCenter` is the place by the soldier it looks past, `TrackOffset`
  how far aside, up and back from there it is, and `TiltValue` how many
  degrees it looks down on them.
- The centre follows the soldier by 40 times what's left a second, but only
  12 up and down. Moved over 80 metres at once, it jumps.
- Something in the way brings it nearer, by rays to its corners.
- `FirstPersonFOV` and `ThirdPersonFOV` are degrees from side to side. Up
  and down it's three quarters of that (0x619f30).
- An explosion's `Shake` turns the camera by chance about all three axes
  (0x4406c4).

A vehicle's seat has the same settings, after its `...SECTION`. Its fields
of view are 48 degrees unless given (0x4b1610).

### In the first person

The class's `FirstPerson` model has the arms, and the weapon's
`HighResGeometry` goes in its hand, at `hp_weapons`. The bone `hp_camera` is
where the eye is (0x43d660). Most models lack it, but their animations move
it (0x43c716). Heroes and natives have no such model, and are seen without
arms. Its animations are named
`_1st_<bank>_<move>`: `idle` and `run` are mixed by the speed, and `jump`,
`shoot` and `reload` over them (0x43c590). The arms are drawn after all else,
with the same field of view.

In a vehicle, the model is the seat's `FirstPerson`: its cockpit. The eye is
at (0, 1.5, 1.5) in all of them, and looks back along z (0x43d70b). In a
walker the cockpit sways with its steps (0x43d861).

### Vehicles

- A class's `GeometryName` is drawn in the pose its parts are turned to. A
  building that broke is its `DestroyedGeometryName`.
- Riders show if the seat has a `PilotAnimation`, which they move by, or a
  `Pilot9Pose`: nine frames, three across by three down, between which their
  aim puts them. In a seat whose turret turns with them, only up and down
  count *(inferred)*.
- **`DamageEffect`** shows at `DamageAttachPoint`, while the health is
  between `DamageStartPercent` and `DamageStopPercent`.
- **Pieces** fly off as it blows up, one for each `CHUNKSECTION`: its
  `ChunkGeometryName`, with `ChunkSpeed`, `ChunkUpFactor` and `ChunkOmega`,
  and `ChunkTrailEffect` behind it. How these make its way is *(guessed)*.
- **`ThrustEffect`** shows while a flyer's in the air, `WakeEffect` and
  `WaterEffect` below what moves near the ground or water, and
  `StompEffect` as a foot comes down.

### Shots

- **A laser bolt** (0x4dc15c) is its `LaserTexture` along a line back from
  the shot, `LaserLength` long at most, `LaserWidth` wide in front and half
  that behind. The width flickers between 0.1 and 1 of itself. Over it goes
  `lightglow` in the `LaserGlowColor`, twice as wide in front and 1.6 times
  behind.
- **Others** are their `GeometryName` model, with a `TrailEffect`.
- **Lightning** is drawn from each one struck to the next.

### Muzzle flashes

`MuzzleFlash` names one of three (0x4e44c1), each a `muzzleflash` facing the
camera and a `muzzleflashstreak` ahead:

| Name | Length | Width | Seconds |
|---|---|---|---|
| `small_muzzle_flash` | 0.6 | 0.15 | 0.1 |
| `med_muzzle_flash` | 1 | 0.25 | 0.15 |
| `large_muzzle_flash` | 1.8 | 0.45 | 0.3 |

### Lightsabres

A blade is a line a metre long, from the hilt's fire point (0x4eadc0). It
points by 0.8 of the hilt's y axis and 0.5 of its z. The weapon's `Texture`
goes along it 0.08 metres wide, then twice over it `lightsabreglow` with an
alpha of 100 of 255, each time by chance 1.5 to 2.5 times as wide.

### Shadows

A soldier's is the picture `player_shadow` on the ground. It's darker the
brighter the ground's light is: twice what the light has over 0.3
(0x48bdd6).

### Light

Shots, muzzle flashes and explosions light what's near them, by
`LightColor` and `LightRadius` or the flash's own.

## In Reluva

`BattleScene` draws what a `Battle` holds and what its events say, and
`SoldierCamera` follows a soldier or what they ride. `VehicleScene` draws the
vehicles and their pieces. The data viewer's
[Battle page](../README.md#the-data-viewer) shows both. What isn't as the
original is in [KNOWN_DIFFERENCES.md](../KNOWN_DIFFERENCES.md).

## Sources and checks

- **Where the facts come from:** the program, at the addresses given, and
  the classes' properties.
- **How it was checked:** by eye in the data viewer, on a software GPU: each
  class of each side on `nab1`, moving and shooting, in both views. Nothing
  has been compared with the original's picture.

## Open questions

- How a droideka's shield is lit. Reluva draws its near side, added to
  what's behind.
- How the program flings a vehicle's pieces, and what `ChunkBounciness` and
  `ChunkStickiness` do. Reluva has them bounce and come to rest, and sink
  into the ground after 10 seconds.
- What the arms of some look like at the picture's edge: a dark trooper's
  left one shows where it's cut off.
