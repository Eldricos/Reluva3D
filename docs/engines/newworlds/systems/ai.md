# Star Trek: New Worlds: the computer's sides

> **Status:** done · **Code:** `src/engines/newworlds/game/ai_sides.cpp`, `src/engines/newworlds/game/ai_data.cpp` · **Checked against:** the exe's code, and recordings of play (K1, F1, J2; November 2026) · **Confidence:** from the code unless marked

## Overview

Every side slot but the player's is played by the game: the other
empires' colonies build and make vehicles, and every side, the natives
included, carries out the orders its mission gives it (patrols, guards,
sweeps, assaults, builds), some from the start and some when the script
sends them. None of it is a planner: it's the mission's records run as
the game runs them.

## How it works

### AI colonies

- **The orders** (each side's AI unit orders in its mission records,
  0xe4 bytes each; [exe-tables.md](../formats/exe-tables.md#levels)):
  task 1, 2 patrol (round the waypoints; 2 a sweep), 4 guard (the first
  waypoint), 5-8 assault (along the waypoints, fighting what it meets), 3
  build (a building of the type at the first waypoint, once), 9 build and
  keep built, 10 never. Named orders wait for the script (`ai <side>
  <name>`), but named builds start armed; unnamed ones run from the start.
  None runs before its mission time.
- **Armed:** the unnamed ones, the named builds, patrols and sweeps (on
  their delay), and named orders in mode 3, which form at once (a mode 3
  assault then holds at its first waypoint until its message); a named
  guard or assault in another mode waits for its message.
- **May start:** its delay passed (patrols, sweeps and builds; guards and
  assaults have none); a sweep (task 2, but for modes 3, 5 and 6) only with
  an enemy within 50000 of its last waypoint; an assault only while its
  target side has anything left.
- **Its units** are beamed in where the game's attack group puts them, or
  are the side's own idle ones of the type, nearest first; those it lacks
  are asked of the side's vehicle yards, and the group sets off once it has
  them all. Units an order beams in carry its name as their label (the
  scripts' group). At the end of its legs a looping patrol (task 1) goes
  round again, a sweep (2) lets its units go and waits to sweep again, a
  patrol or sweep in mode 5 or 6 becomes a guard there, and an assault
  (5-8) goes for its target side, nearest first, each unit dealing first
  with what attacks it. A guard (4) goes to its spot and holds it (mode 4:
  protecting all its side).
- **The other colonies** (slots 0-2) each run an economy as the player's
  does, except that what they build and make costs them nothing, and their
  build orders don't wait for what a building needs or for room in the
  colony. Orders the game marks as also for a human side run for the
  player too, with the player's units.
- **The natives' factories** (a Taubat hangar, a Metar portal) make one
  unit at a time, free: its build value in ticks at full speed, a tick to
  finish, then the roll out through its dock as a yard's; a Metar portal
  gives one every 8-15 s, a Taubat hangar one every 8.7 s.

### AI build orders

A build order's spot is its location record (block x, block y, node) as a
world point (0x4f61f0), fixed at the start; the task (0x5e1260; 0x5e15f0
for task 9) tests it each tick with the hologram's test for its kind
([construction.md](construction.md#building-placement)), for good: no
search for another spot, and one already built on, or whose ground won't
take it, waits there for ever.

### AI groups

- The group commander (built 0x5e56d0/0x5e5930) gives each member a leg's move once (0x5e6200) and waits on each move's report (0x603aa0 -> 0x5e6880). A move held up with no way round (0x5f585d) ends where the unit stands and reports exactly as an arrival: no failure, retry or nearby point, and the member is never sent to that waypoint again. The last member's report gives the next leg in the same tick; fighting holds nothing up and a leg has no minimum time. Each report also gives the unit fire at will for 2000 ticks, renewed.
- By driver: a looping patrol steps its leg round (one waypoint: stays); a sweep ends releasing its units to fire at will; a mode 5 or 6 patrol's last leg is the protect order itself, given from the waypoint before with the last as its post (kind 5's objects round where each unit stands as it's ordered, 0x6003b0); an assault's last leg is the attack on its target side (kind 9), given at that leg's index, not a drive to the last waypoint; a guard's leg end does nothing.
- Reluva's groups now do so (`AiSides::steer`, `Running::sent`; state version 40): each member is sent once a leg and a move that stops short counts as its arrival, where Reluva had sent it again each second; the leg ends as the last move does, fighting or not, without the 2-second floor; assaults turn on their target side at the last leg; mode 5 and 6 patrols get their protect order at the waypoint before the last.
- What the full check shows with it: K7's two Taubat artillery patrols, single units looping between 182:314 and 182:302 in opposite directions (the mission's own data), meet head-on on that track every lap, each giving up and turning for its other waypoint; the check flags them, as it did before. In R14 a Taubat tank on its assault's target side stands 657 beyond its reach of a Romulan scout whose nearer spots are all closed, its approach spot where it stands, so it stays (the exe's approach rule, 0x5ffc10, re-planned the same every few ticks). Neither is a fault of the reimplementation.
- A group that has lost a member never gets another move (+0x50, the count wanted, is never lowered, 0x5e6aa0; a move is given only with that many idle, 0x5e6200). Confirmed by recordings of K1 (2026-11-15 19:45 and 19:51): a pair of Taubat tanks patrolling their loop; with one destroyed, the other stopped where it stood and didn't move again in the 4.5 minutes after. Reluva's groups now so (`AiSides::steer`): a patrol or an assault short of a member is given nothing more (an assault never turns on its target), its units left on fire at will; a sweep's leg still steps every 100 s while none of its units moves (the fire-at-will renewal's report), so it comes to its end and lets its units go.
- The full check with it (600 s, every mission and side, every savestate loading the same): groups halted by a loss are no longer counted stuck. What it still flags: K7's two artillery patrols meeting head-on (the mission's data) and a Taubat tank there held up a while (free by 900 s); R14's tank 657 beyond reach with no nearer spot (the exe's approach rule); J4's Metar jii held up a while (free by 900 s). J7's Taubat tank aimed at a Hubrin up a slope with every muzzle's line in the ground, so no shot goes and fire at will keeps it as its target (the per-gun muzzle rule), is now told as such.
- Since followed (`AiSides::moveLate`, `gather`, `order`, `rearm`; state version 41): a ground member's move is given late, the group's running count mod 12 plus one ticks on (0x5f7950; a flier's at once, its mover skips the wait), so a group sets off staggered; as each member joins on the first leg, the move is given again to every member (0x5e6200 asked with one idle); a named sweep holds at its first waypoint, on fire at will, until its message, the first message releasing it and any later one read as nothing, an abort with its group out ending it for good (0x5e1ca0, 0x5e0620); the units a sweep lets go stay on fire at will for 100 s before a new group may take them; a sweep's delay is never skipped by a message, only a patrol's (0x5e24f0, 0x5e1b70).
- What the full check shows with it: R8's met-corridor, met-plateau and met-valley sentinels and R9's kli and met sentinels now stand at their first waypoints, as the script's trace has them (released by the abort, or never); the check no longer counts a held sweep stuck (`OrderStatus::holding`). A group's leg time is now counted from when it's whole, not from its start, so one that took its time gathering (J7's fed-assault-kli-random4, its last tank made 360 s on) isn't called idle.

### Group counts

Each object type has class bits: 0x2 a small building, 0x4 a large one,
0x8 a mine, 0x10 a turret, 0x100 an armed vehicle, 0x40000 an armed APC,
0x400000 a science vehicle, 0x4000000 a scout. Each side's groups count by
class its small and large buildings and its armed vehicles, standing and
not held by another side, and its colony's size, small + 3 × large, as a
share of what it was at the start; the scripts read them
([mission-scripts.md](mission-scripts.md#script-effects)).

## In Reluva

`AiSides` (`src/engines/newworlds/game/ai_sides.cpp`: `AiSides::steer`,
`moveLate`, `gather`) runs the orders; the sides' records are generated
from a study of STNW.exe into `src/engines/newworlds/game/ai_data.cpp`.
Tests: `tests/engines/newworlds/unit/ai.cpp`. `reluva-tool newworlds
play-check` runs every mission and side headless and flags units stuck or
idle.

## Sources and checks

- **Where the facts come from:** STNW.exe at the addresses given.
- **How it was checked:** recordings of K1 (2026-11-15 19:45 and 19:51: a
  pair of Taubat tanks patrolling, one destroyed, the other stopped) and
  the full play check (600 s, every mission and side).
