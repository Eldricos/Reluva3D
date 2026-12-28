# Star Trek: New Worlds: how a mission starts

> **Status:** done · **Code:** `src/engines/newworlds/game/start_data.cpp`, `src/engines/newworlds/game/mission_sim.cpp` · **Checked against:** the exe's code, and recordings of each mission's opening (F1, J2, R8, J6) · **Confidence:** from the code unless marked

## Overview

Each mission's records in STNW.exe say what every side starts with: its
buildings, vehicles, stock and officers, where they stand, and its
stances. The colony stands on the map's own concrete pads; the vehicles
park in groups by the hub.

## How it works

### Starting colonies

- **The records:** each side's starting objects (0x30-byte records, built
  by 0x58229a: [exe-tables.md](../formats/exe-tables.md#levels)) and its
  starting stock. Each actor type registers its creation function through
  0x5ae4ab (function, class mask, type, race, …); in the creation
  functions 0x5c2180 sets the sensor range and 0x5bac20 a cargo hold's
  capacity.
- **Map positions** from the exe's position records: a = 4y + ⌊sy/2⌋,
  b = 512 − 4x − ⌊sx/2⌋ (all three J4 hubs land exactly on their
  positions this way). A building stands on its footprint's middle, its
  model's origin on its spot ([construction.md](construction.md#building-placement)).
- **The mission's own vehicles:** bees inside the hub (the construction and
  cargo bees flying out to work); those that fight, scout or scan in the
  colony's parking groups (16 to a block, the first round the hub), put
  straight in their places whatever spot the mission gives
  ([movement.md](movement.md#parking)); unarmed APCs in the hub (the
  colony's transports); the rest at their records' own points. A side's
  fighting vehicles line up on its hub's block once the hub is placed;
  before that (or with none) the map's middle.
- **Crews:** the starting buildings begin with none and ask the hub as any
  do, which hands them over the same tick from its pool.
- **Pads:** the colonies stand on the map's own `concrete` tiles (the tile
  record's pad flag, [gmf.md](../formats/gmf.md#map-tiles-and-decor-words)).

- **Where the starting vehicles park:** a recording of J2 (Federation) shows its ten starting combat vehicles, the eight whose records lie on the Klingon hub's point among them, parked in rows of 4, 4 and 2 on the block of open ground just south of the colony, nothing by the hub or at the Klingon base, and no fight at first. That's STNW.exe's parking block (the ring search 0x4f8800: the nearest block of open ground, no pad or building ground, nothing built). Reluva had parked them on the hub's own block; now `rallySpot` uses `parkingBlock`, for the starting vehicles and the rally point alike. The exe's parking groups are now traced and followed (exe-tables.md, the starting vehicles' parking); a recording of F1 and F3 then showed every starting vehicle parked (F1's eight in 4+4 south of the colony, F3's seven in 4+3), so they now park; then R8, recorded side by side with Reluva, showed nine of its fourteen vehicles at the abandoned base's posts and the other five parked by the hub: the nine are the ones its four prepositioner orders take, a vehicle going first to an order waiting for one. Reluva now gives the orders going at the start their vehicles first, on their posts, and parks the rest. R8's own buildings outside the colony (the abandoned base) weren't drawn at all; they are now. Two J6 recordings timed the defences from the click: the Federation's defensive weapon 25.6 s, the Klingons' 29.4 s, their artillery 38.3 s. Less the bees' 4.6 s trip, which matched, that's 21, 25 and 34 s of building where the cycle rule gave 23, 30 and 25; Reluva now uses the timed ones.
  - The headless check now says when a target mends as fast as it's hit (F2's Orion pirate on the hub, once the hub's neighbours no longer took its shots): waiting, as the game's.

### Start pods

J4's cargo pods are each race's cargo pod, not pickups to collect: types 19
(Federation, an 80 t hold), 60 (Klingon) and 79 (Romulan, both 160 t)
share class 0x20, and their "pickup" component (0x5beb50) is only a model
attach point, like "muzzle". They stand at the mission's position
records, by the formula above.

### The Klingon landing pad

J1 and J6 place a Klingon landing pad (type 73) at the start, (54, 85) in
J1 and (226, 297) in J6, and COLONY SIZE counts it: the starting sizes are
the recorded 35 and 47.

## In Reluva

What each mission places for each player side, and the sides' starting
stock, are generated from a study of STNW.exe into
`src/engines/newworlds/game/start_data.cpp` (facts only: type ids,
positions, amounts); `MissionSim` (`src/engines/newworlds/game/mission_sim.cpp`)
places them. Reluva uses `transporter-pad` as its id for every race's
landing pad. Tests: `tests/engines/newworlds/unit/starts.cpp`.

## Sources and checks

- **Where the facts come from:** STNW.exe at the addresses given.
- **How it was checked:** every campaign and joint mission's starting
  objects checked against the exe's records; the recorded starting colony
  sizes; the openings of F1, J2 (its parked vehicles), R8 and J6 recorded
  side by side with Reluva's.
