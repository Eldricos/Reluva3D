# Battleship: Surface Thunder: maps (`.gmb`)

> **Status:** partial · **Code:** `src/engines/surfacethunder/formats/map.cpp` · **Checked on:** the English 1.0 release: `Maps.mgf`'s 34 `.gmb`, every one read to its last byte · **Confidence:** from the code unless marked

## Overview

Each mission has a `.gmb` map in `Maps.mgf` ([mgf.md](mgf.md)), named
after it (`msn01-00.gmb`), beside its `.geo` ground
([geo.md](geo.md)): the things placed in the mission, each a ship, a
static object, a trigger or a waypoint, with where it is, what it is
and the script it runs ([gle.md](gle.md)). Four more files are laid
out the same way but are libraries of the templates things are placed
from, one for each sort: `BShipShip`, `BShipStatic`, `BShipTrigger`
and `BShipWaypoint`. The loader is at 0x43c920 and reads the records
through 0x43cab0.

## Layout

All numbers little-endian; floats are 32-bit; positions are y up.

### The header

| Offset | Size | Field |
|---|---|---|
| 0x00 | 4 | 0, checked (0x43c97e) |
| 0x04 | 4 | The length of the rest of the header: 0x28, 0x14 in the libraries, 0x37 in `Msn04-00` |
| 0x08 | 4 | 0xabcdef63, checked (0x43c9bd) |
| 0x0c | 4 | 0x10000000, checked (0x43c9cb): a version *(inferred)* |
| 0x10 | 4 | The file's size; the records are what follows the header up to it (0x43ca2e) |
| 0x14 | 4 | How many records |

In a map, numbers follow up to 0x30:

| Offset | What |
|---|---|
| 0x18 | The next id free: one past the highest (below) in all but `msn12-00`, where it's two past. The game gives it to the first thing made in play and counts on from it (0xbb4184; 0x43f3b9) |
| 0x1c | A few more than its ships; never read |
| 0x20 | How many static objects; never read |
| 0x24 | How many triggers; never read |
| 0x28 | How many waypoints; never read |
| 0x2c | The climate: 0 tropical, 1 arctic, 2 temperate (below) |

The loader reads only 0x10, 0x14, 0x18, 0x2c and the name at 0x30
(0x43c9ef to 0x43ca0a). The climate picks the terrain's models, `Tr-`,
`Ar-` or `Te-` ([geo.md](geo.md#the-terrain-table)), and the water's
(`WaterTropical`, `WaterArctic` or `WaterTemperate`, 0x439de9); the
models are loaded again only when it differs from the last mission's
(0x43c75f). Arctic are `Msn03`, `msn11`, 17 and 20 to 25, temperate
`Msn04`, `msn06`, 12 and 13, tropical the rest.

In a library, 0x18 is how many templates. In `Msn04-00` the header goes
on past 0x30 with a script's name, `Timer90secs.slg`, which the loader
copies out (0x43ca0a) and loads as the mission's own script
(0x43c88b).

### The records

Each is a kind (4 bytes), a length (4 bytes) and that many bytes. In a
map, a kind 1 record places a thing and the records after it, up to
the next kind 1, are about it; 0x43cc20 reads the kind 1 and 0x43cab0
hands the rest to a reader for its sort (0x43cda0, 0x43cf90, 0x43d2b0,
0x43d890). In a library a kind 14 starts each template the same way.

| Kind | Length | What |
|---|---|---|
| 1 | 28 | A thing placed: x, y and z (floats); its sort; its template; its group; its id |
| 2 | 12 | A waypoint's: its radius, within which a ship has reached it (`GO WPT`, 0x406096); a float never read; flags, of which 0x10 marks those a ship steers by when near (0x402441) (0x43cf10) |
| 3 | 4 | A waypoint's place along its path, from 0: the waypoints are kept in that order (0x43f7a0), and `WPT ORD` finds one by it |
| 4 | 8 and more | A trigger: its size in x and in z (floats, to the trigger's +0xe4 and +0xe8: 0x43cd00), then the script it runs |
| 5 | 16 and more | A model: four numbers, then a `.npf` in `Objects.mgf` (below) |
| 6 | 4 | A heading, in degrees (float): 0 along +x, 90 along +z (below) |
| 7 | varies | A second model, such as `BomberShadow.npf` or `CraneDestroyed.npf`: a shadow or a wreck, by the names |
| 8, 9 | 32 and more | The first and second weapon (below) |
| 10 | 16 | Statics' only: four floats (below) |
| 11, 15 | 15, 12 | Statics' only: kept with the template (+0x480, +0x4) but never read when a static is made (0x43d420). Kind 11 is in `msn26-00` only: `RevealGrp71`, a script's name |
| 12 | 28 | Ships' only: seven numbers (below) |
| 13 | 4 and more | A ship's: a number, then a script it runs (`MR1LRopen`, `allships`); up to three, its first, second and third (0x43f08b). The number is the group of the path its script follows (`WPT SLUG`): 431 of the files' 442 non-zero ones are a waypoint group of the map's |
| 14 | 4 | A library's: a template's number |
| 16 | 28 | Ships' only: of its seven numbers, the second is the ship's mass, by which a collision's push is shared (0x4244a2), 1000000 for what doesn't move *(inferred)*; the others are never read |

Ships' records are read by 0x43ef80 and statics' by 0x43f180; each
refuses the other's kinds (10, 11 and 15 a ship's; 12, 13 and 16 a
static's).

Kind 5's four numbers, the same for ships and statics:

| Number | What |
|---|---|
| 1 | Its type: the game finds a template by it to make one in play (0x43f5d0); statics are told apart by it (0x43d703) |
| 2 | Its side: 1 the player's, whose ship 1 gets the player's weapons (0x43d211); 2 the enemy's *(inferred)* |
| 3 | Its health, as it starts and at most (+0x4c, +0x50: 0x43e292; a static's 0 is 256): 25000 for a battleship, 5000 for a port |
| 4 | Flags: 0x4 at a height of 3 and without its second model, 0x10 at 0, 0x20 on the ground there (0x43a370), else at kind 1's y; 0x1, 0x8 and 0x80 set flags of the object's (0x43d07c to 0x43d1cb) |

Kinds 8 and 9, the weapons, made by 0x43e0a0, one for each of the
model's mounts:

| Offset | What |
|---|---|
| +0x00 | Its shots' speed, a float, to the weapon's +0x18: the firing leads a target by the distance over it (`MAIN FIRE`, `SEC FIRE`) *(inferred)* |
| +0x04 | Its range, a float made whole (+0x14; the ship's +0xe0) |
| +0x10 | Milliseconds between shots (0x432734) |
| +0x14 | What it fires: 0, 1 and 9 `Missile`, 2 and 3 `Torpedo`, 4 `Depthcharge`, 5 `Bomb`, 6 `Flamer`, 7 `Mine`, 8 `RocketFlare` (0x43e1b4); 255 none |
| +0x18 | A word to the weapon's +0x20, not followed further |
| +0x08, +0x0c, +0x1c, the name | Never read |

Kind 12's seven numbers, a ship's (0x43d060):

| Number | What |
|---|---|
| 1 | Its search radius, +0xe4 (`SEARCH`) |
| 2 | Its encounter radius, +0xe8 (`ENCOUNTER`); 0 is its weapon's range, or 10 (0x43e34c) |
| 3 | How much its speed changes a step, +0x1ac (0x423c9e) *(inferred)* |
| 4 | +0x1b0, used with its speed in steering (0x404858): its turning *(inferred)* |
| 5 | 1 in every file; above 1, 0x427a90 is called (0x43d0c7) |
| 6 | Its top speed, +0x1a8 (0x427b70) |
| 7 | Flags 0x1, 0x4, 0x8 and 0x10 (0x43d147 to 0x43d1c3) |

Kind 10's four floats, a static's: its search radius (+0xe4), its
encounter radius and range (+0xe8, +0xe0), for a static of type 2 a
time, × 3600 (+0x44: 0x43d76a), and +0xf4 (0x43d643).

A heading turns the way the program works out a point ahead: x plus
the distance × cos, z plus the distance × sin (0x4042c5, 0x43c3a0,
whose table at 0xb2d0a0 is the sine of each tenth of a degree). So 0
is along +x and 90 along +z: anticlockwise, seen from above with +z
up.

The sorts:

| Sort | What | Its library |
|---|---|---|
| 0 | A waypoint | `BShipWaypoint` |
| 1 | A ship: boats, aircraft, gates, crates, animals | `BShipShip` |
| 2 | A static object: ports, docks, turrets, shipyards | `BShipStatic` |
| 3 | A trigger: a box that runs a script | `BShipTrigger` |

Every placement's template is a number in its sort's library: 307 among
the ships is `Gate1.npf`, 311 among the statics `Port.npf`. Its group
is shared by things that go together: a path's waypoints, a gate and
the triggers that work it (as [running.md](../systems/running.md#arcades-second-mission)
found), a port's turrets *(inferred)*. Its id is unique in the
file. The sorts' readers are picked by a table (0x43cc04).

A placement's records after the first say what's its own, and those
its template gives are left out: most placements have only a heading
*(inferred)*.

## In Reluva

`parseMap` (`src/engines/surfacethunder/formats/map.h`) reads a map or
a library: its records as stored, and grouped into placements or
templates, with the fields above read where they're known. The data
viewer's *Maps* page draws a map from above over its `.geo` ground:
ships, static objects, triggers as their boxes and waypoints joined
along their paths; a library's page lists its templates.

```bash
reluva-tool surfacethunder page <install> maps <out.png>
reluva-tool surfacethunder decode <install>
```

## Sources and checks

- **Where the facts come from:** the program's loader at 0x43c920 and
  0x43cab0, the sorts' readers and the code that makes ships, statics,
  weapons and waypoints from them; the files compared, the
  placements' templates against the libraries.
- **How it was checked:** every `.gmb` read to its last byte, with as
  many records as its header says; the maps drawn by the viewer over
  their ground and looked at, the things in the water and the triggers
  of the second mission's first gate where the game had them; the
  game-files test's `readers` step; the unit test
  `surfacethunder.unit.map`.

## Open questions

- The weapons' +0x18, kind 12's fifth number and seventh's flags,
  kind 10's +0xf4, and kind 2's second float: where they go is known,
  not what reads them there.
