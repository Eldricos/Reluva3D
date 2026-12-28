# Star Trek: New Worlds: bees, docks and transports

> **Status:** done · **Code:** `src/engines/newworlds/game/economy.cpp`, `src/engines/newworlds/game/mission_sim.cpp` · **Checked against:** the exe's code, and recordings of play (each race's builds timed, November 2026) · **Confidence:** from the code unless marked

## Overview

The small craft that keep a colony going: construction bees that fly out
of the colony hub to build, worker bees that carry a building's cargo
pods in and out, cargo bees that shuttle pods between buildings, and the
unarmed APCs that ferry people. All of them go in and out of buildings
through the buildings' docks.

## How it works

### Bees

- **Construction bees** live in the hub and fly out to a site's four
  spots, up to four to a site, the first sites ordered first; each at work
  puts a quarter of the type's pace in, so one builds four times slower
  than four (as the training missions' times are, with four). A site done,
  its bees go on to one still short of them, or home. How they build a
  model's pieces: [construction.md](construction.md#construction).
- **Flying:** construction and cargo bees fly out of the hub's dock, up to
  their height lanes and on in three dimensions, at 1000 and 600 units a
  tick (every race's: the factories' eleventh argument to the mover at
  0x58eb1f, 0x58ed28, 0x58ef23, from 0x66b778, 0x66bbf8, 0x66b930, which
  start-up sets to 600 at 0x5c0eb8, 0x5c1856, 0x5c120a; the mover's +0xbc,
  read by 0x5fb760 and 0x5f7dd0), each leg at least 10 ticks.
- **The hub they go home to:** the first finished that is crewed, not razed
  and not dying (the vehicle pool's garages in the order they were made,
  each taking a bee while its hub is so; no nearness, no room limit).
- **Worker bees:** each mine, processor, storage facility and yard finished
  without one (not one being razed: the game's searches pass it over)
  asks for one, at priority 2, once. An idle one (on its way home first,
  then those docked in the hub) goes to the oldest request not yet started
  at a yard, which is then withdrawn; else a vehicle yard makes one for
  it, with no thought for COLONY SIZE. Docked in its building, a worker bee
  takes in a pod set down on its yard (out of the dock, to the pod, a tick
  to take it, back and in: its contents go into the store), or takes one
  of its own out (with two places free more than are coming): out of the
  dock, to the highest free place, a tick and a 30-tick lift to set it
  down, back and in.
- **Cargo pods:** a mine packs what it digs into pods (80 t the
  Federation's, 160 t the Klingons' and Romulans'; its stock split evenly
  over stock / size + 1 of them) once it holds a pod's worth, and stops
  while four wait inside it. Each pod goes to the first processor (ore) or
  storage facility (goods) that takes it. A building with more than one
  pod waiting on another yard asks for a cargo bee (0x5ee30f: the queue's
  count more than 1, every race's), which brings its bays' worth a trip
  (the Federation's two, the others' one) to its yard, for its worker bee
  to take in. The processor packs its refined goods into pods every 32
  ticks. A mine's, processor's or storage facility's yard is 16 places, an
  L along the outer edges of the quarter block its dock lets out into.
- **A building destroyed:** its bees docked inside are deleted with it (not
  killed, so still counted in COLONY SIZE: the game's count drops only as
  one dies); those on the map within 1.5 × its radius are killed; those
  further off go to a request for one or another hub, and are killed if
  neither will have them. What they carry goes with them.

- **The starting worker bees:** the five depot tasks (storage 0x5f4740, construction yard 0x5f4380, vehicle yard 0x5f44e0, processor 0x5f4830, mine 0x5f49d0) share an init (0x5ead00) that, for a building working at its task's making, makes its race's worker bee (12, 11, 92; the natives' 0x88, 0x98, 0xca) inside it, docked (0x5eaf12–0x5eafb6). A site placed in play makes none and asks later. Reluva's start inside their buildings.

### Docking

Each building's dock is its model's dock points
([mdl.md](../formats/mdl.md#the-lists)), from its middle: a vehicle flies
in from `ARRIVAL` to `CAPTURE` and `LOCK`, out to `RELEASE` and
`DEPARTURE`, each leg its distance over the vehicle's dock speed, at least
10 ticks, the lock and release legs three times that, and 5 ticks once
locked in. One vehicle at a time. Without dock points, 20 ticks each way.
The dock speeds are set at start-up: bees 400-1000 units a tick, most
vehicles 100, the quick ones 150-200. A unit a factory or yard makes rolls
out through the dock to its `DEPARTURE` point.

- **Docking:** only crew parties skip the drive to ARRIVAL (class bit 0x1000, 0x5ef79c), and only they wait before docking: N ticks with someone in the dock within 1000, else 7N, N being the dock's queue (0x60251b–0x602591, up to 10). Vehicles don't wait; with the dock busy they join the building's waiting list.

### Transports

The colony's transports are the unarmed APCs that live in the hub and
ferry people in tens. A building's crew from an accommodation block, or
beamed down to the transporter pad, rides from there; those over a lowered
crew target ride back to a hub or block with room. Each ride waiting
takes a transport from the hub, which drives to where its people are,
stops to take them on, drives them to where they're going, stops to set
them down and drives home into the hub. One lost on the way loses its
passengers; a hub lost loses those inside it. The computer's colonies'
people walk.

Where it pulls up (the personnel transport, 0x5e7e70): at a vertical dock
(the mines', the Federation sickbay's; 0x5bcf60) its `ARRIVAL`, to dock; at
a level one its `DEPARTURE` (0x601ff0). Without dock points, twice the
building's radius out on the side it comes from.

- **The colony transport's stops** (0x5e7e70): at a vertical dock it docks in and out (waiting 80 ticks first if another holds the dock), its people moved across inside at once (0x5eea80); at a level dock, or with none, it never docks: those it takes walk out to it from the building (0x5eedb4: tokens sent from the building's list), those it sets down get off at once as a crew party and walk in (0x5eeb77), and it's free. The transfer loops have no cap. Reluva times a level stop so: its people's walk from the building's LOCK at 380 a second (`MissionSim::runTransports`); not done, the 80-tick wait at a busy vertical dock.

- **People let go with no hub with room:** the building's call for a transport stays open (+0x61, cleared only when one answers; cancelled only when the building goes), so once a hub has room for ten an APC comes for them; until then they wait in it, off its crew, and the building razed stands while they do. Gone, they go with it (0x5e7800). Reluva keeps them as `awaiting` and calls a ride once a hub has room (`Economy::collectAwaiting`).

## In Reluva

`Economy` (`src/engines/newworlds/game/economy.cpp`) runs the bees, pods
and requests (`Economy::planTrip`, `Economy::rollOutTicks`); the docks are
read from the models as the mission loads (`MissionSim::useModels`,
`src/engines/newworlds/game/mission_sim.cpp`), which also drives the
transports. The computer's colonies build at each type's pace without
bees, their ore and goods going straight on. Tests:
`tests/engines/newworlds/unit/transport.cpp` and
`tests/engines/newworlds/unit/economy.cpp`.

## Sources and checks

- **Where the facts come from:** STNW.exe at the addresses given; the
  dated traces in [research/traces-2026-11-21.md](../research/traces-2026-11-21.md)
  and [research/traces-2026-11-29-to-12-04.md](../research/traces-2026-11-29-to-12-04.md)
  ("Transports fly their legs", "The rest of the doors").
- **How it was checked:** each race's buildings timed in recordings of the
  original, four bees to a site (November 2026,
  [research/traces-2026-11-13-to-20.md](../research/traces-2026-11-13-to-20.md));
  the full play check (`reluva-tool newworlds play-check`).
