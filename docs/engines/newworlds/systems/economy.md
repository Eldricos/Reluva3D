# Star Trek: New Worlds: the economy

> **Status:** done · **Code:** `src/engines/newworlds/game/economy.cpp` · **Checked against:** the exe's code, the training missions' timings and recordings of each race's builds (November 2026) · **Confidence:** from the code unless marked

## Overview

A colony mines the planet's six ores, refines them into six materials,
stores them, and pays for buildings and vehicles out of the store; its
buildings draw power, and need crew to work. The New Worlds panel shows
the stock and COLONY SIZE. The bees that carry it all are on
[bees.md](bees.md), building on [construction.md](construction.md), crew
on [crew.md](crew.md).

## How it works

### The economy

- **Mining and refining:** a deposit's kinds 1-6 are dilithium,
  talgonite, silicon, kelbonite, magnesite and dolamide (the Tricorder's
  names, 0x530313; [gmf.md](../formats/gmf.md#resource-deposits)). A mine
  takes in each 8 takes (counted for the whole colony, one global for
  every mine of every side, 0x85fab0) 2 of its cell's own ore and 1 of
  each kind (0x60457b). Each processor refines on its own, from its own
  store, with its own plants: a tick it turns to one of its 16 store slots
  (ores 1-6 in the first six) and refines up to a quarter tonne of that
  ore, one for one, into the material in the same place (0x5bb2b0), twice
  that with its finished plant for the material. The refining step asks
  for no crew, power or efficiency; ore only comes to one with its crew.
- **Power:** each built consumer asks to fill its buffer, at most its
  intake a tick; the supply (with the reserve behind it) is shared out
  class by class, each class in proportion, after the hub's life support;
  then each uses its standing demand from its buffer.
- **The capacity carried on:** the colony's capacity is set to 50 once as
  the game starts and never reset: the next mission played starts from
  where the last ended. The debriefing's scene makes the mission's
  starting placements again (the records of the briefing-less phases 0
  and 3; no mission has housing in phase 3), so their housing is added
  once more on top of the capacity as it ends (past 90 into a bank), and
  never taken off. Housing standing at the start counts twice for the same
  reason.
- **The starting buildings' bees:** the mines, processors, storage
  facilities and yards standing at the start each get a worker bee, free,
  docked inside (the depot task init 0x5ead00, made inside at
  0x5eaf12-0x5eafb6); the recorded starting colony sizes need them.

### Colony size

The New Worlds panel's "Colony Size = n/m" (built at 0x550659–0x5507a1; text at 0x667044):
- **n** (global 0x853414) is reset at the level's start (0x586278).
  - It goes up by one for each object the factory makes (0x5a65c3) for the player's slot whose class has a bit of 0x20001e or 0x4540f40: buildings, vehicles and bees.
  - It goes down by one when such an object goes (0x5c9d48).
  - Each object counts one; no type is left out. Transports (class 0x80), effects, add-ons (0x80000) and the 0x1000 objects don't count.
- **m** (global 0x8566dc) starts at 50 (0x4dfad3) and grows, to at most 90.
- The Klingon landing pad (type 73, class 2) counts.

- An accommodation block raises m by 5. It houses no one: of the buildings' people pools, only a colony hub's (the whole roster in orbit, when the first is made) and a transporter pad's (from the hub's, once, when its task is made) ever take anyone in. The block's own 8 crew come by the usual requests.

Reluva's count (buildings, units but the unarmed APC, and bees) gives the recorded starting sizes. Over the placements alone, the exe's rule comes out one lower per storage facility, vehicle yard and construction yard. That fits each of those starting with a worker bee, as Reluva's do (the code: the depot tasks' init, below).

The build buttons work only while COLONY SIZE is below the limit (no
report is named); upgrades and add-ons don't count in it. What it counts
beside the buildings: the side's vehicles but its transports, its bees,
and objects the economy doesn't hold (escape pods, the containment
device, R8's inert buildings).

### Stores

What the colony's storage facilities hold between them is the stock the
panel shows. Each keeps its own; the mission's stock goes into the first,
as do refunds and what the script gives, and the processor sends its
refined goods there every 32 ticks. Costs are taken from them in turn; a
vehicle's only from the first storage facility the colony ever had
(still, after it's gone: then outside the stock). A storage facility lost
takes what it held with it, as a processor does its ore and goods. Until
the colony has one, the mission's stock waits for it. A vehicle yard
placed with the starting colony fills the first storage facility's store
up to 160 t of each material but thermoconc (1600 of nitrium and
duranium) before the mission's stock goes in. Shortage lines (the
short-resources message and its officer's report) come at most once every
600 ms each.

### The stock

The mission's starting stock is its own record's, or the game's default
(the stock materials 1-6, [exe-tables.md](../formats/exe-tables.md#levels));
the Romulan recordings start a construction yard's cost short.

### Costs and prerequisites

The costs (in stock units: dilithium, polycomp, thermoconc, trans al,
nitrium, duranium), prerequisites and build values of each side's
buildings and vehicles are as the executable registers them, the sides'
worker bees and ground scouts (97, 37, 98) among them. J8's anomaly
devices (types 224-226) and R9's alien device (227) are made by a player's
own vehicle yard only for one of the mission's orders for the player's
side, not from the yard's panel.

### Buildings

Power figures are each building type's; the other sides' differ a little
from the Federation's. The build times follow from the models' pieces
([construction.md](construction.md#construction)), against the training
missions' times (order to finished, the Federation's in seconds:
construction yard 45, vehicle yard 65, power generator 30, advanced
generator 40, resource processor 25, mining station 60;
[research/recordings-without-notes.md](../research/recordings-without-notes.md#build-times)).
The storage facility: a store of the colony's materials with its power
buffer, its one crew and its officer (storage, 8).

### The build menu

- **The lists:** each race has one build list of 18 entries (set up at 0x4bd930, 0x4bd990, 0x4bd9f0). Every mission's side record (0x582acc, +0x40) points to its race's full list; no mission has its own.
- **An entry (0x2c bytes, 0x5b9140):** its name (+0), the locks it still has (+4), the actor type (+0x18) and four prerequisite types (+0x1c–+0x28; 1 for none).
- **When a button shows (0x542c80):** its locks are all open, and each prerequisite is 1 or counted for the side (0x5af818, the per-side type counts).
- **Unlocking:** a script node message naming an entry, sent to `<Race>_Engineering_DB` (0x5b7f80, 0x5b7c00), opens a lock. So scripts can only reveal entries, never hide them. Only the CFDs (types 118, 207, 208) start with a trigger to use.
- **The storage facility** is each list's first entry, has no locks and costs nothing:

  | Race | Type | Needs |
  |---|---|---|
  | Federation | 122 | 26, the resource processor |
  | Klingon | 32 | 53, the construction yard, and 51, the resource processor |
  | Romulan | 66 | 121, the resource processor |

- **What counts:** a building counts from the moment it's placed. The per-side type count rises as the object is made (0x5aec96, from the actor constructors' tails), and a building under construction is already its actor. It falls when the object goes (0x5aee78) and moves on capture (0x5af05a). Reluva's menu now counts placed buildings (`Economy::placed`).
- **The briefing-mode flag:** 0x8285e8 silences the announcement and officer channels during the briefing and after play (0x4dfac3, 0x4dfb28, 0x4dfbd7). Reluva's sounds only run in play, as the game's.
- **The extra planet id** in the environment-map switch (0x50000ef for ice, …) is the planet's own concrete texture, swapped for glblgame's (0x4e4360). Only the unused concact tile names it.

- **Upgrades and add-ons** are never in the build menu: the race lists hold buildings alone. Each building class builds its own list when made (0x5fd080; 0x28-byte records: a lock count, the upgrade table index, a sibling's name, four prerequisite types at +0x18-+0x24), shown on its "<NAME> UPGRADE" pages when its locks are all open (`<Race>_Upgrade_DB`, 0x5fd6b0; every level's start tables, 0x651c90/0x651cc0/0x651cf0, use up the hub and yard ones, so in practice none gates), it isn't ordered on that building yet, and each prerequisite is counted (0x5b8e60). Prerequisites (Federation / Klingon / Romulan types, besides the host): improved hub the construction yard (77/53/78); advanced hub the improved hub and improved yard; improved yard the improved hub; advanced yard the advanced hub and improved yard; extended yard the improved yard; specialist yard the advanced hub, advanced yard (the Romulans' improved: their two yard stages are one type, 176) and extended yard. Labs: shield buffer the improved yard (Romulans' also the improved hub); tracking the advanced yard (Romulans' improved yard and advanced hub); phaser coil the improved hub and shield buffer; disruptor matrix the improved yard and shield buffer (Romulans' also the improved hub); energy the advanced hub and tracking; special weapons tracking and the advanced yard; sensor nothing; away team, trooper centre, infiltration lab the sensor lab. At F1's start the Federation has no construction yard, so no hub upgrade shows. Reluva now offers upgrades on their building's pages only, with these prerequisites.

### Vehicle production

- **One list of orders for all the yards:** an order joins the side's
  list (false if no vehicle yard stands or the colony is at its size
  limit; the colony told if the store can't pay for it now). Orders bind
  to no yard: a yard free (finished, crewed, not razed) takes the waiting
  order of the highest priority, oldest first, that its store can pay
  for, and pays as it starts. A building's worker bee (priority 2) comes
  before the player's orders (1). The vehicle menu lists those in work at
  a yard first, then the player's waiting, as the yards will take them.
- **A job** is its build value × 300 power units; each tick a running yard
  takes up to 300 from its buffer, times its efficiency; it starts above
  0.35 and stops below 0.2. Then the vehicle rolls out through the yard's
  dock: a tick's wait, a clear check, the release leg `LOCK` to `RELEASE`
  three times over, another check, `RELEASE` to `DEPARTURE`, each leg its
  length over the vehicle's dock speed, at least 10 ticks ([bees.md](bees.md#docking)).
  A tank takes about 9.5 s from the Federation's yard, 4-6 s from the
  Klingons', 7.3 s from the Romulans'; a scout less, a bee 2-3 s.
- **A yard lost:** what it had made goes with it (deleted, so still in
  COLONY SIZE), nothing is paid back, and the order waits again where it
  was in the list, to be paid for again; a vehicle rolling out is killed
  with it.

- **"Vehicle Manufacture Delayed!":** a yard's think (0x5f05b0) posts "Insufficient crew" (0x6715c4) when it isn't crewed, and "Insufficient resources" (0x6714f4) when its store can't pay, each on its own 600 ms clock (0x85ef64, 0x85ef60), for the player's race only, with FED001c, KLI001a or ROM001b.

### Still open

What the executable doesn't fix, from the training missions' timings: the
bees carry about 2 t of ore a second from each mine (one mine fed the
processor some 1.1 t of its own ore and 0.2 t of each other a second in
C7) *(seen, not traced)*.

## In Reluva

`Economy` (`src/engines/newworlds/game/economy.cpp`) runs all of this for
every colony; the computer's colonies pay nothing for what they build and
make ([ai.md](ai.md#ai-colonies)). The New Worlds panel and the vehicle
menu are drawn by `src/engines/newworlds/ui/mission_hud.cpp`. Tests:
`tests/engines/newworlds/unit/economy.cpp`.

## Sources and checks

- **Where the facts come from:** STNW.exe at the addresses given; the
  training missions' timings and each race's builds recorded in November
  2026 ([research/traces-2026-11-13-to-20.md](../research/traces-2026-11-13-to-20.md)).
- **How it was checked:** the recorded starting colony sizes and build
  times; the full play check (`reluva-tool newworlds play-check`).
