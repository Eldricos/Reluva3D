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
| 0x18 | One past the highest id (below) in all but `msn12-00`, where it's two past *(inferred)* |
| 0x1c | A few more than its ships, for a reason not known |
| 0x20 | How many static objects |
| 0x24 | How many triggers |
| 0x28 | How many waypoints |
| 0x2c | 0 to 2, not known |

In a library, 0x18 is how many templates. In `Msn04-00` the header goes
on past 0x30 with a script's name, `Timer90secs.slg`, which the loader
copies out (0x43ca0a).

### The records

Each is a kind (4 bytes), a length (4 bytes) and that many bytes. In a
map, a kind 1 record places a thing and the records after it, up to
the next kind 1, are about it; 0x43cc20 reads the kind 1 and 0x43cab0
hands the rest to a reader for its sort (0x43cda0, 0x43cf90, 0x43d2b0,
0x43d890). In a library a kind 14 starts each template the same way.

| Kind | Length | What |
|---|---|---|
| 1 | 28 | A thing placed: x, y and z (floats); its sort; its template; its group; its id |
| 2 | 12 | A waypoint's: two floats, 1 in every file, and 0 or 16 |
| 3 | 4 | A waypoint's place along its path, from 0: a path's waypoints, sharing a group, run 0, 1, 2 and on *(inferred)* |
| 4 | 8 and more | A trigger: its size in x and in z (floats), then the script it runs |
| 5 | 16 and more | A model: four numbers, then a `.npf` in `Objects.mgf`. The third is 25000 for a battleship and 5000 for a port: its strength *(guessed)* |
| 6 | 4 | A heading, in degrees (float) |
| 7 | varies | A second model, such as `BomberShadow.npf` or `CraneDestroyed.npf`: a shadow or a wreck, by the names |
| 8, 9 | 32 and more | Ships' and statics': numbers and floats, some with a `.npf` after them such as `Missile.npf` or `Fireball.npf`: weapons and what they fire *(guessed)* |
| 10, 15 | 16, 12 | Statics' only: not known |
| 11 | 15 | In `msn26-00` only: `RevealGrp71`, a script's name *(inferred)* |
| 12, 16 | 28 | Ships' only: not known |
| 13 | 4 and more | A number, then the script it runs (`MR1LRopen`, `allships`) |
| 14 | 4 | A library's: a template's number |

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
file.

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
  0x43cab0; the files compared, the placements' templates against the
  libraries.
- **How it was checked:** every `.gmb` read to its last byte, with as
  many records as its header says; the maps drawn by the viewer over
  their ground and looked at, the things in the water and the triggers
  of the second mission's first gate where the game had them; the
  game-files test's `readers` step; the unit test
  `surfacethunder.unit.map`.

## Open questions

- What kinds 2, 8 to 10, 12, 15 and 16 hold, and the numbers of kind 5
  and kind 13.
- The header's numbers at 0x1c and 0x2c.
- Which way a heading of 0 points.
